"""Build an offline gallery, one resumable job at a time, from a verified local ISO."""
import os
import sys
from pathlib import Path
import fcntl
import hashlib
import json
import re
import runpy
import shutil
import struct
import subprocess
import tempfile
import traceback

tools = Path(__file__).resolve().parent
sys.path.insert(0, str(tools))
from disc import Disc
from bind_mesh import extract

native = Path(os.environ["GIANTS_GALLERY_BIN"])
scratch = Path("private")
cache = Path(sys.argv[2])
cache.mkdir(parents=True, exist_ok=True)
lock = open("gallery.lock", "a")
fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
disc = Disc(sys.argv[1])
files = disc.files
signature = hashlib.sha256(repr(sorted(files.items())).encode())
signature.update(disc.read(*files["/default.xex"]))
identity = signature.hexdigest()
ledger = Path("gallery-v1-" + identity + ".json")
try:
    state = json.loads(ledger.read_text())
except (FileNotFoundError, ValueError):
    state = {}
repair = "--repair" in sys.argv
failures = []



def progress(label):
    print("GALLERY " + label, flush=True)


def complete(items):
    try:
        return bool(items) and all((cache/p).stat().st_size == n and n > 0 for p,n in items.items())
    except OSError:
        return False


def publish(relative, source, length, outputs):
    # Only a complete file becomes visible to the renderer. Leave existing caches
    # alone when their sizes match, including a previous desktop extraction.
    target = cache / relative
    if length <= 0:
        raise ValueError("Empty preview")
    if repair or not target.is_file() or target.stat().st_size != length:
        target.parent.mkdir(parents=True, exist_ok=True)
        partial = target.with_name("." + target.name + ".partial")
        try:
            with partial.open("wb") as dest:
                while dest.tell() < length:
                    data = source.read(min(1024*1024, length-dest.tell()))
                    if not data:
                        raise IOError("Incomplete file")
                    dest.write(data)
            partial.replace(target)
        finally:
            partial.unlink(missing_ok=True)
    outputs[str(relative)] = length


def run(label, task):
    if not repair and complete(state.get(label)):
        return
    progress(label)
    # Reserve room for Android and for the largest single atomic copy.
    reserve = 512 if label == "Soul Gem movies" else 320
    if shutil.disk_usage(cache).free < reserve*1024*1024:
        progress("Storage low · Free space and reopen Giants")
        sys.exit(3)
    if scratch.exists():
        shutil.rmtree(scratch)
    for folder in ("portal", "models", "hats/icons"):
        (scratch/folder).mkdir(parents=True, exist_ok=True)
    outputs = {}
    try:
        task(outputs)
        for group in ("scenes","models","portal","wardrobe","poses","motions","hats/icons","cues","ambient"):
            for f in sorted((scratch/group).glob("*")):
                if not f.is_file() or f.suffix in (".igz",".tmp"):
                    continue
                dest = "hat-models" if group == "hats/icons" else group
                with f.open("rb") as src:
                    publish(Path(dest)/f.name, src, f.stat().st_size, outputs)
        if not complete(outputs):
            raise ValueError("Incomplete batch")
        state[label] = outputs
        tmp = ledger.with_suffix(".tmp")
        tmp.write_text(json.dumps(state))
        tmp.replace(ledger)
    except Exception as exc:
        traceback.print_exc()
        if isinstance(exc, OSError) and exc.errno == 28:
            progress("Storage low · Free space and reopen Giants")
            sys.exit(3)
        failures.append(label)
    finally:
        shutil.rmtree(scratch, ignore_errors=True)


def scenes(outputs):
    from PIL import Image
    folder = scratch/"scenes"
    folder.mkdir()
    for name,*args in disc.entries("/permanent/global.arc"):
        match = re.search(r"ui_levelfullscreen2/(fullscreen_2[0-9]{2}\.png)/", name)
        if not match:
            continue
        with tempfile.TemporaryDirectory() as td:
            raw = Path(td)/"scene.igz"
            raw.write_bytes(disc.entry(*args))
            meta = subprocess.check_output([native/"libgallery-textures.so",raw,td],text=True)
            tex, w, h, *_ = meta.split()
            Image.frombytes("RGBA",(int(w),int(h)),(Path(td)/tex).read_bytes()).save(folder/match[1])
    if len(list(folder.glob("*.png"))) != 16:
        raise ValueError("Missing chapter scenes")


