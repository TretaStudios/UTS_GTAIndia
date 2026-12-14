"""Builds Saved/VO_Review/Final/<Char>/<Row>.mp3 from picks, then writes "Voice" keys into Content/Main/Data/*.json.
Picks: PICKS[<Char>][<Row>] = "A"/"B" (default A). LOCKED = takes chosen in the voice tests (copied as-is).
Never calls ElevenLabs (no credits). Re-runnable: changing a pick and re-running replaces that final file.
Usage: python finalize_vo.py   (from the project folder)
"""
import glob, json, os, re, shutil, sys

PROJECT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
REVIEW = os.path.join(PROJECT, "Saved", "VO_Review")
FINAL = os.path.join(REVIEW, "Final")
DATA = os.path.join(PROJECT, "Content", "Main", "Data")
JSONS = ["Dialogue_Phase1.json", "Dialogue_GangWar.json", "Barks_Gang.json", "Barks_Police.json"]

CHARS = ["Bhai", "Gang", "Player", "Gupta", "Havaldar", "PoliceGuard", "Witness", "WitnessF"]
PICKS = {  # only non-A picks need listing
    "Bhai": {},
}
LOCKED = {
    ("Bhai", "Bhai_01"): "test/Bhai_01_DanishKhan_v3_Dev.mp3",
    ("Gang", "Gang_Forget"): "test/Gang_Forget_Tukya_v3.mp3",
    ("Havaldar", "Cop_LeaveChowki"): "test/Cop_LeaveChowki_Tukaram_mhrush_v3.mp3",
    ("PoliceGuard", "Cop_Shout"): "test/Guard_Shout_RaunakM_v3.mp3",
}


def build_finals():
    out = {}
    for ch in CHARS:
        dst = os.path.join(FINAL, ch)
        os.makedirs(dst, exist_ok=True)
        rows = {}
        for f in glob.glob(os.path.join(REVIEW, ch, "*_A.mp3")):
            row = os.path.basename(f)[:-6]
            take = PICKS.get(ch, {}).get(row, "A")
            rows[row] = os.path.join(REVIEW, ch, "{}_{}.mp3".format(row, take))
        for (c, row), rel in LOCKED.items():
            if c == ch:
                rows[row] = os.path.join(REVIEW, rel)
        for row, src in rows.items():
            if not os.path.exists(src):
                sys.exit("missing take " + src)
            shutil.copyfile(src, os.path.join(dst, row + ".mp3"))
        out[ch] = sorted(rows)
        print("{}: {} finals".format(ch, len(rows)))
    return out


def link(finals):
    where = {row: ch for ch, rows in finals.items() for row in rows}
    found = set()
    for fn in JSONS:
        p = os.path.join(DATA, fn)
        raw = open(p, "rb").read()
        bom = raw.startswith(b"\xef\xbb\xbf")
        t = raw.decode("utf-8-sig")
        for row, ch in where.items():
            m = re.search(r'(\{\s*"Name":\s*"' + re.escape(row) + r'".*?"EventTag":\s*"[^"]*")(,\s*"Voice":\s*"[^"]*")?(\s*\})', t, re.S)
            if not m:
                continue
            found.add(row)
            voice = ', "Voice": "/Game/Main/Audio/VO/{0}/{1}.{1}"'.format(ch, row)
            t = t[:m.start()] + m.group(1) + voice + m.group(3) + t[m.end():]
        json.loads(t)
        open(p, "wb").write((b"\xef\xbb\xbf" if bom else b"") + t.encode("utf-8"))
    # Rows with no final audio (e.g. heat intros without rows) are just reported.
    for row in sorted(set(where) - found):
        print("note: no DataTable row for", row, "(audio imported, not linked)")
    print("linked", len(found), "rows")


link(build_finals())
