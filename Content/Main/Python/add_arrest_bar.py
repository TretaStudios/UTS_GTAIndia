"""
Adds the arrest bar to WBP_HVHUD (Docs/Police/Plan_ArrestBar.md): a label "ArrestText" and a red progress bar
"ArrestBar", top-right under the wanted block. The C++ (UHVHUDWidget) finds them by NAME and drives them.

Safety: only ADDS these two widgets. If either name already exists it is left alone (your edits are kept).
Nothing else in the HUD is touched. Delete both widgets and re-run to regenerate.

Editor open:  python Plugins/BlueprintTools/Scripts/ue_remote.py run Content/Main/Python/add_arrest_bar.py
Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import unreal

BE = unreal.BlueprintEditTools
HUD = "/Game/Main/Blueprint/UI/WBP_HVHUD.WBP_HVHUD"
ROOT = "HUDRoot"


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVARREST " + line)
            print("HVARREST " + line)


def color(r, g, b, a=1.0):
    return "(R={},G={},B={},A={})".format(r, g, b, a)


def slate_color(r, g, b, a=1.0):
    return "(SpecifiedColor={},ColorUseRule=UseColor_Specified)".format(color(r, g, b, a))


def pin(name, x, y, w=None, h=None):
    # Top-right anchor, right-aligned (same as the C++ default layout).
    data = ("(Offsets=(Left={},Top={},Right={},Bottom={}),Anchors=(Minimum=(X=1,Y=0),Maximum=(X=1,Y=0)),"
            "Alignment=(X=1,Y=0))").format(x, y, w or 0, h or 0)
    log(BE.set_widget_property(HUD, name, "Slot.LayoutData", data))
    if w is None:
        log(BE.set_widget_property(HUD, name, "Slot.bAutoSize", "True"))


def add(cls, name):
    """True if added now; False if it already exists (then we leave it alone)."""
    result = BE.add_widget(HUD, ROOT, cls, name, "None")
    log(result)
    return not str(result).startswith("ERROR")


def main():
    if not unreal.EditorAssetLibrary.does_asset_exist(HUD.split(".")[0]):
        log("ERROR: WBP_HVHUD not found; run setup_game_widgets.py first")
        return
    changed = False
    if add("/Script/UMG.TextBlock", "ArrestText"):
        s = lambda p, v: log(BE.set_widget_property(HUD, "ArrestText", p, v))
        s("Font.Size", "20")
        s("Font.TypefaceFontName", "Bold")
        s("ColorAndOpacity", slate_color(1, 0.3, 0.25))
        s("Justification", "Right")
        s("ShadowOffset", "(X=1,Y=1)")
        s("ShadowColorAndOpacity", color(0, 0, 0, 0.9))
        s("Text", 'INVTEXT("ARREST")')  # the live label comes from DA_PoliceTuning
        s("Visibility", "Collapsed")
        pin("ArrestText", -140, 132)
        changed = True
    if add("/Script/UMG.ProgressBar", "ArrestBar"):
        s = lambda p, v: log(BE.set_widget_property(HUD, "ArrestBar", p, v))
        s("FillColorAndOpacity", color(0.9, 0.1, 0.08))
        s("WidgetStyle.BackgroundImage.TintColor", slate_color(0, 0, 0, 0.55))
        s("Percent", "0.0")
        s("Visibility", "Collapsed")
        pin("ArrestBar", -140, 160, 200, 12)
        changed = True
    if changed:
        log(BE.compile_and_save(HUD))
    else:
        log("both widgets already exist; nothing changed")


main()
