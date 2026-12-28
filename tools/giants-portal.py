"""Build local preview caches from the owner's Giants Xbox 360 IGZ files.
Run tools/giants-models.py first. Requires numpy, Pillow, scipy, soulstruct-havok.
"""

from pathlib import Path
import re, struct, sys, subprocess, tempfile, collections, os
import numpy as np
from PIL import Image
if os.getenv("GIANTS_GALLERY_BIN"):
    from giants_animation import Rotation, decode
else:
    from scipy.spatial.transform import Rotation
    from soulstruct.havok.spline_compression import SplineCompressedAnimationData

root = Path("private/models")
out = Path("private/portal")
out.mkdir(exist_ok=True)


def u(p):
    return struct.unpack_from(">I", b, p)[0]


def addr(x):
    return sec[1 + (x >> 24)] + (x & 0xFFFFFF)


def string(p):
    return b[p : b.index(b"\0", p)].decode("latin1")


def name(o):
    return string(addr(u(o + 8)))


def parse(f):
    global b, sec, objs, handles, types
    b = f.read_bytes()
    assert b[:8] == b"IGZ\1\0\0\0\6"
    sec = [u(i * 16 + 16) for i in range(16)]
    p = sec[0]
    count = u(p + 16)
    p += u(p + 12)
    for k in range(count):
        t, n, l, a = u(p), u(p + 12), u(p + 16), p + u(p + 20)
        if t == 0:
            types = b[a : p + l].split(b"\0")
        if t == 10:
            handles = a
        if t == 5:
            ns = iter(c for s in b[a : p + l] for c in (s & 15, s >> 4))
            x = 0
            objs = collections.defaultdict(list)
            for i in range(n):
                v = 0
                shift = 0
                while True:
                    c = next(ns)
                    v |= (c & 7) << shift
                    shift += 3
                    if c < 8:
                        break
                x = (x + v * 4 + 4) & 0xFFFFFFFF
                o = addr(x)
                objs[types[u(o)].decode()].append(o)
        p += l


def fix(h):
    d = h + u(h + 180)
    return d, {
        u(x): u(x + 4)
        for x in range(d + u(h + 184), d + u(h + 188), 8)
        if u(x) != 0xFFFFFFFF
    }


def clips():
    return [
        (name(o).split("/")[-1].lower().split(".ma")[0], addr(u(o + 24)))
        for o in objs["tfbPhysicsAnimation"]
        if u(o + 24)
    ]


def inspect():
    for f in sorted(root.glob("*.igz")):
        if "113_sniper" in str(f):
            continue
        parse(f)
        c = clips()
        print(
            f.name[:3],
            len(objs["igSkeleton2"]),
            len(objs["igActor2"]),
            len(objs["igBlendMatrixSelect"]),
            len(objs["igSkeletonBone"]),
            [k for k, h in c if "spawn" in k or "idle" in k or "portal" in k][:6],
        )


if __name__ == "__main__" and "--inspect" in sys.argv:
    inspect()
    quit()


def bone_data(s):
    m = (u(s + 16) & 0xFFFFFF) // 64
    pos = addr(u(s + 20))
    inverse = (
        np.frombuffer(b, ">f4", 16 * m, pos)
        .astype(np.float32)
        .reshape(m, 4, 4)
        .transpose(0, 2, 1)
    )
    bone = addr(u(s + 12))
    bone = addr(u(bone + 20))
    global imap
    imap = {
        name(t).lower(): u(t + 16)
        for t in [addr(u(bone + 4 * i)) for i in range(m + 1)]
        if u(t + 16) < m
    }
    for match in re.finditer(bytes.fromhex("57e0e05710c0c010"), b):
        hk = match.start()
        if u(hk + 180) not in (352, 384):
            continue
        d, ref = fix(hk)
        offset = 64 if u(hk + 180) == 384 else 0
        if u(d + 208 + offset) != m:
            continue
        names = [
            string(d + ref[ref[216 + offset] + 8 * i]).split(":")[-1].lower()
            for i in range(m)
        ]
        if all(x in imap for x in names):
            break
    else:
        raise ValueError("skeleton mismatch")
    parents = np.frombuffer(b, ">i2", m, d + ref[204 + offset])
    bind = (
        np.frombuffer(b, ">f4", m * 12, d + ref[228 + offset])
        .astype(float)
        .reshape(m, 12)
    )
    order = np.argsort([imap[x] for x in names])
    return parents, bind, order, inverse


