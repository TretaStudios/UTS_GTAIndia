"""ElevenLabs VO helper for the dialogue sheet. Reads the key from ELEVENLABS_API_KEY (process env,
else the Windows User env var). Never prints the key.

  check                          -> account tier + characters used/limit (free)
  search [--gender male] [--age middle_aged] [--q deep] [--n 8] [--out DIR]
                                 -> lists Hindi library voices, downloads their preview mp3s (free)
  tts VOICE_ID "text" OUT.mp3 [--stability .5 --similarity .8 --style .3]
                                 -> generates ONE line (costs ~len(text) credits). Skips if OUT exists.
"""
import json, os, sys, argparse, urllib.request, urllib.parse

API = "https://api.elevenlabs.io"

def key():
    k = os.environ.get("ELEVENLABS_API_KEY")
    if not k and os.name == "nt":
        import winreg
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, "Environment") as h:
                k = winreg.QueryValueEx(h, "ELEVENLABS_API_KEY")[0]
        except OSError:
            pass
    if not k:
        sys.exit("ELEVENLABS_API_KEY not set")
    return k.strip()

def req(path, body=None, raw=False):
    r = urllib.request.Request(API + path, data=json.dumps(body).encode() if body else None,
                               headers={"xi-api-key": key(), "Content-Type": "application/json"},
                               method="POST" if body else "GET")
    try:
        with urllib.request.urlopen(r, timeout=60) as resp:
            d = resp.read()
            return d if raw else json.loads(d)
    except urllib.error.HTTPError as e:
        sys.exit(f"HTTP {e.code}: {e.read().decode(errors='replace')[:400]}")

def check():
    s = req("/v1/user/subscription")
    print(f"tier={s.get('tier')} used={s.get('character_count')} limit={s.get('character_limit')} "
          f"left={s.get('character_limit', 0) - s.get('character_count', 0)} "
          f"voice_slots={s.get('voice_slots_used')}/{s.get('voice_limit')} reset_unix={s.get('next_character_count_reset_unix')}")

def search(a):
    q = {"page_size": a.n, "language": "hi"}
    if a.gender: q["gender"] = a.gender
    if a.age: q["age"] = a.age
    if a.q: q["search"] = a.q
    d = req("/v1/shared-voices?" + urllib.parse.urlencode(q))
    os.makedirs(a.out, exist_ok=True)
    for v in d.get("voices", []):
        name = v.get("name", "?")
        safe = "".join(c if c.isalnum() else "_" for c in name)[:40]
        print(f"- {name} | id={v.get('voice_id')} | {v.get('gender')}/{v.get('age')}/{v.get('accent')} | "
              f"use={v.get('category')} | {(v.get('description') or '')[:110]}")
        url = v.get("preview_url")
        if url:
            p = os.path.join(a.out, f"{safe}_{v.get('voice_id')}.mp3")
            if not os.path.exists(p):
                urllib.request.urlretrieve(url, p)

def tts(a):
    if os.path.exists(a.out):
        print("exists, skipped (no credits used):", a.out); return
    body = {"text": a.text, "model_id": a.model,
            "voice_settings": {"stability": a.stability, "similarity_boost": a.similarity, "style": a.style, "speed": a.speed}}
    audio = req(f"/v1/text-to-speech/{a.voice_id}?output_format=mp3_44100_64", body, raw=True)
    os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
    open(a.out, "wb").write(audio)
    print(f"wrote {a.out} ({len(a.text)} chars billed approx)")

p = argparse.ArgumentParser(); sp = p.add_subparsers(dest="cmd", required=True)
sp.add_parser("check")
s = sp.add_parser("search"); s.add_argument("--gender"); s.add_argument("--age"); s.add_argument("--q")
s.add_argument("--n", type=int, default=8); s.add_argument("--out", default="Saved/VO_Review/previews")
t = sp.add_parser("tts"); t.add_argument("voice_id"); t.add_argument("text"); t.add_argument("out")
t.add_argument("--model", default="eleven_multilingual_v2"); t.add_argument("--stability", type=float, default=0.5)
t.add_argument("--similarity", type=float, default=0.8); t.add_argument("--style", type=float, default=0.3)
t.add_argument("--speed", type=float, default=1.0)
a = p.parse_args()
{"check": lambda: check(), "search": lambda: search(a), "tts": lambda: tts(a)}[a.cmd]()
