"""
Hafta Vasooli - "PlayArea" blockout v4: the hand-designed 120 x 100 m district. Spec: Docs/PlayArea/v4/LevelDesign.md
(v3 = random 250 m slum, kept as build_playarea_blockout_v3.py.)

DATA-DRIVEN: everything comes from Content/Main/Python/playarea_layout.json (streets, plazas, blocks, landmarks, cover,
occluders, boundary, rooftops, markers). Edit the JSON, re-run this script. Engine basic shapes + existing MI_Block_* only.

Builds /Game/Main/Maps/PlayArea. Re-runnable: deletes and respawns only actors tagged "HVBlockout". L_Lane is never touched.
Coordinates: JSON metres, x east, y north  ->  UE cm: X = x*100, Y = -y*100, yaw = -facing.

Run (editor closed, no build running):
  UnrealEditor-Cmd.exe GTAIndia.uproject -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
or in the open editor (Output Log Cmd):  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/build_playarea_blockout.py"
Dry run (no editor, engine python -I): python <this file> --dry      (counts instances only)
"""
import json
import math
import os
import random
import sys

try:
    import unreal
except ImportError:
    unreal = None

HERE = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python"
LAYOUT = os.path.join(HERE, "playarea_layout.json")
MAP_PATH = "/Game/Main/Maps/PlayArea"
MAT_DIR = "/Game/Main/Materials"
TAG = "HVBlockout"
SEED = 11
CULL = 12000.0          # HISM end cull, cm
ROW = 2.5               # scanline row depth for building fill (m)
STOREY = 3.2            # m

CUBE = "/Engine/BasicShapes/Cube.Cube"
CYL = "/Engine/BasicShapes/Cylinder.Cylinder"
BASE_MAT = "/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"
COLOURS = {
    "Asphalt": (0.05, 0.05, 0.055), "Footpath": (0.35, 0.33, 0.30), "Gutter": (0.12, 0.12, 0.11),
    "Pink": (0.85, 0.45, 0.50), "Mint": (0.45, 0.78, 0.62), "Yellow": (0.92, 0.78, 0.35), "Sky": (0.45, 0.65, 0.88),
    "Peach": (0.95, 0.62, 0.45), "Lilac": (0.62, 0.52, 0.80), "Cream": (0.88, 0.84, 0.72), "Weathered": (0.55, 0.52, 0.46),
    "Shutter": (0.30, 0.31, 0.33), "Window": (0.06, 0.07, 0.09), "Rail": (0.15, 0.15, 0.17),
    "TarpBlue": (0.08, 0.30, 0.75), "TarpGreen": (0.15, 0.50, 0.20), "TarpRed": (0.70, 0.12, 0.10),
    "TarpOrange": (0.90, 0.40, 0.05), "Wood": (0.45, 0.28, 0.14), "TankBlack": (0.03, 0.03, 0.03),
    "DrumBlue": (0.10, 0.25, 0.70), "AutoGreen": (0.10, 0.45, 0.15), "AutoYellow": (0.95, 0.80, 0.10),
    "White": (0.90, 0.90, 0.90), "Red": (0.75, 0.08, 0.06), "Wire": (0.02, 0.02, 0.02),
}
COVER_COL = {"crate": "Wood", "handcart": "Wood", "drum": "DrumBlue", "sandbag": "Cream", "counter": "Yellow", "barrier": "TarpBlue"}
ROOF_COL = ["Weathered", "Weathered", "Rail", "Shutter", "TarpBlue", "TarpGreen", "TarpRed"]

L = json.load(open(LAYOUT, encoding="utf-8"))
PX0, PY0, PX1, PY1 = L["playable"]

_raw, _kind, _stats = [], ["main"], {}


def inst(colour, centre_m, size_m, yaw_map=0.0, shape=CUBE, kind=None):
    """Queue one box/cylinder. centre (x, y, z) m in MAP coords (z = height), size (sx, sy, sz) m, yaw = map-angle degrees."""
    c = (centre_m[0] * 100.0, -centre_m[1] * 100.0, centre_m[2] * 100.0)
    s = (size_m[0] * 100.0, size_m[1] * 100.0, size_m[2] * 100.0)
    _raw.append((colour, c, s, -yaw_map, shape, kind or _kind[-1]))


def count(k, n=1):
    _stats[k] = _stats.get(k, 0) + n


