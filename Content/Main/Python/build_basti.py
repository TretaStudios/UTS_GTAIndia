"""
Hafta Vasooli - L_Basti: a small Dharavi-style basti (96 x 80 m, ~L_Lane's built area) for Phase 1 + the Phase 2 gang war.
Plan: Docs/Basti/Plan.md.  Layout data: basti_layout.json (same folder) - edit that, not this file.

REUSES the v3 shack generator (build_playarea_blockout_v3.py) WITHOUT modifying it: its source is exec'd into a private
module (its trailing main() call stripped) and its globals are re-pointed at this small map (SCALE 1, HALF, raster, TAG).
Streets, frontage/fill/plug shack passes, roofs + roof junk, MI_Block_* materials and AHVInstancedBlockout batching are v3's.
This file only adds: JSON loading, a rectangular footprint, landmarks (chawls, kirana, tea stall, booth, chowki, van),
road cover rhythm, HVMarker TargetPoints, lights + nav.

Re-runnable: deletes and respawns only actors tagged "HVBasti" in L_Basti. Never touches L_Lane or PlayArea.
Run (editor closed): UnrealEditor-Cmd.exe GTAIndia.uproject -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open (Output Log, Cmd):  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/build_basti.py"
Offline preview (no editor):   <UE python.exe> -I build_basti.py --preview out.png
"""
import json
import math
import os
import random
import sys
import types

HERE = os.path.dirname(os.path.abspath(__file__))
L = json.load(open(os.path.join(HERE, "basti_layout.json"), encoding="utf-8-sig"))

# ---------------------------------------------------------------- load v3 as a library (file untouched)
_v3_path = os.path.join(HERE, "build_playarea_blockout_v3.py")
_src = open(_v3_path, encoding="utf-8-sig").read()
_src = _src[:_src.rstrip().rfind("\nmain()")] if _src.rstrip().endswith("main()") else _src
v3 = types.ModuleType("hv_v3")
v3.__file__ = _v3_path
exec(compile(_src, _v3_path, "exec"), v3.__dict__)
unreal = v3.unreal

FX, FY = L["footprint"]["x"], L["footprint"]["y"]
HX, HY = max(abs(FX[0]), abs(FX[1])) * 100, max(abs(FY[0]), abs(FY[1])) * 100
v3.MAP_PATH = L["map"]
v3.TAG = "HVBasti"
v3.SCALE = 1.0
v3.HALF = int(max(HX, HY))
v3.N = int(math.ceil(2 * v3.HALF / v3.CELL)) + 2
v3.ORIGIN = -v3.HALF - v3.CELL
v3.occ = [bytearray(v3.N) for _ in range(v3.N)]
v3.CULL = 12000.0
v3.EDGE_KEEP = 250
v3.HOUSE = (1e9, 1e9, 1e9, 1e9)       # no v3 player house here

inst, U, CUBE, CYL = v3.inst, v3.U, v3.CUBE, v3.CYL
_signs = []      # (text, (x,y,z), yaw)


def m(p):
    return (p[0] * 100.0, p[1] * 100.0)


def street(name):
    return next(s for s in v3.STREETS if s["name"] == name)


# ---------------------------------------------------------------- footprint (rectangle, not v3's square)
def footprint_edges():
    yk = HY - v3.EDGE_KEEP
    xk = HX - v3.EDGE_KEEP
    for j in range(v3.N):
        cy = v3.ORIGIN + j * v3.CELL + v3.CELL / 2
        for i in range(v3.N):
            cx = v3.ORIGIN + i * v3.CELL + v3.CELL / 2
            if abs(cy) > yk or abs(cx) > xk:
                v3.occ[j][i] |= 4


def ground_and_walls():
    h = L["footprint"]["wall_height"] * 100
    inst("Weathered", (0, 0, -50), (2 * HX, 2 * HY, 100))
    for s in (-1, 1):
        inst("Weathered", (s * (HX + 50), 0, h / 2), (100, 2 * HY + 200, h))
        inst("Weathered", (0, s * (HY + 50), h / 2), (2 * HX, 100, h))


