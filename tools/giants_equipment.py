"""Portal attachments for Giants. Input IDs refer to the owner's character archive.
Each line replaces a set of base props with one of the listed tiers. Numbers in
the left column are purchase numbers (1..4, 5a..7b, 8, and w for Wow Pow).
The last applicable tier in a group wins. Other groups remain independent.
"""

from pathlib import Path
import numpy as np
import os
if os.getenv('GIANTS_GALLERY_BIN'):
    from giants_animation import Rotation
else:
    from scipy.spatial.transform import Rotation

# Base physics model IDs, followed by (condition, replacement IDs).
# IDs are local to a character, *not* indices into a shared mesh library.
RULES = {
    0: [("", "w:1")],
    2: [("", "8:1")],
    3: [("", "w:1")],
    4: [("", "8:1"), ("", "5a:2 7a:3")],
    5: [("", "1:2 6b:3"), ("", "7a:1")],
    6: [("5", "1:6 5a:7"), ("", "6b:1,2,3,4")],
    7: [("4,5,6,7", "3:8,9,10,11 5b:12,13,14,15"), ("1", "3:2 7a:3")],
    9: [("", "w:0")],
    10: [("4,5", "1:2,6 7b:3,7"), ("", "8:1")],
    11: [("2,3", "1:5,6 5a:7,8")],
    12: [("0", "w:1")],
    13: [("4,2,3", "2:7,5,6 7a:10,8,9"), ("", "8:1")],
    14: [("3", "1:5 5a:7"), ("1", "5b:2")],
    15: [("", "7a:1,2"), ("", "8:3")],
    16: [("", "w:1,2,3")],
    17: [("1,2", "2:3,4 6b:5,6")],
    18: [("1", "1:2 5a:3")],
    19: [("1", "5a:2 7a:3")],
    21: [("4", "5a:5 7a:6"), ("", "8:1"), ("2", "w:3")],
    22: [("1", "4:2 5a:3")],
    23: [("", "w:1")],
    25: [("1", "1:2 6a:3 w:4")],
    26: [("0", "2:1 6a:2")],
    27: [("", "1:1"), ("", "4:2")],
    30: [("7", "5b:0 7b:1"), ("8", "6a:4 7a:5"), ("", "1:2 7b:3")],
    31: [("2", "1:1,3")],
    100: [("1", "4:2 6b:3"), ("4", "3:5 7a:6"), ("8", "5b:9"), ("", "8:7")],
    101: [("1", "1:2 7a:3"), ("4,6", "5a:5,7")],
    102: [("3", "3:4 6a:5"), ("", "7b:2,6,7")],
    103: [("", "4:11")],
    104: [("", "3:2 5a:3 6a:3"), ("", "5a:1"), ("", "6a:6"), ("", "8:4,5")],
    106: [("1", "3:2"), ("3", "3:4"), ("5", "5a:6")],
    107: [("1", "4:3 7a:2"), ("", "6b:4,5,6")],
    108: [("1", "4:2 5b:3")],
    109: [("1", "2:5 7a:4"), ("", "7b:3")],
    110: [("1", "5b:2")],
    111: [("1", "6a:2")],
    112: [("", "7a:4,5,6,7 7b:8,9,10,11"), ("", "8:2,3")],
    113: [("1", "5b:2")],
    114: [("", "3:5,6 6a:7,8"), ("", "7a:2,3,4"), ("", "5b:11,12")],
    115: [("3,4", "1:5,6 4:7,8 7a:9,10"), ("", "8:2")],
}
VARIANTS = {
    1026: [("1", "2:2 6a:3")],
    430: [("1", "5b:3 7b:4"), ("2", "6a:7 7a:8"), ("", "1:5 7b:6")],
    1106: [("2", "3:3"), ("8", "5a:9")],
}
# Optional native animations for the skill viewer. For characters without
# persistent gear, play the clip instead of mounting an attack effect.
DEMOS = {
    0: "upgradeambientc",
    1: "upgradeambientc",
    3: "upgradeidle",
    8: "upgradeambienta",
    9: "upgradeambientc",
    12: "upgradeambienta",
    20: "upgradeambienta",
    24: "upgradeambient_a",
    29: "upgradeambienta",
    32: "attackupgradeloop",
    103: "attackwingsloop",
    105: "beebark",
    16: "upgradeidle",
}


def condition(tag):
    if tag == "w":
        return 1024, 1024
    flag = 1 << (int(tag[0]) + 1)
    if len(tag) == 1:
        return flag, flag
    return flag | 3, flag | (1 if tag[1] == "a" else 3)


