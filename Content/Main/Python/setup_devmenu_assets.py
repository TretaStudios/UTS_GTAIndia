"""
Debug-key remap for IMC_HV (input assets only - never touches BP_HVPlayer's components).

Our appearance debug keys move off Q/E/G because ALS's debug context uses Q (overlay menu):
      F5  cycle shirt       (gamepad: Face Button Top)
      F6  cycle headgear    (gamepad: Face Button Left)
      F7  gamchha on/off    (gamepad: DPad Up)
The dev menu key itself is NOT an asset: it comes from Project Settings > Game > Hafta Dev Menu
(default Home, gamepad Special Right), editable from the editor menu bar > Dev Menu.

Editor open:   Output Log > Python:  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/setup_devmenu_assets.py"
Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import unreal

EAL = unreal.EditorAssetLibrary
DATA_DIR = "/Game/Main/Blueprint/Data"

ACTIONS = {
    "IA_HV_CycleShirt": ["F5", "Gamepad_FaceButton_Top"],
    "IA_HV_CycleHeadgear": ["F6", "Gamepad_FaceButton_Left"],
    "IA_HV_ToggleFaceCover": ["F7", "Gamepad_DPad_Up"],
}


def log(text):
    unreal.log("HVDEVMENU " + text)
    print("HVDEVMENU " + text)


def key(name):
    k = unreal.Key()
    k.set_editor_property("key_name", name)
    return k


imc = unreal.load_asset(DATA_DIR + "/IMC_HV")
imc.unmap_all()
for name, keys in ACTIONS.items():
    action = unreal.load_asset("{}/{}".format(DATA_DIR, name))
    for k in keys:
        imc.map_key(action, key(k))
EAL.save_loaded_asset(imc)
log("IMC_HV: " + ", ".join("{}={}".format(n, "/".join(k)) for n, k in ACTIONS.items()))
