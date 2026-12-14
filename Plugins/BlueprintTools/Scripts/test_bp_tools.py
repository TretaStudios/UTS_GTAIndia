"""
Headless self-test for the live-edit tools (reroute, cast, comments, auto layout, export format).
Creates /Game/Main/Scratch/BP_ToolTest, exercises the tools, then DELETES the scratch asset. Result: Saved/BlueprintText/_test_result.txt

    UnrealEditor-Cmd.exe GTAIndia.uproject -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import os
import re
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bp  # noqa: E402

SCRATCH = "/Game/Main/Scratch/BP_ToolTest"
results = []


def check(name, cond, detail=""):
    results.append((name, bool(cond), detail))
    unreal.log(("PASS " if cond else "FAIL ") + name + (" :: " + detail if detail and not cond else ""))


def positions(text):
    """{node id: (x, y)} and {node id: title} from an export."""
    pos, titles = {}, {}
    for m in re.finditer(r"^\[N(\d+)\] (.*?)  \((\w+)\).*? @(-?\d+),(-?\d+)$", text, re.M):
        pos[int(m.group(1))] = (int(m.group(4)), int(m.group(5)))
        titles[int(m.group(1))] = m.group(2)
    return pos, titles


def main():
    unreal.EditorAssetLibrary.delete_asset(SCRATCH)  # leftovers from an aborted run
    r = unreal.BlueprintEditTools.create_blueprint(SCRATCH, "/Script/Engine.Actor")
    check("create scratch BP", not r.startswith("ERROR"), r)
    g = bp.graph(SCRATCH, "EventGraph")

    # --- basic add + link + cast + reroute
    ev = g.add("override:/Script/Engine.Actor:ReceiveBeginPlay", 0, 0)
    pr = g.add("call:/Script/Engine.KismetSystemLibrary:PrintString", 400, 0)
    g.link(ev, "", pr, "")
    check("add + link BeginPlay -> PrintString", True)

    pawn = g.add("call:/Script/Engine.GameplayStatics:GetPlayerPawn", 0, 300)
    cast = g.add("cast:/Script/Engine.Character", 400, 300)
    g.link(pawn, "ReturnValue", cast, "Object")
    text = g.read()
    check("cast spec makes 'Cast To Character'", "Cast To Character" in text, text)
    check("cast Object input linked from GetPlayerPawn", "<- N" in text and "Object" in text)
    rr = g.reroute(pawn, "ReturnValue", cast, "Object")
    text = g.read()
    check("reroute adds ~knot", "~knot" in text)
    check("export has @x,y", re.search(r" @-?\d+,-?\d+", text) is not None)

    # --- cast spec with bad class errors and leaves the graph unchanged
    try:
        g.add("cast:/Script/Engine.DoesNotExist")
        check("bad cast class raises", False)
    except bp.BPError:
        check("bad cast class raises", True)

    # --- node comment bubble
    g.note(pr, "prints hello")
    check("node comment in export", "// prints hello" in g.read())

    # --- comment colours
    box = g.comment([pawn, cast], "[Data] pawn", "Data")
    text = g.read()
    check("wrap comment present with purpose=Data", "purpose=Data" in text and "[Data] pawn" in text, text)
    try:
        g.comment([pawn], "x", "Nope")
        check("unknown purpose raises", False)
    except bp.BPError:
        check("unknown purpose raises", True)

    # --- shared pure node feeding an early AND a late consumer -> backward wire -> reroutes
    seq = g.add("class:K2Node_ExecutionSequence", 0, 600)
    a = g.add("call:/Script/Engine.KismetSystemLibrary:PrintString", 100, 900)
    b = g.add("call:/Script/Engine.KismetSystemLibrary:PrintString", 100, 700)
    c = g.add("call:/Script/Engine.KismetSystemLibrary:PrintString", 100, 800)
    d = g.add("call:/Script/Engine.KismetSystemLibrary:PrintString", 100, 1000)
    p = g.add("call:/Script/Engine.KismetSystemLibrary:GetObjectName", 100, 1200)
    g.link(seq, "then_0", a, "")
    g.link(a, "", b, "")
    g.link(b, "", c, "")
    g.link(seq, "then_1", d, "")
    g.link(p, "ReturnValue", c, "InString")
    g.link(p, "ReturnValue", d, "InString")
    inner = g.comment([a, b], "[Logic] first two", "Logic")

    before = g.read()
    msg = g.layout()  # includes backup
    check("auto layout reports", "laid out" in msg, msg)
    backups = os.path.join(unreal.Paths.project_saved_dir(), "BlueprintText", "_backup")
    check("backup folder created", os.path.isdir(backups) and any(n.startswith("BP_ToolTest_") for n in os.listdir(backups)))
    after = g.read()
    pos, titles = positions(after)
    check("layout added reroutes for backward wire", after.count("~knot") >= 3, "knots=" + str(after.count("~knot")))

    # exec order left->right: find the id of each print by following the export is heavy; use ListNodes (guid -> x,y)
    nodes = {}
    for line in unreal.BlueprintEditTools.list_nodes(SCRATCH, "EventGraph").splitlines():
        f = line.split("\t")
        nodes[f[6].replace("-", "").upper()] = (int(f[2]), int(f[3]))
    key = lambda guid: guid.replace("-", "").upper()
    xa, xb, xc = nodes[key(a)][0], nodes[key(b)][0], nodes[key(c)][0]
    check("exec flows left->right (a<b<c)", xa < xb < xc, "{} {} {}".format(xa, xb, xc))
    check("event before its first call", nodes[key(ev)][0] < nodes[key(pr)][0])
    check("pure node left of its first consumer", nodes[key(p)][0] < xc, "{} vs {}".format(nodes[key(p)][0], xc))
    check("second branch below first", nodes[key(d)][1] > nodes[key(a)][1])
    check("lanes separated (BeginPlay lane above Sequence lane)", nodes[key(seq)][1] > nodes[key(ev)][1])
    check("all positions unique", len(set(nodes.values())) == len(nodes))
    m = re.search(r"box w=(\d+) h=(\d+).*purpose=Logic members=([N\d,]*)", after)
    check("Logic comment refit keeps its 2 members", m is not None and len(m.group(3).split(",")) >= 2, after[-600:])

    # --- layout is idempotent about auto-reroutes (no pile-up on a second run)
    k1 = after.count("~knot")
    g.layout(backup=False)
    k2 = g.read().count("~knot")
    check("second layout doesn't pile up reroutes", k2 == k1, "{} -> {}".format(k1, k2))

    # --- refresh + compile
    check("refresh ok", "refreshed" in g.refresh())
    try:
        g.save()
        check("compile + save after edits", True)
    except bp.BPError as e:
        check("compile + save after edits", False, str(e))

    # --- AutoLayout refuses a non-existent graph
    try:
        bp.graph(SCRATCH, "NoSuchGraph").layout(backup=False)
        check("layout on missing graph raises", False)
    except bp.BPError:
        check("layout on missing graph raises", True)

    # --- cleanup
    deleted = unreal.EditorAssetLibrary.delete_asset(SCRATCH)
    check("scratch BP deleted", deleted)
    scratch_dir = os.path.join(unreal.Paths.project_content_dir(), "Main", "Scratch")
    try:
        os.rmdir(scratch_dir)
    except OSError:
        pass

    out = os.path.join(unreal.Paths.project_saved_dir(), "BlueprintText", "_test_result.txt")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8") as f:
        for name, ok, detail in results:
            f.write("{} {}\n".format("PASS" if ok else "FAIL", name))
            if not ok and detail:
                f.write("    " + detail.replace("\n", "\n    ")[:1500] + "\n")
        f.write("TOTAL {} / {}\n".format(sum(1 for r in results if r[1]), len(results)))
    unreal.log("bp tests: {} / {} passed -> {}".format(sum(1 for r in results if r[1]), len(results), out))


try:
    main()
except Exception as e:  # make failures visible in the result file too
    unreal.log_error("bp test crashed: {}".format(e))
    out = os.path.join(unreal.Paths.project_saved_dir(), "BlueprintText", "_test_result.txt")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8") as f:
        f.write("CRASH {}\n".format(e))
    raise
