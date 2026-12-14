# Unity Migrator plugin (2026-12-07)

**What it is:** `Plugins/UnityMigrator`. It migrates any Unity asset folder into Unreal, mobile-first:
- FBX meshes
- textures
- URP / Built-in Standard / HDRP materials
- prefabs → Blueprints
- `.unity` scenes → levels

It's the Indian Street pipeline (`import_indian_street.py` + `build_is_unity_demo.py`) made generic, behind an editor window. The plugin is self-contained, so you can copy the folder into another UE 5.6 project.

**Status:**
- **Python core tested** headless on Indian Street. Result: 168 meshes, 45 MIs, 12 prefab BPs, 0 failed, about 50 s. The scene resolved the same 8,293 pieces as before.
- **C++ not compiled yet.** The project won't open until you compile, because it's a new code plugin.
- Scene level building needs the compiled runtime class (`AUnityMigratedBatch`).

## Files
| Path | Role |
|---|---|
| `UnityMigrator.uplugin` | Two modules. Needs PythonScriptPlugin and EditorScriptingUtilities. |
| `Source/UnityMigratorRuntime/` | `AUnityMigratedBatch`: the HISM batch actor used by migrated levels. It ships in packaged games. |
| `Source/UnityMigratorEditor/` | Tools menu → **Unity Migrator...** window: settings panel, Scan / Migrate / Collision + LODs / Open report folder. Also runs the background job and shows a progress notification. |
| `Content/Python/unity_migrator/importer.py` | Textures, materials, meshes, prefab BPs, showcase map |
| `Content/Python/unity_migrator/scene.py` | `.unity` → level (instanced batches, sun/sky, nav bounds, PlayerStart) |
| `Content/Python/unity_migrator/run.py` | `run_job` / `postprocess` entry points (job JSON keys are listed in its header) |
| `Content/Python/unity_migrator_job.py` | Launcher for the background commandlet |

## How a job runs
1. **Migrate** writes `Saved/UnityMigrator/<Prefix>_<time>/job.json`.
2. **Background (default):** it starts `UnrealEditor-Cmd <project> -run=pythonscript -script=unity_migrator_job.py`. The job path goes in the env var `UNITY_MIGRATOR_JOB`. From a DebugGame editor it also passes `-debug`.
   - You can keep working. The notification shows the stage, e.g. "Meshes 12/40", and has a Cancel button.
   - When it ends, the editor rescans the destination and runs **collision + LODs** itself. That step needs the open editor's StaticMeshEditorSubsystem.
3. **In-editor mode** (untick *Run In Background*) runs everything here and blocks the editor until it's done.
   - The window offers this automatically when the destination already has assets, because a background process can't refresh assets this editor has loaded.
4. **Output:** `result.json`, `report.json` (every mesh: tris, sections, materials, collision, LODs; plus warnings/skipped/failed) and `job.log`.

## What it handles
- **Discovery:** recursive through the whole folder. Duplicate file names are handled (textures and prefabs get suffixes; duplicate FBX names give a warning).
- **Shaders:**
  - URP Lit (`_BaseMap`, `_BumpMap`, `_MetallicGlossMap`, `_EmissionMap`, `_Surface`, `_AlphaClip`, `_Cull`)
  - Standard (`_MainTex`, `_Color`, `_Glossiness`, `_Mode`)
  - HDRP Lit (`_BaseColorMap`, `_MaskMap`, `_NormalMap`, `_SurfaceType`, `_DoubleSidedEnable`)
  - Each material maps to one of 4 masters (opaque, masked, two-sided, translucent).
  - **Tiling/offset** is now applied through the `TilingOffset` parameter.
- **Mesh → material matching:**
  1. prefab renderer
  2. `.fbx.meta` external objects
  3. case-insensitive name
  4. loose name (drops M_/Mat_ prefixes and punctuation)
  5. optional `material_name_fallback`
- **Mesh fileIDs:**
  1. old-style meta tables
  2. GameObject name
  3. single-mesh FBX
  4. elimination
  5. name prefix
- **Unity built-in Cube / Sphere / Cylinder / Plane** map to `/Engine/BasicShapes`, rescaled to Unity's sizes.
- **Prefabs:** nested prefabs and prefab variants work. Lights and SkinnedMeshRenderers are reported, not migrated.
- **Scenes:**
  - prefab overrides (transforms, per-slot material swaps, `m_IsActive`), loose meshes, mirrored pieces
  - the first directional light becomes the sun
  - point/spot lights only up to *Max Point Lights* (0 by default, for mobile)
  - Terrain is reported (use a UE Landscape)
- **Collision guess:**
  - The mesh name is checked first, then the FBX name, but only when that isn't a "props" pack.
  - Decal, leaf, wire and similar → none. Road, wall, floor, building and similar → complex. Two sides over 8 m → complex. Under 40 cm → none. Everything else → box.
  - Override per node in *Collision Overrides*.
  - It matches the hand-tuned Indian Street table on 167 of 168 meshes.
- **ASCII FBX** is imported without the pivot fix, with a warning. **OBJ, .blend, .max** are reported (export them to FBX).

## Characters (added 2026-12-07; plan: `UnityMigrator_Characters_Plan.md`)
Code is in `Content/Python/unity_migrator/characters.py`, plus the C++ helper `UnityMigratorEditorLibrary`. The helper sets a component's parent socket and reads bone ref poses, which Python can't do.

- **Detection.** A binary FBX with bones (`LimbNode`) and a `Skin` deformer counts as a **character**. It's treated as an **animation** file instead when:
  - its name has `@` (e.g. `Hero@Walk.fbx`), or
  - it ends in `.anim.fbx`, or
  - it sits in a folder with "anim" in the name, or
  - it has no skin.
