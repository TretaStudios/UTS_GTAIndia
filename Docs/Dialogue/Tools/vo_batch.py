"""Batch VO generation from a JSON spec. Each take is generated ONCE: existing files are skipped (no credits).
Usage: python vo_batch.py SPEC.json
Spec: {"voice_id": "...", "model": "eleven_v3", "stability": 0.5, "speed": 1.0, "out_dir": "Saved/VO_Review/Bhai",
       "lines": [{"id": "Bhai_02", "roman": "...", "takes": {"A": "[tag] देवनागरी", "B": "..."}}]}
Writes <out_dir>/<id>_<take>.mp3 and <out_dir>/review.html (audio players, Roman line, VO text).
"""
import json, os, sys, html, subprocess

spec = json.load(open(sys.argv[1], encoding="utf-8"))
tool = os.path.join(os.path.dirname(os.path.abspath(__file__)), "eleven_vo.py")
out = spec["out_dir"]; os.makedirs(out, exist_ok=True)
billed = 0
for ln in spec["lines"]:
    for take, text in ln["takes"].items():
        p = os.path.join(out, f"{ln['id']}_{take}.mp3")
        if os.path.exists(p):
            continue
        r = subprocess.run([sys.executable, tool, "tts", spec["voice_id"], text, p, "--model", spec.get("model", "eleven_v3"),
                            "--stability", str(spec.get("stability", 0.5)), "--speed", str(spec.get("speed", 1.0))],
                           capture_output=True, text=True, encoding="utf-8")
        if r.returncode:
            sys.exit(f"FAILED {p}: {r.stdout}{r.stderr}")
        billed += len(text)
        print("ok", p)

rows = []
for ln in spec["lines"]:
    cells = "".join(
        f"<div class=t><b>{k}</b> <audio controls preload=none src='{html.escape(ln['id'])}_{k}.mp3'></audio>"
        f"<div class=vo>{html.escape(v)}</div></div>" for k, v in ln["takes"].items())
    rows.append(f"<tr><td><b>{html.escape(ln['id'])}</b><br>{html.escape(ln['roman'])}</td><td>{cells}</td></tr>")
page = ("<!doctype html><meta charset=utf-8><title>VO review</title><style>body{font-family:Arial;margin:16px}"
        "td{border-bottom:1px solid #ccc;padding:8px;vertical-align:top}.t{margin:4px 0}.vo{color:#666;font-size:12px}"
        "</style><h2>" + html.escape(spec.get("title", "VO review")) + "</h2><table>" + "".join(rows) + "</table>")
open(os.path.join(out, "review.html"), "w", encoding="utf-8").write(page)
print(f"done, approx chars billed this run: {billed}")
