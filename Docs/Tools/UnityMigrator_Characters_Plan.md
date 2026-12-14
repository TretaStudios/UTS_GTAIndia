# Unity Migrator: characters (skeletal meshes), plan (2026-12-07)

**Status:** approved and **built** (`unity_migrator/characters.py` + `UnityMigratorEditorLibrary`). The handover is in `UnityMigrator.md` → *Characters*. The asset names differ slightly from the plan below: the skeleton keeps UE's own name `SK_<fbx>_Skeleton` (no `SKEL_` rename, so no redirectors are left behind). *Max Bone Influences* was dropped, because the FBX importer has no option for it.

## User decisions
1. **Skeleton:** each character keeps its own rig. FBX files whose bone hierarchy is the same **share one skeleton**, so no extra skeleton is made per character. A different rig gets its own skeleton, as usual.
2. **Animations:** the takes inside FBX files are imported as AnimSequences on the matching skeleton, and must play correctly in the editor. Unity `.anim` clips are reported, not converted.
3. **Retarget:** create an IK Rig per new skeleton, with no automatic retargeting.
4. **Prefabs:** character prefabs become a character Blueprint.

## Pipeline (new stage "Characters", after Meshes)
1. **Detect skinned FBX:**
   - The binary FBX has `Deformer`/`Cluster` nodes, or
   - a prefab or scene uses it in a `SkinnedMeshRenderer` (class 137).
   - Anim-only FBX files have bones and takes but no mesh, e.g. Unity's `Hero@Walk.fbx` naming.
2. **Bone signature:**
   - Read the `LimbNode` models and their parent links from the binary FBX, using the same parser as the pivot fix.
   - The signature is the sorted list of (bone, parent) pairs.
   - FBX files with the same signature form a **rig group**.
3. **Import order per group:**
   - The first mesh FBX creates `SKEL_<Group>` and `PHYS_<Char>`.
   - Every other mesh FBX in the group imports with `skeleton = SKEL_<Group>`.
   - If UE rejects the skeleton (bone mismatch), it falls back to its own skeleton and logs a warning.
   - Anim-only FBX files import onto their group's skeleton.
4. **Import settings:**
   - Legacy FbxFactory.
   - **No pivot re-serialise**, because that would break the bind pose.
   - Scale comes from the `.fbx.meta` (`globalScale`, `useFileScale`).
   - Import animations is on; morph targets are on.
   - Bone influences are capped at 4 for mobile.
   - Materials use the same mapping as static meshes (SkinnedMeshRenderer `m_Materials`, then the meta, then the name).
5. **Animation check:** every new AnimSequence must use the skeleton of its mesh. It's opened in the report with its frame count, and an empty or broken take is flagged.
6. **IK Rig:** `IK_<Skeleton>`. The retarget root is a guess (hips/pelvis), and chains come from UE 5.6's auto-generate (`IKRigController.apply_auto_generated_retarget_definition`). If auto-generate fails, a warning is logged.
7. **Character Blueprint `BP_<PREFIX>_<Char>`:**
   - an Actor with a SkeletalMeshComponent, Unity's per-slot material swaps, and an AnimSequence preview (Animation Mode = Single Node, first idle-like take)
   - child static meshes (props, weapons) attached to the bone their Unity parent object is named after (socket name), with the local offset converted
8. **Mobile (postprocess in the editor):** skeletal LODs through the Skeletal Mesh Reduction plugin if it's enabled; otherwise a warning. Textures use the existing caps.
9. **Report:** a `characters` section with each mesh, its rig group, bones, tris, materials, anims and skeleton shared/own. `.anim`, Animator controllers and Humanoid avatars are listed under skipped.

## UI
In step 2 a new tickbox, **Characters**, plus options **Share Skeletons** (on), **Import Animations** (on), **Create IK Rig** (on) and **Max Bone Influences** (4).

## Not in scope
Unity `.anim`/Humanoid clip conversion, Animator state machines → AnimBP, auto-retarget, cloth, blend shapes driven by curves.

## Test (Collection project)
1. Run a kit with 2+ characters on the same rig: there's **one** `SKEL_`, and every mesh uses it.
2. Run a kit with a different rig: there's a second skeleton.
3. Open each AnimSequence: it plays on the mesh with no T-pose or offset.
4. Open the `IK_` rig: it has chains and a retarget root.
5. Drop `BP_<PREFIX>_<Char>` in a level: it has the right materials, attached props sit on the hand or head, and it animates in the editor.
