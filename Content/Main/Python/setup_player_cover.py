"""
Cover v2 step B (Docs/Combat/Plan_Cover_v2.md):
  1. Fills the cover pose anims + the AI slide anim (step C) in /Game/Main/Data/DA_CoverTuning -> Anim (only EMPTY slots: your choices are kept).
  2. ADD-ONLY: adds CoverButton ("COVER", above SPRINT) to /Game/Main/Blueprint/UI/WBP_HVTouchControls. Skipped if it exists.
Result also written to <Project>/Saved/PlayerCover.txt.

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open:   close the WBP_HVTouchControls tab first, then Output Log > Python:
               py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/setup_player_cover.py"
"""
import os

import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary

DA_PATH = "/Game/Main/Data/DA_CoverTuning"
ANIM_DIR = "/Game/Main/Anims/AnimationSequence/Player/Cover/"
ANIMS = {
    "low_idle_left": "anim_CoverDown_Idle_Left",
    "low_idle_right": "anim_CoverDown_Idle_Right",
    "low_move_left": "anim_CoverDown_Loop_Left",
    "low_move_right": "anim_CoverDown_Loop_Right",
    "low_look_left": "anim_CoverDown_Look_Left",
    "low_look_right": "anim_CoverDown_Look_Right",
    # step C: AI slide into cover (full path: another folder)
    "slide_left": "/Game/Main/Anims/AnimationSequence/Player/Slide/anim_Slide_L",
}

WBP_PKG = "/Game/Main/Blueprint/UI/WBP_HVTouchControls"
WBP = WBP_PKG + ".WBP_HVTouchControls"
ROOT = "TouchRoot"
# name, label, anchor, x, y, w, h  (same corner as SPRINT, one row above it)
BUTTON = ("CoverButton", "COVER", (1, 1), -60, -350, 150, 90)

RESULT = os.path.join(unreal.Paths.project_saved_dir(), "PlayerCover.txt")
LINES = []


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVPLAYERCOVER " + line)
            print("HVPLAYERCOVER " + line)
            LINES.append(line)


def point(anchor, x, y, w, h):
    return ("(Offsets=(Left={},Top={},Right={},Bottom={}),Anchors=(Minimum=(X={},Y={}),Maximum=(X={},Y={})),"
            "Alignment=(X={},Y={}))").format(x, y, w, h, anchor[0], anchor[1], anchor[0], anchor[1], anchor[0], anchor[1])


def setup_anims():
    da = unreal.load_asset(DA_PATH)
    if not da:
        log(DA_PATH + " missing - run setup_cover_tuning.py first")
        return
    changed = False
    for prop, anim_name in ANIMS.items():
        if da.get_editor_property(prop):
            log("{} already set, kept".format(prop))
            continue
        anim = unreal.load_asset(anim_name if anim_name.startswith("/") else ANIM_DIR + anim_name)
        if not anim:
            log("missing anim " + ANIM_DIR + anim_name)
            continue
        da.set_editor_property(prop, anim)
        changed = True
        log("{} -> {}".format(prop, anim_name))
    if changed:
        EAL.save_loaded_asset(da, False)
        log("saved " + DA_PATH)


def setup_button():
    if not EAL.does_asset_exist(WBP_PKG):
        log(WBP_PKG + " does not exist - run setup_touch_controls.py first")
        return
    name, label, anchor, x, y, w, h = BUTTON
    added = str(BE.add_widget(WBP, ROOT, "/Script/GTAIndia.HVTouchButton", name, "None"))
    log(added)
    if "ERROR" in added:
        log(name + " skipped (already there, or the root panel is named differently)")
        return
    log(BE.set_widget_property(WBP, name, "Slot.LayoutData", point(anchor, x, y, w, h)))
    text_name = name.replace("Button", "Label")
    log(BE.add_widget(WBP, name, "/Script/UMG.TextBlock", text_name, "None"))
    log(BE.set_widget_property(WBP, text_name, "Text", 'INVTEXT("{}")'.format(label)))
    log(BE.set_widget_property(WBP, text_name, "Font.Size", "20"))
    log(BE.set_widget_property(WBP, text_name, "Justification", "Center"))
    log(BE.set_widget_property(WBP, text_name, "ColorAndOpacity", "(SpecifiedColor=(R=0,G=0,B=0,A=1),ColorUseRule=UseColor_Specified)"))
    log(BE.compile_and_save(WBP))


try:
    setup_anims()
    setup_button()
finally:
    with open(RESULT, "w") as handle:
        handle.write("\n".join(LINES))
