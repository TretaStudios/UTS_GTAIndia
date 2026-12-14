# Indian Street – Modular City → Unreal (handover, 2026-12-03)

Source (read-only): `D:\Naresh\UnityProject\Collection\Assets\India City Kit\Indian Street - Modular City`
Output: `/Game/Marketplace/IndianStreet_UE/` {Meshes, Materials, Textures, Prefabs, Maps} (~680 MB on disk; 4K sources kept, cook is capped)
Script: `Content/Main/Python/import_indian_street.py` (re-runnable). Raw Unity copies in `Content/Marketplace/City/` untouched.

## Run
Editor **closed** (headless, ~90 s):
```
"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\Naresh\UnrealProject\GTAIndia\GTAIndia.uproject" -run=pythonscript -script="D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/import_indian_street.py" -unattended -nosplash -nullrhi
```
Then, editor **open** (collision + LODs, ~1 min):
```
& "C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe" Plugins\BlueprintTools\Scripts\ue_remote.py run Content\Main\Python\import_indian_street.py --postprocess
```
Flags: `--reimport-meshes`, `--reimport-textures`, `--rebuild-masters`, `--rebuild-prefabs`, `--no-map`, `--postprocess`.
Outputs: `Saved/IndianStreet/{materials.json, prefabs.json, report.json, fbx_fixed/}` + `IS_IMPORT` lines in the log.

**Status 2026-12-03:**
- Headless import done, exit 0.
- `--postprocess` done in the open editor:
  - 41 meshes got 3 LODs.
  - Collision is applied. Spot-checked: Door_1 has 1 box, Wall_door_out is complex-as-simple, Electric_wires and Can_2 have none.

## Counts
| | Imported | Skipped | Failed |
|---|---|---|---|
| Textures (PNG) | 87 | 3 (`ReflectionProbe-0/1.exr`, `Skybox.hdr`: Unity lighting) | 0 |
| Materials | 4 masters + 45 MIs | 1 (`M_Skybox`) | 0 |
| Meshes (25 FBX) | 168 (one per FBX node) | – | 0 |
| Prefabs (119) | 12 multi-part → `BP_IS_*`; 107 single-mesh = the mesh itself | Street_lamp's point light (mobile budget) | 0 |
| Showcase | `Maps/L_IS_Showcase`: every mesh + BP on a grid, labelled, PlayerStart, movable sun/sky | – | – |

Warnings: `M_Decals` normal map and `M_RoadLines` metallic map point to textures **missing from the Unity pack** → ignored. FBX has no smoothing groups → UE computes normals (25 log warnings, harmless).

## How it maps
- **Axis/pivot:** the FBX are Y-up, cm. UE's legacy importer drops the scene axis conversion for per-node (non-absolute) imports (tested: doors lay flat). So the script writes copies to `Saved/IndianStreet/fbx_fixed/` with each node's local TRS removed and imports those in absolute mode → Z-up, pivot = node origin. Verified: door 212 cm tall, wall storey 300 cm with base at z=0, road flat.
- **Prefab transforms:** Unity → UE = `(-x, z, y)·100`, quat `(-x, z, y, w)`, scale `(x, z, y)`. Nested prefabs (Big_garbage + caps) and whole-FBX prefabs (Road_decals, Scaffolding) are handled.
- **Materials per slot:** prefab MeshRenderer order → `.fbx.meta` remap → name match → small fallback table (e.g. `M_Crack→Road_decal`).
- **Masters** (mobile, ≤4 samplers, static switches so unused maps cost nothing):
  - `M_IS_Opaque`, `M_IS_Masked` (clip from albedo A × tint A, cutoff per MI), `M_IS_TwoSided` (masked foliage: leaves)
  - **`M_IS_Translucent`: a 4th master, not in the plan.** It covers the 4 Unity transparent glass mats (rickshaw/moped glass, lamp glass, `M_windows_2`), uses VolumetricNonDirectional (cheapest), and the glass looks flat.
  - Roughness = 1 − MS.A × Smoothness, Metallic = MS.R, Emissive = map × colour. Unity colours are converted sRGB → linear.
- **Textures:**
  - Normal maps: Normalmap compression + **green flipped** (Unity OpenGL → UE DirectX).
  - MetallicSmoothness: linear, WorldSpecular group.
  - Albedo: sRGB; alpha is dropped where only opaque mats use the texture.
  - `MaxTextureSize` is 1024. Props get 512 (rubbish, fruit table, pots, building/street props 2, clothes, shrub, blurb); edit `PROP_TEX_KEYS` to change the list.
- **Meshes:** lightmap UVs on, Nanite off, collision on import off (the postprocess sets it):
  - **complex-as-simple (45):** Buildings_1/2, Road, Windows, Scaffolding, door frames, Stairs. This goes beyond "road/floor only" in the plan, because a box would block doorways.
  - **box (46):** other props.
  - **none (77):** decals, road lines/decals, banners, blurbs, wires, leaves, cloth, carpet, fruit, and anything under 40 cm.
  - **Auto LODs:** 3 LODs (100/50/25 %) on the 41 meshes over 2k tris. These are applied in `--postprocess`.

## Draw-call notes
- **Sections per mesh:** 148 meshes have 1, 9 have 2, 6 have 3, and 5 have 4. The 4-section meshes are `Windows_1..4` and `Signboard_10`; door frames, `Signboard_7..9` have 3 each.
- **Prefab BPs are plain StaticMeshComponents, one draw per section each:**
  - `BP_IS_Moped`: 23 parts, about 25 draws. `BP_IS_Auto_rickshaw`: 11 parts, about 12 draws.
  - Use a few as hero props. For streets full of vehicles, merge each one into a single mesh in the editor (Merge Actors) or make an ISM.
- **Heavy meshes:**
  - `Tree` 22.9k + `Tree_leaves` 14.5k tris (37k per tree)
  - rickshaw body 19.6k, Tower 11.3k, Barrel 11k, `Can_2` 12.4k (a 15 cm can!), Moped body 10k
  - Total: 296k tris across all 168 pieces.
  - LODs help, but keep these few per view on the RMX3710 (budget: < 200k tris and < 300 draws on screen).
- Walls are 2-tri quads that share a few MIs, so modular streets batch well once merged/HLOD'd per block.

## Licence (flag)
The pack ships no readme or licence file. It's a Unity Asset Store pack, normally under the Standard Unity Asset Store EULA, which usually allows use in other engines. **Confirm on the pack's Asset Store page before release.**

## In-engine checklist (user)
1. Open `L_IS_Showcase` (the postprocess has already run): no pink/default (WorldGrid) materials and no black or inverted normals (look at the brick walls under the sun).
2. Scale: a door is about 2 m and a storey about 3 m next to the ALS mannequin (drop `BP_HVPlayer`, or Play from the PlayerStart).
3. Masked parts (signboards, road lines, decals, leaves) cut out correctly. Leaves are visible from behind. Glass is see-through.
4. Metal (rickshaw, moped, canopy) shines. Walls and road are rough.
5. Collision in PIE: walk on the road and floors, against walls, through a door frame (the opening must be passable), and up the stairs. Cans and wires don't block.
6. Drag `BP_IS_Auto_rickshaw`, `BP_IS_Tree` and `BP_IS_Door_frame_1` into L_Basti: parts sit together like in Unity (wheels under the body, door in its frame).
7. Preview Rendering Level → Android ES3.1/Vulkan: all 4 masters compile.
8. On the phone: `stat unit` / `stat rhi` after placing a street block. Note draws/tris here.
