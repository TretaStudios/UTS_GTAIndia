"""Build designer guide PDFs from markdown. Stdlib only.

Usage (UE bundled python works):
  python build_pdf.py            -> builds every Docs/Guide/NN_*.md into Docs/Guide/PDF/*.pdf
  python build_pdf.py 03_NPC.md  -> builds one

Markdown subset: # headings, paragraphs, - / 1. lists (one nesting level via 2+ spaces),
| tables |, ```code```, > notes, **bold**, *italic*, `code`, [text](url), --- rule.
Diagrams: a fenced block tagged ```flow, one row per line, boxes split by "->":
    Player presses E -> Interaction trace -> Dialogue starts
  A line starting with "|" is a caption under the row.
Callouts: "> TIP:", "> WARN:", "> NOTE:" give coloured boxes.
"""
import html, os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
GUIDE = os.path.dirname(HERE)            # Docs/Guide
OUT = os.path.join(GUIDE, "PDF")
BROWSERS = [
    r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
    r"C:\Program Files\Google\Chrome\Application\chrome.exe",
]

CSS = """
@page { size: A4; margin: 18mm 16mm 18mm 16mm; }
body { font-family: 'Segoe UI', Arial, sans-serif; font-size: 10.5pt; color: #1d232b; line-height: 1.45; }
h1 { font-size: 24pt; color: #0f3b5f; border-bottom: 3px solid #e07a1f; padding-bottom: 6px; margin: 0 0 4px; }
.sub { color: #5a6673; margin-bottom: 18px; }
h2 { font-size: 15pt; color: #0f3b5f; margin-top: 22px; border-bottom: 1px solid #d5dbe1; padding-bottom: 3px; page-break-after: avoid; }
h3 { font-size: 12pt; color: #1f5582; margin-top: 16px; page-break-after: avoid; }
h4 { font-size: 10.5pt; color: #333; margin-top: 12px; page-break-after: avoid; }
code { font-family: Consolas, monospace; font-size: 9pt; background: #f1f3f5; padding: 0 3px; border-radius: 3px; }
pre { background: #f4f6f8; border: 1px solid #dde2e6; padding: 8px 10px; font-size: 8.8pt; white-space: pre-wrap; page-break-inside: avoid; }
pre code { background: none; padding: 0; }
table { border-collapse: collapse; width: 100%; margin: 8px 0 12px; font-size: 9.2pt; page-break-inside: auto; }
tr { page-break-inside: avoid; }
th { background: #0f3b5f; color: #fff; text-align: left; padding: 5px 6px; }
td { border-bottom: 1px solid #e1e5e9; padding: 4px 6px; vertical-align: top; }
tr:nth-child(even) td { background: #f8f9fa; }
blockquote { margin: 10px 0; padding: 7px 12px; border-left: 4px solid #8a96a3; background: #f4f6f8; page-break-inside: avoid; }
blockquote.tip { border-color: #2e9b5a; background: #eef8f1; }
blockquote.warn { border-color: #d9534f; background: #fdf0ef; }
blockquote.note { border-color: #1f78c1; background: #eef5fc; }
blockquote p { margin: 2px 0; }
.toc { background: #f4f6f8; border: 1px solid #dde2e6; padding: 8px 16px; margin-bottom: 14px; }
.toc ol { margin: 4px 0; padding-left: 20px; } .toc a { color: #1f5582; text-decoration: none; }
.flow { margin: 10px 0 14px; page-break-inside: avoid; }
.row { display: flex; align-items: center; flex-wrap: wrap; gap: 4px; margin: 4px 0; }
.box { border: 1.5px solid #1f5582; background: #eaf2fa; border-radius: 6px; padding: 5px 9px; font-size: 9pt; max-width: 170px; text-align: center; }
.box.first { background: #fdebd9; border-color: #e07a1f; }
.arrow { color: #e07a1f; font-weight: bold; font-size: 13pt; padding: 0 2px; }
.cap { font-size: 8.5pt; color: #5a6673; margin: 0 0 6px 4px; font-style: italic; }
hr { border: 0; border-top: 1px solid #d5dbe1; margin: 16px 0; }
.footer { margin-top: 26px; font-size: 8pt; color: #8a96a3; border-top: 1px solid #e1e5e9; padding-top: 4px; }
"""