def street_surfaces_only():
    n0 = len(v3._raw)
    v3.street_surfaces()
    del v3._raw[n0:n0 + 5]          # v3's square ground + 4 walls; ours come from ground_and_walls()


# ---------------------------------------------------------------- landmarks (queued as HISM instances like everything else)
FRONT = {"N": 90.0, "S": -90.0, "E": 0.0, "W": 180.0}


def lm_frame(lm):
    cx, cy = m(lm["pos"])
    w, d = lm["size"][0] * 100, lm["size"][1] * 100
    fa = math.radians(FRONT.get(lm.get("front", "S"), -90.0))
    fx, fy = math.cos(fa), math.sin(fa)
    return cx, cy, w, d, fx, fy


# ---------------------------------------------------------------- light interiors (Docs/Basti/Plan_Interiors.md)
def box_local(frame, colour, u, v, z, su, sv, sz):
    """Box in a local frame (cx, cy, yaw): u = along the width, v = toward the front. Sizes in local axes, cm."""
    cx, cy, yaw = frame
    r = math.radians(yaw)
    c, s = math.cos(r), math.sin(r)
    inst(colour, (cx + u * c - v * s, cy + u * s + v * c, z), (su, sv, sz), yaw)


def hollow_room(frame, w, d, z0, h, colour, door_u=0.0, door_w=120.0, door_h=220.0, t=20.0):
    """4 walls (front = +v) with a door gap in the front wall. No floor/roof - callers add those."""
    for su in (-1, 1):
        box_local(frame, colour, su * (w / 2 - t / 2), 0, z0 + h / 2, t, d, h)
    box_local(frame, colour, 0, -(d / 2 - t / 2), z0 + h / 2, w - 2 * t, t, h)
    vf = d / 2 - t / 2
    a0, a1 = -w / 2 + t, w / 2 - t
    g0, g1 = max(a0 + 20, door_u - door_w / 2), min(a1 - 20, door_u + door_w / 2)
    if g0 > a0:
        box_local(frame, colour, (a0 + g0) / 2, vf, z0 + h / 2, g0 - a0, t, h)
    if a1 > g1:
        box_local(frame, colour, (g1 + a1) / 2, vf, z0 + h / 2, a1 - g1, t, h)
    if h > door_h:
        box_local(frame, colour, (g0 + g1) / 2, vf, z0 + (door_h + h) / 2, g1 - g0, t, h - door_h)


def lm_local(lm):
    """Local frame for an axis-aligned landmark whose +v points to its 'front'. Returns frame, w (along u), d (along v)."""
    cx, cy, w, d, fx, fy = lm_frame(lm)
    if abs(fx) > 0.5:
        w, d = d, w
    return (cx, cy, math.degrees(math.atan2(-fx, fy))), w, d


def emit_house(lm):
    """2-storey player house: ground room + upper room, straight stair along the back wall, balcony door to the front."""
    f, W, D = lm_local(lm)
    hollow_room(f, W, D, 0, 300, "Peach")
    hollow_room(f, W, D, 300, 300, "Cream", door_h=240)                       # balcony door (floor at 320)
    box_local(f, "Weathered", 0, 70, 310, W - 40, D - 180, 20)                 # upper floor, minus the stair strip
    box_local(f, "Weathered", -W / 2 + 110, -D / 2 + 90, 310, 180, 180, 20)   # landing at the top of the stair
    for i in range(16):                                                       # 16 x 20 cm, rising toward -u
        top = 20 * (i + 1)
        box_local(f, "Wood", W / 2 - 80 - 40 * i, -D / 2 + 80, top / 2, 40, 100, top)
    box_local(f, "Rail", (W / 2 - 260) / 2, -D / 2 + 145, 370, W / 2 + 220, 6, 100)   # rail along the stair hole
    box_local(f, "Weathered", 0, 0, 610, W + 30, D + 30, 20)                   # roof
    box_local(f, "TankBlack", W / 2 - 120, -D / 2 + 120, 700, 120, 120, 140)
    box_local(f, "Cream", 0, D / 2 + 60, 310, 300, 120, 20)                    # balcony + rails
    box_local(f, "Rail", 0, D / 2 + 117, 370, 300, 6, 100)
    for su in (-1, 1):
        box_local(f, "Rail", su * 147, D / 2 + 60, 370, 6, 120, 100)
    box_local(f, "Wood", -W / 2 + 80, D / 2 - 130, 342, 90, 190, 44)          # bed upstairs
    box_local(f, "Shutter", W / 2 - 3, 60, 160, 6, 100, 80)                    # a window slab outside


