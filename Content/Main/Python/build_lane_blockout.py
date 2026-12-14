"""
Hafta Vasooli - lane blockout generator (HAFTA_POC_PLAN_v4.md section 9).

Builds /Game/Main/Maps/L_Lane: an ~80 m Mumbai chawl lane out of engine basic shapes and flat-colour
material instances, so gameplay can be tested with an Indian feel before any real art.

Re-runnable: it only deletes and respawns actors tagged "HVBlockout"; anything you add or move by hand that
is NOT tagged stays. (Moved blockout actors are rebuilt at their scripted spot, so remove the tag first
from any blockout actor you hand-tweak and want to keep.)

Run (editor open):   Tools > Execute Python Script... > this file      (or: py "<path>/build_lane_blockout.py")
Run (editor closed): UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<path>/build_lane_blockout.py" -unattended -nosplash

Axes: +X runs down the lane (Bhai's adda at X~0, van at X~78 m). LEFT side = -Y, RIGHT side = +Y. Units: cm.
"""
import random
import sys

import unreal

MAP_PATH = "/Game/Main/Maps/L_Lane"
MAT_DIR = "/Game/Main/Materials"
TAG = "HVBlockout"

CUBE = "/Engine/BasicShapes/Cube.Cube"
CYL = "/Engine/BasicShapes/Cylinder.Cylinder"
SPHERE = "/Engine/BasicShapes/Sphere.Sphere"
BASE_MAT = "/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"

ROAD_HALF = 450      # tarmac half-width (9 m road)
WALK_HALF = 600      # footpath outer edge; buildings start here
STOREY = 330

# Flat colours (linear-ish approximations of sRGB paint) -> MI_Block_<name>
COLOURS = {
    "Asphalt": (0.05, 0.05, 0.055), "Footpath": (0.35, 0.33, 0.30), "Gutter": (0.12, 0.12, 0.11),
    "Pink": (0.85, 0.45, 0.50), "Mint": (0.45, 0.78, 0.62), "Yellow": (0.92, 0.78, 0.35), "Sky": (0.45, 0.65, 0.88),
    "Peach": (0.95, 0.62, 0.45), "Lilac": (0.62, 0.52, 0.80), "Cream": (0.88, 0.84, 0.72), "Weathered": (0.55, 0.52, 0.46),
    "Shutter": (0.30, 0.31, 0.33), "Window": (0.06, 0.07, 0.09), "Rail": (0.15, 0.15, 0.17),
    "TarpBlue": (0.08, 0.30, 0.75), "TarpGreen": (0.15, 0.50, 0.20), "TarpRed": (0.70, 0.12, 0.10), "TarpOrange": (0.90, 0.40, 0.05),
    "Wood": (0.45, 0.28, 0.14), "TankBlack": (0.03, 0.03, 0.03), "Khaki": (0.55, 0.48, 0.30), "DrumBlue": (0.10, 0.25, 0.70),
    "AutoGreen": (0.10, 0.45, 0.15), "AutoYellow": (0.95, 0.80, 0.10), "PcoYellow": (0.98, 0.85, 0.10),
    "PoliceBlue": (0.08, 0.15, 0.45), "White": (0.90, 0.90, 0.90), "Red": (0.75, 0.08, 0.06), "Wire": (0.02, 0.02, 0.02),
    "Cloth1": (0.85, 0.20, 0.45), "Cloth2": (0.95, 0.75, 0.10), "Cloth3": (0.20, 0.55, 0.85), "Steel": (0.55, 0.57, 0.60),
    "Marker": (1.0, 0.2, 0.9),
}
PASTELS = ["Pink", "Mint", "Yellow", "Sky", "Peach", "Lilac", "Cream", "Weathered"]
TARPS = ["TarpBlue", "TarpGreen", "TarpRed", "TarpOrange"]
SHOP_NAMES = ["Om Sai Hardware", "Laxmi Medical", "Bombay Tailors", "Ganesh Vada Pav", "Pooja Pan Bhandar",
              "Shree Mobile Repair", "Jai Ambe Sweets", "New India Kirana", "Royal Hair Salon", "Balaji Xerox",
              "Mumbai Chinese Corner", "Sai Krupa Electricals"]

actors_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary

_mats = {}
_meshes = {}
_count = 0


# ---------------------------------------------------------------- helpers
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