def inline(s):
    s = html.escape(s, quote=False)
    s = re.sub(r"`([^`]+)`", r"<code>\1</code>", s)
    s = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", s)
    s = re.sub(r"(?<![\w*])\*([^*\n]+)\*(?!\w)", r"<em>\1</em>", s)
    s = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", r'<a href="\2">\1</a>', s)
    return s


def slug(t):
    return re.sub(r"[^a-z0-9]+", "-", t.lower()).strip("-")


def flow(lines):
    out = ['<div class="flow">']
    for ln in lines:
        if not ln.strip():
            continue
        if ln.lstrip().startswith("|"):
            out.append(f'<div class="cap">{inline(ln.lstrip()[1:].strip())}</div>')
            continue
        parts = [p.strip() for p in ln.split("->")]
        cells = []
        for i, p in enumerate(parts):
            cls = "box first" if i == 0 else "box"
            cells.append(f'<div class="{cls}">{inline(p)}</div>')
        out.append('<div class="row">' + '<span class="arrow">&#10140;</span>'.join(cells) + "</div>")
    out.append("</div>")
    return "\n".join(out)


def table(rows):
    def cells(r):
        return [c.strip() for c in r.strip().strip("|").split("|")]
    head = cells(rows[0])
    body = [cells(r) for r in rows[2:]]
    h = "".join(f"<th>{inline(c)}</th>" for c in head)
    b = "".join("<tr>" + "".join(f"<td>{inline(c)}</td>" for c in r) + "</tr>" for r in body)
    return f"<table><thead><tr>{h}</tr></thead><tbody>{b}</tbody></table>"


