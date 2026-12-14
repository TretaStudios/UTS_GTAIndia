"""
ADD-ONLY: adds the PunchButton and InteractButton to /Game/Main/UI/WBP_HVTouchControls.
Never regenerates the Widget Blueprint: your layout tweaks stay. A button that already exists is skipped.
(Delete the button in the Designer first if you want the script to re-add it at the default spot.)

The C++ finds them by name. InteractButton is contextual: it only shows while something can be talked to.

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open:   close the WBP_HVTouchControls tab first, then Output Log > Python:
               py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/add_mission_touch_buttons.py"
"""
import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary

WBP_PKG = "/Game/Main/UI/WBP_HVTouchControls"
WBP = WBP_PKG + ".WBP_HVTouchControls"
ROOT = "TouchRoot"

# name, label, anchor, x, y, w, h   (offsets from the anchor; bottom-right cluster, left of Crouch/Aim)
BUTTONS = [
    ("PunchButton", "PUNCH", (1, 1), -400, -70, 130, 130),
    ("InteractButton", "TALK", (1, 1), -400, -220, 130, 100),
]


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVMISSIONTOUCH " + line)
            print("HVMISSIONTOUCH " + line)


def point(anchor, x, y, w, h):
    return ("(Offsets=(Left={},Top={},Right={},Bottom={}),Anchors=(Minimum=(X={},Y={}),Maximum=(X={},Y={})),"
            "Alignment=(X={},Y={}))").format(x, y, w, h, anchor[0], anchor[1], anchor[0], anchor[1], anchor[0], anchor[1])


if not EAL.does_asset_exist(WBP_PKG):
    log(WBP_PKG + " does not exist - run setup_touch_controls.py first")
else:
    for name, label, anchor, x, y, w, h in BUTTONS:
        # add_widget refuses to add a name that already exists ("ERROR: ... already has a widget") = add-only guarantee.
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
