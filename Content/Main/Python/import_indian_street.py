"""
import_indian_street.py  --  Unity "Indian Street - Modular City" -> Unreal (re-runnable).

Reads the Unity pack (read-only) and builds /Game/Marketplace/IndianStreet_UE/:
  Textures/  T_<png>         (normal = Normalmap + green flip, MetallicSmoothness = linear, capped by MaxTextureSize)
  Materials/ M_IS_Opaque / M_IS_Masked / M_IS_TwoSided / M_IS_Translucent + MI_<unity mat>
  Meshes/<Fbx>/<node>        (one static mesh per FBX node, pivot = node origin, lightmap UVs, no Nanite)
  Prefabs/   BP_IS_<prefab>  (Unity prefabs with 2+ mesh parts, transforms from the prefab YAML)
  Maps/      L_IS_Showcase   (every mesh + prefab BP on a grid, labelled)

Run with the editor CLOSED (headless):
  "C:\\Program Files\\Epic Games\\UE_5.6\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe" "D:\\Naresh\\UnrealProject\\GTAIndia\\GTAIndia.uproject"
      -run=pythonscript -script="D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/import_indian_street.py" -unattended -nosplash -nullrhi
Flags (append inside the -script quotes):
  --reimport-textures   re-import PNGs that already exist (default: keep, only re-apply settings)
  --reimport-meshes     re-import FBX that already have meshes
  --rebuild-masters     delete + rebuild the 4 master materials
  --rebuild-prefabs     delete + recreate BP_IS_* (default: keep the asset, rebuild its mesh components)
  --no-map              skip L_IS_Showcase
  --postprocess         collision + LODs only. Needs the OPEN editor (StaticMeshEditorSubsystem does not exist
                        in the commandlet):  ue_remote.py run Content/Main/Python/import_indian_street.py --postprocess
Outputs: Saved/IndianStreet/materials.json, prefabs.json, report.json  (+ "IS_IMPORT" lines in the log).

Unity -> UE axis note (verified from the FBX: Y-up, front +Z, cm):
  Unity imports FBX as u = (-fx, fy, fz)/100, UE as (fx, fz, fy)  =>  UE = (-ux, uz, uy)*100,
  quat (x,y,z,w) -> (-x, z, y, w), scale (sx,sy,sz) -> (sx, sz, sy).
"""
import glob
import json
import math
import os
import re
import struct
import sys

import unreal

# ------------------------------------------------------------------ config
SRC = r"D:\Naresh\UnityProject\Collection\Assets\India City Kit\Indian Street - Modular City"
MODELS = os.path.join(SRC, "Models")
DEST = "/Game/Marketplace/IndianStreet_UE"
TEX_DIR, MAT_DIR, MESH_DIR, PREFAB_DIR, MAP_DIR = (DEST + "/" + d for d in ("Textures", "Materials", "Meshes", "Prefabs", "Maps"))
MAP_PATH = MAP_DIR + "/L_IS_Showcase"
SAVED = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "IndianStreet")

MAX_TEX = 1024          # plan v4 §5: world textures <= 1024
MAX_TEX_PROP = 512      # small props <= 512
PROP_TEX_KEYS = ("rubbish", "fruit_table", "pot_", "building_props", "street_props_2", "clothes", "shrub", "shurb", "blurb")
LOD_TRI_THRESHOLD = 2000
LOD_STEPS = [(1.0, 1.0), (0.5, 0.35), (0.25, 0.12)]     # (percent triangles, screen size)
TINY_NO_COLLISION_CM = 40.0                               # props smaller than this get no collision

# Collision class per FBX (default "box"); node overrides below.
COMPLEX_FBX = {"Buildings_1", "Buildings_2", "Road", "Windows", "Scaffolding"}
NONE_FBX = {"Decals", "Road_decals", "Road_lines", "Street_Banner", "Blurb"}
NODE_COLLISION = {
    "Door_frame_1": "complex", "Door_frame_2": "complex", "Door_frame_3": "complex",
    "Stairs": "complex", "Electric_wires": "none", "Tree_leaves": "none", "SM_Shrub_2_leaves": "none",
    "Fruits_1": "none", "Fruits_2": "none", "Cloth_1": "none", "Cloth_2": "none", "Cloth_3": "none", "Carpet": "none",
}
# Last-resort FBX material name -> Unity .mat when no prefab / meta / name match decides it.
MAT_NAME_FALLBACK = {"M_Fruit_Table": "M_Fruit_table", "M_Shrub_2_leaves": "M_Shurb_leaves",
                     "M_Shrub_2_tree": "Shrub_tree", "M_Crack": "Road_decal", "Material": "M_Fruit_table"}

ARGS = set(a for a in sys.argv[1:] if a.startswith("--"))
REIMPORT_TEX = "--reimport-textures" in ARGS
REIMPORT_MESH = "--reimport-meshes" in ARGS
REBUILD_MASTERS = "--rebuild-masters" in ARGS
REBUILD_PREFABS = "--rebuild-prefabs" in ARGS   # delete + recreate BP_IS_* (breaks placed copies in other levels)
POSTPROCESS = "--postprocess" in ARGS     # collision + LODs only (needs the open editor, see below)
NO_MAP = "--no-map" in ARGS or POSTPROCESS

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def smsub():
    """StaticMeshEditorSubsystem (collision, LODs). It is NOT created in the -run=pythonscript commandlet
    (and the deprecated EditorStaticMeshLibrary silently no-ops there), so those steps run in the open
    editor:  ue_remote.py run Content/Main/Python/import_indian_street.py --postprocess"""
    return unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)

REPORT = {"imported": {}, "skipped": [], "failed": [], "warnings": [], "meshes": {}, "prefabs": {}}


def log(msg):
    unreal.log("IS_IMPORT " + msg)


def warn(msg):
    REPORT["warnings"].append(msg)
    unreal.log_warning("IS_IMPORT " + msg)


def fail(msg):
    REPORT["failed"].append(msg)
    unreal.log_error("IS_IMPORT " + msg)


def count(kind, n=1):
    REPORT["imported"][kind] = REPORT["imported"].get(kind, 0) + n


def safe(name):
    return re.sub(r"[^A-Za-z0-9_]", "_", name)


# ------------------------------------------------------------------ Unity YAML
def read(path):
    with open(path, encoding="utf-8", errors="ignore") as f:
        return f.read()


def build_guid_map():
    out = {}
    for meta in glob.glob(os.path.join(SRC, "**", "*.meta"), recursive=True):
        m = re.search(r"guid: (\w+)", read(meta)[:400])
        if m:
            out[m.group(1)] = meta[:-5]
    return out