def convert(md):
    lines = md.splitlines()
    out, toc, i = [], [], 0
    title, sub = "Guide", ""
    while i < len(lines):
        ln = lines[i]
        if ln.startswith("```"):
            tag = ln[3:].strip()
            j = i + 1
            block = []
            while j < len(lines) and not lines[j].startswith("```"):
                block.append(lines[j]); j += 1
            if tag == "flow":
                out.append(flow(block))
            else:
                out.append("<pre><code>" + html.escape("\n".join(block)) + "</code></pre>")
            i = j + 1; continue
        m = re.match(r"^(#{1,4})\s+(.*)", ln)
        if m:
            lvl, txt = len(m.group(1)), m.group(2).strip()
            if lvl == 1:
                title = txt
                out.append(f"<h1>{inline(txt)}</h1>")
                if i + 1 < len(lines) and lines[i + 1].startswith("_") and lines[i + 1].endswith("_"):
                    sub = lines[i + 1].strip("_")
                    out.append(f'<div class="sub">{inline(sub)}</div>'); i += 1
                out.append("<!--TOC-->")
            else:
                sid = slug(txt)
                if lvl == 2:
                    toc.append((sid, txt))
                out.append(f'<h{lvl} id="{sid}">{inline(txt)}</h{lvl}>')
            i += 1; continue
        if ln.strip() == "---":
            out.append("<hr>"); i += 1; continue
        if ln.lstrip().startswith("|") and i + 1 < len(lines) and re.match(r"^\s*\|[\s:|-]+\|\s*$", lines[i + 1]):
            j = i
            rows = []
            while j < len(lines) and lines[j].lstrip().startswith("|"):
                rows.append(lines[j]); j += 1
            out.append(table(rows)); i = j; continue
        if ln.startswith(">"):
            j = i; block = []
            while j < len(lines) and lines[j].startswith(">"):
                block.append(lines[j][1:].strip()); j += 1
            cls = ""
            mm = re.match(r"^(TIP|WARN|NOTE):\s*(.*)", block[0])
            if mm:
                cls = mm.group(1).lower()
                label = {"tip": "Tip", "warn": "Watch out", "note": "Note"}[cls]
                block[0] = f"**{label}:** " + mm.group(2)
            paras = "".join(f"<p>{inline(b)}</p>" for b in block if b)
            out.append(f'<blockquote class="{cls}">{paras}</blockquote>'); i = j; continue
        if re.match(r"^\s*([-*]|\d+\.)\s+", ln):
            j = i; html_l = []; stack = []
            while j < len(lines) and (re.match(r"^\s*([-*]|\d+\.)\s+", lines[j]) or (lines[j].startswith("    ") and lines[j].strip())):
                l2 = lines[j]
                mm = re.match(r"^(\s*)([-*]|\d+\.)\s+(.*)", l2)
                if not mm:  # continuation line
                    html_l[-1] = html_l[-1][:-5] + " " + inline(l2.strip()) + "</li>"; j += 1; continue
                depth = 1 if len(mm.group(1)) >= 2 else 0
                kind = "ol" if mm.group(2)[0].isdigit() else "ul"
                while len(stack) > depth + 1:
                    html_l.append(f"</{stack.pop()}>")
                if len(stack) == depth + 1 and stack[-1] != kind:
                    html_l.append(f"</{stack.pop()}>")
                if len(stack) < depth + 1:
                    stack.append(kind); html_l.append(f"<{kind}>")
                html_l.append(f"<li>{inline(mm.group(3))}</li>")
                j += 1
            while stack:
                html_l.append(f"</{stack.pop()}>")
            out.append("\n".join(html_l)); i = j; continue
        if not ln.strip():
            i += 1; continue
        j = i; para = []
        while j < len(lines) and lines[j].strip() and not re.match(r"^(#|```|>|\||\s*([-*]|\d+\.)\s|---$)", lines[j]):
            para.append(lines[j].strip()); j += 1
        if not para:
            para = [ln.strip()]; j = i + 1
        out.append(f"<p>{inline(' '.join(para))}</p>"); i = j
    tochtml = '<div class="toc"><strong>Contents</strong><ol>' + "".join(
        f'<li><a href="#{s}">{inline(t)}</a></li>' for s, t in toc) + "</ol></div>"
    body = "\n".join(out).replace("<!--TOC-->", tochtml, 1)
    return title, f'<!DOCTYPE html><html><head><meta charset="utf-8"><title>{html.escape(title)}</title><style>{CSS}</style></head><body>{body}<div class="footer">GTAIndia designer guide &middot; source: Docs/Guide (edit the .md, then rerun tools/build_pdf.py)</div></body></html>'


def build(md_path):
    browser = next((b for b in BROWSERS if os.path.exists(b)), None)
    if not browser:
        sys.exit("No Edge/Chrome found for PDF printing")
    with open(md_path, encoding="utf-8-sig") as f:
        _, page = convert(f.read())
    os.makedirs(OUT, exist_ok=True)
    name = os.path.splitext(os.path.basename(md_path))[0]
    html_path = os.path.join(OUT, name + ".html")
    with open(html_path, "w", encoding="utf-8") as f:
        f.write(page)
    pdf = os.path.join(OUT, name + ".pdf")
    prof = tempfile.mkdtemp(prefix="pdfprof_")
    subprocess.run([browser, "--headless=new", "--disable-gpu", "--no-pdf-header-footer",
                    f"--user-data-dir={prof}", f"--print-to-pdf={pdf}", "file:///" + html_path.replace("\\", "/")],
                   check=True, capture_output=True, timeout=120)
    os.remove(html_path)
    print("built", pdf)


if __name__ == "__main__":
    targets = sys.argv[1:] or sorted(f for f in os.listdir(GUIDE) if re.match(r"^\d\d_.*\.md$", f))
    for t in targets:
        build(t if os.path.isabs(t) else os.path.join(GUIDE, t))
