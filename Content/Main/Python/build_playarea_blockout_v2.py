"""
Hafta Vasooli - "PlayArea" blockout v2: a 1 km x 1 km slice of Dharavi, Mumbai.

Builds /Game/Main/Maps/PlayArea.
  * STREETS follow the reference map (straightened to axis-aligned):
      Dharavi Main Rd (north, 12 m), 90 Feet Rd (east, 12 m), Dharavi Main Rd west arm (9 m), Sant Kakkaya Marg (9 m),
      a 9 m ring road through the middle, Tadwadi Ln and other 6 m gallis (L_Lane is 9 m), and 3 m back alleys.
      Holi Maidan is an open grass block north of the centre.
  * BUILDINGS: the space between the streets is rastered on a 3 m grid and packed with chawl plots. Every plot side that
    touches a street gets the L_Lane facade treatment (shop shutter + awning, balconies, grey railings, windows,
    clothes lines, roof parapet, water tank). Plots with no street frontage are plain masses behind.
  * STREET DRESSING: overhead cables, lamp posts, low cover props (crates, drums, handcarts, autos) - the same set as L_Lane.
  * PLAYER HOUSE: 9 m x 9 m, 2 floors (ground + first floor), stairs, balcony over a gali. PlayerStart is in the
    FIRST-FLOOR room. ~55 separate actors so you can hand-edit it.

Mobile: everything except the house is stored in AHVInstancedBlockout actors (C++, Source/.../Extra): one Hierarchical
Instanced Static Mesh per mesh+material (~35 batches), no shadows, end-cull distance. Python can't save instances on a
component, so the actor keeps the transform list as a saved array and rebuilds the instances on construction.
Re-runnable: it deletes and respawns only actors tagged "HVBlockout" in PlayArea.

Run (editor closed, after the C++ build):
  UnrealEditor-Cmd.exe GTAIndia.uproject -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
or in the open editor (Output Log Cmd): py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/build_playarea_blockout.py"

Axes: +X east, +Y north. Map centre (0,0). Units cm. Ground top is z = 0.
"""
import random

import unreal

MAP_PATH = "/Game/Main/Maps/PlayArea"
MAT_DIR = "/Game/Main/Materials"
TAG = "HVBlockout"
HALF = 50000                  # map half-size: 1000 m total
STOREY = 330
CELL = 300                    # raster cell: 3 m
N = 336                       # cells per side (1008 m)
ORIGIN = -50400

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
PASTELS = ["Pink", "Mint", "Yellow", "Sky", "Peach", "Lilac", "Cream", "Weathered"]
TARPS = ["TarpBlue", "TarpGreen", "TarpRed", "TarpOrange"]


# ---------------------------------------------------------------- street network (metres)
def H(y, x0, x1, w):   # E-W street centred on y
    return (x0 * 100, (y - w / 2) * 100, x1 * 100, (y + w / 2) * 100, w)


def V(x, y0, y1, w):   # N-S street centred on x
    return ((x - w / 2) * 100, y0 * 100, (x + w / 2) * 100, y1 * 100, w)


ROADS = [
    # main roads
    H(432, -500, 500, 12),      # Dharavi Main Rd
    V(396, -500, 500, 12),      # 90 Feet Rd
    V(-300, -500, 432, 9),      # Dharavi Main Rd, west arm
    V(-132, -500, 432, 9),      # Sant Kakkaya Marg
    H(100, -300, 396, 9),       # middle ring road
    # gallis (6 m)
    H(300, -300, 396, 6), H(210, -132, 396, 6), H(-60, -300, 396, 6),    # -60 = Tadwadi Ln (player house on its south side)
    H(-250, -300, 396, 6), H(-400, -300, 396, 6),
    V(-216, -500, 300, 6), V(-21, -500, 432, 6), V(66, -500, 300, 6), V(165, -500, 432, 6), V(264, -250, 432, 6),
    # back alleys (3 m)
    H(360, -132, 396, 3), H(150, -132, 396, 3), H(20, -300, 396, 3), H(-150, -300, 396, 3), H(-325, -300, 396, 3),
    V(-170, -400, -60, 3), V(115, -400, -60, 3), V(220, -500, -250, 3), V(30, 100, 300, 3),
]
MAIDAN = (-12700, 21300, -2500, 29700)   # open grass block (cm): x0, y0, x1, y1