def yaml_docs(text):
    """{fileID: (classID, body, stripped)} for one Unity YAML file."""
    out = {}
    for m in re.finditer(r"^--- !u!(\d+) &(-?\d+)( stripped)?[^\n]*\n(.*?)(?=^--- |\Z)", text, re.S | re.M):
        out[m.group(2)] = (int(m.group(1)), m.group(4), bool(m.group(3)))
    return out


def vec(body, key, comps="xyz", default=0.0):
    m = re.search(key + r": \{([^}]*)\}", body)
    if not m:
        return None
    d = dict((k.strip(), float(v)) for k, v in (p.split(":") for p in m.group(1).split(",")))
    return tuple(d.get(c, default) for c in comps)


def srgb_to_linear(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def parse_materials(guids):
    mats = {}
    for path in sorted(glob.glob(os.path.join(MODELS, "Materials", "*.mat"))):
        t = read(path)
        name = os.path.basename(path)[:-4]
        fl = dict((k, float(v)) for k, v in re.findall(r"- (_\w+): (-?[\d.]+(?:e-?\d+)?)\n", t))
        tex = {}
        for m in re.finditer(r"- (_\w+):\n\s+m_Texture: \{fileID: -?\d+(?:, guid: (\w+))?[^\n]*\n\s+m_Scale: \{x: ([^,]+), y: ([^}]+)\}\n\s+m_Offset: \{x: ([^,]+), y: ([^}]+)\}", t):
            slot, g = m.group(1), m.group(2)
            if slot not in ("_BaseMap", "_BumpMap", "_MetallicGlossMap", "_EmissionMap") or not g:
                continue
            p = guids.get(g)
            if not p or not os.path.exists(p):
                warn("material %s: %s texture guid %s missing from the pack -> ignored" % (name, slot, g))
                continue
            tex[slot] = {"file": os.path.basename(p), "tiling": [float(m.group(3)), float(m.group(4))],
                         "offset": [float(m.group(5)), float(m.group(6))]}
        kw = re.findall(r"^  - (_\w+)$", t, re.M)
        bc = vec(t, "_BaseColor", "rgba", 1.0) or (1, 1, 1, 1)
        ec = vec(t, "_EmissionColor", "rgba", 0.0) or (0, 0, 0, 1)
        surface = int(fl.get("_Surface", 0))
        clip = int(fl.get("_AlphaClip", 0))
        two_sided = int(fl.get("_Cull", 2)) == 0
        kind = "translucent" if surface == 1 else ("twosided" if two_sided else ("masked" if clip else "opaque"))
        mats[name] = {
            "kind": kind, "textures": tex, "base_color": list(bc), "emission_color": list(ec),
            "emission": "_EMISSION" in kw, "smoothness": fl.get("_Smoothness", 0.5), "metallic": fl.get("_Metallic", 0.0),
            "cutoff": fl.get("_Cutoff", 0.5), "surface": surface, "alpha_clip": clip, "double_sided": two_sided,
            "guid": re.search(r"guid: (\w+)", read(path + ".meta")).group(1),
        }
    return mats


# ------------------------------------------------------------------ minimal binary FBX reader (node names + local transforms)
def fbx_models(path):
    b = open(path, "rb").read()
    big = struct.unpack_from("<I", b, 23)[0] >= 7500

    def prop(o):
        t = chr(b[o]); o += 1
        if t in "YCILFD":
            f = {"Y": "<h", "C": "<?", "I": "<i", "L": "<q", "F": "<f", "D": "<d"}[t]
            return struct.unpack_from(f, b, o)[0], o + struct.calcsize(f)
        if t in "SR":
            n = struct.unpack_from("<I", b, o)[0]; o += 4
            return (b[o:o + n].decode("latin1") if t == "S" else None), o + n
        n, enc, clen = struct.unpack_from("<III", b, o)
        return None, o + 12 + clen

    def node(o):
        if big:
            end, np_, _pl = struct.unpack_from("<QQQ", b, o); o += 24
        else:
            end, np_, _pl = struct.unpack_from("<III", b, o); o += 12
        nl = b[o]; o += 1
        if end == 0:
            return None, o
        name = b[o:o + nl].decode("latin1"); o += nl
        props = []
        for _ in range(np_):
            v, o = prop(o); props.append(v)
        kids = []
        while o < end:
            k, o = node(o)
            if k is None:
                break
            kids.append(k)
        return (name, props, kids), end

    o, top = 27, []
    while o < len(b) - 200:
        n, o = node(o)
        if n is None:
            break
        top.append(n)
    objs = next(n for n in top if n[0] == "Objects")[2]
    conns = next(n for n in top if n[0] == "Connections")[2]
    models = {}
    for m in objs:
        if m[0] != "Model":
            continue
        p70 = {}
        for pp in (k for k in m[2] if k[0] == "Properties70"):
            for p in pp[2]:
                p70[p[1][0]] = p[1][4:]
        models[m[1][0]] = {"name": m[1][1].split("\x00")[0], "t": p70.get("Lcl Translation", [0, 0, 0]),
                           "r": p70.get("Lcl Rotation", [0, 0, 0]), "s": p70.get("Lcl Scaling", [1, 1, 1]),
                           "parent": None, "has_extra": any(k in p70 for k in ("PreRotation", "GeometricTranslation", "GeometricRotation"))}
    for c in conns:
        if c[1][0] == "OO" and c[1][1] in models and c[1][2] in models:
            models[c[1][1]]["parent"] = c[1][2]
    return models


# ------------------------------------------------------------------ FBX copy with zeroed node transforms (pivot + axis fix)
# UE's legacy importer with transform_vertex_to_absolute OFF ignores the scene axis conversion, import_rotation
# and even GeometricRotation (tested: doors came in 212 cm along Y, roads vertical). With it ON the axis is
# right but every piece keeps its offset inside the FBX. So we write a copy (Saved/IndianStreet/fbx_fixed) with
# each mesh Model's Lcl Translation/Rotation/Scaling removed and import that in absolute mode: pivot = node
# origin, Z-up, vertices at UE (fx, fz, fy) -- the same mapping the prefab transforms use.
# The Unity source is never modified.


def fbx_write_axis_fixed(src, dst):
    b = open(src, "rb").read()
    ver = struct.unpack_from("<I", b, 23)[0]
    big = ver >= 7500
    hdr = 25 if big else 13

    def skip_prop(o):
        t = chr(b[o]); o += 1
        if t in "YCILFD":
            return o + {"Y": 2, "C": 1, "I": 4, "L": 8, "F": 4, "D": 8}[t]
        if t in "SR":
            return o + 4 + struct.unpack_from("<I", b, o)[0]
        return o + 12 + struct.unpack_from("<III", b, o)[2]

    def read_node(o):
        end, np_, _pl = struct.unpack_from("<QQQ" if big else "<III", b, o)
        o += hdr - 1
        nl = b[o]; o += 1
        if end == 0:
            return None, o
        name = b[o:o + nl]; o += nl
        p0 = o
        for _ in range(np_):
            o = skip_prop(o)
        node = {"name": name, "np": np_, "props": b[p0:o], "kids": [], "null": False}
        while o < end:
            k, o2 = read_node(o)
            if k is None:
                node["null"] = True
                o = o2
                break
            node["kids"].append(k); o = o2
        return node, end

    def s_prop(s):
        e = s.encode("latin1")
        return b"S" + struct.pack("<I", len(e)) + e

    def str_props(raw):
        out, o = [], 0
        while o < len(raw):
            t = chr(raw[o])
            if t == "S":
                n = struct.unpack_from("<I", raw, o + 1)[0]
                out.append(raw[o + 5:o + 5 + n].decode("latin1")); o += 5 + n
            else:
                break
        return out

    o, top = 27, []
    while True:
        n, o = read_node(o)
        if n is None:
            break
        top.append(n)
    footer = b[o:]
    changed = 0
    for n in top:
        if n["name"] != b"Objects":
            continue
        for m in n["kids"]:
            sp = str_props(m["props"][9:]) if m["name"] == b"Model" else []     # skip 'L' + int64 id
            if m["name"] != b"Model" or len(sp) < 2 or sp[1] != "Mesh":
                continue
            p70 = next((k for k in m["kids"] if k["name"] == b"Properties70"), None)
            if p70 is None:
                p70 = {"name": b"Properties70", "np": 0, "props": b"", "kids": [], "null": True}
                m["kids"].insert(0, p70); m["null"] = True
            # drop the node's local TRS (defaults = identity): in absolute import each piece then sits at its
            # own origin, while the root axis conversion (Y-up -> Z-up) still applies.
            p70["kids"] = [k for k in p70["kids"] if str_props(k["props"])[:1] not in (
                ["Lcl Translation"], ["Lcl Rotation"], ["Lcl Scaling"], ["PreRotation"], ["PostRotation"])]
            p70["null"] = True
            changed += 1

    out = bytearray(b[:27])

    def write(node):
        start = len(out)
        out.extend(b"\0" * (hdr - 1))
        out.append(len(node["name"])); out.extend(node["name"]); out.extend(node["props"])
        for k in node["kids"]:
            write(k)
        if node["kids"] or node["null"]:
            out.extend(b"\0" * hdr)
        struct.pack_into("<QQQ" if big else "<III", out, start, len(out), node["np"], len(node["props"]))
    for n in top:
        write(n)
    out.extend(b"\0" * hdr)
    # footer: id(16) + 4 zero, pad to 16, version, 120 zero, magic(16) -> rebuild the padding for the new length
    fid = footer[:16]
    rest = footer[20:].lstrip(b"\0")
    out.extend(fid); out.extend(b"\0" * 4)
    pad = ((len(out) + 15) & ~15) - len(out)
    out.extend(b"\0" * (pad if pad else 16))
    out.extend(rest)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "wb") as f:
        f.write(out)
    return changed


