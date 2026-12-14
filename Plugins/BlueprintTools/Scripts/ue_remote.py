"""
Thin CLI over the engine's Python Remote Execution, to drive an OPEN editor from outside.

    python ue_remote.py ping                       # is an editor listening? prints its project/engine info
    python ue_remote.py exec "print('hi')"         # run a statement (output also goes to the editor Output Log)
    python ue_remote.py run <file.py> [args...]    # run a script file inside the editor (args go to sys.argv)

Exit code 0 = ok, 1 = the script raised / failed, 2 = no editor found (use the headless commandlet instead:
UnrealEditor-Cmd GTAIndia.uproject -run=pythonscript -script=<file> -unattended -nullrhi).

Needs `bRemoteExecution=True` in Config/DefaultEngine.ini (already set) and an editor restart after the first change.
remote_execution.py is imported from the ENGINE (not copied). Override the engine folder with UE_ROOT.
Use any Python 3 (UE ships one: <UE>/Engine/Binaries/ThirdParty/Python3/Win64/python.exe).
"""
import os
import sys
import time

UE_ROOT = os.environ.get("UE_ROOT", r"C:\Program Files\Epic Games\UE_5.6")
ENGINE_PY = os.path.join(UE_ROOT, "Engine", "Plugins", "Experimental", "PythonScriptPlugin", "Content", "Python")
sys.path.insert(0, ENGINE_PY)

try:
    import remote_execution as rx
except ImportError:
    print("ERROR: remote_execution.py not found in " + ENGINE_PY + " (set UE_ROOT)")
    sys.exit(2)

DISCOVER_SECONDS = 4.0


def connect():
    """Starts discovery and opens a command connection to the first editor found. Returns the session or None."""
    session = rx.RemoteExecution()
    session.start()
    deadline = time.time() + DISCOVER_SECONDS
    while time.time() < deadline and not session.remote_nodes:
        time.sleep(0.2)
    if not session.remote_nodes:
        session.stop()
        return None
    # Several editors can listen at once (e.g. another project open). Pick the one whose project matches
    # UE_PROJECT (default GTAIndia); wait a bit longer for it if another editor answered first.
    want = os.environ.get("UE_PROJECT", "GTAIndia").lower()
    def pick():
        for n in session.remote_nodes:
            if want and want in str(n.get("project_name", "")).lower():
                return n
        return None
    node = pick()
    while node is None and time.time() < deadline + DISCOVER_SECONDS:
        time.sleep(0.2)
        node = pick()
    if node is None:
        print("ERROR: no editor for project '%s'. Found: %s" % (want, [n.get("project_name") for n in session.remote_nodes]))
        session.stop()
        return None
    session.open_command_connection(node)
    return session


def run_code(session, code, file_mode):
    mode = rx.MODE_EXEC_FILE if file_mode else rx.MODE_EXEC_STATEMENT
    result = session.run_command(code, unattended=True, exec_mode=mode, raise_on_failure=False)
    for line in result.get("output", []):
        text = line.get("output", "").rstrip()
        if text:
            print(text)
    if not result.get("success"):
        print("ERROR: " + str(result.get("result")))
        return 1
    res = result.get("result")
    if res not in (None, "None", ""):
        print(res)
    return 0


def main(argv):
    if not argv or argv[0] not in ("ping", "exec", "run"):
        print(__doc__)
        return 1
    session = connect()
    if session is None:
        print("ERROR: no Unreal editor found (editor closed? bRemoteExecution off? VPN blocking multicast 239.0.0.1?)."
              " Fallback: headless UnrealEditor-Cmd -run=pythonscript.")
        return 2
    try:
        cmd = argv[0]
        if cmd == "ping":
            node = session.remote_nodes[0]
            print("OK editor found: " + str(node))
            return run_code(session, "import unreal; print('project=' + unreal.Paths.get_project_file_path() + "
                                     "' engine=' + unreal.SystemLibrary.get_engine_version())", False)
        if cmd == "exec":
            if len(argv) < 2:
                print("ERROR: exec needs code")
                return 1
            return run_code(session, argv[1], False)
        # run: execute the file with sys.argv set, via exec so it works for any path.
        if len(argv) < 2 or not os.path.isfile(argv[1]):
            print("ERROR: run needs an existing .py file")
            return 1
        path = os.path.abspath(argv[1])
        args = [path] + argv[2:]
        code = "import sys, runpy; sys.argv = %r; _ = runpy.run_path(%r, run_name='__main__')" % (args, path)
        return run_code(session, code, False)
    finally:
        session.stop()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
