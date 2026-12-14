# Dev menu - Maps tab (handover)

**Files:** `DevMenu/HVDevMenuMaps.h/.cpp` (row struct `FHVDevMapRow` + `UHVDevMenuMaps` world subsystem that registers the tab), `HVDevMenuSettings.h` (`MapTable`), `Config/DefaultGame.ini` (`[/Script/GTAIndia.HVDevMenuSettings] MapTable=...`), `Content/Main/Python/setup_dev_maps.py`.

**Row fields:** DisplayName, Map (soft world), Options (URL opts), SortOrder, bEnabled. Table: `/Game/Main/Data/DT_DevMaps` (also set in Project Settings > Game > Hafta Dev Menu > Map Table).

**Steps**
1. Close editor, build (plan section 4 Build.bat), open editor.
2. Python console: `py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/setup_dev_maps.py"` (creates + fills DT_DevMaps; rows for missing maps are created disabled).
3. For phone: add every map to Project Settings > Packaging > List of maps to include in packaged games.

**Test checklist**
- [ ] Dev menu (Home / DEV button) shows a "Maps" tab with the current map name.
- [ ] One button per enabled row, sorted by SortOrder.
- [ ] Tapping Open loads that map (PIE + packaged phone build).
- [ ] Adding/disabling a row in DT_DevMaps changes the list after the next map load.