def figure(path):
    edition = path.endswith(("_alt.bld","_legendary.bld","_red.bld","_dark.bld"))
    folder = scratch/"models"
    if edition:
        folder /= "editions"
        folder.mkdir()
    f = folder / Path(path).with_suffix(".igz").name
    f.write_bytes(disc.level(path))
    tid = int(f.name[:3])
    if not edition:
        with (folder/f"{tid}.mesh").open("wb") as out:
            for points, indices in extract(f.read_bytes(), tid):
                out.write(struct.pack("<II",len(points),len(indices)))
                for point in points:
                    out.write(struct.pack("<3f",*point))
                out.write(struct.pack("<%dH"%len(indices),*indices))
    sys.argv = ["portal", "--gallery"]
    portal["bake"](f)
    subprocess.run([native/"libgallery-poses.so","single"], check=True)
    sys.argv = ["portal", "--showcase"]
    portal["bake"](f)
    sys.argv = ["portal", "--motions"]
    for motion in (1,2):
        portal["bake"](f,motion)


def hat(path):
    f = scratch/"hats"/(Path(path).name+"0")
    f.write_bytes(disc.level(path))
    hats["render"](f,int(f.stem[-3:])+1)


def audio(ambient):
    sys.argv = ["cues"] + (["--ambient"] if ambient else [])
    try:
        runpy.run_path(str(tools/"giants-cues.py"),init_globals={
            "files":files, "entries":disc.entries, "entry":disc.entry})
    except SystemExit as e:
        if e.code:
            raise ValueError(e.code)


def movies(outputs):
    boot = "default.xex alchemy.xml permanent/bootstrap.bld item/legal.bld permanent/global.arc permanent/global.bld character/init_setup.bld level/title.arc level/title.bld movies/tfb_logo_640x456.mov".split()
    clips = [k[1:] for k in files if re.fullmatch(r"/movies/[a-z]+\.mov", k)]
    if len(clips) != 48:
        raise ValueError("Missing Soul Gems")
    for name in boot+clips:
        dest = "clips/"+Path(name).name if name in clips else "player/"+name
        pos, size = files["/"+name]
        disc.stream.seek(pos)
        publish(Path("theater")/dest, disc.stream, size, outputs)
    digest = hashlib.sha256(disc.read(*files["/default.xex"])).hexdigest()
    index = "gamedata 1\nxex="+digest+"\ncomplete=1\n"+"".join(
        f"file\t{files['/'+k][1]}\t{k}\n" for k in boot)
    import io
    publish("theater/index", io.BytesIO(index.encode()), len(index), outputs)


if __name__ == "__main__":
    progress("Checking your gallery")
    if not repair and len(state) == 167 and all(complete(items) for items in state.values()):
        progress("Gallery ready")
        sys.exit(0)
    scratch.mkdir(exist_ok=True)
    portal = runpy.run_path(str(tools/"giants-portal.py"))
    hats = runpy.run_path(str(tools/"giants-hats.py"))
    models = sorted(k for k in files if re.fullmatch(r"/character/[0-9]{3}_[a-z0-9_]+\.bld",k)
                    and not k.startswith("/character/099_") and not k.endswith("/113_sniper.bld"))
    outfits = sorted(k for k in files if re.fullmatch(r"/outfit/hat_[0-9]{3}\.bld", k))
    if len(models) != 67 or len(outfits) != 96:
        raise ValueError("Incomplete Giants disc")
    run("Chapter artwork", scenes)
    for i,path in enumerate(models):
        run(f"Skylanders {i+1} / {len(models)}", lambda outputs: figure(path))
    for i,path in enumerate(outfits):
        run(f"Hats {i+1} / {len(outfits)}", lambda outputs: hat(path))
    run("Voice lines and menu sounds", lambda outputs: audio(False))
    run("Skylands ambience", lambda outputs: audio(True))
    run("Soul Gem movies", movies)
    if failures:
        print("Unfinished", failures, flush=True)
        progress("Incomplete · Reopen Giants to retry")
        sys.exit(2)
    progress("Gallery ready")