# ------------------------------------------------------------------ quaternion helpers (x, y, z, w)
def qmul(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def qrot(q, v):
    x, y, z, w = qmul(qmul(q, (v[0], v[1], v[2], 0.0)), (-q[0], -q[1], -q[2], q[3]))
    return (x, y, z)


def qaxis(axis, deg):
    h = math.radians(deg) / 2
    s = math.sin(h)
    return (axis[0] * s, axis[1] * s, axis[2] * s, math.cos(h))


def compose(parent, child):
    """Unity-space TRS composition: (t, q, s)."""
    pt, pq, ps = parent; ct, cq, cs = child
    st = (ps[0] * ct[0], ps[1] * ct[1], ps[2] * ct[2])
    r = qrot(pq, st)
    return ((pt[0] + r[0], pt[1] + r[1], pt[2] + r[2]), qmul(pq, cq), (ps[0] * cs[0], ps[1] * cs[1], ps[2] * cs[2]))


IDENTITY = ((0.0, 0.0, 0.0), (0.0, 0.0, 0.0, 1.0), (1.0, 1.0, 1.0))


def unity_to_ue(trs):
    t, q, s = trs
    return ((-t[0] * 100, t[2] * 100, t[1] * 100), (-q[0], q[2], q[1], q[3]), (s[0], s[2], s[1]))


def fbx_local_to_unity(m):
    """FBX (RH, Y-up, cm, Euler XYZ) local -> Unity local (mirror X, metres)."""
    t = m["t"]; r = m["r"]; s = m["s"]
    q = qmul(qmul(qaxis((0, 0, 1), r[2]), qaxis((0, 1, 0), r[1])), qaxis((1, 0, 0), r[0]))
    return ((-t[0] / 100, t[1] / 100, t[2] / 100), (q[0], -q[1], -q[2], q[3]), tuple(s))


# ------------------------------------------------------------------ prefabs
STRIP_SUFFIX = re.compile(r" \(\d+\)$")


def parse_prefab(path, guids):
    """Returns {"parts": [(go_name, mesh_fileid, mesh_guid, [mat guids], unity_trs)], "refs": [(fid, guid, go_name)],
    "nested": [(src_path, parent_transform_id, local_trs)], "lights": n} with trs relative to the prefab root."""
    d = yaml_docs(read(path))
    gos, tfs, mfs, mrs, pis = {}, {}, {}, {}, []
    lights = 0
    for fid, (cid, body, stripped) in d.items():
        if cid == 1:
            gos[fid] = re.search(r"m_Name: (.*)", body).group(1).strip()
        elif cid == 4:
            go = re.search(r"m_GameObject: \{fileID: (-?\d+)", body)
            father = re.search(r"m_Father: \{fileID: (-?\d+)", body)
            pi = re.search(r"m_PrefabInstance: \{fileID: (-?\d+)", body)
            tfs[fid] = {"go": go.group(1) if go else None, "father": father.group(1) if father else "0",
                        "stripped": stripped, "pi": pi.group(1) if pi else "0",
                        "trs": (vec(body, "m_LocalPosition") or (0, 0, 0), vec(body, "m_LocalRotation", "xyzw") or (0, 0, 0, 1),
                                vec(body, "m_LocalScale") or (1, 1, 1))}
        elif cid == 33:
            m = re.search(r"m_GameObject: \{fileID: (-?\d+)\}.*?m_Mesh: \{fileID: (-?\d+), guid: (\w+)", body, re.S)
            if m:
                mfs[m.group(1)] = (m.group(2), m.group(3))
        elif cid == 23:
            go = re.search(r"m_GameObject: \{fileID: (-?\d+)", body).group(1)
            blk = re.search(r"m_Materials:\n((?:\s+- \{[^}]*\}\n)*)", body)
            mrs[go] = re.findall(r"guid: (\w+)", blk.group(1)) if blk else []
        elif cid == 108:
            lights += 1
        elif cid == 1001:
            src = re.search(r"m_SourcePrefab: \{fileID: -?\d+, guid: (\w+)", body).group(1)
            parent = re.search(r"m_TransformParent: \{fileID: (-?\d+)", body).group(1)
            mods = dict(re.findall(r"propertyPath: (m_Local(?:Position|Rotation|Scale)\.[xyzw])\n\s+value: (\S+)", body))

            def g(k, dv):
                return float(mods.get(k, dv))
            trs = ((g("m_LocalPosition.x", 0), g("m_LocalPosition.y", 0), g("m_LocalPosition.z", 0)),
                   (g("m_LocalRotation.x", 0), g("m_LocalRotation.y", 0), g("m_LocalRotation.z", 0), g("m_LocalRotation.w", 1)),
                   (g("m_LocalScale.x", 1), g("m_LocalScale.y", 1), g("m_LocalScale.z", 1)))
            pis.append((guids.get(src), parent, trs))
    tf_by_go = {v["go"]: k for k, v in tfs.items() if v["go"]}

    def world(tf_id):
        trs = IDENTITY
        chain = []
        while tf_id and tf_id != "0" and tf_id in tfs:
            chain.append(tfs[tf_id])
            tf_id = tfs[tf_id]["father"]
        # the root's own transform is the prefab origin -> drop it
        for t in reversed(chain[:-1]):
            trs = compose(trs, t["trs"])
        return trs

    parts, refs = [], []
    for go, (fid, g) in mfs.items():
        name = gos.get(go, "?")
        refs.append((fid, g, name))
        parts.append((name, fid, g, mrs.get(go, []), world(tf_by_go.get(go))))
    nested = []
    for src, parent, trs in pis:
        base = IDENTITY if parent == "0" else world(parent)
        if parent != "0" and parent in tfs and tfs[parent]["father"] == "0":
            base = IDENTITY
        nested.append((src, compose(base, trs) if parent != "0" else IDENTITY))
    return {"parts": parts, "refs": refs, "nested": nested, "lights": lights}


# ------------------------------------------------------------------ texture import
def classify_textures(mats):
    role = {}
    opaque_only = {}
    for mname, m in mats.items():
        for slot, info in m["textures"].items():
            f = info["file"]
            r = {"_BumpMap": "normal", "_MetallicGlossMap": "linear", "_EmissionMap": "emissive"}.get(slot, "albedo")
            role.setdefault(f, r)
            if slot == "_BaseMap":
                opaque_only[f] = opaque_only.get(f, True) and m["kind"] == "opaque"
    return role, opaque_only


def tex_asset_name(png):
    return "T_" + safe(os.path.splitext(png)[0])


def import_textures(mats):
    role, opaque_only = classify_textures(mats)
    pngs = sorted(p for p in glob.glob(os.path.join(MODELS, "Textures", "*.png")))
    for ext in ("*.exr", "*.hdr"):
        for p in glob.glob(os.path.join(SRC, "**", ext), recursive=True):
            REPORT["skipped"].append("texture %s (Unity lighting/sky)" % os.path.basename(p))
    tasks, out = [], {}
    for p in pngs:
        name = tex_asset_name(os.path.basename(p))
        path = TEX_DIR + "/" + name
        out[os.path.basename(p)] = path
        if EAL.does_asset_exist(path) and not REIMPORT_TEX:
            continue
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", p)
        t.set_editor_property("destination_path", TEX_DIR)
        t.set_editor_property("destination_name", name)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", False)
        tasks.append(t)
    if tasks:
        log("importing %d textures..." % len(tasks))
        asset_tools.import_asset_tasks(tasks)
    for png, path in out.items():
        tex = EAL.load_asset(path)
        if not tex:
            fail("texture import failed: " + png)
            continue
        low = png.lower()
        r = role.get(png) or ("normal" if "_normal" in low else "linear" if "metallicsmoothness" in low else
                              "emissive" if "_emission" in low else "albedo")
        cap = MAX_TEX_PROP if any(k in low for k in PROP_TEX_KEYS) else MAX_TEX
        if r == "normal":
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("flip_green_channel", True)     # Unity normals are OpenGL (Y+), UE is DirectX (Y-)
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
        elif r == "linear":
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
            tex.set_editor_property("srgb", False)                  # R = metallic, A = smoothness
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_SPECULAR)
        else:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
            tex.set_editor_property("srgb", True)
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
            if r == "albedo" and opaque_only.get(png, False):
                tex.set_editor_property("compression_no_alpha", True)  # alpha unused on opaque mats -> smaller ASTC
        tex.set_editor_property("max_texture_size", cap)
        EAL.save_loaded_asset(tex, False)
        count("textures")
    return out


