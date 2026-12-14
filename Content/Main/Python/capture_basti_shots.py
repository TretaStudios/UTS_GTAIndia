"""
L_Basti check + screenshots (run in the full editor, not a commandlet):
  UnrealEditor.exe GTAIndia.uproject /Game/Main/Maps/L_Basti -ExecutePythonScript="<this file>"
  or Output Log Cmd:  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/capture_basti_shots.py"
1. Rebuilds navigation, waits, then tests nav paths PlayerStart -> every gali / landmark marker (logs "HV BastiNav").
2. Saves the level (nav data), then takes 3 shots (top-down + 2 street) into Saved/Screenshots with temporary cameras.
Writes results to Saved/BastiCheck.txt.
"""
import os
import unreal

MAP = "/Game/Main/Maps/L_Basti"
OUT = os.path.join(unreal.Paths.project_saved_dir(), "BastiCheck.txt")
SHOTS = [  # name, location, rotation (pitch, yaw), fov
    ("Basti_TopDown", (0, 0, 9000), (-90, 0), 70),
    ("Basti_RoadFromAdda", (-4400, -950, 260), (-6, 3), 80),
    ("Basti_GaliG1", (-3000, -500, 230), (-4, 90), 85),
    ("Basti_PlayerStartView", (-4000, -1800, 490), (-8, 90), 85),
    ("Basti_AddaInside", (-4450, 450, 170), (-5, -60), 90),
]
GALI_PROBES = {  # metres: points inside each street that must be reachable
    "G1 north leg": (-30, 8), "G1 top": (-15, 17.5), "G2": (24, 20), "G2 down": (29, 2), "G3 south": (4, -29),
    "A1 squeeze": (13, 2), "A1 east": (22, 9), "Van": (41, -7), "TeaStall": (-20, -12.8), "Chowki": (38, -10.5),
    "House ground": (-38, -18), "Adda inside": (-42, 1), "Chowki inside": (37, -14.8),
}   # paths start at the PlayerStart (upstairs in the player house), so every probe also proves the stair works

import sys
SAVE = "nosave" not in sys.argv     # 'nosave': don't save (avoids revision-control check-out dialogs)
ONLY = [a for a in sys.argv[1:] if a.startswith("Basti_")]   # optional: only these shots
if ONLY:
    SHOTS = [s for s in SHOTS if s[0] in ONLY]
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if not ues.get_editor_world().get_path_name().startswith(MAP):
    les.load_level(MAP)
world = ues.get_editor_world()
lines = []
state = {"t": 0, "stage": "nav", "shot": 0, "cams": []}


def log(s):
    unreal.log("HV BastiNav: " + s)
    lines.append(s)


def nav_test():
    start = next(a for a in eas.get_all_level_actors() if isinstance(a, unreal.PlayerStart))
    p0 = start.get_actor_location()
    ok = 0
    for name, (x, y) in GALI_PROBES.items():
        path = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, p0, unreal.Vector(x * 100, y * 100, 50))
        good = bool(path) and path.is_valid() and not path.is_partial()
        length = path.get_path_length() / 100 if path else 0
        ok += good
        log("{:14s} {} {:.0f} m".format(name, "OK  " if good else "FAIL", length))
    markers = [a for a in eas.get_all_level_actors() if unreal.Name("HVMarker") in a.tags]
    log("markers: {}  nav probes OK {}/{}".format(len(markers), ok, len(GALI_PROBES)))


def tick(dt):
    state["t"] += 1
    t = state["t"]
    if state["stage"] == "nav":
        if t == 5:
            unreal.SystemLibrary.execute_console_command(world, "RebuildNavigation")
        if t == 900:                       # give async nav tiles time to finish
            nav_test()
            if SAVE:
                les.save_current_level()
            state["stage"] = "shots"
            state["t"] = 0
        return
    if state["stage"] == "shots":
        i = state["shot"]
        if t == 1:
            if i >= len(SHOTS):
                state["stage"] = "done"
                return
            name, loc, (pitch, yaw), fov = SHOTS[i]
            cam = eas.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(*loc), unreal.Rotator(pitch=pitch, yaw=yaw))
            cam.camera_component.set_editor_property("field_of_view", fov)
            state["cams"].append(cam)
            unreal.AutomationLibrary.take_high_res_screenshot(1600, 900, name + ".png", camera=cam)
        if t == 120:
            state["shot"] += 1
            state["t"] = 0
        return
    if state["stage"] == "done":
        for c in state["cams"]:
            eas.destroy_actor(c)
        if SAVE:
            les.save_current_level()
        with open(OUT, "w") as f:
            f.write("\n".join(lines))
        log("done -> " + OUT)
        unreal.unregister_slate_post_tick_callback(handle)
        state["stage"] = "off"


handle = unreal.register_slate_post_tick_callback(tick)