_sel = random.Random(L.get("seed", 11) + 99)      # separate stream: picking enterable shacks never reshuffles the map
_orig_emit_shack = v3.emit_shack


def emit_shack(cx, cy, yaw, w, d, kind, front):
    """v3 shack, unchanged - except ~enterable_pct of street-facing 1-storey brick shacks get a hollow room."""
    n0 = len(v3._raw)
    _orig_emit_shack(cx, cy, yaw, w, d, kind, front)
    if kind not in ("b1", "tin") or min(w, d) < 380 or _sel.random() >= L.get("enterable_chance", 0.45):
        return
    r = math.radians(yaw)
    c, s = math.cos(r), math.sin(r)
    out = (cx - front * (d / 2 + 150) * s, cy + front * (d / 2 + 150) * c)
    if not v3.inside_street(out[0], out[1], 0):
        return                                                                # door must open onto a street
    mine = v3._raw[n0:]
    body = mine[0]
    door = next((q for q in mine if tuple(q[2]) == (90, 6, 190)), None)
    du = ((door[1][0] - cx) * c + (door[1][1] - cy) * s) if door else 0.0
    del v3._raw[n0]                                                           # solid body out
    if door:
        v3._raw.remove(door)
    h = body[2][2]
    f = (cx, cy, yaw + (0 if front > 0 else 180))                             # +v must face the door side
    du = du if front > 0 else -du
    hollow_room(f, w, d, 0, h, body[0], door_u=du)
    if _sel.random() < 0.5:
        box_local(f, "Wood", -w / 4, -d / 4, 40, 80, 80, 80)                  # crate
    else:
        box_local(f, "Wood", -w / 2 + 70, -d / 4, 22, 90, 190, 44)            # bed
    v3.count("shack_enterable")


v3.emit_shack = emit_shack


def reserve_landmarks():
    for lm in L["landmarks"]:
        cx, cy, w, d, *_ = lm_frame(lm)
        v3.reserve(cx, cy, 1.0, 0.0, w / 2 + 40, d / 2 + 40)


