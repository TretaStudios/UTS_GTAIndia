# Handover — Designer Guide PDFs (2026-12-14)

## Done
- 5 designer guides in `Docs/Guide/`: `01_Missions`, `02_PlayerCharacter`, `03_NPC_Interaction`, `04_Police_Gang`, `05_Environment` (.md source + `PDF/*.pdf`).
- Built from a scan of C++ + existing Docs (code trusted over docs). Lean: overview, flow diagrams, key assets, tunables, how-to, watch-outs.
- No code or asset changes.

## Rebuild PDFs
Edit the .md, then:
```
"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe" Docs\Guide\tools\build_pdf.py
```
Stdlib only + Edge headless. Diagrams: ```flow blocks, boxes split by `->`, `|` line = caption. Callouts: `> TIP:` / `> WARN:` / `> NOTE:`.

## Issues found (not fixed — candidates for tasks)
1. Steps fill `MarkerTargetId` but 3D circle reads `MissionMarkerId` → circle may never show.
2. Save doesn't store active mission → reload always starts Phase 1.
3. Screen markers ignore actor tags ("Van" is tag-only).
4. Cover has no keyboard/gamepad binding.
5. BT_Cop wiped if saved in BT editor; `Police/Handover_v2.md` says to save it (wrong).
6. Default witness CowerLine is the female voice line.
7. Two shopkeepers would share `Shop_Refused`.
8. Raid "Jump to zone" hard-coded 1-3.
9. Stale paths in `setup_mission_assets.py`, `setup_raid_encounter.py` (wipes BossTargetId), old handovers (`D:/Naresh/UnrealProject/GTAIndia`, `DT_DevMaps`, PlayArea as default map).
10. Missing assets: DA_AimAssist, DA_AmmoDrops (C++ defaults run); UnityMigrator plugin missing.

## Not verified
- In-editor check of values (BP default overrides may differ from C++ defaults quoted).
- Keyboard map for ALS IMC_Default inferred from stock ALS.

## Test checklist
- [ ] Open each PDF; TOC links jump to sections.
- [ ] Edit one .md line, rerun build, PDF updates.
- [ ] Spot-check 3 tunables in editor vs guide (DA_PoliceTuning sight radius, DA_CameraProfiles arm length, DA_MissionPhase1 StartMoney).