def matrices(data, parents):
    a = np.zeros((*data.shape[:2], 4, 4), np.float32)
    a[:, :, 3, 3] = 1
    a[:, :, :3, 3] = data[:, :, :3]
    a[:, :, :3, :3] = (
        Rotation.from_quat(data[:, :, 4:8].reshape(-1, 4))
        .as_matrix()
        .reshape(*data.shape[:2], 3, 3)
        * data[:, :, None, 8:11]
    )
    for i, parent in enumerate(parents):
        if parent >= 0:
            a[:, i] = a[:, parent] @ a[:, i]
    return a


def animate(h, sk):
    parents, bind, order, inverse = sk
    d, ref = fix(h)
    assert u(d + 216) == 3 and u(d + 224) <= len(parents)
    z = ref[324] + d
    if os.getenv("GIANTS_GALLERY_BIN"):
        x = decode(b[z:z + u(d+328)], u(d+224), u(d+252), u(d+248), u(d+256))
    else:
        s = SplineCompressedAnimationData(
            list(b[z : z + u(d + 328)]), u(d + 224), u(d + 252), False
        )
        frames = s.to_interleaved_transforms(u(d + 248), u(d + 256))
        x = np.array(
            [
                [
                    (
                        list(t.translation.data)
                        + [0]
                        + list(t.rotation.data)
                        + list(t.scale.data)
                        + [0]
                    )
                    for t in row
                ]
                for row in frames
            ]
        )
    mapping = np.frombuffer(b, ">i2", u(d + 224), d + max(ref.values()))
    assert (
        min(mapping) >= 0
        and max(mapping) < len(parents)
        and len(set(mapping)) == len(mapping)
    )
    pose = np.broadcast_to(bind, (len(x), *bind.shape)).copy()
    pose[:, mapping] = x
    x = pose
    a = matrices(x, parents)
    return (a[:, order] @ inverse)[:, :, :3, :]


def parts(index=0):
    group = objs["igBlendMatrixSelect"][index]
    lst = addr(u(group + 32))
    for j in range(u(lst + 8)):
        o = addr(u(addr(u(lst + 20)) + j * 4))
        if types[u(o)] != b"tfbRuntimeTechniqueInstance":
            continue
        yield technique(o)


def technique(o):
    g = addr(u(o + 40))
    assert types[u(g)] == b"igGeometryAttr"
    q = addr(u(o + 48))
    tex = {}
    for k in range(u(q + 8)):
        i = addr(u(addr(u(q + 20)) + 4 * k))
        if types[u(i)] == b"tfbAlphaTextureUnitIDAttr":
            img = addr(u(addr(u(i + 16)) + 48))
            tex[u(i + 8) >> 16] = img
    return name(o), g, tex


# Base accessories stored as separate rigid models. Each binding references
# the character archive's physics model index and original attachment joint.
gear = {
    7: {1: "backpack", 4: "wrist_L", 5: "wrist_R", 6: "shoulder_L", 7: "shoulder_R"},
    12: {0: "jetpack"},
    18: {1: "attach"},
    22: {1: "palm_R"},
    25: {1: "attach"},
    106: {1: "head", 3: "attach_shield", 5: "attach_dagger"},
    110: {1: "fingerattach_L fingerattach_R"},
    111: {1: "attach_wrench", 3: "armguard_L armguard_R"},
    112: {0: "ja_attachrockets"},
    113: {1: "attach_slignshot"},
    6: {5: "attach_L attach_R"},
    10: {4: "attach", 5: "attach"},
    11: {2: "attach_F", 3: "attach_F"},
    13: {4: "attach_spear", 2: "attach_spear", 3: "attach_spear"},
    14: {1: "jetpack", 3: "gun"},
    17: {1: "spear", 2: "spear"},
    19: {1: "attach_L attach_R"},
    21: {2: "gun", 4: "drill_L drill_R"},
    26: {0: "attach_L attach_R"},
    30: {7: "shield", 8: "sword"},
    31: {2: "ball"},
    100: {1: "attach_Gun", 4: "attach_Gun", 8: "attach_backpack"},
    101: {1: "bladeL bladeR", 4: "wing_L", 6: "wing_R"},
    102: {3: "attach"},
    107: {1: "anchor"},
    108: {1: "attach_potion", 4: "attach_backpack"},
    109: {1: "attach_BladeLeft attach_BladeRight"},
    115: {3: "attach_Spear", 4: "attach_Spear"},
}


