"""
PlayArea v4 paper-map tool (offline, no editor). Reads playarea_layout.json, VALIDATES it, prints metrics, writes an annotated SVG.
Run with engine python:
  "C:\\Program Files\\Epic Games\\UE_5.6\\Engine\\Binaries\\ThirdParty\\Python3\\Win64\\python.exe" -I playarea_preview_v4.py [layout.json] [out.svg]
SVG -> PNG (Edge headless):
  msedge --headless --disable-gpu --screenshot=layout_v4.png --window-size=2700,1900 file:///.../layout_v4.svg
(The engine Python has no PIL/matplotlib, so the v3 raster preview was not extended; this one emits vector SVG.)
"""
import json, math, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "playarea_layout.json")
OUT = sys.argv[2] if len(sys.argv) > 2 else "layout_v4.svg"
L = json.load(open(SRC, encoding="utf-8"))

COL = {"Asphalt": "#4b4b52", "Footpath": "#8d8777", "Gutter": "#2b3a3d", "Pink": "#e089a0", "Mint": "#82c8a4", "Yellow": "#ebc760",
       "Sky": "#78a6df", "Peach": "#f2a07a", "Lilac": "#a08bd0", "Cream": "#e1d6b8", "Weathered": "#8c8575", "Rail": "#3a3a40",
       "TarpBlue": "#2a5fd0", "TarpGreen": "#35a047", "TarpRed": "#b8281f", "TarpOrange": "#f26a10", "TankBlack": "#18181a",
       "White": "#e6e6e6", "Red": "#c0201a"}
SPEEDS = {"walk": 1.65, "run": 3.5, "sprint": 6.0}  # ALS defaults (cm/s / 100); verify in-engine

# ---------------------------------------------------------------- geometry helpers
def seg_dist(p, a, b):
    ax, ay, bx, by = a[0], a[1], b[0], b[1]
    dx, dy = bx - ax, by - ay
    t = 0 if dx == dy == 0 else max(0, min(1, ((p[0] - ax) * dx + (p[1] - ay) * dy) / (dx * dx + dy * dy)))
    return math.hypot(p[0] - ax - t * dx, p[1] - ay - t * dy)

def poly_dist(p, pts):
    return min(seg_dist(p, pts[i], pts[i + 1]) for i in range(len(pts) - 1))

def in_poly(p, poly):
    x, y, c = p[0], p[1], False
    for i in range(len(poly)):
        x1, y1 = poly[i]; x2, y2 = poly[(i + 1) % len(poly)]
        if (y1 > y) != (y2 > y) and x < (x2 - x1) * (y - y1) / (y2 - y1) + x1:
            c = not c
    return c

def in_rect(p, r):
    return r[0] <= p[0] <= r[2] and r[1] <= p[1] <= r[3]

def plen(pts):
    return sum(math.dist(pts[i], pts[i + 1]) for i in range(len(pts) - 1))

def street_at(p, shrink=0.0):
    return any(poly_dist(p, s["pts"]) <= s["w"] / 2 - shrink for s in L["streets"])

def plaza_at(p, shrink=0.0):
    return any(r["rect"][0] + shrink <= p[0] <= r["rect"][2] - shrink and r["rect"][1] + shrink <= p[1] <= r["rect"][3] - shrink for r in L["plazas"])

def occluded(p):
    return any(o["rect"][0] <= p[0] <= o["rect"][2] and o["rect"][1] <= p[1] <= o["rect"][3] for o in L.get("occluders", []))

def walkable(p, shrink=0.0):
    return (street_at(p, shrink) or plaza_at(p, shrink)) and not (shrink <= 0 and occluded(p))

def block_at(p):
    return any(in_poly(p, b["poly"]) for b in L["blocks"])

# ---------------------------------------------------------------- validation
issues = []
PX0, PY0, PX1, PY1 = L["playable"]
for m in L["markers"]:
    if m["type"] in ("Zone.Trigger",):
        continue
    if not walkable(m["pos"], -0.2) and m["type"] not in ("Roof.Start", "Roof.End", "Marker.Kirana", "Marker.Shopkeeper", "Marker.Chowki", "PhoneBooth"):
        issues.append("marker off-walkable: %s %s" % (m["label"], m["pos"]))
for c in L["cover"]:
    if not walkable(c["pos"], -0.2):
        issues.append("cover off-walkable: %s %s" % (c["id"], c["pos"]))