def emit_landmark(lm):
    t = lm["type"]
    cx, cy, w, d, fx, fy = lm_frame(lm)
    half_front = (d if abs(fy) > 0.5 else w) / 2            # distance centre -> street face
    face_len = w if abs(fy) > 0.5 else d
    yaw_face = 0.0 if abs(fy) > 0.5 else 90.0               # slabs on the front face run along this yaw
    fxp, fyp = cx + fx * (half_front + 4), cy + fy * (half_front + 4)

    def along(off):                                         # point on the front face, 'off' cm along it
        return (fxp - fy * off, fyp + fx * off) if abs(fy) > 0.5 else (fxp + 0 * off, fyp + off)

    if t == "house":
        emit_house(lm)
    elif t == "chawl":
        fl = lm.get("floors", 3)
        h = fl * 300
        col = random.choice(("Cream", "Mint", "Peach", "Pink", "Sky"))
        if lm.get("interior"):                       # ground floor = one hollow room with a 2 m door gap; floors above solid
            inst(col, (cx, cy, (300 + h) / 2), (w, d, h - 300))
            f, wl, dl = lm_local(lm)
            hollow_room(f, wl, dl, 0, 300, col, door_w=200)
            box_local(f, "Wood", 0, -dl / 4, 40, 150, 90, 80)              # table
            box_local(f, "Wood", 0, -dl / 4 - 110, 22, 200, 40, 44)        # bench
        else:
            inst(col, (cx, cy, h / 2), (w, d, h))
        for k in range(1, fl):
            inst("Weathered", (cx, cy, k * 300), (w + 10, d + 10, 14))
            bx, by = cx + fx * (half_front + 60), cy + fy * (half_front + 60)
            inst("Cream", (bx, by, k * 300 + 5), (face_len * 0.8 if yaw_face == 0 else 120, 120 if yaw_face == 0 else face_len * 0.8, 15))
            for side in (-1, 1):
                for q in (0.25, 0.5):
                    x, y = along(side * face_len * q)
                    inst("Window", (x, y, k * 300 + 160), (90 if yaw_face == 0 else 6, 6 if yaw_face == 0 else 90, 90))
        if not lm.get("interior"):
            x, y = along(0)
            inst("Shutter", (x, y, 120), (260 if yaw_face == 0 else 6, 6 if yaw_face == 0 else 260, 240))
        inst("Weathered", (cx, cy, h + 40), (w + 20, d + 20, 80))                       # parapet slab
        inst("TankBlack", (cx + w * 0.25, cy - d * 0.2, h + 150), (140, 140, 150), shape=CYL)
        inst(random.choice(v3.TARPS), (cx - w * 0.2, cy + d * 0.1, h + 90), (w * 0.4, d * 0.4, 6), roll=4)
    elif t == "shop":
        inst("Yellow", (cx, cy, 160), (w, d, 320))
        x, y = along(0)
        inst("Shutter", (x, y, 130), (w * 0.8 if yaw_face == 0 else 6, 6 if yaw_face == 0 else w * 0.8, 240))
        ax, ay = cx + fx * (half_front + 80), cy + fy * (half_front + 80)
        inst("TarpBlue", (ax, ay, 255), (face_len + 60 if yaw_face == 0 else 170, 170 if yaw_face == 0 else face_len + 60, 6),
             roll=-10 if fy < 0 else 10)
        cxp, cyp = cx + fx * (half_front + 60), cy + fy * (half_front + 60)
        inst("Wood", (cxp, cyp, 45), (face_len * 0.6, 60, 90) if yaw_face == 0 else (60, face_len * 0.6, 90))   # counter = cover
        inst("Weathered", (cx, cy, 330), (w + 30, d + 30, 20))
    elif t == "teastall":
        inst("Wood", (cx, cy, 50), (400, 120, 100))                                     # counter (cover)
        inst("TarpOrange", (cx, cy - fy * 40, 270), (520, 360, 6), roll=8)
        for px in (-240, 240):
            for py in (-160, 160):
                inst("Rail", (cx + px, cy + py, 135), (10, 10, 270), shape=CYL)
        inst("Wood", (cx, cy + fy * 230, 25), (300, 40, 50))                            # bench toward the road
        inst("DrumBlue", (cx + 230, cy - fy * 100, 47), (60, 60, 95), shape=CYL)
    elif t == "booth":
        inst("Red", (cx, cy, 120), (w, d, 240))
        inst("AutoYellow", (cx, cy, 250), (w + 20, d + 20, 20))
    elif t == "chowki":
        if lm.get("interior"):
            f, wl, dl = lm_local(lm)
            hollow_room(f, wl, dl, 0, 300, "Sky")
            box_local(f, "White", 0, dl / 2 + 4, 240, wl, 6, 40)               # white band on the front face only
            box_local(f, "Wood", wl / 4, -dl / 4, 40, 160, 80, 80)             # desk
        else:
            inst("Sky", (cx, cy, 150), (w, d, 300))
            inst("White", (cx, cy, 240), (w + 6, d + 6, 40))
            x, y = along(0)
            inst("Shutter", (x, y, 110), (120, 6, 220))
        inst("Weathered", (cx, cy, 310), (w + 30, d + 30, 20))
    elif t == "van":
        yaw = lm.get("yaw", 0.0)
        inst("White", (cx, cy, 110), (w, d, 190), yaw)
        inst("Window", (cx + 180, cy, 160), (60, d + 4, 60), yaw)
        for px in (-160, 160):
            for py in (-110, 110):
                inst("TankBlack", (cx + px, cy + py, 35), (70, 25, 70), shape=CYL, roll=90)
    v3.count("landmark_" + t)
    if lm.get("sign"):
        sx, sy = cx + fx * (half_front + 10), cy + fy * (half_front + 10)
        _signs.append((lm["sign"], (sx, sy, 360 if t != "chawl" else 290), math.degrees(math.atan2(fy, fx))))   # TextRender reads from its +X side: face the street


