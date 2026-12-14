# Indian Street — Unity demo scene rebuilt in UE (mobile)

**Status (2026-12-03):** built. The map is `/Game/Marketplace/IndianStreet_UE/Maps/L_IS_UnityDemo`, made by `Content/Main/Python/build_is_unity_demo.py`.
- **Source:** `Scenes/Indian Street - modular city.unity`. It's read-only and was never modified.
- **Needs:** the kit import done first (`IndianStreet_Import.md`).

## How the Unity scene was converted
| Unity | Unreal (mobile) |
|---|---|
| 7,705 prefab instances + 81 loose meshes, in groups (Geometry → Roads, Buildings, Electric_pillars…) | **8,293 pieces → 255 `HVInstancedBlockout` actors** (HISM batches). There's one batch per mesh + material swap + mirrored flag. Outliner folders `UnityDemo/<Unity group>`. |
| Per-instance material swaps (`m_Materials.Array.data[i]`, e.g. wall colours) | Set on that batch's slot. A different swap goes into a different batch. |
| Negative scale (mirrored pieces) | A separate batch on an actor scaled (−1,1,1). Otherwise the pieces would render inside-out. |
| Inactive objects (`m_IsActive 0`) | Skipped (23 instances, 1 part). |
| Baked Unity lightmaps + reflection probe | **Movable** sun (1 CSM cascade, 40 m shadow distance) + movable SkyLight + SkyAtmosphere + 1 sphere reflection capture. No bake needed. |
| Street-lamp point light | Not converted. It's over the mobile budget (no dynamic point lights, plan §5). |
| Camera | PlayerStart on the road tile nearest the centre. NavMeshBoundsVolume covers the whole map (103 × 70 m). |

**Scale (2026-12-03):** the kit is authored about 15% small for our 180 cm character. Examples: rickshaw 150 cm tall, moped seat ~64 cm, door 212 cm. The Unity scene places everything at scale 1. So the whole map is built at **`WORLD_SCALE = 1.15`**: every piece is scaled about the origin, with no reimport.
- Pass `--scale=1.2` (etc.) to try another value.
- The prefab BPs (`BP_IS_*`) and `L_IS_Showcase` stay at 1.0. Scale placed copies by hand if you use them.
- After opening the map, run **Build → Build Paths** and **Build Reflection Captures** to clear the on-screen "needs rebuild" warnings.

**Mobile choices made by the script** (constants at the top of the file):
- Cull distance by piece size: < 1 m → 35 m, < 4 m → 70 m, bigger → never culled.
- Shadows only from pieces ≥ 3 m.
- LOD1/LOD2 already exist on meshes over 2k tris (from the import).

**Numbers:**
- Worst case is 352 draw calls if every batch is visible with no culling. On screen it's lower, because of culling and frustum.
- Total LOD0 tris across all instances is 4.0 M. LODs and culling cut what's on screen. **Measure it; don't trust this number.**

**Approximations (in `Saved/IndianStreet/unity_demo_report.json`):**
- 27 objects parented *inside* a prefab are placed at that prefab's root.
- 7 FBX child-transform overrides are ignored.
- 5 loose scaffolding boards were matched by name (Unity hashes sub-mesh IDs), so a board may be the other board variant.

## Re-run
- **Editor open:**
  `python ue_remote.py run "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/build_is_unity_demo.py"`
  Save your open level first; the script switches levels.
- **Editor closed:**
  `UnrealEditor-Cmd.exe GTAIndia.uproject -run=pythonscript -script=".../build_is_unity_demo.py" -unattended -nosplash -nullrhi`
- **Dry run** (parse only, no level touched): add `--collect-only`.
- Every run deletes and rebuilds `L_IS_UnityDemo`, so don't hand-edit that map. Duplicate it first.

## Step by step: making a map like this mobile-ready in UE
1. **Import:** Nanite off, lightmap UVs, auto LODs, and textures ≤ 1024 (≤ 512 for props). This was done by `import_indian_street.py`.
2. **Materials:** use 4 cheap masters (opaque / masked / two-sided / translucent) with static switches, and one MI per Unity material. Keep the number of texture samplers low for ES3.1/Vulkan.
3. **Placement:** use instanced batches (HISM), not thousands of actors. Draw calls follow batches × material sections, not the piece count.
4. **Cull distances:** set these per batch for small props. Optionally add a `CullDistanceVolume` for anything you place by hand.
5. **Shadows:**
   - Only big pieces cast shadows.
   - Use 1 cascade with a short distance.
   - The other option is static lighting: set the batches to *Static* (they already are), turn the sun to *Stationary/Static*, and **Build Lighting**. That's cheapest on the phone, but builds take time and need lightmap density checks.
6. **No dynamic point lights.** Fake lamp glow with emissive materials.
7. **Collision:**
   - Complex-as-simple only on roads and buildings.
   - Boxes on props.
   - None on decals and tiny items (done at import).
8. **NavMesh:** the bounds volume is placed. Press **Build → Build Paths**, or let it auto-build.
9. **Cook only this map** for a test APK: add `-map=/Game/Marketplace/IndianStreet_UE/Maps/L_IS_UnityDemo` to the M0 packaging command (plan §10).
10. **Profile on the RMX3710** with `stat unit`, `stat fps`, `stat rhi` (draw calls/tris) and `memreport`. Then tune the cull constants and re-run.

## In-engine checklist
1. Open `L_IS_UnityDemo`. The street layout matches the Unity scene: roads, chawl buildings, pillars with wires, trees, rickshaw, moped, fruit table.
2. Wall colours differ between buildings (material swaps applied).
3. Mirrored pieces aren't inside-out. Look for missing faces on balconies and fences.
4. Walk it in PIE with BP_HVPlayer (World Settings → GameMode override = `BP_HVGameMode`). Collision on roads and buildings works.
5. **Known issue:** pothole/crack decals (`Road_decals`) render **black** patches. Their translucent material ignores alpha.
6. **Known issue:** tree leaves look grey/white. Check `MI_Tree_leaves` (tint/alpha).
7. On the phone: `stat unit` shows game < 20 ms and GPU < 28 ms. `stat rhi` shows < 300 draw calls and < 200k tris from street level. Note the numbers.
8. If it's over budget, lower `CULL_MEDIUM_CM` / `CULL_SMALL_CM` or raise `SHADOW_MIN_CM`, then re-run. Or bake static lighting (step 5).