def box(label, folder, colour, center, size, yaw=0.0, pitch=0.0, roll=0.0, shape=CUBE, collide=True):
    """size = (X, Y, Z) in cm; basic shapes are 100 cm with centered pivots."""
    actor = actors_sub.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*center),
                                              unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw))
    comp = actor.static_mesh_component
    comp.set_static_mesh(mesh(shape))
    comp.set_material(0, mat(colour))
    actor.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    if not collide:
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        comp.set_editor_property("can_character_step_up_on", unreal.CanBeCharacterBase.ECB_NO)
    comp.set_editor_property("cast_shadow", collide and size[2] > 60)
    return tag(actor, label, folder)


def cyl(label, folder, colour, base, diameter, height, collide=True, pitch=0.0, yaw=0.0):
    x, y, z = base
    return box(label, folder, colour, (x, y, z + height / 2.0), (diameter, diameter, height), yaw=yaw, pitch=pitch,
               shape=CYL, collide=collide)


def text(label, folder, words, location, yaw, size=45.0, colour=(255, 255, 255)):
    actor = actors_sub.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(*location), unreal.Rotator(yaw=yaw))
    comp = actor.text_render
    comp.set_editor_property("text", words)
    comp.set_editor_property("world_size", size)
    comp.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
    comp.set_editor_property("text_render_color", unreal.Color(r=colour[0], g=colour[1], b=colour[2], a=255))
    return tag(actor, label, folder)


def marker(label, folder, location, yaw=0.0):
    """Placeholder for gameplay actors (zone triggers, cover points, patrol points) - replaced by real classes in M5-M8."""
    actor = actors_sub.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(*location), unreal.Rotator(yaw=yaw))
    tag(actor, label, folder)
    actor.set_actor_label(label)
    return actor


def side_sign(side):
    return -1.0 if side == "L" else 1.0


# ---------------------------------------------------------------- pieces
def street():
    box("Road", "Street", "Asphalt", (4000, 0, -5), (8800, ROAD_HALF * 2, 10))
    for side in "LR":
        s = side_sign(side)
        box("Footpath", "Street", "Footpath", (4000, s * (ROAD_HALF + 75), 5), (8800, 150, 30))
        box("Gutter", "Street", "Gutter", (4000, s * (ROAD_HALF + 5), -2), (8800, 12, 6), collide=False)
    # Dead end behind Bhai's adda, gate at the far end behind the van.
    box("EndWall", "Street", "Weathered", (-420, 0, 300), (40, WALK_HALF * 2 + 400, 600))
    for s in (-1, 1):
        box("GatePillar", "Street", "Cream", (8420, s * 520, 200), (60, 160, 400))
    box("GateBeam", "Street", "Rail", (8420, 0, 420), (40, 1200, 40))


def building(side, x0, x1, storeys, colour, shop=None, open_front=False, alley_side=False):
    """A chawl block from x0 to x1 on one side: ground-floor shop, balconies and railings above, roof tank."""
    s = side_sign(side)
    depth = 900
    width = x1 - x0
    cx = (x0 + x1) / 2.0
    face_y = s * WALK_HALF                 # facade plane
    cy = face_y + s * depth / 2.0
    h = storeys * STOREY
    if open_front:
        # Hollow ground floor (shop interior visible): back wall, side walls, ceiling slab, upper floors as a block.
        box("ShopBack", "Buildings", colour, (cx, face_y + s * (depth - 20), STOREY / 2), (width, 40, STOREY))
        for xx in (x0 + 20, x1 - 20):
            box("ShopSide", "Buildings", colour, (xx, cy, STOREY / 2), (40, depth, STOREY))
        box("Upper", "Buildings", colour, (cx, cy, STOREY + (h - STOREY) / 2), (width, depth, h - STOREY))
    else:
        box("Block", "Buildings", colour, (cx, cy, h / 2), (width, depth, h))
        if shop:
            box("Shutter", "Buildings", "Shutter", (cx, face_y - s * 3, 140), (width * 0.75, 10, 260), collide=False)
    if shop:
        tarp = random.choice(TARPS)
        box("Awning", "Buildings", tarp, (cx, face_y - s * 70, STOREY - 30), (width * 0.9, 150, 8), roll=-s * 12, collide=False)
        box("SignBoard", "Signs", "Window", (cx, face_y - s * 6, STOREY + 40), (width * 0.8, 6, 70), collide=False)
        text("Sign", "Signs", shop, (cx, face_y - s * 12, STOREY + 20), 90 if side == "L" else -90, size=36,
             colour=(255, 230, 120))
    # Floors above: balcony slabs, railings, windows, clothes.
    for f in range(1, storeys):
        z = f * STOREY
        box("Balcony", "Buildings", "Cream", (cx, face_y - s * 55, z + 5), (width * 0.85, 110, 12), collide=False)
        box("Railing", "Buildings", "Rail", (cx, face_y - s * 108, z + 55), (width * 0.85, 4, 90), collide=False)
        n_win = max(1, int(width / 350))
        for i in range(n_win):
            wx = x0 + (i + 0.5) * width / n_win
            box("Window", "Buildings", "Window", (wx, face_y - s * 2, z + 170), (110, 6, 140), collide=False)
        if random.random() < 0.6:   # clothesline with drying clothes
            box("Line", "Buildings", "Wire", (cx, face_y - s * 100, z + 230), (width * 0.8, 2, 2), collide=False)
            for i in range(3):
                box("Cloth", "Buildings", random.choice(["Cloth1", "Cloth2", "Cloth3"]),
                    (x0 + width * (0.25 + 0.25 * i), face_y - s * 100, z + 195), (60, 3, 70), collide=False)
    # Roof: parapet + black water tank (the classic Mumbai roofline).
    box("Parapet", "Buildings", colour, (cx, face_y + s * 10, h + 45), (width, 20, 90), collide=False)
    cyl("WaterTank", "Buildings", "TankBlack", (x0 + width * random.uniform(0.25, 0.75), cy, h), 140, 150, collide=False)


