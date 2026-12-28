#!/usr/bin/env python3
"""Read character and element cues from the owner's Giants ISO on the Odin.

Run from the source root with adb and ffmpeg on PATH. No game data is shipped.
Only reads the necessary sectors. Writes WAVs to private/cues for local use.
"""

import struct, subprocess, sys, pathlib, re, shlex

import os
native = os.getenv("GIANTS_GALLERY_BIN")
ffmpeg = str(pathlib.Path(native) / "libgallery-audio.so") if native else "ffmpeg"
if native:
    ambient = "--ambient" in sys.argv
    out = pathlib.Path("private/ambient" if ambient else "private/cues")
    out.mkdir(parents=True, exist_ok=True)
    # files, entries and entry are supplied by the shared ISO reader.
else:
    sys.path.insert(0, "lib/forge/tools/shaders")
    import xdvdfs
    import giants_extract as iga

    ambient = "--ambient" in sys.argv
    if ambient:
        sys.argv.remove("--ambient")
    iso = (
        sys.argv[1]
        if len(sys.argv) > 1
        else subprocess.check_output(
            ["adb", "shell", "ls /sdcard/Roms/xb360/*Giants*.iso"], text=True
        ).strip()
    )
    if not iso.endswith(".iso") or "\n" in iso:
        raise SystemExit("Supply one Giants ISO path on the device.")


    class Disc:
        def seek(self, o):
            self.o = o

        def read(self, n):
            cmd = f"dd if={shlex.quote(iso)} bs=2048 skip={self.o // 2048} count={(n + self.o % 2048 + 2047) // 2048} 2>/dev/null"
            data = subprocess.check_output(["adb", "exec-out", cmd])
            return data[self.o % 2048 : self.o % 2048 + n]


    f = Disc()

    base = xdvdfs.find_partition(f)
    f.seek(base + 32 * 2048 + 20)
    listing = []
    xdvdfs.walk(f, base, *struct.unpack("<II", f.read(8)), "", listing)
    files = {name.lower(): (base + sector * 2048, n) for name, n, sector in listing if n}
    out = pathlib.Path("private/ambient" if ambient else "private/cues")
    out.mkdir(parents=True, exist_ok=True)


    def entries(path):
        pos, n = files[path]
        f.seek(pos)
        head = f.read(min(n, 65536))
        ents = iga.iga_entries(head)
        if not ents:
            return
        offs, names = struct.unpack_from("<II", head, 28)
        f.seek(pos + offs)
        names = f.read(names)
        for i, (o, len_, flag) in enumerate(ents):
            start = struct.unpack_from("<I", names, i * 4)[0]
            name = names[start:].split(b"\0", 1)[0].decode("latin-1")
            yield name, pos + o, len_, flag


    def entry(pos, n, flag):
        f.seek(pos)
        data = f.read(n)
        if flag == 0xFFFFFFFF:
            return data
        return iga.unpack(lambda o, n: data[o : o + n], 0, n)


def decode(bank, target):
    assert bank[:4] == b"FSB5"
    ver, count, headers, names, size, codec = struct.unpack_from("<6I", bank, 4)
    assert count == 1 and codec == 10
    start = 60 if ver else 64
    (field,) = struct.unpack_from("<Q", bank, start)
    rate = [4000, 8000, 11000, 11025, 16000, 22050, 24000, 32000, 44100, 48000, 96000][
        (field >> 1) & 15
    ]
    channels = ((field >> 5) & 3) + 1
    samples = field >> 34
    more = field & 1
    at = start + 8
    while more and at < start + headers:
        (chunk,) = struct.unpack_from("<I", bank, at)
        at += 4
        kind = chunk >> 25
        more = chunk & 1
        if kind == 2:
            (rate,) = struct.unpack_from("<I", bank, at)
        if kind == 1:
            channels = bank[at]
        at += (chunk >> 1) & 0xFFFFFF
    data = bank[start + headers + names :][:size]
    fmt = struct.pack(
        "<HHIIHHHHIIIIIIIBBH",
        0x166,
        channels,
        rate,
        rate * channels // 4,
        channels * 2,
        16,
        34,
        1,
        4 if channels == 1 else 3,
        samples,
        65536,
        0,
        samples,
        0,
        0,
        0,
        4,
        (size + 65535) // 65536,
    )

    def chunk(tag, d):
        return tag + struct.pack("<I", len(d)) + d

    wav = chunk(b"RIFF", b"WAVE" + chunk(b"fmt ", fmt) + chunk(b"data", data))
    subprocess.run(
        [
            ffmpeg,
            "-hide_banner",
            "-v",
            "error",
            "-y",
            "-i",
            "pipe:0",
            "-ac",
            "1",
            "-ar",
            "32000",
            "-af",
            "volume=-5dB",
            "-t",
            str(min(45 if ambient else 4, samples / rate)),
            "-c:a",
            "pcm_s16le",
            str(out / target),
        ],
        input=wav,
        check=True,
    )


if ambient:
    loops = {
        "am_exterior_day_birds.wav",
        "am_hub_ship_windy.wav",
        "am_windy_ice_external.wav",
        "am_titan_cave.wav",
        "am_night_exterior.wav",
        "am_air_docks_wind_birds.wav",
    }
    for name, *args in entries("/permanent/global.arc"):
        filename = name.split("/")[-2]
        if filename in loops:
            decode(entry(*args), filename)
            loops.remove(filename)
    if loops:
        raise SystemExit(f"Missing loops {sorted(loops)}")
    sys.exit(0)

seen = set()
for path in sorted(files, key=len):
    m = re.match(r"^/character/(\d{3})_.+\.arc$", path)
    if not m or m[1] == "099" or m[1] in seen:
        continue
    options = [
        (name, *args)
        for name, *args in entries(path)
        if re.search("/champion_audio/[^/]+/vo_", name) and "evil_" not in name
    ]
    choices = sorted(
        (
            next(
                (
                    i
                    for i, key in enumerate(
                        [
                            "catchphrase",
                            "catch_phrase",
                            "battle_cry",
                            "victory",
                            "success",
                            "additional_lines",
                            "level_up",
                        ]
                    )
                    if key in name
                ),
                10,
            ),
            name,
            args,
        )
        for name, *args in options
    )
    if choices:
        seen.add(m[1])
        _, name, args = choices[0]
        print(m[1], name.split("/")[-2], flush=True)
        decode(entry(*args), str(int(m[1])) + ".wav")
    else:
        print("skip", path, flush=True)
for name, *args in entries("/permanent/global.arc"):
    if "ui_elemental_strength_" in name and name.split("/")[-2].split("_")[-1] in (
        "death.wav",
        "earth.wav",
        "air.wav",
        "fire.wav",
        "life.wav",
        "water.wav",
        "magic.wav",
        "tech.wav",
    ):
        decode(
            entry(*args), name.split("/")[-2].split("_")[-1].replace("death", "undead")
        )

# A short sweep from the disc's title logo for page and cursor moves.
for name, *args in entries("/level/title.arc"):
    if "/fx_giant_logo_out.wav/" not in name:
        continue
    decode(entry(*args), "logo-out.wav")
    subprocess.run(
        [
            ffmpeg,
            "-loglevel",
            "error",
            "-y",
            "-i",
            str(out / "logo-out.wav"),
            "-t",
            "0.14",
            "-af",
            "afade=t=in:d=0.006,afade=t=out:st=0.065:d=0.075",
            str(out / "move.wav"),
        ],
        check=True,
    )
    break