# blocks vs streets: sample polygon bbox, report cells inside block closer to a street centreline than half width
for b in L["blocks"]:
    xs = [p[0] for p in b["poly"]]; ys = [p[1] for p in b["poly"]]
    bad = 0; worst = None
    x = min(xs)
    while x <= max(xs):
        y = min(ys)
        while y <= max(ys):
            if in_poly((x, y), b["poly"]) and walkable((x, y), 0.3):   # 0.3 m tolerance: blocks may touch street edges
                bad += 1; worst = worst or (round(x, 1), round(y, 1))
            y += 0.5
        x += 0.5
    if bad:
        issues.append("block %s overlaps walkable at %d samples, first %s" % (b["id"], bad, worst))
# street width per role
for s in L["streets"]:
    lo = 2.0 if s["role"] == "squeeze" else 3.0
    if s["w"] < lo:
        issues.append("street %s too narrow" % s["id"])

# walkable-grid metrics
STEP = 1.0
cells = {"street": 0, "plaza": 0, "block": 0, "remainder": 0}
for ix in range(int(PX0), int(PX1)):
    for iy in range(int(PY0), int(PY1)):
        p = (ix + .5, iy + .5)
        if plaza_at(p): cells["plaza"] += 1
        elif street_at(p): cells["street"] += 1
        elif block_at(p): cells["block"] += 1
        else: cells["remainder"] += 1
bnd = sum((r["rect"][2] - r["rect"][0]) * (r["rect"][3] - r["rect"][1]) for r in L["boundary"] if r["id"] != "S_bridge")

# ---------------------------------------------------------------- connectivity / dead ends (graph on street endpoints)
def endpoints_connected():
    dead = []
    for s in L["streets"]:
        for end in (s["pts"][0], s["pts"][-1]):
            if plaza_at(end, -0.6):
                continue
            hits = [o for o in L["streets"] if o is not s and poly_dist(end, o["pts"]) <= o["w"] / 2 + 0.3]
            if not hits:
                dead.append("%s end %s" % (s["id"], end))
    return dead
dead = endpoints_connected()
for d in dead:
    issues.append("DEAD END: " + d)

# ---------------------------------------------------------------- sightline measurement (rays through walkable space)
def ray_len(p, ang, cap=70.0, clip=None):
    d = 0.0
    while d < cap:
        q = (p[0] + math.cos(ang) * d, p[1] + math.sin(ang) * d)
        if not walkable(q, -0.05) or (clip and not in_rect(q, clip)):
            return d
        d += 0.5
    return cap

def zone_max_sight(z):
    r = z["rect"]; best = (0, None, None)
    x = r[0]
    while x <= r[2]:
        y = r[1]
        while y <= r[3]:
            if walkable((x, y), 0.3):
                for k in range(0, 360, 10):
                    ln = ray_len((x, y), math.radians(k), clip=r)
                    if ln > best[0]:
                        best = (ln, (round(x, 1), round(y, 1)), k)
            y += 2.0
        x += 2.0
    return best
sight = {z["id"]: zone_max_sight(z) for z in L["zones"]}

# ---------------------------------------------------------------- route lengths
RL = {k: plen(v) for k, v in L["routes"].items()}
cp = L["routes"]["critical_path"]
def cp_dist_to(pt):  # arc length along critical path up to nearest vertex-projection
    best = (1e9, 0); acc = 0
    for i in range(len(cp) - 1):
        a, b = cp[i], cp[i + 1]
        d = seg_dist(pt, a, b)
        if d < best[0]:
            t = max(0, min(1, ((pt[0] - a[0]) * (b[0] - a[0]) + (pt[1] - a[1]) * (b[1] - a[1])) / max(1e-9, (b[0] - a[0]) ** 2 + (b[1] - a[1]) ** 2)))
            best = (d, acc + t * math.dist(a, b))
        acc += math.dist(a, b)
    return best[1]
zone_arc = {}
for z in L["zones"]:
    zone_arc[z["id"]] = cp_dist_to(z["trigger"]["pos"])
zone_arc["end"] = plen(cp)
inst_streets = sum(s["w"] * plen(s["pts"]) for s in L["streets"])

