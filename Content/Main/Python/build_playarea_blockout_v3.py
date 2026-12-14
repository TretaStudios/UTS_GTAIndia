"""
Hafta Vasooli - "PlayArea" blockout v3: a 250 m x 250 m Dharavi-style slum with twisting gallis.
(v2 = 1 km axis-aligned grid, kept as build_playarea_blockout_v2.py.)  Spec: Docs/PlayArea/Plan.md

Builds /Game/Main/Maps/PlayArea.  Engine basic shapes + the existing MI_Block_* flat materials only.
  * STREETS are polylines (metres): one 7 m S-curve road, 4 m gallis (L / T turns, a zig-zag, curves), 2 m alleys
    (hand-made dog-legs + procedurally branched dog-legs / dead ends). Smooth ones use Catmull-Rom.
  * SHACKS: a frontage pass (rotated to the street tangent, random setbacks) then a fill pass and a plug pass on a
    1.5 m occupancy raster. Exact street-clearance + rotated-rect (SAT) tests, so nothing overlaps and no street is blocked.
    Mix: brick 1-storey 40 %, brick 2-storey 25 %, tin hut 35 %. Roofs: flat / sloped sheet / tarp; 30 % carry junk.
  * DRESSING (light): overhead wires, lamps on the 7 m road, cover props in 4 m gallis, 2 autos.
  * PLAYER HOUSE (v2 build_house): on a straight stretch of a 4 m gali, PlayerStart on the first floor.
  * SKYLINE: 5 tall boxes outside the edge, no collision (HISM batches with kind "sky"), no shadows.
Everything but the house goes into AHVInstancedBlockout actors (one HISM per mesh+material+kind).
Re-runnable: it deletes and respawns only actors tagged "HVBlockout" in PlayArea.  L_Lane is never touched.

Run (editor closed):
  UnrealEditor-Cmd.exe GTAIndia.uproject -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
or in the open editor (Output Log Cmd):  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/build_playarea_blockout.py"
Offline layout preview (no editor, UE's bundled python): python <this file> --preview out.png

Axes: +X east, +Y north. Map centre (0,0). Units cm. Ground top is z = 0.
"""
import bisect
import math
import random
import struct
import sys
import zlib

try:
    import unreal
except ImportError:          # offline preview mode
    unreal = None

MAP_PATH = "/Game/Main/Maps/PlayArea"
MAT_DIR = "/Game/Main/Materials"
TAG = "HVBlockout"
SCALE = 0.5                   # street coordinates below were authored for 500 m; SCALE shrinks them (widths unchanged)
HALF = 12500                  # map half-size: 250 m total
CELL = 150                    # occupancy raster cell: 1.5 m
N = 168                       # cells per side (252 m)
ORIGIN = -12600
SEED = 7
MARGIN = 45                   # shack keep-out beyond a street edge (cm)
EDGE_KEEP = 300               # shacks stay 3 m inside the perimeter wall
CULL = 15000.0                # HISM end-cull distance, cm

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
    "Cloth1": (0.85, 0.20, 0.45), "Cloth2": (0.95, 0.75, 0.10), "Cloth3": (0.20, 0.55, 0.85), "Grass": (0.12, 0.35, 0.10),
}
TARPS = ["TarpBlue", "TarpGreen", "TarpRed", "TarpOrange"]
BRICK_COL = ["Wood"] * 4 + ["Weathered"] * 3 + ["Peach"] * 2 + ["Cream", "Pink", "Mint", "Sky"]
TIN_COL = ["Shutter"] * 3 + ["Weathered"] * 3 + ["Sky", "White"]
SHEET_COL = ["Weathered", "Weathered", "Shutter", "Wire", "Rail"]
FLAT_COL = ["Weathered", "Weathered", "Rail", "Shutter"]
SKY_COL = ["Cream", "Weathered", "Sky", "Lilac", "Peach"]


def U(a, b):
    return random.uniform(a, b)


def pick(options):
    """options = [(value, weight), ...]"""
    r = random.random() * sum(w for _, w in options)
    for v, w in options:
        r -= w
        if r <= 0:
            return v
    return options[-1][0]


# ---------------------------------------------------------------- instance queue
_raw = []          # (colour, centre, size, yaw, pitch, roll, shape, kind)
_kind = ["main"]   # "main" = collides, "sky" = no collision + never culled
_stats = {}


def inst(colour, centre, size, yaw=0.0, shape=CUBE, pitch=0.0, roll=0.0):
    """Queue one box (or cylinder). size = (X, Y, Z) cm, centre in cm (engine basic shapes are 100 cm, centred)."""
    _raw.append((colour, centre, size, yaw, pitch, roll, shape, _kind[-1]))


def count(key, n=1):
    _stats[key] = _stats.get(key, 0) + n


# ---------------------------------------------------------------- street network (metres -> cm)
STREETS = []     # dicts: id name w(cm) hw(cm) pts(dense, cm) verts(render, cm) cum
HB = 600         # street sample hash bucket (cm)
_hash = {}


