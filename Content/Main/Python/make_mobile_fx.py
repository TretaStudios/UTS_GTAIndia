"""
Mobile copies of the pistol's Cascade FX (user-approved 2026-11-27). Run headless with the editor CLOSED:
  UnrealEditor-Cmd GTAIndia.uproject -run=pythonscript -script="<this file> [--report|--apply]" -unattended -nullrhi

--report : prints every emitter of the 3 Marketplace originals (nothing changes)
--apply  : duplicates them into /Game/Main/FX/, trims the copies (unreal.ParticleEditTools, BlueprintTools plugin),
           saves, and points DA_Weapon_Pistol at the copies. Re-runnable: existing copies are deleted and rebuilt.
The Marketplace originals are never edited. Tune KEEP / MAX_BURST below and run --apply again.
"""
import sys
import unreal

OUT_DIR = "/Game/Main/FX"

# source -> (copy name, emitters to keep, max particles per burst, max spawn rate, fixed bounds extent cm, DA property)
JOBS = [
    ("/Game/Marketplace/Guns/MilitaryWeapDark/FX/P_Impact_Metal_Medium_01", "P_Impact_Metal_Mobile",
     ["Core", "Sparks Large Gravity"], 8, 20.0, 60.0, "impact_fx_cascade"),
    ("/Game/Marketplace/Particle/Blood/Particles/Blood/P_Blood_Splat_Cone", "P_Blood_Mobile",
     ["blood_b", "drops"], 8, 20.0, 80.0, "impact_fx_character_cascade"),
    ("/Game/Marketplace/Guns/MilitaryWeapDark/FX/P_Pistol_MuzzleFlash_01", "P_MuzzleFlash_Mobile",
     ["Flash Core", "Streaks"], 8, 20.0, 100.0, "muzzle_flash_cascade"),
]
DATA_ASSET = "/Game/Main/Data/Weapons/DA_Weapon_Pistol"

tools = unreal.ParticleEditTools
eal = unreal.EditorAssetLibrary
mode = "--apply" if "--apply" in sys.argv else "--report"
LOG = unreal.Paths.project_saved_dir() + "MobileFX.txt"
_lines = []
_print = print
def print(*a):
    _lines.append(" ".join(str(x) for x in a))
    _print(*a)
    with open(LOG, "w", encoding="utf-8") as fh:
        fh.write("\n".join(_lines))

for src, name, keep, max_burst, max_rate, bounds, prop in JOBS:
    print("=" * 20, "ORIGINAL")
    print(tools.report_particle_system(src))

if mode == "--apply":
    da = eal.load_asset(DATA_ASSET)
    for src, name, keep, max_burst, max_rate, bounds, prop in JOBS:
        dst = OUT_DIR + "/" + name
        if eal.does_asset_exist(dst):
            eal.delete_asset(dst)
        if not eal.duplicate_asset(src, dst):
            print("ERROR: duplicate failed", src)
            continue
        print("=" * 20, "TRIM", dst)
        print(tools.trim_particle_system_for_mobile(dst, keep, max_burst, max_rate, True, True, True, bounds))
        print(tools.report_particle_system(dst))
        eal.save_asset(dst, only_if_is_dirty=False)
        da.set_editor_property(prop, eal.load_asset(dst))
    eal.save_asset(DATA_ASSET, only_if_is_dirty=False)
    print("DA_Weapon_Pistol now uses the /Game/Main/FX copies")