# Edition archives can use a different model ordering from the normal actor.
edition_gear = {
    26: {1: "attach_L attach_R"},
    30: {1: "shield", 2: "sword"},
    106: {1: "head", 2: "attach_shield", 8: "attach_dagger"},
}


# These props have additional translations/rotations specifically for portal previews.
portal_mounts = {
    (10, 4): "sword/hilt for portal",
    (10, 5): "sword/hilt for portal",
    (13, 2): "maceheadportalUI",
    (13, 3): "macespikesportalUI",
    (100, 1): "fan_UI",
    (115, 2): "claw_PortalUI",
    (115, 4): "spearhead_portalUI",
}


def attachments(tid, anim, sk, edition):
    offsets = objs["tfbPhysicsModel"] + [len(b)]
    for index, joints in (
        edition_gear.get(tid) if edition and tid in edition_gear else gear.get(tid, {})
    ).items():
        for o in objs["tfbRuntimeTechniqueInstance"]:
            if not offsets[index] < o < offsets[index + 1]:
                continue
            nm, g, tex = technique(o)
            if 0 not in tex:
                continue
            # The reflective visor is transparent in game. Opaque rendering
            # of its reflection pass would hide Jet-Vac's face.
            if tid == 100 and index == 7 and nm == "weaphon_canister_Reflect":
                continue
            pos, uv, idx = geometry(g, True)
            mount = portal_mounts.get((tid, index))
            if mount:
                info = next(o for o in objs["BoneAttachInfo"] if name(o) == mount)
                translation = np.frombuffer(b, ">f4", 3, info + 36)
                angles = np.frombuffer(b, ">f4", 3, info + 48)
                pos = (
                    Rotation.from_euler("xyz", angles, degrees=True).apply(pos)
                    + translation
                )
            for joint in joints.split():
                bone = imap[
                    joint.lower() if joint.startswith("ja_") else "j_" + joint.lower()
                ]
                world = anim[:, bone] @ np.linalg.inv(sk[3][bone])
                pts = pos @ world[:, :, :3].transpose(0, 2, 1) + world[:, None, :, 3]
                yield pts, uv, idx, tex[0]


def geometry(g, rigid=False):
    v, i = [addr(u(g + o)) for o in (16, 20)]
    n, m = u(v + 8), u(i + 8)
    vh, ih = [handles + u(o + 20) * 8 for o in (v, i)]
    a, h = addr(u(vh + 4)), addr(u(ih + 4))
    stride = int(round((u(vh) & 0xFFFFFFF) / n / 4)) * 4
    # Short streams include alignment padding. Swarm's nine-vertex symbol
    # is 44 bytes per vertex plus 20 bytes of padding.
    if not rigid and n == 9 and (u(vh) & 0xFFFFFFF) == 416:
        stride = 44
    if rigid:
        assert stride in (36, 40, 44)
        return (
            np.ndarray(
                (n, 3), ">f4", b, a + (8 if stride == 44 else 4), (stride, 4)
            ).astype("f"),
            np.ndarray((n, 2), ">f2", b, a, (stride, 2)).astype("f"),
            np.frombuffer(b, ">u2", m, h).astype("u2"),
        )
    pos = np.ndarray((n, 3), ">f4", b, a, (40, 4)).astype("f")
    w = np.ndarray((n, 4), "u1", b, a + 16, (40, 1))[:, ::-1].astype("f") / 255
    bones = np.ndarray((n, 4), "u1", b, a + 20, (40, 1))[:, ::-1]
    start = a + ((n * 40 + 15) & ~15)
    uv = np.ndarray((n, 2), ">f2", b, start, (stride - 40, 2)).astype("f")
    idx = np.frombuffer(b, ">u2", m, h).astype("u2")
    return pos, w, bones, uv, idx