def catmull(pts, step=60.0):
    P = [pts[0]] + list(pts) + [pts[-1]]
    out = []
    for k in range(1, len(P) - 2):
        p0, p1, p2, p3 = P[k - 1], P[k], P[k + 1], P[k + 2]
        n = max(2, int(math.dist(p1, p2) / step))
        for s in range(n):
            t = s / n
            out.append(tuple(0.5 * (2 * p1[a] + (-p0[a] + p2[a]) * t + (2 * p0[a] - 5 * p1[a] + 4 * p2[a] - p3[a]) * t * t
                                    + (-p0[a] + 3 * p1[a] - 3 * p2[a] + p3[a]) * t ** 3) for a in (0, 1)))
    out.append(tuple(pts[-1]))
    return out


def densify(pts, step=75.0):
    out = [tuple(pts[0])]
    for a, b in zip(pts, pts[1:]):
        n = max(1, int(math.ceil(math.dist(a, b) / step)))
        for s in range(1, n + 1):
            t = s / n
            out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
    return out


def add_street(name, w_m, pts_m, smooth=False):
    pts = [(x * 100.0 * SCALE, y * 100.0 * SCALE) for x, y in pts_m]
    if smooth:
        base = catmull(pts)
        verts = [base[0]] + base[2:-1:4] + [base[-1]]       # ~2.4 m between render vertices
        dense = densify(base)
    else:
        verts = pts
        dense = densify(pts)
    cum = [0.0]
    for a, b in zip(dense, dense[1:]):
        cum.append(cum[-1] + math.dist(a, b))
    st = dict(id=len(STREETS), name=name, w=w_m * 100.0, hw=w_m * 50.0, pts=dense, verts=verts, cum=cum, smooth=smooth)
    STREETS.append(st)
    for k, p in enumerate(dense):
        a = dense[max(0, k - 2)]
        b = dense[min(len(dense) - 1, k + 2)]
        ang = math.atan2(b[1] - a[1], b[0] - a[0])
        _hash.setdefault((int(p[0] // HB), int(p[1] // HB)), []).append((p[0], p[1], st["hw"], st["id"], ang))
    return st


def near(x, y, ring=1):
    bx, by = int(x // HB), int(y // HB)
    for i in range(bx - ring, bx + ring + 1):
        for j in range(by - ring, by + ring + 1):
            yield from _hash.get((i, j), ())


def street_ok(x, y, margin):
    for sx, sy, hw, _sid, _a in near(x, y):
        r = hw + margin
        if (x - sx) ** 2 + (y - sy) ** 2 < r * r:
            return False
    return True


def inside_street(x, y, shrink):
    for sx, sy, hw, _sid, _a in near(x, y):
        r = hw - shrink
        if r > 0 and (x - sx) ** 2 + (y - sy) ** 2 <= r * r:
            return True
    return False


def tangent_near(x, y):
    best, bd = None, 1e18
    for sx, sy, _hw, _sid, a in near(x, y, 2):
        d = (x - sx) ** 2 + (y - sy) ** 2
        if d < bd:
            best, bd = a, d
    return best


def pos_at(st, s):
    """Point + tangent angle (rad) at arclength s along a street."""
    cum, pts = st["cum"], st["pts"]
    s = max(0.0, min(cum[-1], s))
    k = max(1, min(len(pts) - 1, bisect.bisect_left(cum, s)))
    a, b = pts[k - 1], pts[k]
    seg = max(1e-6, cum[k] - cum[k - 1])
    t = (s - cum[k - 1]) / seg
    p = (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)
    a2, b2 = pts[max(0, k - 3)], pts[min(len(pts) - 1, k + 2)]
    return p, math.atan2(b2[1] - a2[1], b2[0] - a2[0])


def define_streets():
    # --- 7 m road: one full sine period = a proper S-curve across the map, passing the centre
    add_street("Main Road", 7, [(x, 55 * math.sin(math.pi * x / 245.0)) for x in range(-246, 247, 41)], smooth=True)
    # --- 4 m gallis
    add_street("G1 house gali (L + bends)", 4, [(-60, -38), (-60, 70), (-130, 70), (-140, 130), (-90, 165), (-90, 205)])
    add_street("G2 zig-zag", 4, [(60, 38), (60, 90), (105, 105), (95, 150), (140, 165), (130, 215), (170, 235)])
    add_street("G3 south curve", 4, [(40, 27), (25, -30), (-5, -80), (-50, -120), (-110, -140), (-170, -150), (-225, -140)], smooth=True)
    add_street("G4 east T", 4, [(190, 36), (190, 100), (230, 125)])
    add_street("G4b T arm (dead end)", 4, [(190, 100), (150, 95)])
    add_street("G5 south-east curve", 4, [(122, 55), (118, 10), (140, -40), (190, -70), (210, -120), (180, -170), (120, -190), (60, -185)], smooth=True)
    add_street("G6 south-west L", 4, [(-150, -52), (-150, -100), (-190, -120), (-190, -170), (-130, -195), (-80, -195)])
    add_street("G7 west curve", 4, [(-200, -30), (-205, 20), (-175, 60), (-195, 110), (-170, 165), (-200, 200), (-170, 235)], smooth=True)
    add_street("G8 north connector", 4, [(-90, 205), (-30, 190), (10, 215), (60, 200), (130, 215)])
    add_street("G9 mid connector", 4, [(-5, -80), (60, -80), (75, -120), (120, -135), (165, -55)])
    add_street("G10 south connector", 4, [(-80, -195), (-20, -200), (30, -215), (60, -185)])
    # --- 2 m alleys (hand-made: dog-legs + dead ends)
    add_street("A1 dead end", 2, [(-60, 20), (-30, 20), (-30, 45), (-5, 45)])
    add_street("A2 dog-leg", 2, [(60, 64), (25, 64), (25, 90), (-10, 90), (-10, 110)])


def gen_alleys():
    """Branch dog-leg / straight dead-end 2 m alleys off the 4 m gallis and the road. Each one must stay >= 3.2 m of
    building depth away from every other street (so shacks fit between), and clear of the player house."""
    hx0, hy0, hx1, hy1 = HOUSE
    made = 0
    for st in [s for s in STREETS if s["w"] >= 400]:
        s = U(1500, 2800)
        side = 1
        while s < st["cum"][-1] - 1500:
            side = -side
            for attempt in range(3):
                p, ang = pos_at(st, s)
                n = (-math.sin(ang) * side, math.cos(ang) * side)
                t = (math.cos(ang), math.sin(ang))
                if random.random() < 0.6:
                    l1, sh, l2 = U(1200, 2200), random.choice((-1, 1)) * U(700, 1200), U(800, 2200)
                    a = (p[0] + n[0] * l1, p[1] + n[1] * l1)
                    b = (a[0] + t[0] * sh, a[1] + t[1] * sh)
                    c = (b[0] + n[0] * l2, b[1] + n[1] * l2)
                    pts = [p, a, b, c]
                else:
                    ln = U(1500, 3500)
                    pts = [p, (p[0] + n[0] * ln, p[1] + n[1] * ln)]
                dense = densify(pts, 100.0)
                ok = True
                for k, (x, y) in enumerate(dense):
                    if abs(x) > HALF - 1300 or abs(y) > HALF - 1300:
                        ok = False
                        break
                    if hx0 - 600 < x < hx1 + 600 and hy0 - 600 < y < hy1 + 600:
                        ok = False
                        break
                    for sx, sy, hw, sid, _a in near(x, y, 2):
                        if sid == st["id"] and k * 100.0 < 900:
                            continue
                        need = hw + 100 + 320
                        if (x - sx) ** 2 + (y - sy) ** 2 < need * need:
                            ok = False
                            break
                    if not ok:
                        break
                if ok:
                    add_street("alley{}".format(made + 1), 2, [(q[0] / 100.0, q[1] / 100.0) for q in pts])
                    made += 1
                    break
            s += U(2200, 3800)
    count("alleys_generated", made)


# ---------------------------------------------------------------- occupancy raster (1.5 m) + placed shack rects
occ = [bytearray(N) for _ in range(N)]     # bit 1 street corridor, bit 2 shack, bit 4 edge
RECTS = []
RB = 800
_rbuck = {}


def cell(x, y):
    return int((x - ORIGIN) // CELL), int((y - ORIGIN) // CELL)


def stamp_streets():
    for j in range(N):
        cy = ORIGIN + j * CELL + CELL / 2
        for i in range(N):
            cx = ORIGIN + i * CELL + CELL / 2
            if abs(cx) > HALF - EDGE_KEEP or abs(cy) > HALF - EDGE_KEEP:
                occ[j][i] |= 4
    for st in STREETS:
        r = st["hw"] + 40
        for x, y in st["pts"]:
            i0, j0 = cell(x - r, y - r)
            i1, j1 = cell(x + r, y + r)
            for j in range(max(0, j0), min(N - 1, j1) + 1):
                cy = ORIGIN + j * CELL + CELL / 2
                for i in range(max(0, i0), min(N - 1, i1) + 1):
                    cx = ORIGIN + i * CELL + CELL / 2
                    if (cx - x) ** 2 + (cy - y) ** 2 <= r * r:
                        occ[j][i] |= 1


def _sat(a, b, gap):
    ax, ay, ac, as_, ahw, ahd = a
    bx, by, bc, bs, bhw, bhd = b
    dx, dy = bx - ax, by - ay
    for lx, ly in ((ac, as_), (-as_, ac), (bc, bs), (-bs, bc)):
        ra = ahw * abs(ac * lx + as_ * ly) + ahd * abs(-as_ * lx + ac * ly)
        rb = bhw * abs(bc * lx + bs * ly) + bhd * abs(-bs * lx + bc * ly)
        if abs(dx * lx + dy * ly) > ra + rb + gap:
            return False
    return True


def _bucket_keys(cx, cy, hw, hd):
    r = math.hypot(hw, hd)
    for i in range(int((cx - r) // RB), int((cx + r) // RB) + 1):
        for j in range(int((cy - r) // RB), int((cy + r) // RB) + 1):
            yield (i, j)


def reserve(cx, cy, c, s, hw, hd):
    idx = len(RECTS)
    RECTS.append((cx, cy, c, s, hw, hd))
    for key in _bucket_keys(cx, cy, hw, hd):
        _rbuck.setdefault(key, []).append(idx)
    i0, j0 = cell(cx - math.hypot(hw, hd) - 20, cy - math.hypot(hw, hd) - 20)
    i1, j1 = cell(cx + math.hypot(hw, hd) + 20, cy + math.hypot(hw, hd) + 20)
    for j in range(max(0, j0), min(N - 1, j1) + 1):
        y = ORIGIN + j * CELL + CELL / 2
        for i in range(max(0, i0), min(N - 1, i1) + 1):
            x = ORIGIN + i * CELL + CELL / 2
            u = (x - cx) * c + (y - cy) * s
            v = -(x - cx) * s + (y - cy) * c
            if abs(u) <= hw + 20 and abs(v) <= hd + 20:
                occ[j][i] |= 2


def try_place(cx, cy, yaw, w, d, margin=MARGIN, gap=8):
    r = math.radians(yaw)
    c, s = math.cos(r), math.sin(r)
    hw, hd = w / 2, d / 2
    if abs(cx) + abs(hw * c) + abs(hd * s) > HALF - EDGE_KEEP or abs(cy) + abs(hw * s) + abs(hd * c) > HALF - EDGE_KEEP:
        return False
    nu, nv = int(math.ceil(w / 90)), int(math.ceil(d / 90))
    for iu in range(nu + 1):
        u = -hw + w * iu / nu
        for iv in range(nv + 1):
            v = -hd + d * iv / nv
            x, y = cx + u * c - v * s, cy + u * s + v * c
            i, j = cell(x, y)
            if occ[j][i] & 6:
                return False
            if not street_ok(x, y, margin):
                return False
    rect = (cx, cy, c, s, hw, hd)
    seen = set()
    for key in _bucket_keys(cx, cy, hw, hd):
        for k in _rbuck.get(key, ()):
            if k in seen:
                continue
            seen.add(k)
            if _sat(rect, RECTS[k], gap):
                return False
    reserve(cx, cy, c, s, hw, hd)
    return True


# ---------------------------------------------------------------- shacks
def emit_shack(cx, cy, yaw, w, d, kind, front):
    """kind: b1 brick 1-storey, b2 brick 2-storey, tin hut. front = +1/-1 along local Y (side facing the street)."""
    r = math.radians(yaw)
    c, s = math.cos(r), math.sin(r)

    def W(u, v):
        return cx + u * c - v * s, cy + u * s + v * c

    if kind == "b1":
        h, col = U(270, 330), random.choice(BRICK_COL)
        roof = pick([("flat", 50), ("sheet", 30), ("tarp", 20)])
    elif kind == "b2":
        h, col = U(540, 640), random.choice(BRICK_COL)
        roof = pick([("flat", 55), ("sheet", 25), ("tarp", 20)])
    else:
        h, col = U(220, 270), random.choice(TIN_COL)
        roof = pick([("flat", 5), ("sheet", 60), ("tarp", 35)])
    count("shack_" + kind)
    count("roof_" + roof)
    inst(col, (cx, cy, h / 2), (w, d, h), yaw)
    if kind == "b2":
        inst("Weathered", (cx, cy, 310), (w + 8, d + 8, 14), yaw)                 # floor band
    ztop, a_signed = h, 0.0
    if roof == "flat":
        inst(random.choice(FLAT_COL), (cx, cy, h + 8), (w + 30, d + 30, 16), yaw)
        ztop = h + 16
        if random.random() < 0.4:                                                  # tarp patch tied down on the slab
            inst(random.choice(TARPS), W(U(-0.15, 0.15) * w, U(-0.15, 0.15) * d) + (h + 19,), (w * 0.6, d * 0.6, 6), yaw, roll=U(-4, 4))
            ztop = h + 22
    else:
        a = U(6, 14)
        a_signed = a * random.choice((-1, 1))
        col_r = random.choice(TARPS) if roof == "tarp" else random.choice(SHEET_COL)
        zc = h + 0.5 * d * math.sin(math.radians(a)) + 5
        inst(col_r, (cx, cy, zc), (w + 40, d / math.cos(math.radians(a)) + 40, 6), yaw, roll=a_signed)
        ztop = zc + 3
    # door + windows on the street side
    fv = front * (d / 2 + 3)
    du = U(-0.25, 0.25) * w
    x, y = W(du, fv)
    inst(random.choice(("Wood", "Shutter", "Rail")), (x, y, 95), (90, 6, 190), yaw)
    if random.random() < 0.6:
        x, y = W(-du * 0.5 + w * 0.3 * random.choice((-1, 1)), fv)
        inst("Window", (x, y, min(h - 60, 150)), (80, 6, 70), yaw)
    if kind == "b2":
        x, y = W(U(-0.3, 0.3) * w, fv)
        inst("Window", (x, y, 450), (90, 6, 90), yaw)
    # junk on 30 % of roofs
    if random.random() < 0.30:
        count("roof_junk")
        for _ in range(random.randint(1, 3)):
            x, y = W(U(-0.33, 0.33) * w, U(-0.15, 0.15) * d)
            t = random.choice(("sacks", "drum", "tank", "dish", "plank", "tyres"))
            ry = yaw + U(-30, 30)
            if t == "sacks":
                inst(random.choice(("Cream", "Weathered", "White")), (x, y, ztop + 22), (70, 50, 45), ry)
            elif t == "drum":
                inst(random.choice(("DrumBlue", "TankBlack", "Red")), (x, y, ztop + 45), (60, 60, 90), shape=CYL)
            elif t == "tank":
                inst("TankBlack", (x, y, ztop + 65), (120, 120, 130), shape=CYL)
            elif t == "dish":
                inst("White", (x, y, ztop + 55), (70, 70, 6), shape=CYL, pitch=random.choice((-50, 50)), roll=U(-15, 15))
            elif t == "plank":
                inst("Wood", (x, y, ztop + 10), (300, 15, 8), ry)
            else:
                inst("Wire", (x, y, ztop + 12), (70, 70, 22), shape=CYL)


def pick_kind():
    return pick([("b1", 40), ("b2", 25), ("tin", 35)])


def dims(kind):
    if kind == "b2":
        return U(380, 600), U(380, 500)
    if kind == "tin":
        return U(300, 520), U(300, 450)
    return U(350, 600), U(300, 500)


def frontage_pass():
    placed = 0
    for st in sorted(STREETS, key=lambda q: -q["w"]):
        L = st["cum"][-1]
        for side in (-1, 1):
            s = U(0, 300)
            while s < L - 100:
                ok = False
                kind = pick_kind()
                for attempt in range(3):
                    w, d = dims(kind)
                    if attempt:
                        w, d = (400, d) if attempt == 1 else (300, min(d, 350))
                    p, ang = pos_at(st, s + w / 2)
                    n = (-math.sin(ang) * side, math.cos(ang) * side)
                    off = st["hw"] + MARGIN + 6 + U(0, 60) + d / 2
                    cx, cy = p[0] + n[0] * off, p[1] + n[1] * off
                    yaw = math.degrees(ang) + U(-3, 3)
                    if try_place(cx, cy, yaw, w, d):
                        emit_shack(cx, cy, yaw, w, d, kind, -side)
                        s += w + U(0, 90)
                        placed += 1
                        ok = True
                        break
                if not ok:
                    s += 150
    count("shacks_frontage", placed)


def fill_pass(sizes_fn, label, gap):
    placed = 0
    for j in range(N):
        cy = ORIGIN + j * CELL + CELL / 2
        for i in range(N):
            if occ[j][i]:
                continue
            cx = ORIGIN + i * CELL + CELL / 2
            ang = tangent_near(cx, cy)
            base = math.degrees(ang) if (ang is not None and random.random() < 0.6) else 0.0
            yaw = base + U(-14, 14)
            r = math.radians(yaw)
            c, s = math.cos(r), math.sin(r)
            for kind, w, d in sizes_fn():
                x, y = cx + (w / 2 - 30) * c - (d / 2 - 30) * s, cy + (w / 2 - 30) * s + (d / 2 - 30) * c
                if try_place(x, y, yaw, w, d, gap=gap):
                    emit_shack(x, y, yaw, w, d, kind, random.choice((-1, 1)))
                    placed += 1
                    break
    count(label, placed)


def fill_sizes():
    k = pick_kind()
    w, d = dims(k)
    return [(k, w, d), (_small(), U(300, 400), U(300, 400)), (_small(), 300.0, 300.0)]


def _small():
    """Kind for small leftovers: same 40/25/35 weights, but no 2-storey (too small a footprint)."""
    k = pick_kind()
    return "b1" if k == "b2" and random.random() < 0.5 else k


def plug_sizes():
    return [(_small(), U(300, 380), U(280, 350)), (_small(), 250.0, 250.0), (_small(), 200.0, 200.0)]


# ---------------------------------------------------------------- ground, streets, dressing
def street_surfaces():
    inst("Weathered", (0, 0, -50), (HALF * 2, HALF * 2, 100))
    for s in (-1, 1):
        inst("Weathered", (s * (HALF - 50), 0, 300), (100, HALF * 2, 600))
        inst("Weathered", (0, s * (HALF - 50), 300), (HALF * 2, 100, 600))
    for st in STREETS:
        w = st["w"]
        top = 3 if w <= 200 else (4 if w <= 400 else 5)
        colour = "Footpath" if w <= 200 else ("Gutter" if w <= 400 else "Asphalt")
        V = st["verts"]
        for k, (a, b) in enumerate(zip(V, V[1:])):
            length = math.dist(a, b)
            ang = math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))
            inst(colour, ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, top / 2.0), (length + 30, w, top), ang)
        for k, p in enumerate(V):                       # round caps hide the wedge gaps at bends and the ends
            turn = 90.0
            if 0 < k < len(V) - 1:
                a1 = math.atan2(p[1] - V[k - 1][1], p[0] - V[k - 1][0])
                a2 = math.atan2(V[k + 1][1] - p[1], V[k + 1][0] - p[0])
                turn = abs(math.degrees(math.atan2(math.sin(a2 - a1), math.cos(a2 - a1))))
            if turn > 6.0:
                inst(colour, (p[0], p[1], top / 2.0), (w, w, top), shape=CYL)
        count("street_len_m_{}".format(int(w / 100)), int(st["cum"][-1] / 100))


def dressing():
    random.seed(SEED + 11)
    lamp = 0
    for st in STREETS:
        L, hw = st["cum"][-1], st["hw"]
        # overhead wires across the street (and a few long runs on the road)
        if st["w"] >= 400:
            s = U(1500, 3500)
            while s < L - 800:
                p, ang = pos_at(st, s)
                inst("Wire", (p[0], p[1], U(430, 640)), (st["w"] + 160, 3, 3), math.degrees(ang) + 90 + U(-4, 4))
                count("wires")
                s += U(3500, 6000)
        if st["w"] >= 700:                                          # lamp posts on the road
            s = U(800, 2000)
            while s < L - 800:
                lamp += 1
                side = -1 if lamp % 2 else 1
                p, ang = pos_at(st, s)
                n = (-math.sin(ang) * side, math.cos(ang) * side)
                inst("Rail", (p[0] + n[0] * (hw - 40), p[1] + n[1] * (hw - 40), 325), (18, 18, 650), shape=CYL)
                inst("White", (p[0] + n[0] * (hw - 110), p[1] + n[1] * (hw - 110), 640), (150, 40, 15), math.degrees(ang) + 90)
                count("lamps")
                s += U(3500, 5000)
            for frac, side in ((0.28, -1), (0.72, 1)):                # 2 autos
                p, ang = pos_at(st, L * frac)
                n = (-math.sin(ang) * side, math.cos(ang) * side)
                x, y = p[0] + n[0] * 190, p[1] + n[1] * 190
                inst("AutoGreen", (x, y, 60), (260, 140, 100), math.degrees(ang))
                inst("AutoYellow", (x, y, 145), (200, 140, 70), math.degrees(ang))
                count("autos")
        elif st["w"] == 400:                                      # low cover props in the 4 m gallis
            s = U(1200, 2400)
            while s < L - 800:
                p, ang = pos_at(st, s)
                side = random.choice((-1, 1))
                n = (-math.sin(ang) * side, math.cos(ang) * side)
                t = (math.cos(ang), math.sin(ang))
                cxp, cyp = p[0] + n[0] * (hw - 75), p[1] + n[1] * (hw - 75)
                ok = all(inside_street(cxp + t[0] * a + n[0] * b, cyp + t[1] * a + n[1] * b, 10)
                         for a in (-110, 0, 110) for b in (-60, 0, 60))
                if ok:
                    yawp = math.degrees(ang)
                    kind = random.choice(("crates", "drums", "handcart", "crates"))
                    if kind == "crates":
                        inst("Wood", (cxp, cyp, 45), (100, 100, 90), yawp)
                        inst("Wood", (cxp + t[0] * 105, cyp + t[1] * 105, 45), (100, 100, 90), yawp)
                    elif kind == "drums":
                        for da, db in ((0, 0), (70, 0), (35, 60)):
                            inst("DrumBlue", (cxp + t[0] * da + n[0] * (db - 30), cyp + t[1] * da + n[1] * (db - 30), 47), (60, 60, 95), shape=CYL)
                    else:
                        inst("Wood", (cxp, cyp, 70), (220, 110, 40), yawp)
                        inst("TarpGreen", (cxp, cyp, 100), (200, 100, 30), yawp)
                    count("props")
                s += U(1800, 3500)


def skyline():
    random.seed(SEED + 5)
    _kind.append("sky")
    inst("Gutter", (0, 0, -80), (HALF * 2 + 40000, HALF * 2 + 40000, 100))          # far ground so tower bases aren't floating
    spots = [(-16500, 2000), (2500, 17000), (17500, -3000), (-3000, -17500), (16500, 11000), (-15500, -12500)]
    for x, y in random.sample(spots, 5):
        h = U(4500, 8000)
        w, d = U(2500, 4000), U(2500, 3500)
        col = random.choice(SKY_COL)
        inst(col, (x, y, h / 2 - 50), (w, d, h))
        inst("Window", (x, y, h * 0.6), (w + 20, d + 20, 400))
        inst("Weathered", (x, y, h + 150), (w * 0.6, d * 0.6, 300))
        count("towers")
    _kind.pop()


# ---------------------------------------------------------------- player house (v2 build_house, unchanged except placement)
# On G1's straight east-west run y = 35 m (x -65..-30 m). House south of the gali, door on the north wall at the gali's south edge.
HX0, HX1, HY0, HY1 = -5150, -4250, 2400, 3300
HOUSE = (HX0, HY0, HX1, HY1)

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


def tag(actor, label, folder):
    global _actor_count
    _actor_count += 1
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    actor.set_actor_label("{}_{:03d}".format(label, _actor_count))
    actor.set_folder_path(unreal.Name("Blockout/" + folder))
    return actor


def flush_instances():
    """One AHVInstancedBlockout actor per (mesh, material, kind). BP equivalent: Actor BP with a HISM + array variable."""
    groups = {}
    for colour, centre, size, yaw, pitch, roll, shape, kind in _raw:
        t = unreal.Transform(location=unreal.Vector(*centre), rotation=unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw),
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
            "Skyline" if kind == "sky" else "Instanced")
        unreal.log("HV PlayArea: {} {} {} x{}".format(shape.split("/")[-1], colour, kind, len(transforms)))
    return len(groups)


def box(label, colour, centre, size, shape=CUBE, collide=True):
    actor = actors_sub.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*centre), unreal.Rotator())
    comp = actor.static_mesh_component
    comp.set_static_mesh(mesh(shape))
    comp.set_material(0, mat(colour))
    actor.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    comp.set_editor_property("cast_shadow", False)
    if not collide:
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    return tag(actor, label, "PlayerHouse")


def wall(label, along, a0, a1, c, z0, z1, openings=(), colour="Cream", t=20):
    """Wall along 'x' or 'y' at fixed coordinate c, with rectangular openings (a0, a1, z_bottom, z_top)."""
    def piece(p0, p1, q0, q1):
        if along == "x":
            box(label, colour, ((p0 + p1) / 2, c, (q0 + q1) / 2), (p1 - p0, t, q1 - q0))
        else:
            box(label, colour, (c, (p0 + p1) / 2, (q0 + q1) / 2), (t, p1 - p0, q1 - q0))
    pos = a0
    for o0, o1, oz0, oz1 in sorted(openings):
        if o0 > pos:
            piece(pos, o0, z0, z1)
        if oz0 > z0:
            piece(o0, o1, z0, oz0)
        if oz1 < z1:
            piece(o0, o1, oz1, z1)
        pos = o1
    if pos < a1:
        piece(pos, a1, z0, z1)


def build_house():
    cx, cy, W = (HX0 + HX1) / 2, (HY0 + HY1) / 2, 10
    G, SLAB, F1, ROOF = 300, 320, 620, 640
    door = (cx - 100, cx + 100)
    swin = (cy - 100, cy + 100)                       # east-wall window span
    sx1 = HX0 + 320                                    # stair well east edge (stairs x HX0+20 .. HX0+320)
    stair_end = HY1 - 40 - 43 * 16                     # south end of the 16-step run
    # Ground floor (z 0-300): door on the gali side (north), small window east.
    wall("GWallN", "x", HX0, HX1, HY1 - W, 0, G, [(door[0], door[1], 0, 220)])
    wall("GWallS", "x", HX0, HX1, HY0 + W, 0, G)
    wall("GWallW", "y", HY0, HY1, HX0 + W, 0, G)
    wall("GWallE", "y", HY0, HY1, HX1 - W, 0, G, [(swin[0], swin[1], 100, 220)])
    # Stairs along the west wall rising south: 16 steps x 20 cm = 320 cm, 43 cm run each.
    for i in range(16):
        y_hi = HY1 - 40 - 43 * i
        top = 20 * (i + 1)
        box("Step", "Wood", ((HX0 + 20 + sx1) / 2, y_hi - 21.5, top / 2), (sx1 - HX0 - 20, 43, top))
    # First-floor slab with a stair opening.
    box("SlabEast", "Weathered", ((sx1 + HX1) / 2, cy, 310), (HX1 - sx1, HY1 - HY0, 20))
    box("SlabLanding", "Weathered", ((HX0 + sx1) / 2, (HY0 + stair_end) / 2, 310), (sx1 - HX0, stair_end - HY0, 20))
    box("SlabNorthStrip", "Weathered", ((HX0 + sx1) / 2, HY1 - 20, 310), (sx1 - HX0, 40, 20))
    # First floor (z 320-620): balcony door north, windows east and south.
    wall("FWallN", "x", HX0, HX1, HY1 - W, SLAB, F1, [(door[0], door[1], SLAB, 540)], colour="Peach")
    wall("FWallS", "x", HX0, HX1, HY0 + W, SLAB, F1, [(cx - 100, cx + 100, 420, 540)], colour="Peach")
    wall("FWallW", "y", HY0, HY1, HX0 + W, SLAB, F1, colour="Peach")
    wall("FWallE", "y", HY0, HY1, HX1 - W, SLAB, F1, [(swin[0], swin[1], 420, 540)], colour="Peach")
    # Balcony over the gali + railing.
    box("Balcony", "Cream", (cx, HY1 + 75, 310), (300, 150, 20))
    wall("BalRailF", "x", cx - 150, cx + 150, HY1 + 145, SLAB, SLAB + 100, colour="Rail", t=6)
    wall("BalRailL", "y", HY1, HY1 + 150, cx - 145, SLAB, SLAB + 100, colour="Rail", t=6)
    wall("BalRailR", "y", HY1, HY1 + 150, cx + 145, SLAB, SLAB + 100, colour="Rail", t=6)
    # Roof, parapet, tank.
    box("Roof", "Weathered", (cx, cy, 630), (HX1 - HX0, HY1 - HY0, 20))
    for label, along, a0, a1, c in (("ParN", "x", HX0, HX1, HY1 - 5), ("ParS", "x", HX0, HX1, HY0 + 5),
                                    ("ParW", "y", HY0, HY1, HX0 + 5), ("ParE", "y", HY0, HY1, HX1 - 5)):
        wall(label, along, a0, a1, c, ROOF, ROOF + 70, t=10)
    box("Tank", "TankBlack", (HX1 - 200, HY0 + 200, ROOF + 75), (140, 140, 150), shape=CYL, collide=False)
    # Furniture + PlayerStart in the first-floor room, facing the balcony (north, +Y).
    box("Bed", "Wood", (HX1 - 150, HY0 + 130, SLAB + 22), (190, 90, 44))
    box("Table", "Wood", (HX1 - 200, HY1 - 250, SLAB + 35), (80, 80, 70))
    box("Shelf", "Wood", (HX1 - 40, cy + 100, SLAB + 90), (30, 140, 180))
    start = actors_sub.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(HX1 - 300, cy, SLAB + 100),
                                              unreal.Rotator(yaw=90))
    tag(start, "PlayerStart", "Gameplay")


def lighting_and_nav():
    sun = actors_sub.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000),
                                            unreal.Rotator(roll=0, pitch=-50, yaw=35))
    sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property("intensity", 6.0)
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    tag(sun, "Sun", "Lighting")
    sky = actors_sub.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 800), unreal.Rotator())
    sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky.light_component.set_editor_property("real_time_capture", False)
    tag(sky, "SkyLight", "Lighting")
    tag(actors_sub.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), unreal.Rotator()), "Atmosphere", "Lighting")
    fog = actors_sub.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0), unreal.Rotator())
    fog.component.set_editor_property("fog_density", 0.01)
    tag(fog, "Fog", "Lighting")
    # Nav bounds over the whole map: default brush is 200 cm -> 125 x 125 x 6 = 250 m x 250 m x 12 m.
    nav = actors_sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 400), unreal.Rotator())
    nav.set_actor_scale3d(unreal.Vector(125.0, 125.0, 6.0))
    tag(nav, "NavBounds", "Gameplay")
    for words, loc, yaw in (("DHARAVI MAIN ROAD", (-11400, -800, 450), 0), ("TADWADI GALI", (-4700, 3750, 450), -90)):
        a = actors_sub.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(*loc), unreal.Rotator(yaw=yaw))
        a.text_render.set_editor_property("text", words)
        a.text_render.set_editor_property("world_size", 200.0)
        tag(a, "RoadSign", "Signs")


