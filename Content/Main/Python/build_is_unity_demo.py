"""
build_is_unity_demo.py  --  rebuild the Unity demo scene "Indian Street - modular city.unity" in Unreal,
mobile-first, as /Game/Marketplace/IndianStreet_UE/Maps/L_IS_UnityDemo.

Needs the kit imported first (import_indian_street.py). Reads the .unity YAML (read-only), resolves every prefab
instance / loose mesh to world transforms + per-slot material overrides, and writes them as instanced batches:
  one AHVInstancedBlockout (HISM, transforms saved on the actor) per (mesh, material overrides, mirrored)
  -> ~200 batches instead of ~8000 actors; per-batch cull distance by piece size; shadows only from big pieces.
Mirrored Unity pieces (negative scale) go in their own batch whose actor is mirrored (-1 X scale), because an
instanced component culls all its instances one way and mirrored instances would render inside-out.

Run with the editor CLOSED (~1-2 min):
  "C:\\Program Files\\Epic Games\\UE_5.6\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe" "D:\\Naresh\\UnrealProject\\GTAIndia\\GTAIndia.uproject"
      -run=pythonscript -script="D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/build_is_unity_demo.py" -unattended -nosplash -nullrhi
Output: Saved/IndianStreet/unity_demo_report.json + "IS_DEMO" log lines.
"""
import collections
import json
import os
import re
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys._is_import_as_lib = True
import import_indian_street as isi  # noqa: E402  (parsers, transform maths, paths)

SCENE = os.path.join(isi.SRC, "Scenes", "Indian Street - modular city.unity")
MAP_PATH = isi.MAP_DIR + "/L_IS_UnityDemo"
FBX_ROOT_FID = "-8679921383154817045"       # Unity's fileID for a model prefab's root Transform

# mobile tuning (plan v4 §5): cull small things early, shadows only from big ones
CULL_SMALL_CM, CULL_MEDIUM_CM = 3500.0, 7000.0   # max piece size < 100 cm / < 400 cm ; bigger = never culled
SHADOW_MIN_CM = 300.0
# The kit is authored ~15% small for a 180 cm character (rickshaw 150 cm tall, moped seat ~64 cm, Unity scene
# places everything at scale 1). Uniform world scale about the origin; override with --scale=1.2 etc.
WORLD_SCALE = next((float(a.split("=")[1]) for a in sys.argv if a.startswith("--scale=")), 1.15)


def ue(trs):
    t, q, s = isi.unity_to_ue(trs)
    k = WORLD_SCALE
    return ((t[0] * k, t[1] * k, t[2] * k), q, (s[0] * k, s[1] * k, s[2] * k))

EAL = unreal.EditorAssetLibrary
REPORT = collections.Counter()
NOTES = []


def log(m):
    unreal.log("IS_DEMO " + m)


def note(m):
    NOTES.append(m)
    unreal.log_warning("IS_DEMO " + m)