# LOS break distance for loop entrances: from a cop at the junction, walk up each loop alley until LOS to the junction is lost
def los_clear(a, b):
    d = math.dist(a, b); n = max(2, int(d / 0.4))
    return all(walkable((a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n), -0.05) for i in range(n + 1))
def los_break(start, route, cop):
    acc = 0
    for i in range(len(route) - 1):
        a, b = route[i], route[i + 1]; n = int(math.dist(a, b) / 0.5)
        for k in range(1, n + 1):
            q = (a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n)
            if not los_clear(cop, q):
                return acc + k * 0.5
        acc += math.dist(a, b)
    return None
losA = los_break((71, 50), [[71, 50], [71, 66], [65, 71.5]], (63, 50))
losB = los_break((71, 50), [[71, 50], [71, 34], [65, 28.5]], (63, 50))
losSQ = los_break((43, 56), [[43, 56], [36, 56]], (47, 50))

# ---------------------------------------------------------------- report
print("== VALIDATION ==")
print("issues:", len(issues))
for i in issues: print("  -", i)
tot = sum(cells.values())
print("== AREA (m2) == playable %d | street %d (%.0f%%) | plaza %d (%.0f%%) | hand blocks %d | filler remainder %d (incl. boundary strips %d)" % (
    tot, cells["street"], 100 * cells["street"] / tot, cells["plaza"], 100 * cells["plaza"] / tot, cells["block"], cells["remainder"], bnd))
print("== SIGHTLINES (measured max straight clear line INSIDE each zone rect) ==")
for k, v in sight.items(): print("  Z%d: %.1f m from %s bearing %s" % (k, v[0], v[1], v[2]))
print("== ROUTES (m) ==")
for k, v in RL.items(): print("  %-16s %.1f" % (k, v))
print("  zone arc along critical path:", {k: round(v, 1) for k, v in zone_arc.items()})
print("  LOS break (cop at chowk E exit): loopA %s m, loopB %s m, squeeze(from chowk W) %s m" % (losA, losB, losSQ))
for k in ("bhai_to_kirana", "critical_path", "witness_run", "player_intercept"):
    v = RL[k]
    print("  %s: %.1f m -> walk %.1f s, run %.1f s, sprint %.1f s" % (k, v, v / SPEEDS["walk"], v / SPEEDS["run"], v / SPEEDS["sprint"]))
mk = {m["label"]: m["pos"] for m in L["markers"]}
print("  W1->booth straight %.1f | W2 %.1f | W3 %.1f" % tuple(math.dist(mk["Witness.%d" % i], mk["PhoneBooth"]) for i in (1, 2, 3)))
print("  chowki door -> chowk centre straight %.1f" % math.dist(mk["Chowki.Door"], (53, 50)))
print("  squeeze nav width 2.0 m | alleys >=3 m: %s" % all(s["w"] >= 3 or s["role"] == "squeeze" for s in L["streets"]))
if "--metrics" in sys.argv:
    sys.exit(0)

# ---------------------------------------------------------------- SVG
S = 17.0               # px per metre
MX, MY = 70, 150       # map origin (px) top-left of playable
W, H = 3000, 2060
def X(x): return MX + x * S
def Y(y): return MY + (100 - y) * S
def pts_str(pts): return " ".join("%.1f,%.1f" % (X(p[0]), Y(p[1])) for p in pts)
o = []
a = o.append
a('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d" font-family="Segoe UI, Arial, sans-serif">' % (W, H, W, H))
a('<rect width="100%" height="100%" fill="#16171b"/>')
a('<defs><pattern id="hatch" width="9" height="9" patternUnits="userSpaceOnUse" patternTransform="rotate(45)"><rect width="9" height="9" fill="#3a352f"/><line x1="0" y1="0" x2="0" y2="9" stroke="#4a443b" stroke-width="3"/></pattern>'
  '<marker id="arr" markerWidth="10" markerHeight="10" refX="8" refY="5" orient="auto"><path d="M0,0 L10,5 L0,10 z" fill="#ffd24a"/></marker></defs>')
