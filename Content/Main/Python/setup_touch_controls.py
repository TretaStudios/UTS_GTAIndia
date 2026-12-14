"""
Creates the editable touch HUD Widget Blueprint: /Game/Main/UI/WBP_HVTouchControls (parent: UHVTouchControlsWidget).

The default layout is written INTO the Widget Blueprint's Designer tree, so you can open it and move, resize,
restyle or delete anything in UMG. The C++ finds widgets by name (all optional):
  MoveJoystick, LookArea, JumpButton, CrouchButton, SprintButton, AimButton, ShirtButton, HeadgearButton, FaceCoverButton
Then sets BP_HVPlayerController.TouchControlsClass to it.

Never overwrites: if the Widget Blueprint exists it is left alone (delete it first to regenerate).

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open:   Output Log > Python:  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/setup_touch_controls.py"
"""
import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary

WBP_PKG = "/Game/Main/UI/WBP_HVTouchControls"
WBP = WBP_PKG + ".WBP_HVTouchControls"
CONTROLLER = "/Game/Main/Blueprint/Data/PlayerController/BP_HVPlayerController.BP_HVPlayerController"


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVTOUCH " + line)
            print("HVTOUCH " + line)


def layout(anchor_min, anchor_max, alignment, left, top, right, bottom):
    return ("(Offsets=(Left={},Top={},Right={},Bottom={}),Anchors=(Minimum=(X={},Y={}),Maximum=(X={},Y={})),"
            "Alignment=(X={},Y={}))").format(left, top, right, bottom, anchor_min[0], anchor_min[1],
                                            anchor_max[0], anchor_max[1], alignment[0], alignment[1])


def point(anchor, x, y, w, h):
    """Fixed-size widget pinned to an anchor point (alignment = same corner)."""
    return layout(anchor, anchor, anchor, x, y, w, h)


# name, label, anchor, x, y, w, h   (positions are offsets from the anchor, in Slate units)
BUTTONS = [
    ("JumpButton", "JUMP", (1, 1), -60, -70, 150, 150),
    ("CrouchButton", "CROUCH", (1, 1), -230, -60, 130, 100),
    ("SprintButton", "SPRINT", (1, 1), -60, -240, 150, 90),
    ("AimButton", "AIM", (1, 1), -230, -180, 130, 100),
    ("ShirtButton", "SHIRT", (1, 0.5), -20, -110, 120, 64),
    ("HeadgearButton", "HELMET", (1, 0.5), -20, -36, 120, 64),
    ("FaceCoverButton", "GAMCHHA", (1, 0.5), -20, 38, 120, 64),
]


def build():
    log(BE.create_blueprint(WBP_PKG, "/Script/GTAIndia.HVTouchControlsWidget"))
    log(BE.set_root_widget(WBP, "/Script/UMG.CanvasPanel", "TouchRoot"))

    # Look area first (drawn underneath the buttons): right 55% of the screen, stretched.
    log(BE.add_widget(WBP, "TouchRoot", "/Script/GTAIndia.HVTouchLookArea", "LookArea", "None"))
    log(BE.set_widget_property(WBP, "LookArea", "Slot.LayoutData", layout((0.45, 0), (1, 1), (0, 0), 0, 0, 0, 0)))

    log(BE.add_widget(WBP, "TouchRoot", "/Script/GTAIndia.HVVirtualJoystick", "MoveJoystick", "None"))
    log(BE.set_widget_property(WBP, "MoveJoystick", "Slot.LayoutData", point((0, 1), 70, -70, 280, 280)))

    for name, label, anchor, x, y, w, h in BUTTONS:
        log(BE.add_widget(WBP, "TouchRoot", "/Script/GTAIndia.HVTouchButton", name, "None"))
        log(BE.set_widget_property(WBP, name, "Slot.LayoutData", point(anchor, x, y, w, h)))
        text_name = name.replace("Button", "Label")
        log(BE.add_widget(WBP, name, "/Script/UMG.TextBlock", text_name, "None"))
        log(BE.set_widget_property(WBP, text_name, "Text", 'INVTEXT("{}")'.format(label)))
        log(BE.set_widget_property(WBP, text_name, "Font.Size", "20"))
        log(BE.set_widget_property(WBP, text_name, "Justification", "Center"))
        log(BE.set_widget_property(WBP, text_name, "ColorAndOpacity", "(SpecifiedColor=(R=0,G=0,B=0,A=1),ColorUseRule=UseColor_Specified)"))
    log(BE.compile_and_save(WBP))


if EAL.does_asset_exist(WBP_PKG):
    log(WBP_PKG + " already exists - left untouched (delete it to regenerate)")
else:
    build()

log(BE.set_class_default(CONTROLLER, "TouchControlsClass", WBP + "_C"))
log(BE.compile_and_save(CONTROLLER))