# ------------------------------------------------------------------ Unity data
class Kit(object):
    """Unity-side lookups shared with the importer: guid -> file, fileID -> FBX node, mesh/MI asset paths."""

    def __init__(self):
        self.guids = isi.build_guid_map()
        self.name_by_guid = dict((g, os.path.basename(p)) for g, p in self.guids.items())
        self.mats = isi.parse_materials(self.guids)
        self.mat_by_guid = dict((m["guid"], n) for n, m in self.mats.items())
        self.fbx_nodes, self.fbx_stem = {}, {}
        for p in isi.glob.glob(os.path.join(isi.MODELS, "*.fbx")):
            g = re.search(r"guid: (\w+)", isi.read(p + ".meta")).group(1)
            self.fbx_nodes[g] = isi.fbx_models(p)
            self.fbx_stem[g] = os.path.splitext(os.path.basename(p))[0]
        self.prefab_docs = {}
        self.fid_node = {}
        refs = collections.defaultdict(set)
        for p in isi.glob.glob(os.path.join(isi.MODELS, "Prefabs", "*.prefab")):
            d = isi.yaml_docs(isi.read(p))
            self.prefab_docs[p] = d
            gos = dict((fid, re.search(r"m_Name: (.*)", b).group(1).strip()) for fid, (c, b, s) in d.items() if c == 1 and not s)
            for fid, (c, b, s) in d.items():
                if c == 33:
                    m = re.search(r"m_GameObject: \{fileID: (-?\d+)\}.*?m_Mesh: \{fileID: (-?\d+), guid: (\w+)", b, re.S)
                    if m:
                        refs[m.group(3)].add((m.group(2), isi.STRIP_SUFFIX.sub("", gos.get(m.group(1), ""))))
        for g, rs in refs.items():
            names = set(m["name"] for m in self.fbx_nodes.get(g, {}).values())
            for fid, go in rs:
                if go in names:
                    self.fid_node[(g, fid)] = go
            left_f = set(f for f, _ in rs if (g, f) not in self.fid_node)
            left_n = names - set(v for (gg, _), v in self.fid_node.items() if gg == g)
            if len(left_f) == 1 and len(left_n) == 1:
                self.fid_node[(g, left_f.pop())] = left_n.pop()
        self._mesh, self._mi = {}, {}

    def mesh(self, fbx_guid, node):
        """Same naming rule as isi.import_fbx: asset '<Fbx>_<Node>' (UE may sanitise the node part)."""
        if fbx_guid not in self._mesh:
            stem = self.fbx_stem.get(fbx_guid)
            folder = isi.MESH_DIR + "/" + isi.safe(stem or "?")
            found = {}
            if stem and EAL.does_directory_exist(folder):
                for a in EAL.list_assets(folder, recursive=False):
                    o = EAL.load_asset(a)
                    if isinstance(o, unreal.StaticMesh):
                        n = o.get_name()
                        found[n[len(stem) + 1:] if n.startswith(stem + "_") else n] = o
            self._mesh[fbx_guid] = found
        found = self._mesh[fbx_guid]
        return found.get(node) or found.get(isi.safe(node or ""))

    def node_for(self, fbx_guid, fid, go_name):
        n = self.fid_node.get((fbx_guid, fid))
        if n:
            return n
        names = set(m["name"] for m in self.fbx_nodes.get(fbx_guid, {}).values())
        base = re.sub(r"( \(\d+\))?( \d+)?$", "", go_name or "")
        base = re.sub(r"( \(\d+\))$", "", base)
        if base in names:
            return base
        near = sorted(n for n in names if n.startswith(base + "_"))   # e.g. Scaffolding_board -> Scaffolding_board_1
        if near:
            REPORT["meshes guessed by name prefix (Unity sub-mesh id unknown)"] += 1
            return near[0]
        return None

    def mi(self, unity_mat):
        if unity_mat not in self._mi:
            n = "MI_" + isi.safe(unity_mat[2:] if unity_mat.startswith("M_") else unity_mat)
            p = isi.MAT_DIR + "/" + n
            self._mi[unity_mat] = EAL.load_asset(p) if EAL.does_asset_exist(p) else None
        return self._mi[unity_mat]


def parse_mods(body):
    """PrefabInstance modifications -> {target_fid: {propertyPath: (value, objectRef guid)}}."""
    mods = collections.defaultdict(dict)
    for tgt, path, val, ref in re.findall(
            r"- target: \{fileID: (-?\d+), guid: \w+,\s*type: \d+\}\n\s+propertyPath: '?([^'\n]+)'?\n\s+value: ([^\n]*)\n\s+objectReference: \{fileID: -?\d+(?:, guid: (\w+))?", body):
        mods[tgt][path] = (val.strip(), ref)
    return mods


def trs_with_mods(trs, m):
    if not m:
        return trs
    (t, q, s) = trs

    def g(k, dv):
        v = m.get(k)
        try:
            return float(v[0]) if v else dv
        except ValueError:
            return dv
    return ((g("m_LocalPosition.x", t[0]), g("m_LocalPosition.y", t[1]), g("m_LocalPosition.z", t[2])),
            (g("m_LocalRotation.x", q[0]), g("m_LocalRotation.y", q[1]), g("m_LocalRotation.z", q[2]), g("m_LocalRotation.w", q[3])),
            (g("m_LocalScale.x", s[0]), g("m_LocalScale.y", s[1]), g("m_LocalScale.z", s[2])))


def mats_with_mods(mguids, renderer_mods, kit):
    out = [kit.mat_by_guid.get(x) for x in mguids]
    for path, (val, ref) in (renderer_mods or {}).items():
        mm = re.match(r"m_Materials\.Array\.data\[(\d+)\]", path)
        if mm and ref:
            i = int(mm.group(1))
            while len(out) <= i:
                out.append(None)
            out[i] = kit.mat_by_guid.get(ref)
    return out