def side_buildings():
    random.seed(7)
    # (side, x0, x1, storeys, shop name or None, open_front)
    plan = [
        ("L", -400, 700, 3, "Bhai ka Adda", True),       # Bhai's adda (hangout): open room at the start
        ("L", 700, 1600, 4, SHOP_NAMES[0], False),
        ("L", 1600, 2500, 2, "Ganesh Chai", True),        # tea stall backdrop (stall itself is in the street)
        ("L", 2500, 3400, 3, SHOP_NAMES[1], False),
        ("L", 3400, 4200, 4, SHOP_NAMES[2], False),
        ("L", 4200, 5100, 3, "Sharma Kirana Store", True), # hero: the hafta shop
        ("L", 5100, 6200, 4, SHOP_NAMES[3], False),
        ("L", 6200, 7200, 3, SHOP_NAMES[4], False),
        ("L", 7200, 8400, 2, SHOP_NAMES[5], False),
        ("R", -400, 600, 4, SHOP_NAMES[6], False),
        ("R", 600, 1700, 3, SHOP_NAMES[7], False),
        ("R", 1700, 2600, 2, SHOP_NAMES[8], False),
        ("R", 2600, 3300, 4, SHOP_NAMES[9], False),
        ("R", 3300, 4300, 3, None, False),
        ("R", 4300, 5300, 4, SHOP_NAMES[10], False),
        ("R", 5300, 6300, 3, SHOP_NAMES[11], False),
        # 6300-6800: side alley to the police chowki (police post) "around the corner"
        ("R", 6800, 7700, 4, None, False),
        ("R", 7700, 8400, 2, None, False),
    ]
    for i, (side, x0, x1, st, shop, open_front) in enumerate(plan):
        building(side, x0, x1, st, PASTELS[i % len(PASTELS)], shop, open_front)
    # Alley walls + chowki.
    for xx in (6300, 6800):
        box("AlleyWall", "Buildings", "Weathered", (xx, 1500, 300), (30, 1800, 600))
    box("AlleyFloor", "Street", "Footpath", (6550, 1500, 0), (500, 1800, 10))
    chowki()


def chowki():
    box("Chowki", "Chowki", "PoliceBlue", (6550, 1900, 150), (420, 380, 300))
    box("ChowkiRoof", "Chowki", "White", (6550, 1900, 310), (460, 420, 20), collide=False)
    text("ChowkiSign", "Chowki", "POLICE CHOWKI", (6550, 1700, 260), -90, size=40, colour=(255, 255, 255))
    for i in range(3):   # striped barricades
        bx = 6400 + i * 150
        box("Barricade", "Chowki", "Red" if i % 2 else "White", (bx, 700, 55), (140, 30, 110))


