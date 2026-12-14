"""
Creates editable Widget Blueprints for every game widget (same idea as WBP_HVTouchControls):

  /Game/Main/Blueprint/UI/WBP_HVWanted       parent UHVWantedWidget      (eye + "Police ko pata hai")
  /Game/Main/Blueprint/UI/WBP_HVHUD          parent UHVHUDWidget         (health, objective, money, ammo, ... + Wanted)
  /Game/Main/Blueprint/UI/WBP_HVSubtitle     parent UHVSubtitleWidget    (dialogue box, choices, barks)
  /Game/Main/Blueprint/UI/WBP_HVEndScreen    parent UHVEndScreenWidget   (Mission Failed + Restart)
  /Game/Main/Blueprint/UI/WBP_HVWeaponWheel  parent UHVWeaponWheelWidget (backdrop, centre text, X, hint)

The C++ default layout is written INTO each Designer tree, so you can open the Widget Blueprint and move, resize,
restyle or delete anything. The C++ finds widgets by NAME (all optional, see Docs/UI/Handover_Widgets.md).

Safety:
  - Never overwrites: an existing Widget Blueprint is left alone (delete it to regenerate).
  - A Widget Blueprint whose build reported an error is NOT assigned to the controller (the C++ layout stays).
  - Controller slots (HUDClass, SubtitleClass, ...) are only filled when EMPTY. Your own choices are kept.
  - Revert any one: clear that slot on BP_HVPlayerController -> the C++ layout comes back.

Editor open (recommended):
  "C:/Program Files/Epic Games/UE_5.6/Engine/Binaries/ThirdParty/Python3/Win64/python.exe"
      Plugins/BlueprintTools/Scripts/ue_remote.py run Content/Main/Python/setup_game_widgets.py
  or Output Log > Python:  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/setup_game_widgets.py"
Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary

FOLDER = "/Game/Main/Blueprint/UI/"
CONTROLLER_PKG = "/Game/Main/Blueprint/Data/PlayerController/BP_HVPlayerController"
CONTROLLER = CONTROLLER_PKG + ".BP_HVPlayerController"

errors = []  # per-widget error lines (reset for each Widget Blueprint)


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVWIDGETS " + line)
            print("HVWIDGETS " + line)
            if line.startswith("ERROR") or ": error" in line.lower():
                errors.append(line)


def obj(name):
    return FOLDER + name + "." + name


# ------------------------------------------------------------------ text formats


def color(r, g, b, a=1.0):
    return "(R={},G={},B={},A={})".format(r, g, b, a)


def slate_color(r, g, b, a=1.0):
    return "(SpecifiedColor={},ColorUseRule=UseColor_Specified)".format(color(r, g, b, a))


def margin(left, top, right, bottom):
    return "(Left={},Top={},Right={},Bottom={})".format(left, top, right, bottom)


def layout(anchor_min, anchor_max, alignment, left, top, right, bottom):
    return ("(Offsets=(Left={},Top={},Right={},Bottom={}),Anchors=(Minimum=(X={},Y={}),Maximum=(X={},Y={})),"
            "Alignment=(X={},Y={}))").format(left, top, right, bottom, anchor_min[0], anchor_min[1],
                                            anchor_max[0], anchor_max[1], alignment[0], alignment[1])


# ------------------------------------------------------------------ builders


class W:
    """Small wrapper around one Widget Blueprint."""

    def __init__(self, name):
        self.path = obj(name)

    def add(self, parent, cls, name):
        log(BE.add_widget(self.path, parent, cls, name, "None"))

    def set(self, name, prop, value):
        log(BE.set_widget_property(self.path, name, prop, value))

    # Canvas slot helpers -------------------------------------------------
    def pin(self, name, anchor, alignment, x, y, w=None, h=None):
        """Point anchor. w/h None = auto size (fits its content)."""
        self.set(name, "Slot.LayoutData", layout(anchor, anchor, alignment, x, y, w or 0, h or 0))
        if w is None:
            self.set(name, "Slot.bAutoSize", "True")

    def stretch(self, name, amin=(0, 0), amax=(1, 1)):
        self.set(name, "Slot.LayoutData", layout(amin, amax, (0, 0), 0, 0, 0, 0))

    # Widget helpers ------------------------------------------------------
    def text(self, parent, name, size, rgb, bold=False, justify="Center", shadow=True, wrap=False, value=None):
        self.add(parent, "/Script/UMG.TextBlock", name)
        self.set(name, "Font.Size", str(size))
        self.set(name, "Font.TypefaceFontName", "Bold" if bold else "Regular")
        self.set(name, "ColorAndOpacity", slate_color(*rgb))
        self.set(name, "Justification", justify)
        if shadow:
            self.set(name, "ShadowOffset", "(X=1,Y=1)")
            self.set(name, "ShadowColorAndOpacity", color(0, 0, 0, 0.9))
        if wrap:
            self.set(name, "AutoWrapText", "True")
        self.set(name, "Text", 'INVTEXT("{}")'.format(value) if value else 'INVTEXT("")')

    def border(self, parent, name, rgba, pad=None):
        self.add(parent, "/Script/UMG.Border", name)
        self.set(name, "BrushColor", color(*rgba))
        if pad:
            self.set(name, "Padding", margin(*pad))

    def bar(self, parent, name, fill_rgb, back_rgba=None):
        self.add(parent, "/Script/UMG.ProgressBar", name)
        self.set(name, "FillColorAndOpacity", color(*fill_rgb))
        if back_rgba:
            self.set(name, "WidgetStyle.BackgroundImage.TintColor", slate_color(*back_rgba))

    def hidden(self, name):
        self.set(name, "Visibility", "Collapsed")

    def save(self):
        log(BE.compile_and_save(self.path))


# ------------------------------------------------------------------ the five widgets


def build_wanted():
    # Matches UHVWantedWidget::BuildLayout. The eye brush comes from EyeBrush / EyeSize (class defaults).
    w = W("WBP_HVWanted")
    log(BE.set_root_widget(w.path, "/Script/UMG.VerticalBox", "WantedRoot"))
    w.add("WantedRoot", "/Script/UMG.HorizontalBox", "WantedRow")
    w.set("WantedRow", "Slot.HorizontalAlignment", "HAlign_Right")
    w.add("WantedRow", "/Script/UMG.Image", "EyeImage")
    w.set("EyeImage", "Slot.VerticalAlignment", "VAlign_Center")
    w.set("EyeImage", "Slot.Padding", margin(0, 0, 8, 0))
    w.text("WantedRow", "HeadingText", 20, (0.6, 0.6, 0.6), bold=True, justify="Left")
    w.set("HeadingText", "Slot.VerticalAlignment", "VAlign_Center")
    w.text("WantedRoot", "DescriptionText", 18, (1, 1, 1), justify="Right", wrap=True)
    w.set("DescriptionText", "WrapTextAt", "360")
    w.set("DescriptionText", "Slot.HorizontalAlignment", "HAlign_Right")
    w.set("DescriptionText", "Slot.Padding", margin(0, 4, 0, 0))
    w.save()


def build_hud():
    # Matches UHVHUDWidget::BuildLayout (FontSize 22). Positions are offsets from each anchor.
    w = W("WBP_HVHUD")
    log(BE.set_root_widget(w.path, "/Script/UMG.CanvasPanel", "HUDRoot"))
    R = "HUDRoot"

    w.bar(R, "HealthBar", (0.15, 0.8, 0.2), (0, 0, 0, 0.55))
    w.set("HealthBar", "Percent", "1.0")
    w.pin("HealthBar", (0, 0), (0, 0), 24, 24, 320, 18)

    w.text(R, "ObjectiveText", 22, (1, 0.85, 0.3), bold=True)
    w.pin("ObjectiveText", (0.5, 0), (0.5, 0), 0, 16)

    w.text(R, "EnemyNameText", 18, (1, 0.6, 0.4), bold=True)
    w.pin("EnemyNameText", (0.5, 0), (0.5, 0), 0, 54)
    w.hidden("EnemyNameText")
    w.bar(R, "EnemyBar", (0.95, 0.5, 0.1))
    w.pin("EnemyBar", (0.5, 0), (0.5, 0), 0, 82, 260, 12)
    w.hidden("EnemyBar")

    # Money: top-right, left of the DEV button (16..126 px from the right edge).
    w.text(R, "MoneyText", 24, (0.5, 1, 0.5), bold=True)
    w.pin("MoneyText", (1, 0), (1, 0), -140, 22)

    # Wanted block = WBP_HVWanted, under the money. Must be named "Wanted".
    w.add(R, obj("WBP_HVWanted") + "_C", "Wanted")
    w.pin("Wanted", (1, 0), (1, 0), -140, 64)

    w.text(R, "PromptText", 22, (1, 1, 1), bold=True)
    w.pin("PromptText", (0.5, 1), (0.5, 1), 0, -230)
    w.hidden("PromptText")

    # Aim dot: white rounded 6 px dot with a dark rim (no texture).
    w.add(R, "/Script/UMG.Image", "AimDot")
    w.set("AimDot", "Brush", "(ImageSize=(X=6,Y=6),DrawAs=RoundedBox,TintColor=" + slate_color(1, 1, 1) +
          ",OutlineSettings=(Color=" + slate_color(0, 0, 0, 0.85) + ",Width=1,RoundingType=HalfHeightRadius))")
    w.pin("AimDot", (0.5, 0.5), (0.5, 0.5), 0, 0, 6, 6)
    w.hidden("AimDot")

    # Ammo "12 / 60" and fire mode: top-right under the WEAPON button.
    w.text(R, "AmmoText", 28, (1, 1, 1), bold=True, justify="Right")
    w.pin("AmmoText", (1, 0), (1, 0), -20, 186)
    w.hidden("AmmoText")
    w.text(R, "FireModeText", 18, (1, 0.85, 0.3), bold=True, justify="Right")
    w.pin("FireModeText", (1, 0), (1, 0), -20, 222)
    w.hidden("FireModeText")

    w.text(R, "ToastText", 28, (1, 1, 1), bold=True)
    w.pin("ToastText", (0.5, 0.3), (0.5, 0.5), 0, 0)
    w.hidden("ToastText")

    # Witness call bar: MUST stay a direct child of a Canvas Panel (the HUD moves it over his head).
    w.bar(R, "CallBar", (1, 0.55, 0.1))
    w.pin("CallBar", (0, 0), (0.5, 1), 0, 0, 110, 10)
    w.hidden("CallBar")
    w.save()


def build_subtitle():
    # Matches UHVSubtitleWidget::BuildLayout (FontSize 24). Choice buttons are still made in code inside ChoiceRow.
    w = W("WBP_HVSubtitle")
    log(BE.set_root_widget(w.path, "/Script/UMG.CanvasPanel", "SubtitleRoot"))
    R = "SubtitleRoot"

    # Invisible full-screen tap catcher (first = underneath). Not focusable, so WASD keeps working.
    w.add(R, "/Script/UMG.Button", "Catcher")
    w.set("Catcher", "BackgroundColor", color(0, 0, 0, 0))
    w.set("Catcher", "IsFocusable", "False")
    w.stretch("Catcher")

    w.border(R, "BarkPanel", (0, 0, 0, 0.55), (16, 8, 16, 8))
    w.pin("BarkPanel", (0.5, 0.66), (0.5, 1), 0, 0)
    w.add("BarkPanel", "/Script/UMG.HorizontalBox", "BarkRow")
    w.text("BarkRow", "BarkSpeakerText", 22, (0.6, 0.85, 1), bold=True, justify="Left", shadow=False)
    w.set("BarkSpeakerText", "Slot.Padding", margin(0, 0, 10, 0))
    w.text("BarkRow", "BarkLineText", 22, (1, 1, 1), justify="Left", shadow=False)

    w.border(R, "Panel", (0, 0, 0, 0.75), (24, 14, 24, 14))
    w.stretch("Panel", (0.08, 0.72), (0.92, 0.97))
    w.add("Panel", "/Script/UMG.VerticalBox", "PanelColumn")
    w.text("PanelColumn", "SpeakerText", 24, (1, 0.8, 0.2), bold=True, justify="Left", shadow=False, wrap=True)
    w.set("SpeakerText", "Slot.Padding", margin(0, 0, 0, 6))
    w.text("PanelColumn", "LineText", 26, (1, 1, 1), justify="Left", shadow=False, wrap=True)
    w.set("LineText", "Slot.Size", "(SizeRule=Fill,Value=1.0)")
    w.add("PanelColumn", "/Script/UMG.HorizontalBox", "ChoiceRow")
    w.set("ChoiceRow", "Slot.Padding", margin(0, 8, 0, 0))
    w.text("PanelColumn", "HintText", 18, (0.7, 0.7, 0.7), justify="Right", shadow=False, wrap=True)
    w.save()


def build_end_screen():
    # Matches UHVEndScreenWidget::BuildLayout (FontSize 30).
    w = W("WBP_HVEndScreen")
    log(BE.set_root_widget(w.path, "/Script/UMG.CanvasPanel", "EndRoot"))
    R = "EndRoot"
    w.border(R, "Dim", (0, 0, 0, 0.75))
    w.stretch("Dim")
    w.add(R, "/Script/UMG.VerticalBox", "EndColumn")
    w.pin("EndColumn", (0.5, 0.5), (0.5, 0.5), 0, 0)
    w.text("EndColumn", "TitleLabel", 44, (0.9, 0.2, 0.15), bold=True, shadow=False, value="Mission Failed")
    w.set("TitleLabel", "Slot.HorizontalAlignment", "HAlign_Center")
    w.set("TitleLabel", "Slot.Padding", margin(0, 0, 0, 28))
    w.add("EndColumn", "/Script/UMG.Button", "RestartButton")
    w.set("RestartButton", "IsFocusable", "False")
    w.set("RestartButton", "TouchMethod", "PreciseTap")
    w.set("RestartButton", "Slot.HorizontalAlignment", "HAlign_Center")
    w.set("RestartButton", "Slot.Padding", margin(40, 10, 40, 10))
    w.text("RestartButton", "RestartLabel", 30, (0, 0, 0), bold=True, shadow=False, value="Restart")
    w.save()


def build_weapon_wheel():
    # Matches UHVWeaponWheelWidget::BuildLayout (FontSize 20). Slot boxes are made in code inside SlotLayer.
    w = W("WBP_HVWeaponWheel")
    log(BE.set_root_widget(w.path, "/Script/UMG.CanvasPanel", "WheelRoot"))
    R = "WheelRoot"
    w.border(R, "Backdrop", (0, 0, 0, 0.45))
    w.stretch("Backdrop")
    w.add(R, "/Script/UMG.CanvasPanel", "SlotLayer")
    w.stretch("SlotLayer")
    w.text(R, "CenterName", 26, (1, 1, 1), bold=True)
    w.pin("CenterName", (0.5, 0.5), (0.5, 1), 0, 4)
    w.text(R, "CenterAmmo", 20, (0.85, 0.85, 0.85))
    w.pin("CenterAmmo", (0.5, 0.5), (0.5, 0), 0, 8)
    w.add(R, "/Script/UMG.Button", "CloseButton")
    w.set("CloseButton", "BackgroundColor", color(0.75, 0.12, 0.1, 0.95))
    w.pin("CloseButton", (0, 0), (0, 0), 24, 24, 110, 110)
    w.text("CloseButton", "CloseLabel", 34, (1, 1, 1), bold=True, value="X")
    w.text(R, "Hint", 16, (0.8, 0.8, 0.8), value="Tap a weapon to equip")
    w.pin("Hint", (0.5, 1), (0.5, 1), 0, -40)
    w.save()


# name, parent C++ class, builder, controller property (python name)
WIDGETS = [
    ("WBP_HVWanted", "/Script/GTAIndia.HVWantedWidget", build_wanted, "wanted_widget_class"),
    ("WBP_HVHUD", "/Script/GTAIndia.HVHUDWidget", build_hud, "hud_class"),
    ("WBP_HVSubtitle", "/Script/GTAIndia.HVSubtitleWidget", build_subtitle, "subtitle_class"),
    ("WBP_HVEndScreen", "/Script/GTAIndia.HVEndScreenWidget", build_end_screen, "end_screen_class"),
    ("WBP_HVWeaponWheel", "/Script/GTAIndia.HVWeaponWheelWidget", build_weapon_wheel, "weapon_wheel_class"),
]


def controller_cdo():
    bp = unreal.load_asset(CONTROLLER_PKG)
    return unreal.get_default_object(bp.generated_class()) if bp else None


def main():
    cdo = controller_cdo()
    if not cdo:
        log("ERROR: cannot load " + CONTROLLER_PKG)
        return
    changed = False
    for name, parent, builder, prop in WIDGETS:
        del errors[:]
        pkg = FOLDER + name
        if EAL.does_asset_exist(pkg):
            log(pkg + " already exists - left untouched (delete it to regenerate)")
        else:
            log(BE.create_blueprint(pkg, parent))
            builder()
        if errors:
            log("SKIP assign " + name + ": its build reported errors (C++ layout stays in use)")
            continue
        try:
            current = cdo.get_editor_property(prop)
        except Exception as exc:  # unknown name: never guess, just report
            log("ERROR: cannot read BP_HVPlayerController." + prop + ": " + str(exc))
            continue
        if current:
            log("BP_HVPlayerController." + prop + " already set to " + current.get_name() + " - kept")
            continue
        cpp_name = {"wanted_widget_class": "WantedWidgetClass", "hud_class": "HUDClass",
                    "subtitle_class": "SubtitleClass", "end_screen_class": "EndScreenClass",
                    "weapon_wheel_class": "WeaponWheelClass"}[prop]
        log(BE.set_class_default(CONTROLLER, cpp_name, obj(name) + "_C"))
        changed = True
    if changed:
        log(BE.compile_and_save(CONTROLLER))
    log("done")


main()