a('<text x="%d" y="70" fill="#fff" font-size="40" font-weight="700">PlayArea v4 — paper map (120 × 100 m)</text>' % MX)
a('<text x="%d" y="108" fill="#aab" font-size="22">Step A for approval · north up · generated from playarea_layout.json by playarea_preview_v4.py</text>' % MX)
# base + boundary
a('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="url(#hatch)"/>' % (X(0), Y(100), 120 * S, 100 * S))
BC = {"N": "#55565e", "S": "#1d4a58", "E": "#9a5a22", "W": "#7a5a55"}
for b in L["boundary"]:
    r = b["rect"]
    c = "#7b2a22" if b["id"] == "S_bridge" else BC[b["side"]]
    a('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="%s" opacity="0.95"/>' % (X(r[0]), Y(r[3]), (r[2] - r[0]) * S, (r[3] - r[1]) * S, c))
a('<text x="%.1f" y="%.1f" fill="#dfe" font-size="22" text-anchor="middle">N · RAIL EMBANKMENT (5 m)</text>' % (X(60), Y(95.5)))
a('<text x="%.1f" y="%.1f" fill="#cfe" font-size="22" text-anchor="middle">S · NALLAH + 2.6 m WALL</text>' % (X(50), Y(4)))
a('<text x="%.1f" y="%.1f" fill="#fff" font-size="18" text-anchor="middle">bridge closed</text>' % (X(108), Y(4)))
a('<text transform="translate(%.1f,%.1f) rotate(-90)" fill="#fff" font-size="21" text-anchor="middle">E · CONSTRUCTION HOARDING</text>' % (X(117.7), Y(50)))
a('<text transform="translate(%.1f,%.1f) rotate(-90)" fill="#fff" font-size="21" text-anchor="middle">W · SHACK WALL (7 m)</text>' % (X(1.7), Y(50)))
# blocks
for b in L["blocks"]:
    c = COL[b["palette"][0]]
    a('<polygon points="%s" fill="%s" opacity="0.85" stroke="#111" stroke-width="2"/>' % (pts_str(b["poly"]), c))
    cx = sum(p[0] for p in b["poly"]) / len(b["poly"]); cy = sum(p[1] for p in b["poly"]) / len(b["poly"])
    a('<text x="%.1f" y="%.1f" fill="#222" font-size="19" font-weight="600" text-anchor="middle">%s</text>' % (X(cx), Y(cy) - 4, b["id"]))
    a('<text x="%.1f" y="%.1f" fill="#222" font-size="15" text-anchor="middle">%s</text>' % (X(cx), Y(cy) + 14, b["name"]))
# streets
for s in L["streets"]:
    c = "#6a6a73" if s["role"] not in ("squeeze",) else "#c9a34a"
    a('<polyline points="%s" fill="none" stroke="#2a2a2e" stroke-width="%.1f" stroke-linecap="butt" stroke-linejoin="round"/>' % (pts_str(s["pts"]), (s["w"] + 0.5) * S))
for s in L["streets"]:
    c = "#74747d" if s["role"] != "squeeze" else "#d8b050"
    a('<polyline points="%s" fill="none" stroke="%s" stroke-width="%.1f" stroke-linecap="butt" stroke-linejoin="round"/>' % (pts_str(s["pts"]), c, s["w"] * S))
for p in L["plazas"]:
    r = p["rect"]
    a('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="#9a9482" stroke="%s" stroke-width="5"/>' % (X(r[0]), Y(r[3]), (r[2] - r[0]) * S, (r[3] - r[1]) * S, COL[p["accent"]]))
    a('<text x="%.1f" y="%.1f" fill="#111" font-size="15" font-weight="700" text-anchor="middle">%s</text>' % (X((r[0] + r[2]) / 2), Y(r[3]) + 22, p["name"].upper()))