def expand_prefab(path, mods, kit, depth=0):
    """Parts of one prefab instance relative to its root: [(mesh, [unity mats], trs, go_name)] (+ root trs)."""
    d = kit.prefab_docs[path]
    tfs, gos, active, mfs, mrs, pis = {}, {}, {}, {}, {}, []
    for fid, (c, b, s) in d.items():
        if c == 1 and not s:
            gos[fid] = re.search(r"m_Name: (.*)", b).group(1).strip()
            active[fid] = "m_IsActive: 0" not in b
        elif c == 4 and not s:
            go = re.search(r"m_GameObject: \{fileID: (-?\d+)", b).group(1)
            tfs[fid] = {"go": go, "father": re.search(r"m_Father: \{fileID: (-?\d+)", b).group(1),
                        "trs": (isi.vec(b, "m_LocalPosition") or (0, 0, 0), isi.vec(b, "m_LocalRotation", "xyzw") or (0, 0, 0, 1),
                                isi.vec(b, "m_LocalScale") or (1, 1, 1))}
        elif c == 33:
            m = re.search(r"m_GameObject: \{fileID: (-?\d+)\}.*?m_Mesh: \{fileID: (-?\d+), guid: (\w+)", b, re.S)
            if m:
                mfs[m.group(1)] = (m.group(2), m.group(3))
        elif c == 23:
            go = re.search(r"m_GameObject: \{fileID: (-?\d+)", b).group(1)
            blk = re.search(r"m_Materials:\n((?:\s+- \{[^}]*\}\n)*)", b)
            mrs[go] = (fid, re.findall(r"guid: (\w+)", blk.group(1)) if blk else [])
        elif c == 1001:
            pis.append(b)
    for gid in gos:
        v = mods.get(gid, {}).get("m_IsActive")
        if v:
            active[gid] = v[0] != "0"
    root_tf = next((k for k, v in tfs.items() if v["father"] == "0"), None)
    root_trs = trs_with_mods(tfs[root_tf]["trs"], mods.get(root_tf)) if root_tf else isi.IDENTITY

    def rel(tid):
        trs, chain = isi.IDENTITY, []
        while tid in tfs and tid != root_tf:
            chain.append(tid)
            tid = tfs[tid]["father"]
        for t in reversed(chain):
            trs = isi.compose(trs, trs_with_mods(tfs[t]["trs"], mods.get(t)))
        return trs

    def is_active(tid):
        while tid in tfs:
            if not active.get(tfs[tid]["go"], True):
                return False
            tid = tfs[tid]["father"]
        return True
    tf_by_go = dict((v["go"], k) for k, v in tfs.items())
    parts = []
    for go, (fid, g) in mfs.items():
        tid = tf_by_go.get(go)
        if not is_active(tid):
            REPORT["inactive parts skipped"] += 1
            continue
        node = kit.node_for(g, fid, gos.get(go))
        rfid, mg = mrs.get(go, (None, []))
        parts.append((kit.mesh(g, node) if node else None, mats_with_mods(mg, mods.get(rfid), kit), rel(tid), gos.get(go)))
    for b in pis:   # nested prefab instances inside this prefab (Big_garbage caps)
        src = kit.guids.get(re.search(r"m_SourcePrefab: \{fileID: -?\d+, guid: (\w+)", b).group(1))
        parent = re.search(r"m_TransformParent: \{fileID: (-?\d+)", b).group(1)
        if src and src.endswith(".prefab"):
            sub_root, sub_parts = expand_prefab(src, parse_mods(b), kit, depth + 1)
            base = isi.compose(rel(parent), sub_root) if parent in tfs else sub_root
            parts += [(m, ml, isi.compose(base, t), n) for m, ml, t, n in sub_parts]
    return root_trs, parts


def expand_fbx(fbx_path, mods, kit):
    g = re.search(r"guid: (\w+)", isi.read(fbx_path + ".meta")).group(1)
    models = kit.fbx_nodes[g]
    root_trs = trs_with_mods(isi.IDENTITY, mods.get(FBX_ROOT_FID))
    other = [t for t in mods if t != FBX_ROOT_FID and any(k.startswith("m_Local") for k in mods[t])]
    if other:
        REPORT["fbx child transform overrides ignored"] += len(other)

    def world(mid):
        m = models[mid]
        loc = isi.fbx_local_to_unity(m)
        return isi.compose(world(m["parent"]), loc) if m["parent"] else loc
    return root_trs, [(kit.mesh(g, m["name"]), None, world(mid), m["name"]) for mid, m in models.items()]