def vertex_color(g):
    # On Pop Fizz the blue and red fur comes from the second vertex stream.
    v = addr(u(g + 16))
    n = u(v + 8)
    handle = handles + u(v + 20) * 8
    if round((u(handle) & 0xFFFFFFF) / n / 4) != 12:
        return None
    start = addr(u(handle + 4)) + ((40 * n + 15) & ~15) + 4
    return np.ndarray((n, 4), "u1", b, start, (8, 1))[:, [1, 2, 3, 0]].tobytes()


def wardrobe(f, key, sk, anim, mid, extent, chunks, colors, mats, armored=False):
    # Each hat has its own mesh. Keep the actor pose separate to avoid baking
    # every possible combination of character, edition and outfit.
    directory = Path("private/wardrobe")
    directory.mkdir(exist_ok=True)
    mounts = {}
    for o in objs["BoneAttachInfo"]:
        label = name(o).lower()
        match = re.fullmatch(r"hatname\(([0-9]+)\)", label)
        if label != "hat" and not match:
            continue
        index = 1 + int(match[1]) if match else 0
        if index in mounts:
            continue
        joint = string(addr(u(o + 28))).lower()
        if key == 21:
            joint = "j_gun"
        if joint not in imap:
            continue
        bone = imap[joint]
        world = anim[:, bone] @ np.linalg.inv(sk[3][bone])
        local = np.eye(4)
        local[:3, 3] = np.frombuffer(b, ">f4", 3, o + 36)
        local[:3, :3] = Rotation.from_euler(
            "xyz", np.frombuffer(b, ">f4", 3, o + 48), degrees=True
        ).as_matrix()
        # The preview keeps the full hair and helmet meshes. Give shallow
        # crowns clearance over them without moving the attachment joint.
        if key in (1, 2001):
            # Leave Sonic Boom's brow and feather tips clear.
            local[:3, :3] *= 0.8
            local[1, 3] += 0.065
            local[2, 3] -= 0.06
        if key in (19, 419):
            # Fit between Trigger Happy's ears with the pistols raised.
            local[:3, :3] *= 0.81
            local[1, 3] += 0.06
        if key in (15, 1015):
            # Slam Bam's idle head joint leans forward by roughly 45 degrees.
            local[:3, :3] = (
                Rotation.from_euler("x", -39, degrees=True).as_matrix() * 0.78
            )
            local[1, 3] += 0.021
            local[2, 3] -= 0.12
        if key == 21:
            # Keep the brim on the pivoting turret, above the barrel.
            local[1, 3] = (0.47 if armored else 0.224) + (local[1, 3] - 0.79248) * 0.5
            local[2, 3] += 0.14 if armored else 0.06
            local[:3, :3] *= 0.79
        if armored and key in (102, 1102):
            local[1, 3] = max(local[1, 3], 0.84)
        if armored and key in (112, 1112):
            local[1, 3] += 0.17
        if armored and key in (4, 404):
            local[:3, :3] *= 0.85
            local[1, 3] += 0.14
        if key == 111:
            local[1, 3] = max(local[1, 3], 1.57 if index not in (50, 61) else 1.40)
        if key in (106, 1106) and index == 83:
            local[1, 3] = 1.47
        transform = world @ local
        transform[:, :, 3] -= mid
        transform *= 15000 / extent
        transform[:, :, :3] /= 4096
        assert np.isfinite(transform).all()
        mounts[index] = transform
    assert 0 in mounts, f
    if key in (15, 1015, 23):
        # Slam Bam and Wrecking Ball squash independently of the hat bone.
        # Follow the skin around the default socket, preserving each hat's
        # original offset and orientation. Use the first idle pose as rest.
        rest = len(mats[0])
        points = np.concatenate([c[0] for c in chunks], axis=1)
        points = np.rint((points - mid) * 15000 / extent).astype(float)
        basis = mounts[0][:, :, :3] * 4096
        origin = mounts[0][:, :, 3]
        local = np.linalg.solve(basis[rest], (points[rest] - origin[rest]).T)
        crown = np.linalg.norm(local, axis=0).argsort()[:40]
        predicted = (basis @ local[:, crown]).transpose(0, 2, 1)
        predicted += origin[:, None, :]
        shift = np.median(points[:, crown] - predicted, axis=1)
        shift[np.linalg.norm(shift, axis=1) < 2] = 0
        # Seat brims against the fur. Slam Bam ducks further during summon.
        depth = 0.055 if key == 23 else 0.078 + 0.14 * np.clip(
            np.linalg.norm(shift, axis=1) / 650, 0, 1
        )[:, None]
        shift -= basis[:, :, 1] * depth
        for transform in mounts.values():
            transform[:, :, 3] += shift
        # Keep the halo airborne. Fit the shallower hats individually so the
        # default mount doesn't bury deeper helmets in the character's face.
        if key == 23:
            offsets = {9: .018, 44: .09, 52: .04, 61: .04, 81: .024, 83: .11}
        else:
            offsets = {
                44: .06, 45: .02, 49: .02, 52: .085, 58: .02,
                61: .065, 67: .02, 69: .08, 83: .105, 85: .07,
            }
        for index, distance in offsets.items():
            pose = mounts.get(index, mounts[0]).copy()
            pose[:, :, 3] -= basis[:, :, 1] * distance
            mounts[index] = pose
        if key in (15, 1015):
            # A full-width brim hits the ice spikes throughout idle. Center
            # the fire helmet on the crown too, away from the back plate.
            mounts[50] = mounts[0].copy()
            for pose in mounts.values():
                pose[:, :, :3] *= 0.77
                pose[:, :, 3] += basis[:, :, 2] * 0.09 + basis[:, :, 1] * 0.025
            # Individual wide brims, tails and antlers need extra shoulder
            # clearance. Keep these offsets in the animated mount space.
            hat_basis = mounts[0][:, :, :3] * 4096
            for ids, size, forward, lift in (
                ((2, 10, 86), 0.86, 0.12, 0.015),
                ((6, 53, 89), 0.80, 0.18, 0.02),
                ((8, 17, 54), 0.71, 0.16, 0.0),
                ((31,), 0.80, 0.22, -0.055),
                ((33,), 0.78, 0.20, 0.0),
            ):
                for index in ids:
                    pose = mounts.get(index, mounts[0]).copy()
                    pose[:, :, :3] *= size
                    pose[:, :, 3] += (
                        hat_basis[:, :, 2] * forward + hat_basis[:, :, 1] * lift
                    )
                    mounts[index] = pose
    suffix = "-armor" if armored else ""
    with (directory / f"{key}{suffix}.rig").open("wb") as out:
        out.write(struct.pack("<4sII", b"GHR1", len(anim), len(mounts)))
        for index, transform in mounts.items():
            out.write(struct.pack("<I", index))
            out.write(transform.astype("<f4").tobytes())
    if not armored and key in (4, 404, 21, 102, 1102, 112, 1112):
        wardrobe(f, key, sk, anim, mid, extent, chunks, colors, mats, True)
    # Independently extracted rigid anchor upgrades replace only the base prop.
    if key == 107:
        for stage, model in [(2, 3), (3, 2)]:
            gear[107] = {model: "anchor"}
            extras = list(attachments(key, anim, sk, False))
            gear[107] = {1: "anchor"}
            write_parts(
                f, key, extras, [], mats, mid, extent, directory / f"anchor{stage}.mesh"
            )
        with (directory / "anchor.count").open("w") as out:
            out.write(str(len(list(attachments(key, anim, sk, False)))))


