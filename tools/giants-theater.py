"""Cache only the disc's boot resources and character movies for the local viewer.
The original image and the game's installed game-data folder are never written.
"""

import pathlib, subprocess, shlex, struct, sys, re

sys.path.insert(0, "lib/forge/tools/shaders")
import xdvdfs

iso = subprocess.check_output(
    ["adb", "shell", "ls /sdcard/Roms/xb360/*Giants*.iso"], text=True
).strip()
if not iso.endswith(".iso") or "\n" in iso:
    raise ValueError("Expected one Giants ISO")


class Reader:
    def seek(self, pos):
        self.pos = pos

    def read(self, n):
        p = self.pos
        return subprocess.check_output(
            [
                "adb",
                "exec-out",
                f"dd if={shlex.quote(iso)} bs=2048 skip={p//2048} count={(p%2048+n+2047)//2048} 2>/dev/null",
            ]
        )[p % 2048 : p % 2048 + n]


f = Reader()
base = xdvdfs.find_partition(f)
f.seek(base + 32 * 2048 + 20)
listing = []
xdvdfs.walk(f, base, *struct.unpack("<II", f.read(8)), "", listing)
files = {
    name.lower().lstrip("/"): (base + sector * 2048, n)
    for name, n, sector in listing
    if n
}
root = "/sdcard/Arkeyan/Giants/launcher-cache/theater"


def shell(cmd):
    return subprocess.check_output(["adb", "shell", cmd], text=True).strip()


names = "default.xex alchemy.xml permanent/bootstrap.bld item/legal.bld permanent/global.arc permanent/global.bld character/init_setup.bld level/title.arc level/title.bld movies/tfb_logo_640x456.mov".split()
clips = [k for k in files if re.fullmatch(r"movies/[a-z]+\.mov", k)]
assert len(clips) == 48
for k in names + clips:
    path = root + ("/clips/" + k.split("/")[-1] if k in clips else "/player/" + k)
    pos, n = files[k]
    assert pos % 2048 == 0
    shell(
        f"mkdir -p {path.rsplit('/',1)[0]} && dd if={shlex.quote(iso)} of={path}.part bs=2048 skip={pos//2048} count={(n+2047)//2048} 2>/dev/null && test $(stat -c %s {path}.part) -ge {n} && truncate -s {n} {path}.part && mv {path}.part {path}"
    )
    print(k, n, flush=True)
digest = shell(f"sha256sum {root}/player/default.xex").split()[0]
manifest = (
    "gamedata 1\nxex="
    + digest
    + "\ncomplete=1\n"
    + "".join(f"file\t{files[k][1]}\t{k}\n" for k in names)
)
subprocess.run(
    ["adb", "shell", "cat > " + root + "/index"], input=manifest.encode(), check=True
)