# ------------------------------------------------------------------ scene
def collect_scene(kit):
    docs = isi.yaml_docs(isi.read(SCENE))
    tfs, stripped, gos, pis, mfs, mrs = {}, {}, {}, {}, {}, {}
    for fid, (c, b, s) in docs.items():
        if c == 4 and s:
            pi = re.search(r"m_PrefabInstance: \{fileID: (-?\d+)", b).group(1)
            src = re.search(r"m_CorrespondingSourceObject: \{fileID: (-?\d+)", b).group(1)
            stripped[fid] = (pi, src)
        elif c == 4:
            tfs[fid] = {"go": re.search(r"m_GameObject: \{fileID: (-?\d+)", b).group(1),
                        "father": re.search(r"m_Father: \{fileID: (-?\d+)", b).group(1),
                        "trs": (isi.vec(b, "m_LocalPosition") or (0, 0, 0), isi.vec(b, "m_LocalRotation", "xyzw") or (0, 0, 0, 1),
                                isi.vec(b, "m_LocalScale") or (1, 1, 1))}
        elif c == 1 and not s:
            gos[fid] = (re.search(r"m_Name: (.*)", b).group(1).strip(), "m_IsActive: 0" not in b)
        elif c == 1001:
            pis[fid] = b
        elif c == 33 and not s:
            m = re.search(r"m_GameObject: \{fileID: (-?\d+)\}.*?m_Mesh: \{fileID: (-?\d+), guid: (\w+)", b, re.S)
            if m:
                mfs[m.group(1)] = (m.group(2), m.group(3))
        elif c == 23 and not s:
            go = re.search(r"m_GameObject: \{fileID: (-?\d+)", b).group(1)
            blk = re.search(r"m_Materials:\n((?:\s+- \{[^}]*\}\n)*)", b)
            mrs[go] = re.findall(r"guid: (\w+)", blk.group(1)) if blk else []

    pi_cache = {}

    def pi_data(pid):
        if pid not in pi_cache:
            b = pis[pid]
            src = kit.guids.get(re.search(r"m_SourcePrefab: \{fileID: -?\d+, guid: (\w+)", b).group(1))
            mods = parse_mods(b)
            parent = re.search(r"m_TransformParent: \{fileID: (-?\d+)", b).group(1)
            hidden = any(v.get("m_IsActive", ("1",))[0] == "0" for v in mods.values())
            if src and src.endswith(".prefab"):
                root_trs, parts = expand_prefab(src, mods, kit)
            elif src and src.lower().endswith(".fbx"):
                root_trs, parts = expand_fbx(src, mods, kit)
            else:
                root_trs, parts = isi.IDENTITY, []
                note("prefab instance %s: unknown source" % pid)
            pi_cache[pid] = {"src": os.path.basename(src or "?"), "parent": parent, "root": root_trs, "parts": parts,
                             "hidden": hidden}
        return pi_cache[pid]

    world_cache, active_cache = {}, {}

    def world(tid):
        """Unity world TRS of a transform id (regular, stripped or '0')."""
        if tid == "0" or not tid:
            return isi.IDENTITY
        if tid in world_cache:
            return world_cache[tid]
        if tid in tfs:
            w = isi.compose(world(tfs[tid]["father"]), tfs[tid]["trs"])
        elif tid in stripped:
            pid, src_fid = stripped[tid]
            d = pi_data(pid)
            w = pi_world(pid)
            if src_fid not in (FBX_ROOT_FID,):
                REPORT["children parented inside a prefab (placed at its root)"] += 1
        else:
            w = isi.IDENTITY
        world_cache[tid] = w
        return w

    def pi_world(pid):
        d = pi_data(pid)
        return isi.compose(world(d["parent"]), d["root"])

    def active(tid):
        if tid in active_cache:
            return active_cache[tid]
        if tid == "0" or not tid:
            r = True
        elif tid in tfs:
            r = gos.get(tfs[tid]["go"], ("", True))[1] and active(tfs[tid]["father"])
        elif tid in stripped:
            d = pi_data(stripped[tid][0])
            r = not d["hidden"] and active(d["parent"])
        else:
            r = True
        active_cache[tid] = r
        return r

    def top_group(tid):
        name = "Misc"
        for _ in range(64):
            if tid in tfs:
                go = gos.get(tfs[tid]["go"], ("?", True))[0]
                if tfs[tid]["father"] == "0":
                    return name
                if go not in ("Geometry",):
                    name = go
                tid = tfs[tid]["father"]
            elif tid in stripped:
                tid = pi_data(stripped[tid][0])["parent"]
            else:
                break
        return name

    out = []        # (mesh, [unity mats], ue trs, group, source)
    for pid in pis:
        d = pi_data(pid)
        if d["hidden"] or not active(d["parent"]):
            REPORT["hidden instances skipped"] += 1
            continue
        w = pi_world(pid)
        grp = top_group(d["parent"])
        REPORT["prefab instances"] += 1
        for mesh, ml, rel, name in d["parts"]:
            if not mesh:
                REPORT["parts without mesh"] += 1
                note("%s: part %s has no imported mesh" % (d["src"], name))
                continue
            out.append((mesh, ml, ue(isi.compose(w, rel)), grp, d["src"]))
    for go, (fid, g) in mfs.items():          # loose meshes placed straight in the scene
        tid = next((k for k, v in tfs.items() if v["go"] == go), None)
        if not tid or not active(tid):
            continue
        node = kit.node_for(g, fid, gos.get(go, ("", True))[0])
        mesh = kit.mesh(g, node) if node else None
        if not mesh:
            note("loose GO %s: mesh not resolved" % gos.get(go, ("?",))[0])
            REPORT["parts without mesh"] += 1
            continue
        REPORT["loose meshes"] += 1
        out.append((mesh, [kit.mat_by_guid.get(x) for x in mrs.get(go, [])], ue(world(tid)), top_group(tid), "loose"))
    sun = None
    for tid, v in tfs.items():
        if gos.get(v["go"], ("",))[0] == "Directional Light":
            sun = world(tid)
    return out, sun


