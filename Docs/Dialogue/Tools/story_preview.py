"""Writes Saved/VO_Review/Final/story.html: every voiced row in story order (Phase 1 -> police -> return -> raid), with
a Play-all button. Reads the JSON Voice keys, plays Final/<Char>/<Row>.mp3. No credits."""
import html, json, os

PROJECT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
DATA = os.path.join(PROJECT, "Content", "Main", "Data")
FINAL = os.path.join(PROJECT, "Saved", "VO_Review", "Final")


def rows(fn):
    return json.load(open(os.path.join(DATA, fn), encoding="utf-8-sig"))


p1 = rows("Dialogue_Phase1.json")
order = [("Phase 1: Bhai gives the job", [r for r in p1 if r["Name"].startswith("Bhai_") and not r["Name"].startswith("Bhai_R")]),
         ("Phase 1: Gupta's shop", [r for r in p1 if r["Name"].startswith("Shop_")]),
         ("Phase 1: witnesses + police", rows("Barks_Police.json")),
         ("Phase 1: back to Bhai", [r for r in p1 if r["Name"].startswith("Bhai_R")]),
         ("Phase 2: raid intro", rows("Dialogue_GangWar.json")),
         ("Phase 2: gang war barks", rows("Barks_Gang.json"))]
items = []
for section, rs in order:
    for r in rs:
        v = r.get("Voice", "")
        if not v:
            continue
        ch = v.split("/")[-2]
        items.append([section, r["Name"], r["Speaker"], r["Line"], "{}/{}.mp3".format(ch, r["Name"])])

page = """<!doctype html><meta charset=utf-8><title>Hafta VO story</title><style>
body{font-family:Arial;margin:16px;max-width:820px}li{padding:5px;border-bottom:1px solid #ddd;cursor:pointer}
li.on{background:#ffeeb0}h3{margin:18px 0 4px}small{color:#777}button{font-size:16px;padding:6px 14px}</style>
<h2>Hafta Vasooli: all voice lines in story order</h2>
<p><button id=play>&#9654; Play all</button> <button id=stop>&#9632; Stop</button> <small>Click a line to play it alone.</small></p>
<audio id=a controls style="width:100%"></audio><div id=list></div><script>
const L=""" + json.dumps(items, ensure_ascii=False) + """;
const a=document.getElementById('a'),box=document.getElementById('list');let i=-1,all=false,lis=[],sec='',ol;
L.forEach((r,k)=>{if(r[0]!=sec){sec=r[0];const h=document.createElement('h3');h.textContent=sec;box.appendChild(h);ol=document.createElement('ol');box.appendChild(ol)}
const li=document.createElement('li');li.innerHTML='<b>'+r[2]+'</b> <small>'+r[1]+'</small><br>'+r[3];li.onclick=()=>{all=false;go(k)};ol.appendChild(li);lis.push(li)});
function go(k){i=k;lis.forEach((e,n)=>e.className=n==k?'on':'');a.src=L[k][4];a.play();lis[k].scrollIntoView({block:'nearest'})}
a.onended=()=>{if(all&&i+1<L.length)setTimeout(()=>go(i+1),400)};
document.getElementById('play').onclick=()=>{all=true;go(0)};document.getElementById('stop').onclick=()=>{all=false;a.pause()};
</script>"""
open(os.path.join(FINAL, "story.html"), "w", encoding="utf-8").write(page)
print("story.html:", len(items), "lines")