# ------------------------------------------------------------------ materials
def _expr(m, cls, x, y):
    return MEL.create_material_expression(m, cls, x, y)


def build_master(name, blend, two_sided, translucent, defaults):
    path = MAT_DIR + "/" + name
    if EAL.does_asset_exist(path):
        if not REBUILD_MASTERS:
            return EAL.load_asset(path)
        EAL.delete_asset(path)
    m = asset_tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", blend)
    m.set_editor_property("two_sided", two_sided)
    if translucent:
        m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)

    def tex_param(pname, x, y, sampler, default):
        e = _expr(m, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
        e.set_editor_property("parameter_name", pname)
        e.set_editor_property("sampler_type", sampler)
        e.set_editor_property("texture", default)
        return e

    def scalar(pname, val, x, y):
        e = _expr(m, unreal.MaterialExpressionScalarParameter, x, y)
        e.set_editor_property("parameter_name", pname); e.set_editor_property("default_value", val)
        return e

    def vector(pname, val, x, y):
        e = _expr(m, unreal.MaterialExpressionVectorParameter, x, y)
        e.set_editor_property("parameter_name", pname); e.set_editor_property("default_value", unreal.LinearColor(*val))
        return e

    def switch(pname, x, y):
        e = _expr(m, unreal.MaterialExpressionStaticSwitchParameter, x, y)
        e.set_editor_property("parameter_name", pname); e.set_editor_property("default_value", False)
        return e

    def mul(a, ao, b, bo, x, y):
        e = _expr(m, unreal.MaterialExpressionMultiply, x, y)
        MEL.connect_material_expressions(a, ao, e, "A"); MEL.connect_material_expressions(b, bo, e, "B")
        return e

    C = MEL.connect_material_expressions
    P = unreal.MaterialProperty
    base = tex_param("BaseColorTex", -900, -300, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, defaults["white"])
    tint = vector("BaseColorTint", (1, 1, 1, 1), -900, -80)
    MEL.connect_material_property(mul(base, "RGB", tint, "", -500, -300), "", P.MP_BASE_COLOR)
    if blend != unreal.BlendMode.BLEND_OPAQUE:
        a = mul(base, "A", tint, "A", -500, -150)
        MEL.connect_material_property(a, "", P.MP_OPACITY if translucent else P.MP_OPACITY_MASK)
    # normal
    sw_n = switch("UseNormalMap", -300, 0)
    ntex = tex_param("NormalTex", -900, 80, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, defaults["normal"])
    flat = _expr(m, unreal.MaterialExpressionConstant3Vector, -600, 260)
    flat.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 1))
    C(ntex, "RGB", sw_n, "True"); C(flat, "", sw_n, "False")
    MEL.connect_material_property(sw_n, "", P.MP_NORMAL)
    # metallic / smoothness (URP: metal = MS.R, smooth = MS.A * _Smoothness; no map -> scalars)
    ms = tex_param("MetallicSmoothnessTex", -900, 360, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, defaults["linear"])
    met = scalar("Metallic", 0.0, -900, 600)
    smo = scalar("Smoothness", 0.5, -900, 680)
    sw_m = switch("UseMSMap", -300, 380)
    C(ms, "R", sw_m, "True"); C(met, "", sw_m, "False")
    MEL.connect_material_property(sw_m, "", P.MP_METALLIC)
    sw_s = switch("UseMSMap", -300, 560)
    C(mul(ms, "A", smo, "", -550, 520), "", sw_s, "True"); C(smo, "", sw_s, "False")
    rough = _expr(m, unreal.MaterialExpressionOneMinus, -100, 560)
    C(sw_s, "", rough, "")
    MEL.connect_material_property(rough, "", P.MP_ROUGHNESS)
    # emission (URP: EmissionMap * EmissionColor)
    etex = tex_param("EmissiveTex", -900, 780, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, defaults["white"])
    ecol = vector("EmissiveColor", (0, 0, 0, 1), -900, 1000)
    sw_e = switch("UseEmissiveMap", -300, 800)
    C(mul(etex, "RGB", ecol, "", -550, 800), "", sw_e, "True"); C(ecol, "", sw_e, "False")
    MEL.connect_material_property(mul(sw_e, "", scalar("EmissiveStrength", 1.0, -550, 1000), "", -100, 820), "", P.MP_EMISSIVE_COLOR)
    MEL.layout_material_expressions(m)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m, False)
    count("master materials")
    return m