# ---------------------------------------------------------------- road cover rhythm + light dressing
COVER_POS = []    # (x, y, yaw_deg, side) - side -1 / +1 of the road


def cover_prop(kind, x, y, yaw):
    r = math.radians(yaw)
    t = (math.cos(r), math.sin(r))
    if kind == "auto":
        inst("AutoGreen", (x, y, 60), (260, 140, 100), yaw)
        inst("AutoYellow", (x, y, 145), (200, 140, 70), yaw)
    elif kind == "barricade":
        for k in (-1, 0, 1):
            inst("Red" if k else "White", (x + t[0] * k * 120, y + t[1] * k * 120, 50), (115, 40, 100), yaw)
    elif kind == "crates":
        inst("Wood", (x, y, 45), (100, 100, 90), yaw)
        inst("Wood", (x + t[0] * 105, y + t[1] * 105, 50), (100, 100, 100), yaw)
    elif kind == "drums":
        for da in (0, 65, 130):
            inst("DrumBlue", (x + t[0] * da, y + t[1] * da, 47), (60, 60, 95), shape=CYL)
    elif kind == "sandbags":
        inst("Cream", (x, y, 50), (220, 70, 100), yaw)
    else:                                                       # handcart
        inst("Wood", (x, y, 70), (220, 110, 40), yaw)
        inst("TarpGreen", (x, y, 100), (200, 100, 30), yaw)
    v3.count("cover_" + kind)


def road_cover():
    c = L["cover"]
    st = street(c["street"])
    explicit = [m(e["pos"]) for e in c["explicit"]]
    for e in c["explicit"]:
        x, y = m(e["pos"])
        cover_prop(e["kind"], x, y, e.get("yaw", 0.0))
        COVER_POS.append((x, y, e.get("yaw", 0.0), 1 if y > -800 else -1))
    s, side, step = 0.0, 1, c["spacing"] * 100
    while s < st["cum"][-1]:
        p, ang = v3.pos_at(st, s)
        s += step / 2
        if not (c["from"] * 100 <= p[0] <= c["to"] * 100):
            continue
        side = -side
        n = (-math.sin(ang) * side, math.cos(ang) * side)
        off = st["hw"] - c["edge_inset"] * 100
        x, y = p[0] + n[0] * off, p[1] + n[1] * off
        if any(math.dist((x, y), e) < 400 for e in explicit):
            continue
        if any(sid != st["id"] and math.dist((x, y), (sx, sy)) < hw + 200 for sx, sy, hw, sid, _ in v3.near(x, y, 1)):
            continue                                             # keep gali mouths open
        cover_prop(random.choice(("crates", "drums", "sandbags", "handcart")), x, y, math.degrees(ang))
        COVER_POS.append((x, y, math.degrees(ang), side))
        s += step / 2