def open_or_create_map():
    if EAL.does_asset_exist(MAP_PATH):
        level_sub.load_level(MAP_PATH)
        removed = 0
        for actor in actors_sub.get_all_level_actors():
            if unreal.Name(TAG) in actor.tags:
                actors_sub.destroy_actor(actor)
                removed += 1
        unreal.log("HV PlayArea: removed {} old blockout actors".format(removed))
    elif not level_sub.new_level(MAP_PATH):
        raise RuntimeError("ERROR: could not create " + MAP_PATH)


# ---------------------------------------------------------------- offline preview (top-down PNG, no editor needed)
def write_preview(path, px_cm=50):
    size = int(HALF * 2 / px_cm) + 1
    rgb = bytearray([20, 22, 26] * (size * size))
    items = [r for r in _raw if r[7] == "main" and r[0] not in ("Wire",) and r[2][2] > 4]
    items.sort(key=lambda r: r[1][2] + r[2][2] / 2)
    for colour, (cx, cy, cz), (sx, sy, sz), yaw, pitch, roll, shape, _k in items:
        if sx > HALF * 1.5:
            continue
        col = [int(255 * (v ** (1 / 2.2))) for v in COLOURS[colour]]
        shade = 0.75 + 0.25 * min(1.0, (cz + sz / 2) / 700.0)
        col = [min(255, int(v * shade)) for v in col]
        r = math.radians(yaw)
        c, s = math.cos(r), math.sin(r)
        ext_x = abs(sx / 2 * c) + abs(sy / 2 * s)
        ext_y = abs(sx / 2 * s) + abs(sy / 2 * c)
        x0, x1 = int((cx - ext_x + HALF) / px_cm), int((cx + ext_x + HALF) / px_cm)
        y0, y1 = int((cy - ext_y + HALF) / px_cm), int((cy + ext_y + HALF) / px_cm)
        for py in range(max(0, y0), min(size - 1, y1) + 1):
            wy = py * px_cm - HALF + px_cm / 2
            for px in range(max(0, x0), min(size - 1, x1) + 1):
                wx = px * px_cm - HALF + px_cm / 2
                u = (wx - cx) * c + (wy - cy) * s
                v = -(wx - cx) * s + (wy - cy) * c
                if abs(u) <= sx / 2 and abs(v) <= sy / 2:
                    o = ((size - 1 - py) * size + px) * 3
                    rgb[o:o + 3] = bytes(col)
    raw = b"".join(b"\x00" + bytes(rgb[y * size * 3:(y + 1) * size * 3]) for y in range(size))
    def chunk(tp, data):
        return struct.pack(">I", len(data)) + tp + data + struct.pack(">I", zlib.crc32(tp + data) & 0xFFFFFFFF)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 2, 0, 0, 0)) \
        + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