def box(colour, x, y, w, d, h, z0=0.0, yaw=0.0, kind=None):
    inst(colour, (x, y, z0 + h / 2.0), (w, d, h), yaw, CUBE, kind)


# ---------------------------------------------------------------- geometry helpers
def seg_dist(p, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    t = 0 if dx == dy == 0 else max(0, min(1, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / (dx * dx + dy * dy)))
    return math.hypot(p[0] - a[0] - t * dx, p[1] - a[1] - t * dy)


def poly_dist(p, pts):
    return min(seg_dist(p, pts[i], pts[i + 1]) for i in range(len(pts) - 1))


def in_poly(p, poly):
    x, y, c = p[0], p[1], False
    for i in range(len(poly)):
        x1, y1 = poly[i]
        x2, y2 = poly[(i + 1) % len(poly)]
        if (y1 > y) != (y2 > y) and x < (x2 - x1) * (y - y1) / (y2 - y1) + x1:
            c = not c
    return c


def in_rect(p, r, pad=0.0):
    return r[0] - pad <= p[0] <= r[2] + pad and r[1] - pad <= p[1] <= r[3] + pad


def near_walkable(p, pad):
    if any(poly_dist(p, s["pts"]) <= s["w"] / 2 + pad for s in L["streets"]):
        return True
    return any(in_rect(p, pl["rect"], pad) for pl in L["plazas"])


def landmark_rect(lm, pad=0.4):
    return (lm["pos"][0] - lm["size"][0] / 2 - pad, lm["pos"][1] - lm["size"][1] / 2 - pad,
            lm["pos"][0] + lm["size"][0] / 2 + pad, lm["pos"][1] + lm["size"][1] / 2 + pad)


# no-build rects: landmarks that stand inside blocks, rooftop steps, occluders
KEEP_OUT = [landmark_rect(lm) for lm in L["landmarks"] if not lm.get("outside_playable")]
for rt in L["rooftops"]:
    for st in rt["steps"]:
        KEEP_OUT.append((st["pos"][0] - st["size"][0] / 2 - 0.3, st["pos"][1] - st["size"][1] / 2 - 0.3,
                         st["pos"][0] + st["size"][0] / 2 + 0.3, st["pos"][1] + st["size"][1] / 2 + 0.3))
BLOCK_POLYS = [b["poly"] for b in L["blocks"]]


def kept_out(p):
    return any(in_rect(p, r) for r in KEEP_OUT)


# ---------------------------------------------------------------- building fill (scanline: rows of ROW m, conservative spans)
def spans(free, x0, x1, yc, step=0.5):
    """x-intervals along row centre yc where free() holds at yc-ROW/2, yc, yc+ROW/2 (so a box fits fully)."""
    out, start, x = [], None, x0
    while x <= x1 + 1e-6:
        ok = all(free((x, yc + d)) for d in (-ROW / 2, 0, ROW / 2))
        if ok and start is None:
            start = x
        if not ok and start is not None:
            out.append((start, x - step))
            start = None
        x += step
    if start is not None:
        out.append((start, x1))
    return out


def build_row_chunks(free, region, palette, storeys, density, label, roof_flat_h=None):
    y = region[1] + ROW / 2
    while y < region[3]:
        for a, b in spans(free, region[0], region[2], y):
            x = a
            while b - x > 1.0:
                w = min(b - x, random.uniform(3.5, 6.5))
                if b - (x + w) < 2.0:
                    w = b - x                                   # no tiny leftover
                if w >= 1.5 and random.random() < density:
                    n = random.randint(storeys[0], storeys[1])
                    h = roof_flat_h if roof_flat_h else n * STOREY + random.uniform(-0.2, 0.4)
                    col = random.choice(palette)
                    box(col, x + w / 2, y, w - 0.05, ROW - 0.05, h)
                    box(random.choice(ROOF_COL), x + w / 2, y, w + 0.2, ROW + 0.1, 0.25, z0=h)
                    count(label)
                    if n >= 2 and random.random() < 0.5:        # shutter/window band on the street-facing side
                        box("Window", x + w / 2, y, w + 0.02, ROW + 0.02, 0.7, z0=2.0)
                x += w
        y += ROW


def fill_blocks():
    for b in L["blocks"]:
        xs, ys = [p[0] for p in b["poly"]], [p[1] for p in b["poly"]]
        flat = STOREY if b["id"] in ("B_S", "B_SE") else None   # rooftop-route blocks stay 1 storey so the 3.8 m roof walks read
        build_row_chunks(lambda p, poly=b["poly"]: in_poly(p, poly) and not kept_out(p),
                         (min(xs), min(ys), max(xs), max(ys)), b["palette"], b["storeys"], 1.0, "block_" + b["id"], flat)


def fill_remainder():
    fr = L["fill_remainder"]
    dens = max(fr["density"], 0.9)

    def free(p):
        if not (PX0 + 3.0 <= p[0] <= PX1 - 5.0 and PY0 + 8.5 <= p[1] <= PY1 - 8.0):
            return False
        if near_walkable(p, 0.45) or kept_out(p):
            return False
        return not any(in_poly(p, poly) for poly in BLOCK_POLYS)
    build_row_chunks(free, (PX0, PY0, PX1, PY1), ["Pink", "Mint", "Yellow", "Sky", "Peach", "Lilac", "Cream", "Weathered", "Wood"],
                     fr["storeys"], dens, "filler")


# ---------------------------------------------------------------- ground, streets, plazas
def seg_box(colour, a, b, w, h, z0):
    dx, dy = b[0] - a[0], b[1] - a[1]
    ln = math.hypot(dx, dy)
    if ln < 1e-6:
        return
    box(colour, (a[0] + b[0]) / 2, (a[1] + b[1]) / 2, ln, w, h, z0=z0, yaw=math.degrees(math.atan2(dy, dx)))


def ground():
    box("Gutter", (PX0 + PX1) / 2, (PY0 + PY1) / 2, PX1 - PX0 + 20, PY1 - PY0 + 20, 0.2, z0=-0.24)     # top = -0.04
    for s in L["streets"]:
        col = {"spine": "Asphalt", "squeeze": "Footpath"}.get(s["role"], "Gutter")
        pts = s["pts"]
        for i in range(len(pts) - 1):
            seg_box(col, pts[i], pts[i + 1], s["w"], 0.08, -0.08)
        for p in pts:                                                   # round joints so corners have no notch
            inst(col, (p[0], p[1], -0.04), (s["w"], s["w"], 0.08), 0, CYL)
        count("street_segments", len(pts) - 1)
    for pl in L["plazas"]:
        r = pl["rect"]
        box(pl["ground"], (r[0] + r[2]) / 2, (r[1] + r[3]) / 2, r[2] - r[0], r[3] - r[1], 0.1, z0=-0.1)
        # accent kerb stripe on the plaza's long edge (colour language)
        box(pl["accent"], (r[0] + r[2]) / 2, r[3] - 0.15, r[2] - r[0], 0.3, 0.3)
        count("plazas")


# ---------------------------------------------------------------- landmarks
def landmarks():
    for lm in L["landmarks"]:
        x, y = lm["pos"]
        w, d = lm["size"]
        h = lm["height"]
        i = lm["id"]
        if i == "minaret":
            inst("White", (x, y, h / 2), (w, d, h), 0, CYL)
            inst("TarpRed", (x, y, h * 0.8), (w + 1.2, d + 1.2, 0.5), 0, CYL)       # balcony ring
            inst("TarpGreen", (x, y, h + 1.2), (w * 0.8, d * 0.8, 2.4), 0, CYL)      # cap
        elif i == "water_tank":
            for dx in (-w / 2 + 0.3, w / 2 - 0.3):
                for dy in (-d / 2 + 0.3, d / 2 - 0.3):
                    box("Rail", x + dx, y + dy, 0.4, 0.4, h - 3.0)
            inst("TankBlack", (x, y, h - 1.5), (w, d, 3.0), 0, CYL)
        elif i == "highrise":
            _kind.append("sky")
            for gx in range(-2, 3):
                for gy in range(-2, 3):
                    box("Weathered", x + gx * w / 4, y + gy * d / 4, 1.2, 1.2, h)
            for k in range(1, 12):
                if k < 9:                                                         # upper floors still open, no slab
                    box("Cream", x, y, w, d, 0.4, z0=k * 4.6)
            box("Rail", x + w / 2 - 2, y, 0.4, d, 6, z0=h)                          # crane mast stub
            _kind.pop()
            count("highrise_parts", 40)
        elif i == "phone_booth":
            box(lm["mat"], x, y, w, d, h)
            box("Window", x, y - d / 2 - 0.01, w * 0.7, 0.05, 1.2, z0=0.8)
        else:
            box(lm["mat"], x, y, w, d, h)
            if i in ("kirana", "chowki_bldg", "adda_house"):
                box("Shutter", x, y, w + 0.02, d + 0.02, 0.9, z0=0.2)               # shutter / door band
            if i == "mosque":
                inst("White", (x, y, h + 0.8), (w * 0.5, d * 0.5, 1.6), 0, CYL)       # dome


def cover_and_occluders():
    for c in L["cover"]:
        w, d, h = c["size"]
        # width axis perpendicular to the protected direction (facing)
        box(COVER_COL[c["kind"]], c["pos"][0], c["pos"][1], w, d, h, yaw=c["facing"] + 90)
        count("cover_" + c["team"])
    for o in L.get("occluders", []):
        r = o["rect"]
        box("AutoYellow" if "auto" in o["kind"] else "DrumBlue", (r[0] + r[2]) / 2, (r[1] + r[3]) / 2, r[2] - r[0], r[3] - r[1], o["height"])
        count("occluders")


def rooftops():
    for rt in L["rooftops"]:
        for st in rt["steps"]:
            box("Wood" if st["top"] < 1.3 else ("Shutter" if st["top"] < 3 else "TarpOrange"), st["pos"][0], st["pos"][1],
                st["size"][0], st["size"][1], st["top"])
            count("roof_steps")


def boundary():
    for b in L["boundary"]:
        r = b["rect"]
        cx, cy, w, d = (r[0] + r[2]) / 2, (r[1] + r[3]) / 2, r[2] - r[0], r[3] - r[1]
        i = b["id"]
        if i == "N_rail":
            box("Weathered", cx, cy, w, d, b["height"])
            box("Rail", cx, r[1] + 1.2, w, 1.5, 0.4, z0=b["height"])                 # track strip
            box("Rail", cx, r[1] - 0.05, w, 0.2, 1.8, z0=0)                          # fence on the playable side
        elif i == "S_nallah":
            box("Cream", cx, r[3] - 0.5, w, 1.0, b["height"])                         # retaining wall
            box("Rail", cx, r[3] - 0.1, w, 0.15, 1.0, z0=b["height"])                 # rail on top
            box("Gutter", cx, (r[1] + r[3] - 1.0) / 2, w, r[3] - 1.0, 0.05, z0=-0.3)  # drain surface behind the wall
        elif i == "S_bridge":
            box("Cream", cx, 4.0, w, 8.0, 0.4, z0=-0.2)                              # deck
            box("TarpBlue", cx, r[3] + 0.4, w, 0.8, 2.4)                              # barricade across the mouth
            box("Red", cx - 1.5, r[3] + 1.8, 4.0, 2.0, 2.2)                           # police truck
        elif i == "E_hoarding":
            box("TarpOrange", cx, cy, w, d, b["height"])
            for k in range(int(d // 6)):                                              # panel seams
                box("Weathered", r[0] - 0.02, r[1] + 3 + k * 6, 0.08, 0.3, b["height"])
        elif i == "W_wall":
            cols = b["mats"]
            y = r[1]
            k = 0
            while y < r[3]:
                seg = min(7.0, r[3] - y)
                box(cols[k % len(cols)], cx, y + seg / 2, w, seg, b["height"])
                y += seg
                k += 1
        count("boundary")


def dressing_and_skyline():
    # lamp poles on the spine (markers come separately)
    for m in L["markers"]:
        if m["type"] == "Lamp":
            x, y = m["pos"]
            inst("Rail", (x, y, 2.25), (0.15, 0.15, 4.5), 0, CYL)
            box("TarpOrange", x, y, 0.6, 0.6, 0.25, z0=4.5)
            count("lamps")
    # shop awnings on the chowk faces (flat tin canopies, 2.6 m up)
    for (x0, x1, face, col) in ((44.0, 50.0, "S", "TarpOrange"), (53.0, 58.0, "S", "Yellow"),
                               (44.5, 49.5, "N", "TarpRed"), (51.0, 56.0, "N", "TarpOrange"), (57.5, 62.5, "N", "Yellow")):
        y = 43.3 if face == "S" else 56.7
        box(col, (x0 + x1) / 2, y, x1 - x0, 1.6, 0.12, z0=2.7)
    # skyline: a few tall boxes just outside the map, no collision, never culled
    _kind.append("sky")
    rnd = random.Random(5)
    for (x, y) in ((-14, 30), (-12, 78), (60, 118), (95, 124), (30, 125), (150, 20), (145, 105)):
        h, w, d = rnd.uniform(35, 70), rnd.uniform(14, 22), rnd.uniform(14, 20)
        box(rnd.choice(["Cream", "Weathered", "Sky", "Lilac", "Peach"]), x, y, w, d, h)
        count("towers")
    _kind.pop()


def generate():
    random.seed(SEED)
    ground()
    fill_blocks()
    fill_remainder()
    landmarks()
    cover_and_occluders()
    rooftops()
    boundary()
    dressing_and_skyline()


# ---------------------------------------------------------------- engine side
if unreal is not None:
    actors_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    EAL = unreal.EditorAssetLibrary
    MEL = unreal.MaterialEditingLibrary
_mats, _meshes, _actor_count = {}, {}, 0


def mat(name):
    if name in _mats:
        return _mats[name]
    path = "{}/MI_Block_{}".format(MAT_DIR, name)
    if EAL.does_asset_exist(path):
        mi = unreal.load_asset(path)
    else:
        mi = asset_tools.create_asset("MI_Block_" + name, MAT_DIR, unreal.MaterialInstanceConstant,
                                      unreal.MaterialInstanceConstantFactoryNew())
        MEL.set_material_instance_parent(mi, unreal.load_asset(BASE_MAT))
        r, g, b = COLOURS[name]
        MEL.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(r, g, b, 1.0))
        MEL.update_material_instance(mi)
        EAL.save_loaded_asset(mi)
    _mats[name] = mi
    return mi


def mesh(path):
    if path not in _meshes:
        _meshes[path] = unreal.load_asset(path)
    return _meshes[path]


def tag(actor, label, folder, extra=()):
    global _actor_count
    _actor_count += 1
    actor.set_editor_property("tags", [unreal.Name(t) for t in (TAG,) + tuple(extra)])
    actor.set_actor_label("{}_{:03d}".format(label, _actor_count) if not label.startswith("@") else label[1:])
    actor.set_folder_path(unreal.Name(folder))
    return actor


def flush_instances():
    groups = {}
    for colour, centre, size, yaw, shape, kind in _raw:
        t = unreal.Transform(location=unreal.Vector(*centre), rotation=unreal.Rotator(roll=0, pitch=0, yaw=yaw),
                             scale=unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
        groups.setdefault((shape, colour, kind), []).append(t)
    for (shape, colour, kind), transforms in sorted(groups.items(), key=lambda kv: -len(kv[1])):
        actor = actors_sub.spawn_actor_from_class(unreal.HVInstancedBlockout, unreal.Vector(0, 0, 0), unreal.Rotator())
        actor.set_editor_property("mesh", mesh(shape))
        actor.set_editor_property("material", mat(colour))
        actor.set_editor_property("cull_distance", 0.0 if kind == "sky" else CULL)
        actor.set_editor_property("instances", transforms)
        actor.rebuild()
        if kind == "sky":
            actor.get_editor_property("batch").set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        tag(actor, "Batch_{}_{}{}".format("Cyl" if shape == CYL else "Box", colour, "_Sky" if kind == "sky" else ""),
            "Blockout/Skyline" if kind == "sky" else "Blockout/Instanced")
        unreal.log("HV PlayArea v4: {} {} {} x{}".format(shape.split("/")[-1], colour, kind, len(transforms)))
    return len(groups)


def spawn_markers():
    """Every marker = a TargetPoint tagged HVBlockout + HVMarker + <type>. Cover points come from the cover list."""
    n = 0
    items = [(m["type"], m["label"], m["pos"], m["facing"], m) for m in L["markers"]]
    for c in L["cover"]:
        team = "Gang" if c["team"] == "gang" else "Police"
        items.append(("Cover.%s.Z%d" % (team, c["zone"]), "Cover.%s.Z%d.%s" % (team, c["zone"], c["id"]),
                      c["pos"], c["facing"] + 180, c))
    for o in L.get("occluders", []):
        if o.get("cover"):
            r = o["rect"]
            team = "Gang" if o["cover"]["team"] == "gang" else "Police"
            items.append(("Cover.%s.Z%d" % (team, o["cover"]["zone"]), "Cover.%s.Z%d.%s" % (team, o["cover"]["zone"], o["id"]),
                          [(r[0] + r[2]) / 2, (r[1] + r[3]) / 2], 180, o))
    for typ, label, pos, face, m in items:
        loc = unreal.Vector(pos[0] * 100.0, -pos[1] * 100.0, 100.0)
        if typ == "PlayerStart":
            a = actors_sub.spawn_actor_from_class(unreal.PlayerStart, loc, unreal.Rotator(yaw=-face))
            tag(a, "@PlayerStart", "Blockout/Markers/PlayerStart", ("HVMarker", typ))
            n += 1
            continue
        a = actors_sub.spawn_actor_from_class(unreal.TargetPoint, loc, unreal.Rotator(yaw=-face))
        extra = ["HVMarker", typ]
        if "zone" in m:
            extra.append("Zone.%d" % m["zone"])
        if m.get("tier"):
            extra.append("Tier." + m["tier"])
        if m.get("size"):
            extra.append("Size.%gx%g" % (m["size"][0], m["size"][1]))
        tag(a, "@" + label, "Blockout/Markers/" + typ.split(".")[0] + ("/" + typ if "." in typ else ""), extra)
        n += 1
    return n


def signs():
    for words, x, y, z, yaw in (("KIRANA STORE", 47, 42.55, 3.4, 90), ("CHAI", 55.5, 42.55, 2.5, 90),
                                ("BHAI KA ADDA", 7.1, 50, 5.2, 0), ("CHOWKI", 92, 60.1, 3.6, -90),
                                ("PHONE", 72.8, 46.85, 2.5, 90), ("NALLAH PUL BAND", 108, 12.4, 2.6, -90)):
        a = actors_sub.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(x * 100, -y * 100, z * 100), unreal.Rotator(yaw=-yaw))
        a.text_render.set_editor_property("text", words)
        a.text_render.set_editor_property("world_size", 45.0)
        tag(a, "Sign", "Blockout/Signs")


def lighting_and_nav():
    sun = actors_sub.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(6000, -5000, 3000), unreal.Rotator(roll=0, pitch=-50, yaw=35))
    sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property("intensity", 6.0)
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    tag(sun, "Sun", "Blockout/Lighting")
    sky = actors_sub.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(6000, -5000, 2000), unreal.Rotator())
    sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky.light_component.set_editor_property("real_time_capture", False)
    tag(sky, "SkyLight", "Blockout/Lighting")
    tag(actors_sub.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), unreal.Rotator()), "Atmosphere", "Blockout/Lighting")
    fog = actors_sub.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0), unreal.Rotator())
    fog.component.set_editor_property("fog_density", 0.01)
    tag(fog, "Fog", "Blockout/Lighting")
    # NavMeshBoundsVolume: default brush 200 cm -> scale = half-extent(cm)/100. Covers the 120x100 m map + 1 m, z -2..12 m
    nav = actors_sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(6000, -5000, 500), unreal.Rotator())
    nav.set_actor_scale3d(unreal.Vector(61.0, 51.0, 7.0))
    tag(nav, "NavBounds", "Blockout/Gameplay")


def open_or_create_map():
    if EAL.does_asset_exist(MAP_PATH):
        level_sub.load_level(MAP_PATH)
        removed = 0
        for actor in actors_sub.get_all_level_actors():
            if unreal.Name(TAG) in actor.tags:
                actors_sub.destroy_actor(actor)
                removed += 1
        unreal.log("HV PlayArea v4: removed {} old blockout actors".format(removed))
    elif not level_sub.new_level(MAP_PATH):
        raise RuntimeError("ERROR: could not create " + MAP_PATH)


def main():
    if unreal is None:
        generate()
        print({k: v for k, v in sorted(_stats.items())}, "instances", len(_raw))
        return
    open_or_create_map()
    generate()
    batches = flush_instances()
    markers = spawn_markers()
    signs()
    lighting_and_nav()
    level_sub.save_current_level()
    unreal.log("HV PlayArea v4 DONE: {} instances in {} batches, {} markers, stats {}".format(len(_raw), batches, markers, _stats))


main()