def build_materials(mats, tex_paths):
    linear_default = next((EAL.load_asset(p) for f, p in sorted(tex_paths.items()) if "MetallicSmoothness" in f), None)
    defaults = {"white": unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"),
                "normal": unreal.load_asset("/Engine/EngineMaterials/DefaultNormal"),
                "linear": linear_default}
    B = unreal.BlendMode
    masters = {
        "opaque": build_master("M_IS_Opaque", B.BLEND_OPAQUE, False, False, defaults),
        "masked": build_master("M_IS_Masked", B.BLEND_MASKED, False, False, defaults),
        "twosided": build_master("M_IS_TwoSided", B.BLEND_MASKED, True, False, defaults),
        "translucent": build_master("M_IS_Translucent", B.BLEND_TRANSLUCENT, False, True, defaults),
    }
    out = {}
    for name, m in mats.items():
        mi_name = "MI_" + safe(name[2:] if name.startswith("M_") else name)
        path = MAT_DIR + "/" + mi_name
        mi = EAL.load_asset(path) if EAL.does_asset_exist(path) else asset_tools.create_asset(
            mi_name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        if not mi:
            fail("could not create " + mi_name)
            continue
        MEL.set_material_instance_parent(mi, masters[m["kind"]])
        MEL.clear_all_material_instance_parameters(mi)
        bc = m["base_color"]
        MEL.set_material_instance_vector_parameter_value(mi, "BaseColorTint", unreal.LinearColor(
            srgb_to_linear(bc[0]), srgb_to_linear(bc[1]), srgb_to_linear(bc[2]), bc[3]))
        MEL.set_material_instance_scalar_parameter_value(mi, "Metallic", m["metallic"])
        MEL.set_material_instance_scalar_parameter_value(mi, "Smoothness", m["smoothness"])
        tx = m["textures"]

        def tex(slot):
            p = tex_paths.get(tx[slot]["file"]) if slot in tx else None
            return EAL.load_asset(p) if p else None
        t = tex("_BaseMap")
        if t:
            MEL.set_material_instance_texture_parameter_value(mi, "BaseColorTex", t)
        t = tex("_BumpMap")
        MEL.set_material_instance_static_switch_parameter_value(mi, "UseNormalMap", bool(t))
        if t:
            MEL.set_material_instance_texture_parameter_value(mi, "NormalTex", t)
        t = tex("_MetallicGlossMap")
        MEL.set_material_instance_static_switch_parameter_value(mi, "UseMSMap", bool(t))
        if t:
            MEL.set_material_instance_texture_parameter_value(mi, "MetallicSmoothnessTex", t)
        if m["emission"]:
            ec = m["emission_color"]
            MEL.set_material_instance_vector_parameter_value(mi, "EmissiveColor", unreal.LinearColor(
                srgb_to_linear(ec[0]), srgb_to_linear(ec[1]), srgb_to_linear(ec[2]), 1.0))
            t = tex("_EmissionMap")
            MEL.set_material_instance_static_switch_parameter_value(mi, "UseEmissiveMap", bool(t))
            if t:
                MEL.set_material_instance_texture_parameter_value(mi, "EmissiveTex", t)
        if m["kind"] in ("masked", "twosided"):
            ov = mi.get_editor_property("base_property_overrides")
            ov.set_editor_property("override_opacity_mask_clip_value", True)
            ov.set_editor_property("opacity_mask_clip_value", m["cutoff"])
            mi.set_editor_property("base_property_overrides", ov)
        for slot, info in tx.items():
            if info["tiling"] != [1.0, 1.0] or info["offset"] != [0.0, 0.0]:
                warn("material %s %s has tiling/offset %s/%s (not applied)" % (name, slot, info["tiling"], info["offset"]))
        MEL.update_material_instance(mi)
        EAL.save_loaded_asset(mi, False)
        out[name] = mi
        count("material instances")
    return out


# ------------------------------------------------------------------ meshes
def fbx_import_options():
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("automated_import_should_detect_type", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    d = ui.get_editor_property("static_mesh_import_data")
    d.set_editor_property("combine_meshes", False)               # one asset per FBX node
    d.set_editor_property("transform_vertex_to_absolute", True)   # node TRS already zeroed in the fbx_fixed copy
    d.set_editor_property("bake_pivot_in_vertex", False)
    d.set_editor_property("convert_scene", True)
    d.set_editor_property("convert_scene_unit", False)           # file is already cm
    d.set_editor_property("generate_lightmap_u_vs", True)
    d.set_editor_property("auto_generate_collision", False)
    d.set_editor_property("build_nanite", False)
    d.set_editor_property("remove_degenerates", True)
    d.set_editor_property("reorder_material_to_fbx_order", True)
    d.set_editor_property("one_convex_hull_per_ucx", True)
    return ui      # axis: see fbx_write_axis_fixed (import_rotation is ignored in non-absolute mode)


def import_fbx(fbx_path):
    stem = os.path.splitext(os.path.basename(fbx_path))[0]
    folder = MESH_DIR + "/" + safe(stem)
    existing = [a for a in EAL.list_assets(folder, recursive=False) if EAL.does_asset_exist(a)] if EAL.does_directory_exist(folder) else []
    if existing and REIMPORT_MESH:
        # a reimport keeps the asset's stored FBX import data (new options ignored) -> delete and import fresh.
        # Prefab BPs + the showcase are rebuilt later in this run; other levels re-link by path on reload.
        for a in existing:
            EAL.delete_asset(a)
        existing = []
    if not existing:
        fixed = os.path.join(SAVED, "fbx_fixed", os.path.basename(fbx_path))
        n_fixed = fbx_write_axis_fixed(fbx_path, fixed)
        if not n_fixed:
            warn("%s: no mesh nodes got the axis fix" % stem)
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", fixed)
        t.set_editor_property("destination_path", folder)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", False)
        t.set_editor_property("options", fbx_import_options())
        asset_tools.import_asset_tasks([t])
        if not t.get_editor_property("imported_object_paths"):
            fail("FBX import produced nothing: " + os.path.basename(fbx_path))
    meshes = {}
    for a in EAL.list_assets(folder, recursive=False):
        o = EAL.load_asset(a)
        if isinstance(o, unreal.StaticMesh):
            n = o.get_name()        # legacy importer names assets "<Fbx>_<Node>"
            meshes[n[len(stem) + 1:] if n.startswith(stem + "_") else n] = o
    return stem, meshes


def mesh_tris(mesh):
    try:
        return int(mesh.get_num_triangles(0))
    except Exception:
        return -1


def mesh_size(mesh):
    e = mesh.get_bounds().box_extent
    return (e.x * 2, e.y * 2, e.z * 2)


def mesh_origin(mesh):
    o = mesh.get_bounds().origin
    return (o.x, o.y, o.z)


def set_collision(mesh, kind):
    sm_sub = smsub()
    sm_sub.remove_collisions(mesh)
    body = mesh.get_editor_property("body_setup")
    if kind == "complex":
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    elif kind == "box":
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
        sm_sub.add_simple_collisions(mesh, unreal.ScriptCollisionShapeType.BOX)
    else:   # none: no simple shapes + simple-as-complex => nothing to hit
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)


def set_lods(mesh):
    opts = unreal.EditorScriptingMeshReductionOptions()
    opts.set_editor_property("auto_compute_lod_screen_size", False)
    steps = []
    for pct, scr in LOD_STEPS:
        s = unreal.EditorScriptingMeshReductionSettings()
        s.set_editor_property("percent_triangles", pct)
        s.set_editor_property("screen_size", scr)
        steps.append(s)
    opts.set_editor_property("reduction_settings", steps)
    return smsub().set_lods(mesh, opts)


# ------------------------------------------------------------------ main
def main():
    if not os.path.isdir(MODELS):
        raise RuntimeError("Unity source not found: " + MODELS)
    os.makedirs(SAVED, exist_ok=True)
    cvar = "Interchange.FeatureFlags.Import.FBX"
    old_fbx_flag = unreal.SystemLibrary.get_console_variable_bool_value(cvar)
    unreal.SystemLibrary.execute_console_command(None, cvar + " 0")   # legacy FbxFactory honours FbxImportUI below
    try:
        run()
    finally:
        unreal.SystemLibrary.execute_console_command(None, "%s %d" % (cvar, 1 if old_fbx_flag else 0))


def run():
    guids = build_guid_map()
    name_by_guid = dict((g, os.path.basename(p)) for g, p in guids.items())

    # 1) Unity materials -> json
    mats = parse_materials(guids)
    for sky in glob.glob(os.path.join(MODELS, "Materials", "Skybox", "*.mat")):
        REPORT["skipped"].append("material %s (Unity skybox)" % os.path.basename(sky))
    mat_by_guid = dict((m["guid"], n) for n, m in mats.items())
    with open(os.path.join(SAVED, "materials.json"), "w", encoding="utf-8") as f:
        json.dump(mats, f, indent=1)
    log("parsed %d Unity materials" % len(mats))

    # 2) FBX nodes + prefabs
    fbx_files = sorted(glob.glob(os.path.join(MODELS, "*.fbx")))
    fbx_nodes, fbx_meta_mats = {}, {}
    for p in fbx_files:
        g = re.search(r"guid: (\w+)", read(p + ".meta")).group(1)
        fbx_nodes[g] = fbx_models(p)
        ext = re.findall(r"name: (.+)\n\s+second: \{fileID: \d+, guid: (\w+)", read(p + ".meta"))
        fbx_meta_mats[g] = dict((n.strip(), mat_by_guid.get(mg)) for n, mg in ext if mat_by_guid.get(mg))
    prefabs = {}
    for p in sorted(glob.glob(os.path.join(MODELS, "Prefabs", "*.prefab"))):
        prefabs[os.path.basename(p)[:-7]] = parse_prefab(p, guids)
    # resolve mesh fileID -> FBX node name (by GameObject name, then by elimination)
    fid_node = {}
    for g, models in fbx_nodes.items():
        names = set(m["name"] for m in models.values())
        refs = set()
        for pf in prefabs.values():
            for fid, mg, go in pf["refs"]:
                if mg == g:
                    refs.add((fid, STRIP_SUFFIX.sub("", go)))
        for fid, go in refs:
            if go in names:
                fid_node[(g, fid)] = go
        left_f = set(fid for fid, _ in refs if (g, fid) not in fid_node)
        left_n = names - set(v for (gg, _), v in fid_node.items() if gg == g)
        if len(left_f) == 1 and len(left_n) == 1:
            fid_node[(g, left_f.pop())] = left_n.pop()
        for fid in left_f:
            warn("could not resolve mesh %s in %s" % (fid, name_by_guid.get(g)))
    # Unity materials per FBX node, from prefab MeshRenderers (first prefab wins; conflicts reported)
    node_mats = {}
    for pname, pf in sorted(prefabs.items()):
        for go, fid, g, mguids, _trs in pf["parts"]:
            node = fid_node.get((g, fid))
            if not node:
                continue
            ml = [mat_by_guid.get(x) for x in mguids]
            key = (g, node)
            if key not in node_mats or STRIP_SUFFIX.sub("", go) == pname:
                if key in node_mats and node_mats[key] != ml:
                    warn("node %s: prefab %s uses %s, mesh default was %s" % (node, pname, ml, node_mats[key]))
                node_mats[key] = ml
    with open(os.path.join(SAVED, "prefabs.json"), "w", encoding="utf-8") as f:
        json.dump(dict((k, {"parts": [(go, fid_node.get((g, fid)), name_by_guid.get(g), [mat_by_guid.get(x) for x in ml], trs)
                                      for go, fid, g, ml, trs in v["parts"]],
                            "nested": [(os.path.basename(s or "?"), trs) for s, trs in v["nested"]], "lights": v["lights"]})
                       for k, v in prefabs.items()), f, indent=1)
    log("parsed %d prefabs, %d FBX" % (len(prefabs), len(fbx_files)))

    # 3) textures + 4) materials
    tex_paths = import_textures(mats)
    mi = build_materials(mats, tex_paths)
    lower_mats = dict((n.lower(), n) for n in mats)

    # 5) meshes
    mesh_by_node = {}
    for p in fbx_files:
        g = re.search(r"guid: (\w+)", read(p + ".meta")).group(1)
        stem, meshes = import_fbx(p)
        log("%s -> %d meshes" % (stem, len(meshes)))
        for mname, mesh in meshes.items():
            mesh_by_node[(g, mname)] = mesh
            slots = mesh.get_editor_property("static_materials")
            pref = node_mats.get((g, mname))
            if pref is not None and len(pref) != len(slots):
                warn("%s: prefab has %d materials, mesh has %d slots -> using slot names" % (mname, len(pref), len(slots)))
                pref = None
            assigned = []
            for i, s in enumerate(slots):
                slot = str(s.get_editor_property("material_slot_name"))
                um = (pref[i] if pref else None) or fbx_meta_mats.get(g, {}).get(slot) or lower_mats.get(slot.lower()) \
                    or MAT_NAME_FALLBACK.get(slot)
                if um and um in mi:
                    mesh.set_material(i, mi[um])
                    assigned.append(um)
                else:
                    fail("%s/%s slot %d '%s': no Unity material found" % (stem, mname, i, slot))
                    assigned.append(None)
            size = mesh_size(mesh)
            coll = NODE_COLLISION.get(mname) or ("complex" if stem in COMPLEX_FBX else "none" if stem in NONE_FBX else "box")
            if coll == "box" and max(size) < TINY_NO_COLLISION_CM:
                coll = "none"
            tris = mesh_tris(mesh)
            lods = "pending"
            if smsub():
                set_collision(mesh, coll)
                lods = 1
                if tris > LOD_TRI_THRESHOLD:
                    try:
                        lods = set_lods(mesh)
                    except Exception as e:
                        warn("LOD gen failed for %s: %s" % (mname, e))
                    if lods < 2:
                        warn("LOD gen returned %s for %s" % (lods, mname))
            else:
                REPORT["postprocess_pending"] = True
            EAL.save_loaded_asset(mesh, False)
            REPORT["meshes"][stem + "/" + mname] = {"tris": tris, "sections": len(slots), "materials": assigned,
                                                    "size_cm": [round(v) for v in size],
                                                    "origin_cm": [round(v) for v in mesh_origin(mesh)],
                                                    "collision": coll, "lods": lods}
            count("meshes")

    # 6) prefab Blueprints (2+ mesh parts)
    sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    SDL = unreal.SubobjectDataBlueprintFunctionLibrary
    guid_of_path = dict((p, g) for g, p in guids.items())

    def flatten(pf_name, pf, base):
        parts = []
        for go, fid, g, mguids, trs in pf["parts"]:
            parts.append((go, mesh_by_node.get((g, fid_node.get((g, fid)))), [mat_by_guid.get(x) for x in mguids], compose(base, trs)))
        for src, trs in pf["nested"]:
            w = compose(base, trs)
            if src and src.endswith(".prefab"):
                child = os.path.basename(src)[:-7]
                parts += flatten(child, prefabs[child], w)
            elif src and src.lower().endswith(".fbx"):
                g = guid_of_path.get(src)
                models = fbx_nodes.get(g, {})

                def fworld(mid):
                    m = models[mid]
                    loc = fbx_local_to_unity(m)
                    return compose(fworld(m["parent"]), loc) if m["parent"] else loc
                for mid, m in models.items():
                    if m["has_extra"]:
                        warn("%s: FBX node %s has pivots/pre-rotation (ignored)" % (pf_name, m["name"]))
                    parts.append((m["name"], mesh_by_node.get((g, m["name"])), None, compose(w, fworld(mid))))
        return parts

    if not NO_MAP and EAL.does_asset_exist(MAP_PATH):
        EAL.delete_asset(MAP_PATH)
    for pname, pf in sorted(prefabs.items()):
        if POSTPROCESS:
            break
        parts = flatten(pname, pf, IDENTITY)
        if pf["lights"]:
            REPORT["skipped"].append("prefab %s: %d Light component(s) (mobile budget: add lights by hand)" % (pname, pf["lights"]))
        if len(parts) < 2:
            continue
        bp_name = "BP_IS_" + safe(pname)
        bp_path = PREFAB_DIR + "/" + bp_name
        if REBUILD_PREFABS and EAL.does_asset_exist(bp_path):
            EAL.delete_asset(bp_path)
        if EAL.does_asset_exist(bp_path):      # keep the asset (levels may reference it), rebuild its components
            bp = EAL.load_asset(bp_path)
            handles = sub.k2_gather_subobject_data_for_blueprint(bp)
            old = [h for h in handles[1:] if isinstance(SDL.get_object(SDL.get_data(h)), unreal.StaticMeshComponent)]
            if old:                 # keep DefaultSceneRoot, drop only mesh parts
                sub.delete_subobjects(handles[0], old, bp)
        else:
            fac = unreal.BlueprintFactory()
            fac.set_editor_property("parent_class", unreal.Actor)
            bp = asset_tools.create_asset(bp_name, PREFAB_DIR, unreal.Blueprint, fac)
        handles = sub.k2_gather_subobject_data_for_blueprint(bp)
        root = handles[1] if len(handles) > 1 else handles[0]     # [actor, DefaultSceneRoot]
        used = {}
        n_ok = 0
        for go, mesh, mlist, trs in parts:
            if not mesh:
                fail("prefab %s: part %s has no imported mesh" % (pname, go))
                continue
            t, q, s = unity_to_ue(trs)
            h, _ = sub.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=root, new_class=unreal.StaticMeshComponent,
                                                                      blueprint_context=bp))
            cname = safe(STRIP_SUFFIX.sub("", go))
            used[cname] = used.get(cname, 0) + 1
            sub.rename_subobject(h, unreal.Text(cname if used[cname] == 1 else "%s_%d" % (cname, used[cname])))
            comp = SDL.get_object(SDL.get_data(h))
            comp.set_editor_property("static_mesh", mesh)
            comp.set_editor_property("relative_location", unreal.Vector(*t))
            comp.set_editor_property("relative_rotation", unreal.Quat(*q).rotator())
            comp.set_editor_property("relative_scale3d", unreal.Vector(*s))
            if mlist:
                for i, um in enumerate(mlist):
                    if um and um in mi and i < len(mesh.get_editor_property("static_materials")) and mesh.get_material(i) != mi[um]:
                        comp.set_material(i, mi[um])
            n_ok += 1
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        EAL.save_loaded_asset(bp, False)
        REPORT["prefabs"][bp_name] = n_ok
        count("prefab blueprints")
    single = [n for n, pf in prefabs.items() if len(flatten(n, pf, IDENTITY)) == 1]
    REPORT["single_mesh_prefabs"] = len(single)

    # 7) showcase map
    if not NO_MAP:
        build_showcase(mesh_by_node, fbx_files)

    EAL.save_directory(DEST, only_if_is_dirty=True, recursive=True)
    with open(os.path.join(SAVED, "report.json"), "w", encoding="utf-8") as f:
        json.dump(REPORT, f, indent=1)
    log("DONE imported=%s skipped=%d failed=%d warnings=%d -> %s" % (
        REPORT["imported"], len(REPORT["skipped"]), len(REPORT["failed"]), len(REPORT["warnings"]), os.path.join(SAVED, "report.json")))