def light_dressing():
    lamp = 0
    for st in v3.STREETS:
        Ls, hw = st["cum"][-1], st["hw"]
        s = U(300, 900)
        while s < Ls - 300 and st["w"] >= 300:
            p, ang = v3.pos_at(st, s)
            inst("Wire", (p[0], p[1], U(450, 620)), (st["w"] + 160, 3, 3), math.degrees(ang) + 90 + U(-4, 4))
            v3.count("wires")
            s += U(900, 1600)
        if st["w"] >= 700:
            s = 600
            while s < Ls - 300:
                lamp += 1
                side = -1 if lamp % 2 else 1
                p, ang = v3.pos_at(st, s)
                n = (-math.sin(ang) * side, math.cos(ang) * side)
                inst("Rail", (p[0] + n[0] * (hw + 30), p[1] + n[1] * (hw + 30), 325), (18, 18, 650), shape=CYL)
                inst("White", (p[0] + n[0] * (hw - 40), p[1] + n[1] * (hw - 40), 640), (150, 40, 15), math.degrees(ang) + 90)
                v3.count("lamps")
                s += 1800


def skyline():
    v3._kind.append("sky")
    for x, y, h in ((-2000, 6500, 4500), (2500, 7000, 6000), (8000, 1500, 5000), (-8000, -3000, 3800)):
        w, d = U(1800, 2800), U(1800, 2500)
        inst(random.choice(v3.SKY_COL), (x, y, h / 2), (w, d, h))
        inst("Window", (x, y, h * 0.6), (w + 20, d + 20, 300))
        v3.count("towers")
    v3._kind.pop()


# ---------------------------------------------------------------- markers
def all_markers():
    out = [dict(mk) for mk in L["markers"]]
    for z in L["zones"]:
        out.append({"type": "Zone.Trigger", "label": "Z{}".format(z["id"]), "pos": z["trigger"], "zone": z["id"], "facing": 0})
        out.append({"type": "Checkpoint", "label": "CP{}".format(z["id"]), "pos": z["checkpoint"], "zone": z["id"], "facing": 0})
        out.append({"type": "Ally.Follow", "label": "F{}".format(z["id"]), "pos": [z["checkpoint"][0] - 2, z["checkpoint"][1] - 2], "zone": z["id"]})
    for x, y, yaw, side in COVER_POS:                         # cover points: gang hides on the west face, police on the east
        z = next((z for z in L["zones"] if z["x"][0] * 100 <= x < z["x"][1] * 100), None)
        if not z:
            continue
        mid = (z["x"][0] + z["x"][1]) * 50
        gang = x < mid
        out.append({"type": "Cover.Gang" if gang else "Cover.Police", "pos": [(x + (-130 if gang else 130)) / 100, y / 100],
                    "zone": z["id"], "facing": 0 if gang else 180})
    return out


MARK_COL = {"PlayerStart": "Mint", "Witness": "Cloth3", "PhoneBooth": "Red", "Van": "White", "Zone.Trigger": "AutoYellow",
            "Checkpoint": "Grass", "Cover.Gang": "Cloth2", "Cover.Police": "DrumBlue", "Spawn.Police": "DrumBlue",
            "Patrol": "Sky", "Cop.Spawn": "DrumBlue"}


def place_markers():
    n = 0
    for mk in all_markers():
        x, y = m(mk["pos"])
        rot = unreal.Rotator(yaw=mk.get("facing", 0.0))
        z0 = mk.get("z", 0) * 100                                   # optional floor height (m), e.g. upstairs
        if mk["type"] == "PlayerStart":
            a = v3.actors_sub.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(x, y, z0 + 100), rot)
        else:
            a = v3.actors_sub.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(x, y, z0 + 50), rot)
        tags = ["HVBasti", "HVMarker", mk["type"]]
        for k in ("zone", "tier", "label"):
            if k in mk:
                tags.append("{}:{}".format(k, mk[k]))
        a.set_editor_property("tags", [unreal.Name(t) for t in tags])
        a.set_actor_label("{}_{}".format(mk["type"].replace(".", "_"), mk.get("label", n)))
        a.set_folder_path(unreal.Name("Basti/Markers/" + mk["type"].split(".")[0]))
        n += 1
    return n


