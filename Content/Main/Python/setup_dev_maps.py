"""Creates /Game/Main/Data/DT_DevMaps (row struct HVDevMapRow) pre-filled with the project maps.
Run in the open editor (Python console) or headless AFTER the C++ is built. Re-running refills the rows.
Add / edit rows later by double-clicking the table."""
import json
import unreal

PATH = "/Game/Main/Data"
NAME = "DT_DevMaps"
MAPS = [
    ("Basti", "/Game/Main/Maps/L_Basti", 0),
    ("Lane (perf test)", "/Game/Main/Maps/L_Lane", 1),
    ("IS Showcase", "/Game/Marketplace/IndianStreet_UE/Maps/L_IS_Showcase", 2),
    ("IS Unity Demo", "/Game/Marketplace/IndianStreet_UE/Maps/L_IS_UnityDemo", 3),
]

struct = unreal.find_object(None, "/Script/GTAIndia.HVDevMapRow")
if not struct:
    raise RuntimeError("HVDevMapRow not found - build the C++ first")

full = f"{PATH}/{NAME}"
if unreal.EditorAssetLibrary.does_asset_exist(full):
    table = unreal.load_asset(full)
else:
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", struct)
    table = unreal.AssetToolsLibrary.get_asset_tools().create_asset(NAME, PATH, unreal.DataTable, factory)

rows = []
for i, (label, path, order) in enumerate(MAPS):
    rows.append({
        "Name": f"Map{i}",
        "DisplayName": label,
        "Map": f"{path}.{path.split('/')[-1]}",
        "Options": "",
        "SortOrder": order,
        "bEnabled": unreal.EditorAssetLibrary.does_asset_exist(path),
    })
ok = unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(rows), struct)
unreal.log(f"DT_DevMaps filled: {ok}")
unreal.EditorAssetLibrary.save_asset(full)