def build_showcase(mesh_by_node, fbx_files):
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level.new_level(MAP_PATH):
        fail("could not create " + MAP_PATH)
        return

    def label(text, x, y):
        a = actors.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(x, y - 60, 5), unreal.Rotator(pitch=90, yaw=180, roll=0))
        a.text_render.set_editor_property("text", text)
        a.text_render.set_editor_property("world_size", 22)
        a.text_render.set_editor_property("text_render_color", unreal.Color(20, 20, 20, 255))
        a.set_folder_path("Labels")

    rows = []
    for p in fbx_files:
        stem = os.path.splitext(os.path.basename(p))[0]
        items = sorted(((n, m) for (g, n), m in mesh_by_node.items()
                        if m.get_path_name().startswith(MESH_DIR + "/" + safe(stem) + "/")), key=lambda x: x[0])
        rows.append((stem, [(n, m, None) for n, m in items]))
    bps = sorted(EAL.list_assets(PREFAB_DIR, recursive=False)) if EAL.does_directory_exist(PREFAB_DIR) else []
    rows.append(("Prefabs", [(a.split(".")[-1], None, a) for a in bps]))

    y, max_x = 0.0, 0.0
    for stem, items in rows:
        x, depth = 0.0, 300.0
        for name, mesh, bp in items:
            if mesh:
                b = mesh.get_bounds()
                ext, org = b.box_extent, b.origin
                pos = unreal.Vector(x + ext.x - org.x, y + ext.y - org.y, -org.z + ext.z)
                a = actors.spawn_actor_from_class(unreal.StaticMeshActor, pos, unreal.Rotator())   # from_object crashes headless
                a.static_mesh_component.set_static_mesh(mesh)
                w, d = ext.x * 2, ext.y * 2
            else:
                cls = EAL.load_blueprint_class(bp)
                a = actors.spawn_actor_from_class(cls, unreal.Vector(x, y, 0), unreal.Rotator()) if cls else None
                if not a:
                    continue
                org, ext = a.get_actor_bounds(False)
                a.set_actor_location(unreal.Vector(x + ext.x + (x - org.x), y + ext.y + (y - org.y), ext.z - org.z), False, False)
                w, d = ext.x * 2, ext.y * 2
            a.set_folder_path(stem)
            label(name, x + w / 2, y)
            x += max(w, 100) + 200
            depth = max(depth, d)
        max_x = max(max_x, x)
        y += depth + 400
    floor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(max_x / 2, y / 2 - 200, -1), unreal.Rotator())
    floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
    floor.set_actor_scale3d(unreal.Vector(max_x / 100 + 10, y / 100 + 10, 1))
    floor.set_folder_path("Env")
    sun = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(pitch=-50, yaw=35, roll=0))
    sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property("intensity", 6.0)
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    sun.light_component.set_editor_property("dynamic_shadow_cascades", 1)
    sky = actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 800), unreal.Rotator())
    sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    actors.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), unreal.Rotator())
    for a in (sun, sky):
        a.set_folder_path("Env")
    actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-400, -400, 120), unreal.Rotator(yaw=45, pitch=0, roll=0))
    level.save_current_level()
    log("showcase %s: %d rows, %.0f x %.0f m" % (MAP_PATH, len(rows), max_x / 100, y / 100))


if not getattr(sys, "_is_import_as_lib", False):     # build_is_unity_demo.py imports this file for its parsers
    main()