# street labels
for s in L["streets"]:
    mid = s["pts"][len(s["pts"]) // 2]
    if s["role"] == "squeeze" or plen(s["pts"]) < 10:
        continue                                           # short streets are labelled by callouts instead
    lab = "%s %.0f m" % (s["name"], s["w"])
    a('<text x="%.1f" y="%.1f" fill="#eee" font-size="14" text-anchor="middle" paint-order="stroke" stroke="#222" stroke-width="3">%s</text>' % (X(mid[0]) + 4, Y(mid[1]) - 8, lab))
# zones
ZC = {1: "#3fd16a", 2: "#ffd24a", 3: "#ff6a5a"}
for z in L["zones"]:
    r = z["rect"]
    a('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="%s" opacity="0.07" stroke="%s" stroke-width="3" stroke-dasharray="14 8"/>' % (X(r[0]), Y(r[3]), (r[2] - r[0]) * S, (r[3] - r[1]) * S, ZC[z["id"]], ZC[z["id"]]))
    a('<text x="%.1f" y="%.1f" fill="%s" font-size="26" font-weight="700">Z%d</text>' % (X(r[0]) + 8, Y(r[3]) + 28, ZC[z["id"]], z["id"]))
# sightline cones
for sl in L["sightlines"]:
    fx, fy = sl["from"]; b0 = math.radians(sl["bearing"] - sl["fov"] / 2); b1 = math.radians(sl["bearing"] + sl["fov"] / 2)
    p0 = (fx + math.cos(b0) * sl["len"], fy + math.sin(b0) * sl["len"]); p1 = (fx + math.cos(b1) * sl["len"], fy + math.sin(b1) * sl["len"])
    a('<polygon points="%s" fill="#ffffff" opacity="0.18" stroke="#fff" stroke-width="1.5" stroke-dasharray="4 4"/>' % pts_str([(fx, fy), p0, p1]))
    bm = math.radians(sl["bearing"]); tx, ty = fx + math.cos(bm) * sl["len"] * 0.95, fy + math.sin(bm) * sl["len"] * 0.95
    a('<text x="%.1f" y="%.1f" fill="#fff" font-size="14" font-weight="700" text-anchor="middle" paint-order="stroke" stroke="#000" stroke-width="3">%d m</text>' % (X(tx), Y(ty), sl["len"]))
# loops / flank / roof overlays
def dashed(pts, col, w=5, dash="12 8", mkr=False):
    a('<polyline points="%s" fill="none" stroke="%s" stroke-width="%d" stroke-dasharray="%s" stroke-linecap="round" stroke-linejoin="round" opacity="0.95"%s/>' % (pts_str(pts), col, w, dash, ' marker-end="url(#arr)"' if mkr else ""))
dashed(L["routes"]["loop_A"], "#38d6ff", 5); dashed(L["routes"]["loop_B"], "#38d6ff", 5)
dashed(L["routes"]["flank_Z1"], "#ff5fd0", 5); dashed(L["routes"]["flank_Z2_loopB"], "#ff5fd0", 5); dashed(L["routes"]["flank_Z3_slane"], "#ff5fd0", 5)

for rt in L["rooftops"]:
    pts = [st["pos"] for st in rt["steps"]]
    for st in rt["steps"]:
        w, d = st["size"]
        a('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="#ffe14a" opacity="0.55" stroke="#ffe14a" stroke-width="2"/>' % (X(st["pos"][0] - w / 2), Y(st["pos"][1] + d / 2), w * S, d * S))
    dashed(pts, "#ffe14a", 4, "2 8")
    for i, st in enumerate(rt["steps"]):
        a('<text x="%.1f" y="%.1f" fill="#ffe14a" font-size="14" text-anchor="middle" paint-order="stroke" stroke="#000" stroke-width="3">+%.1f</text>' % (X(st["pos"][0]), Y(st["pos"][1]) + 5, st["top"]))
    a('<text x="%.1f" y="%.1f" fill="#ffe14a" font-size="20" font-weight="700" paint-order="stroke" stroke="#000" stroke-width="4">%s</text>' % (X(pts[2][0]) - 12, Y(pts[2][1]) + 28, rt["id"]))
dashed(L["routes"]["critical_path"], "#ffd24a", 9, "26 12", True)
# cover
for c in L["cover"]:
    col = "#3fe06f" if c["team"] == "gang" else "#5a9bff"
    w, d = c["size"][0], c["size"][1]
    a('<g transform="translate(%.1f %.1f) rotate(%.1f)"><rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="%s" stroke="#000" stroke-width="1.5"/></g>' % (X(c["pos"][0]), Y(c["pos"][1]), 0 if abs(c["facing"]) % 180 in (0,) else -90 if False else 0, -w * S / 2 * 0.9, -d * S / 2 * 1.6, w * S * 0.9, d * S * 1.6, col))
# occluders (tall solid props that block LOS)
for oc in L.get("occluders", []):
    r = oc["rect"]
    a('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="#222" stroke="#ff9" stroke-width="2.5"/>' % (X(r[0]), Y(r[3]), (r[2] - r[0]) * S, (r[3] - r[1]) * S))
    a('<text x="%.1f" y="%.1f" fill="#ff9" font-size="14" font-weight="700" paint-order="stroke" stroke="#000" stroke-width="3">%s</text>' % (X(r[2]) + 4, Y(r[3]) + 12, "tanker" if "tanker" in oc["kind"] else ("cart" if "cart" in oc["kind"] else "auto")))
# landmarks
for lm in L["landmarks"]:
    x, y = lm["pos"]; w, d = lm["size"]
    if lm["id"] == "minaret":
        a('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#fff" stroke="#000" stroke-width="2"/><text x="%.1f" y="%.1f" font-size="30" text-anchor="middle" fill="#c33">☪</text>' % (X(x), Y(y), 20, X(x), Y(y) + 11))
        a('<text x="%.1f" y="%.1f" fill="#fff" font-size="17" font-weight="700" text-anchor="middle" paint-order="stroke" stroke="#000" stroke-width="3">MINARET 28 m</text>' % (X(x), Y(y) - 26))
    elif lm["id"] == "water_tank":
        a('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#222" stroke="#6cf" stroke-width="3"/><text x="%.1f" y="%.1f" font-size="22" font-weight="700" text-anchor="middle" fill="#6cf">T</text>' % (X(x), Y(y), w * S / 2, X(x), Y(y) + 8))
        a('<text x="%.1f" y="%.1f" fill="#fff" font-size="17" font-weight="700" text-anchor="middle" paint-order="stroke" stroke="#000" stroke-width="3">WATER TANK 15 m</text>' % (X(x), Y(y) - 32))
    elif lm["id"] == "highrise":
        a('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="#8c8575" stroke="#fff" stroke-width="3" stroke-dasharray="8 4"/>' % (X(121), Y(y + d / 2) + 0, 7 * S, d * S))
        a('<text transform="translate(%.1f,%.1f) rotate(-90)" fill="#fff" font-size="20" font-weight="700" text-anchor="middle" paint-order="stroke" stroke="#000" stroke-width="4">HIGH-RISE 55 m (outside map)</text>' % (X(124.5) + 7, Y(y)))
    elif lm["id"] in ("mosque", "adda_house", "chowki_bldg", "kirana", "phone_booth"):
        cc = COL[lm["mat"]]
        a('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="%s" stroke="#000" stroke-width="2" opacity="0.95"/>' % (X(x - w / 2), Y(y + d / 2), w * S, d * S, cc))
a('<text x="%.1f" y="%.1f" fill="#222" font-size="14" font-weight="700" text-anchor="middle">MOSQUE</text>' % (X(53), Y(63) + 4))
# markers
ICON = {"PlayerStart": ("★", "#fff", None), "Marker.Bhai": ("B", "#35a047", "Bhai"), "Marker.Kirana": ("K", "#82c8a4", "Kirana"), "Marker.Shopkeeper": None,
        "Marker.TeaStall": ("T", "#ebc760", "Tea"), "PhoneBooth": ("☎", "#ff4d40", "Phone"), "Marker.Chowki": ("C", "#2a5fd0", None),
        "Van": ("V", "#fff", "VAN"), "Witness": ("W", "#f0f", None), "Goon.Spawn": ("g", "#f88", None), "Cop.Spawn": ("H", "#2a5fd0", None),
        "Checkpoint": ("⚑", "#fff", None), "Squeeze": None, "ChaseLoop": None, "Roof.Start": ("▲", "#ffe14a", None), "Roof.End": ("▼", "#ffe14a", None),
        "Ally.Spawn": ("a", "#3fe06f", None), "Ally.Follow": ("a", "#3fe06f", None)}
def disc(x, y, txt, col, r=10, tc="#000"):
    a('<circle cx="%.1f" cy="%.1f" r="%d" fill="%s" stroke="#000" stroke-width="2"/><text x="%.1f" y="%.1f" font-size="%d" font-weight="700" text-anchor="middle" fill="%s">%s</text>' % (X(x), Y(y), r, col, X(x), Y(y) + r * 0.38, int(r * 1.15), tc, txt))
for m in L["markers"]:
    t = m["type"]; x, y = m["pos"]
    if t == "Spawn.Police":
        z = m["zone"]; a('<polygon points="%.1f,%.1f %.1f,%.1f %.1f,%.1f" fill="%s" stroke="#fff" stroke-width="1.5"/>' % (X(x), Y(y) - 8, X(x) - 7, Y(y) + 6, X(x) + 7, Y(y) + 6, "#2a5fd0" if m["tier"] == "base" else "#7aa8ff")); continue
    if t == "Patrol":
        disc(x, y, m["label"].split(".")[1], "#b9c6ff", 8); continue
    if t == "Witness":
        disc(x, y, "W", "#ff7dff", 9); continue
    if t == "Lamp":
        a('<circle cx="%.1f" cy="%.1f" r="5" fill="#ffb347" stroke="#c60" stroke-width="1.5"/>' % (X(x), Y(y))); continue
    if t == "Zone.Trigger":
        w, d = m["size"]; a('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="none" stroke="%s" stroke-width="3"/>' % (X(x - w / 2), Y(y + d / 2), w * S, d * S, ZC[m["zone"]])); a('<text x="%.1f" y="%.1f" fill="%s" font-size="15" font-weight="700" text-anchor="middle" paint-order="stroke" stroke="#000" stroke-width="3">TRIG %d</text>' % (X(x), Y(y) - d * S / 2 - 6, ZC[m["zone"]], m["zone"])); continue
    if t == "Checkpoint":
        disc(x, y, "CP" + m["label"][-1], "#fff", 11); continue
    ic = ICON.get(t)
    if ic:
        disc(x, y, ic[0], ic[1], 11 if ic[0] not in ("a", "g") else 8)
        if ic[2]: a('<text x="%.1f" y="%.1f" fill="#fff" font-size="15" font-weight="700" text-anchor="middle" paint-order="stroke" stroke="#000" stroke-width="3">%s</text>' % (X(x), Y(y) + 28, ic[2]))
# squeeze + chase loop callouts
sq = mk["Squeeze.2m"]; a('<text x="%.1f" y="%.1f" fill="#ffd24a" font-size="17" font-weight="700" text-anchor="middle" paint-order="stroke" stroke="#000" stroke-width="3">2 m squeeze</text>' % (X(sq[0]), Y(sq[1]) - 14))
for lab, p in (("CHASE LOOP A (~%.0f m)" % (RL["loop_A"] - 0), mk["ChaseLoop.A"]), ("CHASE LOOP B (~%.0f m)" % RL["loop_B"], mk["ChaseLoop.B"])):
    a('<text x="%.1f" y="%.1f" fill="#38d6ff" font-size="18" font-weight="700" text-anchor="middle" paint-order="stroke" stroke="#000" stroke-width="4">%s</text>' % (X(p[0]), Y(p[1]) - 10, lab))
# key distance dimension lines
def dim(p1, p2, label, col="#fff", off=(0, 0)):
    a('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-width="2.5" marker-start="url(#arr)"/>' % (X(p1[0]), Y(p1[1]), X(p2[0]), Y(p2[1]), col))
    mx, my = (p1[0] + p2[0]) / 2 + off[0], (p1[1] + p2[1]) / 2 + off[1]
    a('<rect x="%.1f" y="%.1f" width="%d" height="22" rx="4" fill="#000" opacity="0.8"/><text x="%.1f" y="%.1f" fill="%s" font-size="16" font-weight="700" text-anchor="middle">%s</text>' % (X(mx) - len(label) * 4.8, Y(my) - 16, len(label) * 9.6, X(mx), Y(my), col, label))
dim(mk["Witness.1"], mk["PhoneBooth"], "witness→booth %.0f m (call 5 s)" % math.dist(mk["Witness.1"], mk["PhoneBooth"]), "#ff7dff", (-1, 6.5))
dim([13.5, 51], [47, 43.2], "Bhai→kirana %.0f m path ≈ %.0f s run" % (RL["bhai_to_kirana"], RL["bhai_to_kirana"] / SPEEDS["run"]), "#7dffb0", (0, -4.5))
dim([53, 50], [92, 55], "chowk→chowki ≈ %.0f m patrol" % RL["patrol"], "#b9c6ff", (0, 12))
# legend + stats panel
LX = MX + 120 * S + 330
a('<text x="%d" y="150" fill="#fff" font-size="26" font-weight="700">Legend</text>' % LX)
yy = 185
def leg(kind, col, text):
    global yy
    if kind == "line": a('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="%s" stroke-width="6" stroke-dasharray="%s"/>' % (LX, yy - 6, LX + 60, yy - 6, col, "20 8" if col == "#ffd24a" else "10 6"))
    elif kind == "box": a('<rect x="%d" y="%d" width="60" height="18" fill="%s" stroke="#000"/>' % (LX, yy - 18, col))
    elif kind == "dot": a('<circle cx="%d" cy="%d" r="9" fill="%s" stroke="#000" stroke-width="2"/>' % (LX + 30, yy - 8, col))
    elif kind == "tri": a('<polygon points="%d,%d %d,%d %d,%d" fill="%s" stroke="#fff"/>' % (LX + 30, yy - 18, LX + 22, yy - 2, LX + 38, yy - 2, col))
    a('<text x="%d" y="%d" fill="#ddd" font-size="19">%s</text>' % (LX + 80, yy, text)); yy += 34
leg("line", "#ffd24a", "Critical path (spine)"); leg("line", "#38d6ff", "Chase loops A / B"); leg("line", "#ff5fd0", "Zone flank routes")
leg("line", "#ffe14a", "Rooftop routes R1 / R2 (+height m)"); leg("box", "#d8b050", "2 m squeeze")
leg("box", "#3fe06f", "Gang cover (low, 0.9–1.1 m)"); leg("box", "#5a9bff", "Police cover"); leg("tri", "#2a5fd0", "Police spawn (dark = base, light = report)")
leg("dot", "#b9c6ff", "Patrol point"); leg("dot", "#ff7dff", "Witness spot"); leg("dot", "#fff", "Checkpoint / ★ player start"); leg("dot", "#ffb347", "Lamp (warm = breadcrumb)")
leg("box", "#ffffff33", "Sightline cone"); leg("box", "#3a352f", "Hatched = filler shacks (remainder)")
yy += 20
a('<text x="%d" y="%d" fill="#fff" font-size="26" font-weight="700">Numbers</text>' % (LX, yy)); yy += 38
tot_cp = plen(cp)
rows = ["Raid route Adda→Van: %.0f m" % tot_cp,
        "  Z1 %.0f m · Z2 %.0f m · Z3 %.0f m" % (zone_arc[2], zone_arc[3] - zone_arc[2], tot_cp - zone_arc[3]),
        "Bhai→kirana: %.0f m (%.0f s run / %.0f s sprint)" % (RL["bhai_to_kirana"], RL["bhai_to_kirana"] / 3.5, RL["bhai_to_kirana"] / 6),
        "Witness→booth: %.0f m straight, %.0f m run" % (math.dist(mk["Witness.1"], mk["PhoneBooth"]), RL["witness_run"]),
        "Chowki→chowk patrol: %.0f m" % RL["patrol"],
        "Max sightline Z1 / Z2 / Z3: %.0f / %.0f / %.0f m" % (sight[1][0], sight[2][0], sight[3][0]),
        "LOS break in loop alleys: %s / %s m" % (losA, losB),
        "Loop A %.0f m · Loop B %.0f m" % (RL["loop_A"], RL["loop_B"]),
        "R1 %.0f m · R2 %.0f m (mantle ≤ 1.5 m)" % (RL["R1"], RL["R2"]),
        "Alleys ≥ 3 m · gali 5.5 m · chowk 20×15 m"]
for r in rows:
    a('<text x="%d" y="%d" fill="#ddd" font-size="19">%s</text>' % (LX, yy, r)); yy += 30
# scale bar + north
sx, sy = MX, Y(0) + 46
a('<rect x="%.1f" y="%.1f" width="%.1f" height="10" fill="#fff"/><rect x="%.1f" y="%.1f" width="%.1f" height="10" fill="#444" stroke="#fff"/>' % (sx, sy, 10 * S, sx + 10 * S, sy, 10 * S))
a('<text x="%.1f" y="%.1f" fill="#fff" font-size="18">0</text><text x="%.1f" y="%.1f" fill="#fff" font-size="18">10</text><text x="%.1f" y="%.1f" fill="#fff" font-size="18">20 m</text>' % (sx, sy + 32, sx + 10 * S - 6, sy + 32, sx + 20 * S - 10, sy + 32))
a('<text x="%.1f" y="%.1f" fill="#fff" font-size="30" font-weight="700">N ↑</text>' % (X(113), Y(100) - 30))
a('</svg>')
open(OUT, "w", encoding="utf-8").write("\n".join(o))
print("svg ->", OUT)