def bake(d, f, key, tid, edition, anim, sk, mid, extent, chunks, mats):
    directory = Path("private/wardrobe")
    directory.mkdir(exist_ok=True)
    objects = d["objs"]
    u = d["u"]
    addr = d["addr"]
    models = objects["tfbPhysicsModel"]
    bounds = models + [len(d["b"])]
    sprites = {}
    for o in objects["tfbSpriteInfo"]:
        ptr = u(o + 208)
        if 0 < ptr < 0x8000000 and addr(ptr) in models:
            i = models.index(addr(ptr))
            sprites.setdefault(i, {})[u(o + 32)] = o
    # The same piece may appear twice, on different joints. Only hide the
    # matching original geometry after its replacement loaded successfully.
    base = (
        d["edition_gear"].get(tid, d["gear"].get(tid, {}))
        if edition
        else d["gear"].get(tid, {})
    )
    order = []
    for index, joints in base.items():
        for o in objects["tfbRuntimeTechniqueInstance"]:
            if bounds[index] < o < bounds[index + 1]:
                nm, g, tex = d["technique"](o)
                if 0 in tex and not (
                    tid == 100 and index == 7 and nm == "weaphon_canister_Reflect"
                ):
                    order.extend([index] * len(joints.split()))
    assert len(order) == len(list(d["attachments"](tid, anim, sk, edition)))
    first = len(chunks) - len(order)
    rules = VARIANTS.get(key, RULES.get(tid, []))
    if key in (28, 416):
        rules = []

    def pieces(index):
        links = sprites.get(index, {})
        # Props only present in the gameplay actor set use their named joint.
        manual = {
            (4, 2): "J_tailE1",
            (4, 3): "J_tailE1",
            (22, 2): "J_palm_R",
            (22, 3): "J_palm_R",
            (103, 11): "J_root",
        }
        if tid == 30:
            manual[tid, index] = (
                "J_shield"
                if index in ((3, 4, 5, 6) if edition else (0, 1, 2, 3))
                else "J_sword"
            )
        if tid == 26:
            manual[tid, index] = "J_attach_L"
            links = {-1: 0, -2: 0}
        elif (tid, index) in manual:
            links = {-1: 0}
        if not links:
            raise ValueError((key, index, "no sprite"))
        for mount, o in links.items():
            if mount == -2:
                joint = "j_attach_r"
            elif mount == -1:
                joint = manual[tid, index].lower()
            else:
                info = objects["BoneAttachInfo"][mount]
                joint = d["string"](addr(u(info + 28))).lower()
            bone = d["imap"][joint]
            transform = anim[:, bone] @ np.linalg.inv(sk[3][bone])
            local = np.eye(4)
            if mount >= 0:
                local[:3, 3] = np.frombuffer(d["b"], ">f4", 3, info + 36)
                local[:3, :3] = Rotation.from_euler(
                    "XYZ", np.frombuffer(d["b"], ">f4", 3, info + 48), degrees=True
                ).as_matrix()
            # Fit the game-scale props to the portal skeleton. The armor's
            # pitch is relative to the angled body and must cancel its tilt.
            if tid == 21 and index == 1:
                local[:3, :3] = local[:3, :3].T * 0.83
            # Work in joint space. Corrections must rotate with the part,
            # including on the mirrored skeletons and alternate releases.
            if tid == 5 and index in (2, 3):
                # Match the span of the palm claws and expose the metal band.
                hand = 1 if joint.endswith("_l") else -1
                local[:3, :3] *= 0.35 if index == 2 else 0.32
                local[:3, 3] += hand * np.array([0.055, 0.14, 0])
            if tid == 27 and index == 1:
                # In wrist space the wood face is ~0.72 across. Both ends
                # of each hammer share the same tenderizer mesh (1.1 wide).
                local[:3, :3] *= 0.69
                local[1, 3] *= 0.965
            if tid == 27 and index == 2:
                local[:3, :3] *= 0.72
            if tid == 30:
                # The boss points along local +Z, shield front is -Y.
                # The spectral shield has a deeper central socket.
                spike = index - (3 if edition else 0)
                if spike in (2, 3):
                    local[:3, :3] = Rotation.from_euler(
                        "x", 90, degrees=True
                    ).as_matrix()
                    local[1, 3] = -0.008 if spike == 2 else -0.125
            if tid == 103:
                # Follow the arched back rather than the floor under the hips.
                local[:3, :3] = (
                    Rotation.from_euler("x", -12, degrees=True).as_matrix() * 0.43
                )
                local[:3, 3] = (0, 0.27, 0.08)
            transform = transform @ local
            for p in objects["tfbRuntimeTechniqueInstance"]:
                if not bounds[index] < p < bounds[index + 1]:
                    continue
                nm, g, tex = d["technique"](p)
                if 0 not in tex or (tid == 100 and nm == "weaphon_canister_Reflect"):
                    continue
                if tid == 112 and index == 2:
                    pos, _, _, uv, idx = d["geometry"](g)
                else:
                    pos, uv, idx = d["geometry"](g, True)
                if tid == 21 and index == 1:
                    # Drill Sergeant armor carries a second UV before position.
                    v = addr(u(g + 16))
                    a = addr(u(d["handles"] + u(v + 20) * 8 + 4))
                    pos = np.ndarray(
                        (len(pos), 3), ">f4", d["b"], a + 8, (40, 4)
                    ).astype("f")
                pts = (
                    pos @ transform[:, :, :3].transpose(0, 2, 1)
                    + transform[:, None, :, 3]
                )
                assert (
                    np.isfinite(pts).all()
                    and np.max(np.abs(uv)) < 24
                    and idx.max() < len(pos)
                ), (index, nm)
                assert np.abs((pts - mid) * 15000 / extent).max() < 32767, (
                    index,
                    nm,
                    "range",
                )
                yield pts, uv, idx, tex[0]

    rows = []
    for group, (hide, tiers) in enumerate(rules):
        old = [int(k) for k in hide.split(",") if k]
        assert all(i in order for i in old)
        skip = sum(1 << (first + j) for j, i in enumerate(order) if i in old)
        for entry in tiers.split():
            tag, ids = entry.split(":")
            extra = [c for index in ids.split(",") for c in pieces(int(index))]
            if not extra:
                raise ValueError((key, entry))
            num = len(rows)
            d["write_parts"](
                f, key, extra, [], mats, mid, extent, directory / f"{key}-{num}.gear"
            )
            mask, wanted = condition(tag)
            rows.append(f"{group} {mask} {wanted} {skip}\n")
    (directory / f"{key}.kit").write_text(
        f"{len(chunks)} {len(rows)}\n" + "".join(rows)
    )
