"""
ADD-ONLY: adds the WeaponButton (opens the weapon wheel on touch) to /Game/Main/UI/WBP_HVTouchControls.
Never regenerates the Widget Blueprint: your layout tweaks stay. If the button exists it is skipped.
Result also written to <Project>/Saved/WeaponWheelTouch.txt.

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open:   close the WBP_HVTouchControls tab first, then Output Log > Python:
               py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/add_weapon_wheel_touch_button.py"
"""
import os

import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary

WBP_PKG = "/Game/Main/UI/WBP_HVTouchControls"
WBP = WBP_PKG + ".WBP_HVTouchControls"
ROOT = "TouchRoot"
RESULT = os.path.join(unreal.Paths.project_saved_dir(), "WeaponWheelTouch.txt")
LINES = []

# name, label, anchor, x, y, w, h  -> top-right, under the money text
BUTTONS = [("WeaponButton", "WEAPON", (1, 0), -20, 110, 120, 64)]


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVWHEELTOUCH " + line)
            print("HVWHEELTOUCH " + line)
            LINES.append(line)


def point(anchor, x, y, w, h):
    return ("(Offsets=(Left={},Top={},Right={},Bottom={}),Anchors=(Minimum=(X={},Y={}),Maximum=(X={},Y={})),"
            "Alignment=(X={},Y={}))").format(x, y, w, h, anchor[0], anchor[1], anchor[0], anchor[1], anchor[0], anchor[1])


try:
    if not EAL.does_asset_exist(WBP_PKG):
        log(WBP_PKG + " does not exist - run setup_touch_controls.py first")
    else:
        for name, label, anchor, x, y, w, h in BUTTONS:
            added = str(BE.add_widget(WBP, ROOT, "/Script/GTAIndia.HVTouchButton", name, "None"))
            log(added)
            if "ERROR" in added:
                log(name + " skipped (already there, or the root panel is named differently)")
                continue
            log(BE.set_widget_property(WBP, name, "Slot.LayoutData", point(anchor, x, y, w, h)))
            text_name = name.replace("Button", "Label")
            log(BE.add_widget(WBP, name, "/Script/UMG.TextBlock", text_name, "None"))
            log(BE.set_widget_property(WBP, text_name, "Text", 'INVTEXT("{}")'.format(label)))
            log(BE.set_widget_property(WBP, text_name, "Font.Size", "20"))
            log(BE.set_widget_property(WBP, text_name, "Justification", "Center"))
            log(BE.set_widget_property(WBP, text_name, "ColorAndOpacity", "(SpecifiedColor=(R=0,G=0,B=0,A=1),ColorUseRule=UseColor_Specified)"))
        log(BE.compile_and_save(WBP))
finally:
    with open(RESULT, "w") as handle:
        handle.write("\n".join(LINES))