# Extract only clips belonging to the primary skeleton. Child actors share
# these archives (e.g. Sonic Boom's hatchlings). Preview original gear.
def bake(f, performance=0):
    parse(f)
    tid = int(f.name[:3])
    edition = f.parent.name == "editions"
    key = tid
    if edition:
        key = (
            28
            if f.stem.endswith("_dark")
            else tid + 400 if tid in (4, 16, 19, 30) else 1000 + tid
        )
    sk = bone_data(objs["igSkeleton2"][0])
    choices = [(k, h) for k, h in clips() if ".wav" not in k]
    idle = next((k, h) for k, h in choices if "idle" in k)
    if performance:
        prefix = idle[0].split("_")[0] + "_"
        options = {
            1: ["walk", "swordwalk", "run", "fly_run"],
            2: ["victory", "celebrate", "celebrate1", "celebrationa"],

        }
        candidate = next(
            (
                (k, h)
                for suffix in options[performance]
                for k, h in choices
                if k == prefix + suffix
            ),
            None,
        )
        if not candidate:
            return
        idle = candidate
    if "--showcase" in sys.argv:
        from giants_equipment import DEMOS

        if tid not in DEMOS:
            return
        idle = next((k, h) for k, h in choices if k.endswith("_" + DEMOS[tid]))
    spawn = next(((k, h) for k, h in choices if "spawn" in k), None)
    if not spawn and tid == 6:
        spawn = next(a for a in choices if a[0] == "dinorang_landing")
    if not spawn and edition:
        spawn = next(a for a in choices if a[0].endswith("_landing"))
    if performance:
        # Keep the same stream layout. A single lead frame avoids duplicating
        # the full summon animation in each motion study.
        sequence = animate(idle[1], sk)
        mats = [sequence[:1], sequence]
    else:
        mats = [animate(h, sk) for k, h in (spawn, idle)]
    print(tid, spawn[0], idle[0], len(mats[0]), len(mats[1]), flush=True)
    anim = np.concatenate(mats)
    chunks = []
    colors = []
    for nm, g, tex in parts():
        if tid == 100 and nm == "eyes_reflect":
            continue
        p, w, bi, uv, idx = geometry(g)
        if not np.isfinite(uv).all() or abs(uv).max() > 20:
            raise ValueError("Invalid UVs on " + nm)
        assert bi.max() < anim.shape[1] and idx.max() < len(p) and idx.size % 3 == 0
        pts = np.zeros((len(anim), len(p), 3), "f")
        # Blend all four original bone influences, in 32-bit Xbox byte order.
        for j in range(4):
            active = w[:, j] > 0
            if not active.any():
                continue
            sub = anim[:, bi[active, j]]
            pts[:, active] += w[active, j, None] * (
                np.einsum("fnij,nj->fni", sub[:, :, :, :3], p[active]) + sub[:, :, :, 3]
            )
        chunks.append((pts, uv, idx, tex[0]))
        colors.append(vertex_color(g) if tid == 108 else None)
    chunks.extend(attachments(tid, anim, sk, edition))
    if tid == 114:
        # Eye-Brawl's eye and pupil are a second actor attached to his head.
        bone = imap["j_eye"]
        world = anim[:, bone] @ np.linalg.inv(sk[3][bone])
        for nm, g, tex in parts(1):
            pos, _, _, uv, idx = geometry(g)
            pts = pos @ world[:, :, :3].transpose(0, 2, 1) + world[:, None, :, 3]
            chunks.append((pts, uv, idx, tex[0]))
    assert chunks
    allp = np.concatenate([c[0] for c in chunks], 1)
    assert np.isfinite(allp).all() and abs(allp).max() < 100
    lo = allp[len(mats[0]) :].min((0, 1))
    hi = allp[len(mats[0]) :].max((0, 1))
    mid = (lo + hi) * 0.5
    extent = max((hi - lo).max(), abs(allp - mid).max() * 0.5)
    assert extent > 0.01
    if performance:
        dest = out.parent / "motions"
        dest.mkdir(exist_ok=True)
        path = dest / f"{key + 2000 * (1 + performance)}.motion"
        write_parts(f, key, chunks, colors, mats, mid, extent, path)
        print("MOTION", path.stem, key, performance, idle[0], len(sequence), flush=True)
        return
    if "--showcase" in sys.argv:
        wardrobe(f, 2000 + key, sk, anim, mid, extent, chunks, colors, mats)
        write_parts(f, key, chunks, colors, mats, mid, extent, out / f"{key}.demo")
        return
    if "--gallery" in sys.argv:
        import giants_equipment
        write_parts(f, key, chunks, colors, mats, mid, extent, out / f"{key}.portal")
        wardrobe(f, key, sk, anim, mid, extent, chunks, colors, mats)
        giants_equipment.bake(globals(), f, key, tid, edition, anim, sk, mid, extent, chunks, mats)
        return key
    if "--equipment" in sys.argv:
        import giants_equipment

        giants_equipment.bake(
            globals(), f, key, tid, edition, anim, sk, mid, extent, chunks, mats
        )
        return
    if "--wardrobe" in sys.argv:
        wardrobe(f, key, sk, anim, mid, extent, chunks, colors, mats)
        return
    write_parts(f, key, chunks, colors, mats, mid, extent, out / (str(key) + ".portal"))