- **Character output:** `Characters/<Rig>/SK_<fbx>`, with UE's own `_Skeleton` and `_PhysicsAsset`.
- **Shared skeletons:** FBX files whose bone hierarchy matches share one skeleton. "Matches" means the common bones keep the same parents, and they make up at least 90 % of the bones.
  - If UE refuses the shared skeleton, the mesh gets its own and a warning is logged.
- **Animations:**
  - Takes inside a character FBX land next to it.
  - Animation FBX files go to `Characters/<Rig>/Anims/A_<clip>`, on the rig whose bones they match.
  - Every clip is checked: it must be on the right skeleton and have frames. The result is in `report.json` → `skeletons`.
  - Unity `.anim` clips and Animator controllers are only counted (listed as skipped).
- **Facing (auto):** each new rig is test-imported at yaw 0, and the plugin checks where its left toe points. Mesh and clips are then imported turned to **+Y**, the UE mannequin / IK Retargeter convention.
  - Facing differs per kit. Indian Citizens came in at −96°; the Wolf3D rig already faced +Y.
  - The yaw is stored on the skeleton as the metadata tag `UnityMigrator.ImportYaw`, and later clips reuse it.
  - Turn this off with *Character Auto Facing* (then *Character Import Yaw* is used).
- **Clip bake:** a clip whose root scale doesn't match the skeleton's would skin at the wrong size and collapse. These clips are rewritten onto the skeleton:
  - rotations come from the clip
  - bone lengths and scale come from the skeleton
  - the Hips position is scaled to the skeleton's hip height

  Two cases need this:
  - Blender rigs: an "Armature" node with ×100 is baked into the mesh's Hips but dropped from clip-only FBX.
  - Mixamo clips played on such a rig.

  Verified on CityActionTPSGameKit: all 13 clips are the right size and upright.
- **Materials:** prefab SkinnedMeshRenderer slots are matched through the FBX node materials, then the `.fbx.meta` remaps, then the name.
- **IK Rig:** `IK_<Rig>` per new skeleton, using UE's auto retarget chains. No automatic retargeting.
- **LODs:** *Character LOD Count* (3) skeletal LODs, when the mesh has only LOD0.
- **Character BP:** a Unity prefab that holds a SkinnedMeshRenderer, or a nested character FBX, becomes `Prefabs/BP_<P>_<prefab>`:
  - It's an Actor with a `Unity` scene component turned −90 yaw, so the character faces +X.
  - It has a SkeletalMeshComponent that previews the "idle" clip (or the first clip) in Single Node mode.
  - The prefab's props (weapons, hats) are parented to the bone they hang under in Unity, with the offset kept.
- **Window options (step 2):** Characters, Share Skeletons, Import Animations, Create IK Rig, Character LOD Count, Character Auto Facing, Character Import Yaw.

**Limits:**
- Terrain, particles, Unity lightmaps/probes and custom shaders are not migrated. Custom shaders fall back to whatever properties above they expose.
- 27 Indian Street objects that are children *inside* prefab instances land at the prefab root.

## Editor steps
1. **Compile now.** Use your normal build (DebugGame or Development Editor). For headless runs by hand, a Development editor build is needed.
2. Open the project: **Tools → Unity Migrator...**
3. Set **Unity Folder**. Use any folder inside a Unity project's `Assets`; it must have its `.meta` files.
4. Press **Scan**. It fills Destination (`/Game/Marketplace/<Name>_UE`), Prefix and the scene list, and tells you the file counts.
5. Tick the steps and scenes. Set **World Scale** if the kit is the wrong size for your character (Indian Street needed 1.15).
6. Press **Migrate**.

## In-engine checklist
1. The project opens after compiling. Tools menu → *Unity Migrator...* opens the window.
2. Scan on the Indian Street folder reports FBX / prefab / material counts (about 119 prefabs, 46 `.mat` including the skybox) and 1 scene. Destination and Prefix get filled.
3. Migrate (background) into a new folder, e.g. `/Game/Marketplace/ISMC_UE`.
   - The editor stays usable.
   - The notification counts through Textures → Materials → Meshes → Prefab Blueprints → Showcase → Scene.
   - At the end you see "collision + LODs applied".
4. The new folder has Textures/Materials/Meshes/Prefabs/Maps, `L_ISMC_Showcase`, and the scene level `L_ISMC_Indian_Street___modular_city`.
5. Open the scene level. It looks like `L_IS_UnityDemo` (at World Scale 1.0).
6. Cancel mid-job. The notification shows failed, and the editor is fine.
7. Re-run into the same folder. The window offers in-editor mode, and the run completes without errors.
8. Optional: try another Unity kit (Built-in or HDRP shaders). Check `report.json` → `failed` and `warnings`.
9. Delete the test folders you don't want to keep (Content Browser → Delete).
10. **Characters:** recompile (new C++), then Scan + Migrate `Assets/CityActionTPSGameKit`.
    - `Characters/` has one skeleton per rig. Meshes on the same rig share it (the Skeleton column in the Content Browser shows the same asset).
    - Open the `A_*` clips: they play on the character with no T-pose and no drift.
    - Open `IK_<Rig>`: it has a retarget root and chains.
    - Drop `BP_CAT_AdvancedTPSPlayer` / `BP_CAT_EnemyShooter` in a level:
      - the materials are right
      - the character faces the actor's +X arrow
      - it plays its idle in the viewport
      - weapons sit in the hand
    - Check `report.json` → `characters`, `skeletons`, `failed`.