def props():
    """Low cover every 6-10 m, alternating sides, 80-110 cm high, leaving flanking routes (plan section 9)."""
    # Tea stall (X 20 m, left): counter = low cover, kettle, benches.
    box("TeaCounter", "Props", "Wood", (2050, -330, 52), (240, 90, 105))
    cyl("Kettle", "Props", "Steel", (2000, -330, 105), 30, 35, collide=False)
    for dx in (-150, 150):
        box("Bench", "Props", "Wood", (2050 + dx, -150, 22), (140, 40, 45))
    text("ChaiSign", "Signs", "Cutting Chai Rs 10", (2050, -380, 160), 90, size=28, colour=(255, 255, 255))
    # STD/PCO phone booth (X 35 m, right) - the witness runs here.
    box("PhoneBooth", "Props", "PcoYellow", (3500, 380, 110), (110, 110, 220))
    text("PcoSign", "Signs", "STD ISD PCO", (3500, 320, 200), -90, size=26, colour=(200, 20, 20))
    # Kirana interior: counter (low cover) + shelves.
    box("KiranaCounter", "Props", "Wood", (4650, -780, 50), (500, 70, 100))
    for dx in (-300, 0, 300):
        box("Shelf", "Props", "Wood", (4650 + dx, -1450, 110), (250, 40, 220), collide=False)
    # Bhai's adda: carrom table + plastic chairs.
    box("Carrom", "Props", "Wood", (150, -900, 70), (90, 90, 10))
    for dx, dy in ((-90, 0), (90, 0), (0, -90), (0, 90)):
        box("Chair", "Props", "Red", (150 + dx, -900 + dy, 25), (45, 45, 50))

    cover = [
        # (kind, x, y)
        ("auto", 900, 250), ("crates", 1500, -250), ("drums", 2600, 280), ("handcart", 3100, -200),
        ("sandbags", 3800, 220), ("auto", 4200, -260), ("crates", 5000, 260), ("handcart", 5500, -230),
        ("sandbags", 6100, 150), ("drums", 6600, -250), ("auto", 7100, 260), ("crates", 7400, -150),
    ]
    for kind, x, y in cover:
        if kind == "crates":
            box("Crate", "Cover", "Wood", (x, y, 45), (100, 100, 90))
            box("Crate", "Cover", "Wood", (x + 105, y, 45), (100, 100, 90))
        elif kind == "drums":
            for dx in (0, 70, 35):
                cyl("Drum", "Cover", "DrumBlue", (x + dx, y + (0 if dx != 35 else 60), 0), 60, 95)
        elif kind == "handcart":
            box("Handcart", "Cover", "Wood", (x, y, 70), (220, 110, 40))
            box("CartLoad", "Cover", "TarpGreen", (x, y, 100), (200, 100, 30))
            for dx in (-60, 60):
                cyl("Wheel", "Cover", "Rail", (x + dx, y, 0), 60, 10, collide=False, pitch=90)
            box("Handle", "Cover", "Wood", (x - 150, y, 75), (90, 8, 8), collide=False)
        elif kind == "sandbags":
            for row, (n, z) in enumerate(((3, 25), (3, 75))):
                for i in range(n):
                    box("Sandbag", "Cover", "Khaki", (x + i * 85 - 85 + row * 20, y, z), (90, 50, 50))
        elif kind == "auto":   # auto-rickshaw: green body, yellow canopy - full-height cover
            yaw = random.choice([0, 180]) + random.uniform(-8, 8)
            box("AutoBody", "Cover", "AutoGreen", (x, y, 60), (260, 140, 100), yaw=yaw)
            box("AutoTop", "Cover", "AutoYellow", (x, y, 145), (200, 140, 70), yaw=yaw)
            box("AutoFront", "Cover", "AutoGreen", (x + 140, y, 85), (60, 60, 150), yaw=yaw)

    # Lamp posts every ~15 m alternating, cable bundles across the lane.
    for i, x in enumerate(range(400, 8200, 1500)):
        s = -1 if i % 2 == 0 else 1
        cyl("LampPole", "Street", "Rail", (x, s * 520, 0), 18, 650)
        box("LampHead", "Street", "White", (x, s * 450, 640), (40, 150, 15), collide=False)
    random.seed(11)
    for x in range(200, 8200, 600):
        for k in range(random.randint(2, 4)):
            z = 620 + random.uniform(-40, 80)
            yaw = 90 + random.uniform(-25, 25)
            box("Cable", "Wires", "Wire", (x + random.uniform(-150, 150), 0, z), (1300, 3, 3), yaw=yaw, collide=False)
    # Gateway cutouts: the getaway van at the far end.
    box("VanBody", "Van", "White", (7850, 0, 120), (480, 210, 200))
    box("VanCab", "Van", "White", (8130, 0, 95), (120, 200, 150))
    text("VanText", "Van", "GETAWAY", (7850, -110, 140), -90, size=50, colour=(30, 30, 30))


