"""Render the user's extracted Giants outfit archives with the Home renderer.
Run from the repository root in the portal tool's environment. No assets included.
"""

import os, runpy, subprocess, tempfile, struct
from pathlib import Path
from PIL import Image
import numpy as np

g = runpy.run_path(str(Path(__file__).with_name("giants-portal.py")))
native = os.getenv("GIANTS_GALLERY_BIN")
data = g["parse"].__globals__
root = Path("private/hats")
out = root / "icons"
out.mkdir(parents=True, exist_ok=True)


def render(f, index):
    g["parse"](f)
    chunks = []
    for obj in data["objs"]["tfbRuntimeTechniqueInstance"]:
        name, geometry, tex = g["technique"](obj)
        if 0 not in tex:
            continue
        if index == 26:
            pos, _, _, uv, ids = g["geometry"](geometry)
        else:
            pos, uv, ids = g["geometry"](geometry, True)
        assert ids.max() < len(pos) and len(ids) % 3 == 0
        chunks.append((pos, uv, ids, tex[0]))
    maps = list(dict.fromkeys(c[-1] for c in chunks))
    points = np.concatenate([c[0] for c in chunks])
    mid = (points.min(0) + points.max(0)) / 2
    scale = 15000 / np.ptp(points, axis=0).max()
    with tempfile.TemporaryDirectory() as td:
        log = subprocess.check_output(
            [Path(native) / "libgallery-textures.so" if native else "private/giants-textures", str(f), td], text=True
        )
        dims = {
            int(id): (int(w), int(h))
            for id, w, h, *_ in [r.split() for r in log.splitlines()]
        }
        path = Path(td) / "hat.portal"
        with path.open("wb") as stream:
            stream.write(struct.pack("<4s4I", b"GP01", 1, 1, len(maps), len(chunks)))
            for m in maps:
                stream.write(struct.pack("<II", *dims[m]))
                stream.write((Path(td) / str(m)).read_bytes())
            for p, uv, ids, m in chunks:
                stream.write(struct.pack("<III", len(p), len(ids), maps.index(m)))
                stream.write(uv.astype("<f4").tobytes())
                stream.write(ids.astype("<u2").tobytes())
                stream.write(np.rint((p - mid) * scale).astype("<i2").tobytes() * 2)
        # Reuse this renderer's texture and UV layout. Preserve the original
        # pivot in game units instead of centring as for the thumbnail.
        target = Path("private/wardrobe")
        target.mkdir(exist_ok=True)
        with (target / f"hat{index}.mesh").open("wb") as stream:
            stream.write(struct.pack("<4s4I", b"GP01", 1, 1, len(maps), len(chunks)))
            for m in maps:
                stream.write(struct.pack("<II", *dims[m]))
                stream.write((Path(td) / str(m)).read_bytes())
            for p, uv, ids, m in chunks:
                stream.write(struct.pack("<III", len(p), len(ids), maps.index(m)))
                stream.write(uv.astype("<f4").tobytes())
                stream.write(ids.astype("<u2").tobytes())
                assert abs(p).max() < 8
                stream.write(np.rint(p * 4096).astype("<i2").tobytes() * 2)
        im = Image.frombytes(
            "RGBA", (576, 448), subprocess.check_output([Path(native) / "libgallery-hat.so" if native else "private/hats/render", path])
        )
        im = im.crop(im.getbbox())
        im.thumbnail((192, 192), Image.Resampling.LANCZOS)
        im.save(out / f"{index}.png")


if __name__ == "__main__":
    archives = sorted(root.glob("hat_*.bld0"))
    if not archives:
        raise SystemExit("Run tools/giants-models.py --extras first.")
    for f in archives:
        render(f, int(f.stem[-3:]) + 1)