def lights_nav_signs():
    sun = v3.actors_sub.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(pitch=-50, yaw=35))
    sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property("intensity", 6.0)
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    sun.light_component.set_editor_property("dynamic_shadow_cascades", 1)
    v3.tag(sun, "Sun", "Lighting")
    sky = v3.actors_sub.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 800), unreal.Rotator())
    sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    v3.tag(sky, "SkyLight", "Lighting")
    v3.tag(v3.actors_sub.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), unreal.Rotator()), "Atmosphere", "Lighting")
    nav = v3.actors_sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 400), unreal.Rotator())
    nav.set_actor_scale3d(unreal.Vector(HX / 100 + 1, HY / 100 + 1, 6.0))       # default brush 200 cm
    v3.tag(nav, "NavBounds", "Gameplay")
    for text, (x, y, z), yaw in _signs:
        a = v3.actors_sub.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(x, y, z), unreal.Rotator(yaw=yaw))
        a.text_render.set_editor_property("text", text)
        a.text_render.set_editor_property("world_size", 70.0)
        a.text_render.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
        v3.tag(a, "Sign", "Signs")


# ---------------------------------------------------------------- main
def generate():
    random.seed(L.get("seed", 11))
    for s in L["streets"]:
        v3.add_street(s["name"], s["w"], s["pts"], smooth=s.get("smooth", False))
    v3.stamp_streets()
    footprint_edges()
    reserve_landmarks()
    ground_and_walls()
    street_surfaces_only()
    for lm in L["landmarks"]:
        emit_landmark(lm)
    v3.frontage_pass()
    v3.fill_pass(v3.fill_sizes, "shacks_fill", 8)
    v3.fill_pass(v3.plug_sizes, "shacks_plug", 5)
    road_cover()
    light_dressing()
    skyline()
    skip_hand_regions()


def skip_hand_regions():
    """Spots broken out with basti_breakout.py are hand-edited: drop generated geometry centred inside them.
    Must run AFTER generation so the random stream (and so every other shack) stays identical."""
    sys.path.insert(0, HERE)
    import importlib
    import basti_hand
    importlib.reload(basti_hand)
    regions = basti_hand.load()
    if not regions:
        return
    before = len(v3._raw)
    v3._raw[:] = [r for r in v3._raw
                  if not (basti_hand.breakable(r[0], r[2], r[7] == "sky") and basti_hand.hit(regions, r[1][0], r[1][1]))]
    _signs[:] = [s for s in _signs if not basti_hand.hit(regions, s[1][0], s[1][1])]
    v3.count("hand_skipped", before - len(v3._raw))


def preview(out):
    generate()
    v3._raw[:] = [r if not (r[0] in ("Gutter", "Footpath") and r[2][2] <= 4) else r[:2] + ((r[2][0], r[2][1], 5),) + r[3:]
                  for r in v3._raw]                             # v3's preview skips slabs <= 4 cm: show gallis
    for mk in all_markers():                                 # markers drawn as tall coloured pins (preview only)
        x, y = m(mk["pos"])
        sz = 160 if mk["type"].startswith("Cover") else 110
        if mk["type"] == "Zone.Trigger":
            inst("AutoYellow", (x, 0, 2000), (40, 2 * HY, 10))
            continue
        inst(MARK_COL.get(mk["type"], "Cloth1"), (x, y, 2000), (sz, sz, 10))
    v3.write_preview(out, px_cm=10)
    st = street(L["streets"][0]["name"])
    print("preview ->", out, "| instances", len(v3._raw), "| road m", int(st["cum"][-1] / 100),
          "|", {k: v for k, v in sorted(v3._stats.items())})


def main():
    if unreal is None:
        preview(sys.argv[sys.argv.index("--preview") + 1] if "--preview" in sys.argv else "basti_preview.png")
        return
    v3.open_or_create_map()
    generate()
    batches = v3.flush_instances()
    nm = place_markers()
    lights_nav_signs()
    v3.level_sub.save_current_level()
    msg = "HV Basti: {} instances in {} batches, {} markers, stats {} -> {}".format(len(v3._raw), batches, nm, v3._stats, v3.MAP_PATH)
    unreal.log(msg)
    print(msg)


main()