def lighting():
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


def gameplay_markers():
    start = actors_sub.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(300, 0, 110), unreal.Rotator())
    tag(start, "PlayerStart", "Gameplay")
    nav = actors_sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(4000, 600, 200), unreal.Rotator())
    nav.set_actor_scale3d(unreal.Vector(46.0, 22.0, 4.0))   # default brush is 200 cm -> ~92 x 44 x 8 m (lane + alley)
    tag(nav, "NavBounds", "Gameplay")
    # Zone triggers (Phase 2), checkpoints, Phase 1 spots and cop patrol points - TargetPoints for now.
    for i, x in enumerate((1500, 4500, 6200), start=1):
        marker("HV_ZoneTrigger_{}".format(i), "Gameplay/Zones", (x, 0, 100))
    for i, x in enumerate((300, 4500, 6200), start=1):
        marker("HV_Checkpoint_{}".format(i), "Gameplay/Zones", (x, 0, 100))
    marker("HV_Spot_Bhai", "Gameplay/Phase1", (200, -700, 100))
    marker("HV_Spot_Shopkeeper", "Gameplay/Phase1", (4650, -900, 100))
    marker("HV_Spot_TeaStall", "Gameplay/Phase1", (2050, -250, 100))
    marker("HV_Spot_PhoneBooth", "Gameplay/Phase1", (3500, 300, 100))
    marker("HV_Spot_Chowki", "Gameplay/Phase1", (6550, 1600, 100))
    marker("HV_Spot_Van", "Gameplay/Phase2", (7600, 0, 100))
    patrol = [(6550, 1300), (5200, -150), (3600, 150), (1800, -150), (3600, 150), (5200, -150)]
    for i, (x, y) in enumerate(patrol):
        marker("HV_Patrol_{}".format(i + 1), "Gameplay/Patrol", (x, y, 100))
    # Police-side cover points (Phase 2): behind cover, facing back down the lane (-X) towards the player.
    police_cover = [(1, 1620, -250), (1, 2700, 280), (1, 3220, -200), (2, 3920, 220), (2, 4320, -260), (2, 5120, 260),
                    (2, 5620, -230), (3, 6220, 150), (3, 6700, -250), (3, 7220, 260), (3, 7500, -150)]
    for i, (zone, x, y) in enumerate(police_cover):
        marker("HV_CoverPolice_Z{}_{}".format(zone, i), "Gameplay/Cover", (x + 120, y, 100), yaw=180)
    gang_cover = [(1, 780, 250), (1, 1380, -250), (2, 3680, 220), (2, 4080, -260), (3, 5980, 150), (3, 6480, -250)]
    for i, (zone, x, y) in enumerate(gang_cover):
        marker("HV_CoverGang_Z{}_{}".format(zone, i), "Gameplay/Cover", (x - 120, y, 100), yaw=0)


# ---------------------------------------------------------------- main
def open_or_create_map():
    if EAL.does_asset_exist(MAP_PATH):
        level_sub.load_level(MAP_PATH)
        # 2026-11-24: the user merged most of the blockout into SM_SM_MERGED_Lane by hand (Merge Actors).
        # Re-running would spawn ~430 pieces on top of it, so refuse unless explicitly forced.
        merged = [a for a in actors_sub.get_all_level_actors() if "MERGED" in a.get_actor_label().upper()]
        if merged and "--force" not in sys.argv[1:]:
            raise RuntimeError("ERROR: L_Lane contains a hand-merged lane ({}); not rebuilding. "
                               "Delete it first or pass --force.".format(merged[0].get_actor_label()))
        removed = 0
        for actor in actors_sub.get_all_level_actors():
            if unreal.Name(TAG) in actor.tags:
                actors_sub.destroy_actor(actor)
                removed += 1
        unreal.log("HV blockout: removed {} old blockout actors".format(removed))
    else:
        if not level_sub.new_level(MAP_PATH):
            raise RuntimeError("ERROR: could not create " + MAP_PATH)


def main():
    open_or_create_map()
    street()
    side_buildings()
    props()
    lighting()
    gameplay_markers()
    level_sub.save_current_level()
    unreal.log("HV blockout: spawned {} actors into {} (all tagged {})".format(_count, MAP_PATH, TAG))
    print("HV blockout: spawned {} actors into {}".format(_count, MAP_PATH))


main()