# Player house (south side of Tadwadi Ln, door faces north onto the gali). 9 m x 9 m, grid-aligned.
HX0, HX1, HY0, HY1 = -8100, -7200, -7200, -6300

actors_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary

_mats, _meshes, _count = {}, {}, 0
_inst = {}   # (mesh path, colour) -> [unreal.Transform]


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
    global _count
    _count += 1
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    actor.set_actor_label("{}_{:03d}".format(label, _count))
    actor.set_folder_path(unreal.Name("Blockout/" + folder))
    return actor


# ---------------------------------------------------------------- instanced pieces
def inst(colour, centre, size, yaw=0.0, shape=CUBE):
    """Queue one box (or cylinder). size = (X, Y, Z) cm, centre in cm (engine basic shapes are 100 cm, centred)."""
    t = unreal.Transform(location=unreal.Vector(*centre), rotation=unreal.Rotator(roll=0, pitch=0, yaw=yaw),
                         scale=unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    _inst.setdefault((shape, colour), []).append(t)


def flush_instances():
    """One AHVInstancedBlockout actor per (mesh, material). BP equivalent: Actor BP with a HISM + array variable."""
    for (shape, colour), transforms in _inst.items():
        actor = actors_sub.spawn_actor_from_class(unreal.HVInstancedBlockout, unreal.Vector(0, 0, 0), unreal.Rotator())
        actor.set_editor_property("mesh", mesh(shape))
        actor.set_editor_property("material", mat(colour))
        actor.set_editor_property("instances", transforms)
        actor.rebuild()
        tag(actor, "Batch_{}_{}".format("Cyl" if shape == CYL else "Box", colour), "Instanced")
        unreal.log("HV PlayArea: {} {} x{}".format(shape.split("/")[-1], colour, len(transforms)))


# ---------------------------------------------------------------- raster: 0 building, 1 road, 2 open
def build_grid():
    grid = [bytearray(N) for _ in range(N)]
    for j in range(N):
        cy = ORIGIN + j * CELL + CELL / 2
        for i in range(N):
            cx = ORIGIN + i * CELL + CELL / 2
            if abs(cx) > HALF - 100 or abs(cy) > HALF - 100:
                grid[j][i] = 2
    for (x0, y0, x1, y1, w) in ROADS:
        i0, i1 = int((x0 - ORIGIN) // CELL), int((x1 - ORIGIN - 1) // CELL)
        j0, j1 = int((y0 - ORIGIN) // CELL), int((y1 - ORIGIN - 1) // CELL)
        for j in range(max(0, j0), min(N - 1, j1) + 1):
            for i in range(max(0, i0), min(N - 1, i1) + 1):
                if grid[j][i] != 2:
                    grid[j][i] = 1
    for rect in (MAIDAN, (HX0, HY0, HX1, HY1)):
        x0, y0, x1, y1 = rect
        for j in range(N):
            cy = ORIGIN + j * CELL + CELL / 2
            if not (y0 <= cy <= y1):
                continue
            for i in range(N):
                cx = ORIGIN + i * CELL + CELL / 2
                if x0 <= cx <= x1 and grid[j][i] == 0:
                    grid[j][i] = 2
    return grid


def cls(grid, i, j):
    return grid[j][i] if 0 <= i < N and 0 <= j < N else 2


def build_city():
    random.seed(21)
    grid = build_grid()
    # Ground, perimeter walls, maidan.
    inst("Weathered", (0, 0, -50), (HALF * 2, HALF * 2, 100))
    for s in (-1, 1):
        inst("Weathered", (s * (HALF - 50), 0, 300), (100, HALF * 2, 600))
        inst("Weathered", (0, s * (HALF - 50), 300), (HALF * 2, 100, 600))
    mx0, my0, mx1, my1 = MAIDAN
    inst("Grass", ((mx0 + mx1) / 2, (my0 + my1) / 2, 3), (mx1 - mx0, my1 - my0, 6))
    # Road surfaces: alleys lowest, mains highest so overlaps at junctions never z-fight.
    for (x0, y0, x1, y1, w) in ROADS:
        top = 3 if w <= 3 else (4 if w <= 6 else 5)
        colour = "Footpath" if w <= 3 else ("Gutter" if w <= 6 else "Asphalt")
        inst(colour, ((x0 + x1) / 2, (y0 + y1) / 2, top / 2.0), (x1 - x0, y1 - y0, top))
    # Plots: greedy rectangles over the building cells.
    used = [bytearray(N) for _ in range(N)]
    plots = 0
    for j in range(N):
        for i in range(N):
            if grid[j][i] != 0 or used[j][i]:
                continue
            w, maxw = 1, random.randint(4, 7)
            while w < maxw and i + w < N and grid[j][i + w] == 0 and not used[j][i + w]:
                w += 1
            d, maxd = 1, random.randint(4, 7)
            while d < maxd and j + d < N and all(grid[j + d][i + k] == 0 and not used[j + d][i + k] for k in range(w)):
                d += 1
            for dj in range(d):
                for di in range(w):
                    used[j + dj][i + di] = 1
            make_plot(grid, i, j, w, d)
            plots += 1
    unreal.log("HV PlayArea: {} plots".format(plots))
    street_dressing()


def make_plot(grid, i, j, w, d):
    x0, y0 = ORIGIN + i * CELL, ORIGIN + j * CELL
    x1, y1 = x0 + w * CELL, y0 + d * CELL
    faces = []
    if sum(cls(grid, i + k, j - 1) == 1 for k in range(w)) * 2 >= w:
        faces.append("S")
    if sum(cls(grid, i + k, j + d) == 1 for k in range(w)) * 2 >= w:
        faces.append("N")
    if sum(cls(grid, i - 1, j + k) == 1 for k in range(d)) * 2 >= d:
        faces.append("W")
    if sum(cls(grid, i + w, j + k) == 1 for k in range(d)) * 2 >= d:
        faces.append("E")
    storeys = random.choice((2, 3, 3, 4)) if faces else random.choice((2, 3))
    colour = random.choice(PASTELS)
    h = storeys * STOREY
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    inst(colour, (cx, cy, h / 2), (x1 - x0, y1 - y0, h))
    for face in faces:
        facade(face, x0, y0, x1, y1, storeys, colour)
    if random.random() < 0.5:   # black water tank on the roof
        inst("TankBlack", (x0 + (x1 - x0) * random.uniform(0.25, 0.75), cy, h + 75), (140, 140, 150), shape=CYL)


def facade(face, x0, y0, x1, y1, storeys, colour):
    """L_Lane building(): shop shutter + awning, balconies, railings, windows, clothes, parapet - on one plot side."""
    if face in "SN":
        w, u0 = x1 - x0, x0
        plane, s = (y0, -1) if face == "S" else (y1, 1)
    else:
        w, u0 = y1 - y0, y0
        plane, s = (x1, 1) if face == "E" else (x0, -1)

    def fbox(clr, u, off, z, du, dn, hh):
        """u = position along the facade, off = distance out from the wall (+ = into the street)."""
        if face in "SN":
            inst(clr, (u, plane + s * off, z), (du, dn, hh))
        else:
            inst(clr, (plane + s * off, u, z), (dn, du, hh))

    uc = u0 + w / 2
    if random.random() < 0.7:   # ground-floor shop
        fbox("Shutter", uc, 3, 140, w * 0.75, 10, 260)
        fbox(random.choice(TARPS), uc, 75, STOREY - 30, w * 0.9, 150, 8)
    for f in range(1, storeys):
        z = f * STOREY
        fbox("Cream", uc, 55, z + 6, w * 0.85, 110, 12)          # balcony slab
        fbox("Rail", uc, 108, z + 55, w * 0.85, 4, 90)           # railing panel
        n_win = max(1, int(w / 350))
        for k in range(n_win):
            fbox("Window", u0 + (k + 0.5) * w / n_win, 2, z + 170, 110, 6, 140)
        if random.random() < 0.6:                                 # clothes line + clothes
            fbox("Wire", uc, 100, z + 230, w * 0.8, 2, 2)
            for k in range(3):
                fbox(random.choice(("Cloth1", "Cloth2", "Cloth3")), u0 + w * (0.25 + 0.25 * k), 100, z + 195, 60, 3, 70)
    fbox(colour, uc, -10, storeys * STOREY + 45, w, 20, 90)       # parapet


def street_dressing():
    random.seed(11)
    lamp = 0
    for (x0, y0, x1, y1, w) in ROADS:
        horizontal = (x1 - x0) > (y1 - y0)
        length = (x1 - x0) if horizontal else (y1 - y0)
        width = (y1 - y0) if horizontal else (x1 - x0)
        c0 = (x0 if horizontal else y0)
        mid = ((y0 + y1) / 2) if horizontal else ((x0 + x1) / 2)

        def at(a, lateral, z, size, clr, shape=CUBE):
            """a = distance along the road, lateral = offset from the road centre line."""
            pos = (c0 + a, mid + lateral, z) if horizontal else (mid + lateral, c0 + a, z)
            inst(clr, pos, size if horizontal else (size[1], size[0], size[2]), shape=shape)

        if w >= 6:
            a = random.uniform(300, 900)
            while a < length - 300:                                # overhead cables across the street
                for _ in range(random.randint(2, 3)):
                    z = 620 + random.uniform(-40, 80)
                    inst("Wire", ((c0 + a + random.uniform(-150, 150)) if horizontal else mid,
                                  mid if horizontal else (c0 + a + random.uniform(-150, 150)), z),
                         (3, width, 3) if horizontal else (width, 3, 3))
                a += random.uniform(2800, 4200)
            a = random.uniform(500, 1500)
            while a < length - 500:                                # lamp posts, alternating sides
                lamp += 1
                side = -1 if lamp % 2 else 1
                at(a, side * (width / 2 - 40), 325, (18, 18, 650), "Rail", CYL)
                at(a, side * (width / 2 - 100), 640, (40, 150, 15), "White")
                a += random.uniform(3500, 5000)
            a = random.uniform(800, 1800)
            while a < length - 800:                                # low cover props hugging the walls
                lateral = random.choice((-1, 1)) * (width / 2 - 130)
                kind = random.choice(("crates", "drums", "handcart", "auto", "crates"))
                if kind == "crates":
                    at(a, lateral, 45, (100, 100, 90), "Wood")
                    at(a + 105, lateral, 45, (100, 100, 90), "Wood")
                elif kind == "drums":
                    for dx, dy in ((0, 0), (70, 0), (35, 60)):
                        at(a + dx, lateral + dy, 47, (60, 60, 95), "DrumBlue", CYL)
                elif kind == "handcart":
                    at(a, lateral, 70, (220, 110, 40), "Wood")
                    at(a, lateral, 100, (200, 100, 30), "TarpGreen")
                else:
                    at(a, lateral, 60, (260, 140, 100), "AutoGreen")
                    at(a, lateral, 145, (200, 140, 70), "AutoYellow")
                a += random.uniform(2200, 3200)


# ---------------------------------------------------------------- player house (separate actors, hand-editable)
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
    # Nav bounds over the whole map: default brush is 200 cm -> 500 x 500 x 6 = 1000 m x 1000 m x 12 m.
    nav = actors_sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 400), unreal.Rotator())
    nav.set_actor_scale3d(unreal.Vector(500.0, 500.0, 6.0))
    tag(nav, "NavBounds", "Gameplay")
    for words, loc, yaw in (("DHARAVI MAIN RD", (0, 42600, 400), -90), ("90 FEET RD", (39000, 0, 400), 180),
                            ("SANT KAKKAYA MARG", (-13800, 0, 400), 0), ("HOLI MAIDAN", (-7600, 25500, 300), -90),
                            ("TADWADI LN", (-3000, -6300, 400), -90)):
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


def main():
    open_or_create_map()
    build_city()
    flush_instances()
    build_house()
    lighting_and_nav()
    level_sub.save_current_level()
    total = sum(len(v) for v in _inst.values())
    msg = "HV PlayArea: {} instances in {} batches, {} tagged actors -> {}".format(total, len(_inst), _count, MAP_PATH)
    unreal.log(msg)
    print(msg)


main()
