"""
Shared helper for L_Basti hand-edit regions (used by build_basti.py and basti_breakout.py).
Regions live in basti_hand.json: {"regions": [{"name", "shape": "rect"|"circle", "x", "y", ...}]}  (metres).
A region means: "this spot is hand-edited - the generator must not emit generated geometry centred inside it".
"""
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
PATH = os.path.join(HERE, "basti_hand.json")
NEVER = ("Asphalt", "Gutter", "Footpath")      # street slabs are never broken out (they run across regions)
MAX_SIZE_CM = 3000                             # ground / perimeter walls are never broken out


def load():
    if not os.path.exists(PATH):
        return []
    with open(PATH, encoding="utf-8-sig") as f:
        return json.load(f).get("regions", [])


def save(regions):
    with open(PATH, "w", encoding="utf-8") as f:
        json.dump({"_doc": "Hand-edited spots in L_Basti (basti_breakout.py writes this). Metres.", "regions": regions}, f, indent=2)


def inside(x_cm, y_cm, r):
    x, y = x_cm / 100.0, y_cm / 100.0
    if r["shape"] == "rect":
        return abs(x - r["x"]) <= r["hx"] and abs(y - r["y"]) <= r["hy"]
    return (x - r["x"]) ** 2 + (y - r["y"]) ** 2 <= r["r"] ** 2


def breakable(colour, size_cm, sky):
    return not sky and colour not in NEVER and size_cm[0] < MAX_SIZE_CM and size_cm[1] < MAX_SIZE_CM


def hit(regions, x_cm, y_cm):
    return next((r for r in regions if inside(x_cm, y_cm, r)), None)