# ---------------------------------------------------------------- main
def generate():
    random.seed(SEED)
    define_streets()
    gen_alleys()
    stamp_streets()
    # reserve the player house footprint (+60 cm) so no shack lands on it
    hw, hd = (HX1 - HX0) / 2 + 60, (HY1 - HY0) / 2 + 60
    reserve((HX0 + HX1) / 2, (HY0 + HY1) / 2, 1.0, 0.0, hw, hd)
    street_surfaces()
    frontage_pass()
    fill_pass(fill_sizes, "shacks_fill", 8)
    fill_pass(plug_sizes, "shacks_plug", 5)
    dressing()
    skyline()


def main():
    if unreal is None:
        out = sys.argv[sys.argv.index("--preview") + 1] if "--preview" in sys.argv else "preview.png"
        generate()
        write_preview(out)
        print("preview ->", out, {k: v for k, v in sorted(_stats.items())}, "instances", len(_raw))
        return
    open_or_create_map()
    generate()
    batches = flush_instances()
    build_house()
    lighting_and_nav()
    level_sub.save_current_level()
    msg = "HV PlayArea v3: {} instances in {} batches, {} tagged actors, stats {} -> {}".format(
        len(_raw), batches, _actor_count, _stats, MAP_PATH)
    unreal.log(msg)
    print(msg)


main()