def write_parts(f, tid, chunks, colors, mats, mid, extent, destination):
    texture_ids = list(dict.fromkeys(c[3] for c in chunks))
    with tempfile.TemporaryDirectory() as tmp, destination.with_suffix(".tmp").open(
        "wb"
    ) as stream:
        if os.getenv("GIANTS_GALLERY_BIN"):
            # The same archive supplies the figure, hats, motions and every tier.
            tmp = Path("private/textures")
            tmp.mkdir(exist_ok=True)
            index = tmp / "index"
            if not index.exists():
                index.write_text(subprocess.check_output(
                    [Path(os.environ["GIANTS_GALLERY_BIN"]) / "libgallery-textures.so", f, tmp], text=True))
            log = index.read_text()
        else:
            log = subprocess.check_output(["private/giants-textures", str(f), tmp], text=True)
        dims = {
            int(a): (int(w), int(h))
            for a, w, h, *_ in [row.split() for row in log.splitlines()]
        }
        if tid == 107 and destination.suffix == ".portal":
            for row in log.splitlines():
                if row.endswith("/glow1.png"):
                    t = int(row.split()[0])
                    Image.frombytes(
                        "RGBA", dims[t], (Path(tmp) / str(t)).read_bytes()
                    ).save(out / "glow.png")
        stream.write(
            struct.pack(
                "<4s4I",
                b"GP02" if any(colors) else b"GP01",
                len(mats[0]),
                len(mats[1]),
                len(texture_ids),
                len(chunks),
            )
        )
        for t in texture_ids:
            path = Path(tmp) / str(t)
            if not path.exists():
                raise ValueError(
                    "Missing texture "
                    + str(t)
                    + " "
                    + next(r for r in log.splitlines() if r.startswith(str(t) + " "))
                )
            im = Image.frombytes("RGBA", dims[t], path.read_bytes())
            im.thumbnail((512, 512), Image.Resampling.LANCZOS)
            stream.write(struct.pack("<II", *im.size))
            stream.write(im.tobytes())
        for j, (pts, uv, idx, t) in enumerate(chunks):
            stream.write(
                struct.pack("<III", pts.shape[1], len(idx), texture_ids.index(t))
            )
            stream.write(uv.astype("<f4").tobytes())
            if any(colors):
                rgba = colors[j] if j < len(colors) else None
                stream.write(struct.pack("<I", int(bool(rgba))))
                if rgba:
                    stream.write(rgba)
            stream.write(idx.astype("<u2").tobytes())
            stream.write(np.rint((pts - mid) * 15000 / extent).astype("<i2").tobytes())
    destination.with_suffix(".tmp").replace(destination)


if __name__ == "__main__":
    failures = []
    for f in sorted([*root.glob("*.igz"), *(root / "editions").glob("*.igz")]):
        if "113_sniper" in f.name or (
            [x for x in sys.argv[1:] if x.isdigit()]
            and str(int(f.name[:3])) not in sys.argv[1:]
        ):
            continue
        try:
            if "--motions" in sys.argv:
                for kind in (1, 2):
                    bake(f, kind)
            else:
                bake(f)
        except Exception as e:
            failures.append(f.name)
            print("ERROR", f.name, repr(e), flush=True)
    if failures:
        sys.exit(1)