# ------------------------------------------------------------------ build
def mirror_x(t, q, s):
    """Instance in a (-1,1,1)-scaled actor: L = M * W (M = mirror X, its own inverse)."""
    return ((-t[0], t[1], t[2]), (q[0], -q[1], -q[2], q[3]), (-s[0], s[1], s[2]))


def build(items, sun_trs, kit):
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if EAL.does_asset_exist(MAP_PATH):
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        if world and world.get_path_name().split(".")[0] == MAP_PATH:
            level.load_level(isi.MAP_PATH)     # deleting the open level crashes the editor -> leave it first
        EAL.delete_asset(MAP_PATH)
    if not level.new_level(MAP_PATH):
        raise RuntimeError("could not create " + MAP_PATH)

    groups = collections.OrderedDict()
    lo = [1e9, 1e9, 1e9]; hi = [-1e9, -1e9, -1e9]
    for mesh, ml, (t, q, s), grp, src in items:
        neg = s[0] * s[1] * s[2] < 0
        defaults = [m.material_interface for m in mesh.get_editor_property("static_materials")]
        over = []
        for i, um in enumerate(ml or []):
            mi = kit.mi(um) if um else None
            over.append(mi.get_path_name() if (mi and i < len(defaults) and defaults[i] != mi) else "")
        key = (mesh.get_path_name(), tuple(over), neg)
        g = groups.setdefault(key, {"mesh": mesh, "over": over, "neg": neg, "xf": [], "grp": collections.Counter()})
        if neg:
            t, q, s = mirror_x(t, q, s)
        g["xf"].append(unreal.Transform(location=unreal.Vector(*t), rotation=unreal.Quat(*q).rotator(), scale=unreal.Vector(*s)))
        g["grp"][grp] += 1
        for i in range(3):
            v = t[i] if not neg or i else -t[i]
            lo[i] = min(lo[i], v); hi[i] = max(hi[i], v)

    draws, tris = 0, 0
    for (mpath, over, neg), g in groups.items():
        mesh = g["mesh"]
        size = max(isi.mesh_size(mesh))
        a = actors.spawn_actor_from_class(unreal.HVInstancedBlockout, unreal.Vector(0, 0, 0), unreal.Rotator())
        if neg:
            a.set_actor_scale3d(unreal.Vector(-1, 1, 1))
        a.set_editor_property("mesh", mesh)
        a.set_editor_property("cull_distance", CULL_SMALL_CM if size < 100 else CULL_MEDIUM_CM if size < 400 else 0.0)
        a.set_editor_property("instances", g["xf"])
        a.rebuild()
        batch = a.get_editor_property("batch")
        for i, p in enumerate(g["over"]):          # per-slot Unity material swaps (wall colours etc.)
            if p:
                batch.set_material(i, unreal.load_asset(p))
        batch.set_editor_property("cast_shadow", size >= SHADOW_MIN_CM)
        grp = g["grp"].most_common(1)[0][0]
        a.set_actor_label("%s%s_x%d" % (mesh.get_name(), "_M" if neg else "", len(g["xf"])))
        a.set_folder_path(unreal.Name("UnityDemo/" + grp))
        n_sec = len(mesh.get_editor_property("static_materials"))
        draws += n_sec
        tris += isi.mesh_tris(mesh) * len(g["xf"])
        REPORT["instances"] += len(g["xf"])
    REPORT["batches"] = len(groups)

    # lighting / sky: movable sun (1 CSM cascade) + skylight, no baking needed
    if sun_trs:
        q = sun_trs[1]
        f = isi.qrot(q, (0, 0, 1))                       # Unity light shines along local +Z
        rot = unreal.MathLibrary.make_rot_from_x(unreal.Vector(-f[0], f[2], f[1]))
    else:
        rot = unreal.Rotator(pitch=-50, yaw=35, roll=0)
    sun = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 2000), rot)
    lc = sun.light_component
    lc.set_mobility(unreal.ComponentMobility.MOVABLE)
    lc.set_editor_property("intensity", 6.0)
    lc.set_editor_property("atmosphere_sun_light", True)
    lc.set_editor_property("dynamic_shadow_cascades", 1)
    lc.set_editor_property("dynamic_shadow_distance_movable_light", 4000.0)
    sky = actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 1500), unreal.Rotator())
    sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    atm = actors.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), unreal.Rotator())
    cx, cy = (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2
    refl = actors.spawn_actor_from_class(unreal.SphereReflectionCapture, unreal.Vector(cx, cy, 600), unreal.Rotator())
    refl.capture_component.set_editor_property("influence_radius", max(hi[0] - lo[0], hi[1] - lo[1]) * 0.75)
    for x in (sun, sky, atm, refl):
        x.set_folder_path(unreal.Name("UnityDemo/Lighting"))
    nav = actors.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(cx, cy, (lo[2] + hi[2]) / 2), unreal.Rotator())
    nav.set_actor_scale3d(unreal.Vector((hi[0] - lo[0]) / 200 + 2, (hi[1] - lo[1]) / 200 + 2, max((hi[2] - lo[2]) / 200, 2) + 2))
    nav.set_folder_path(unreal.Name("UnityDemo/Gameplay"))

    # PlayerStart on the road tile nearest the middle
    best = None
    for mesh, ml, (t, q, s), grp, src in items:
        if mesh.get_name().endswith(("_Concrete_road", "_Road")):
            dist = (t[0] - cx) ** 2 + (t[1] - cy) ** 2
            if best is None or dist < best[0]:
                best = (dist, t)
    ps = best[1] if best else (cx, cy, 0)
    a = actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(ps[0], ps[1], ps[2] + 120), unreal.Rotator())
    a.set_folder_path(unreal.Name("UnityDemo/Gameplay"))
    level.save_current_level()
    return {"draw_calls_all_batches_no_culling": draws, "tris_all_instances_lod0": tris,
            "bounds_m": [round((hi[i] - lo[i]) / 100, 1) for i in range(3)]}


def main():
    if not EAL.does_directory_exist(isi.MESH_DIR):
        raise RuntimeError("run import_indian_street.py first")
    kit = Kit()
    items, sun = collect_scene(kit)
    log("resolved %d mesh instances" % len(items))
    if "--collect-only" in sys.argv:      # dry run: parse + resolve, no level touched
        stats = {"unique_mesh_material_combos": len(set((m.get_path_name(), tuple(ml or [])) for m, ml, _t, _g, _s in items))}
    else:
        stats = build(items, sun, kit)
    rep = {"counts": dict(REPORT), "stats": stats, "notes": sorted(set(NOTES))}
    with open(os.path.join(isi.SAVED, "unity_demo_report.json"), "w", encoding="utf-8") as f:
        json.dump(rep, f, indent=1)
    log("DONE scale %.2f %s %s -> %s" % (WORLD_SCALE, dict(REPORT), stats, MAP_PATH))


main()
