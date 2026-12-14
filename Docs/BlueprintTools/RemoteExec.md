# Python Remote Execution

Lets a script outside the editor run Python **inside the open editor** (same Python as the editor's console).

## One-time setup (done)
`Config/DefaultEngine.ini`:
```
[/Script/PythonScriptPlugin.PythonScriptPluginSettings]
bRemoteExecution=True
```
Restart the editor once after this is set. Listens on multicast `239.0.0.1:6766` (localhost-only by default).
First run may show a **Windows Firewall** prompt → allow on Private networks.

## CLI — `Plugins/BlueprintTools/Scripts/ue_remote.py`
Any Python 3 works; UE ships one: `C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe`.

```powershell
$py = "C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
& $py Plugins\BlueprintTools\Scripts\ue_remote.py ping
& $py Plugins\BlueprintTools\Scripts\ue_remote.py exec "print('hi')"
& $py Plugins\BlueprintTools\Scripts\ue_remote.py run Plugins\BlueprintTools\Scripts\test_bp_tools.py
```
| Command | Does |
|---|---|
| `ping` | finds the editor, prints project + engine version |
| `exec "<code>"` | runs a statement; output printed here **and** in the editor Output Log |
| `run <file.py> [args]` | runs a file in the editor; `sys.argv` = file + args |

Exit codes: `0` ok · `1` script raised · `2` no editor found.
`remote_execution.py` is imported from the **engine folder** (not copied). Other engine install → set `UE_ROOT`.

## Using bp.py remotely
Inside the editor `bp.py` isn't on `sys.path`. Prefix your code:
```python
import sys; sys.path.insert(0, r"D:\Naresh\UnrealProject\GTAIndia\Plugins\BlueprintTools\Scripts"); import bp
```

## Troubleshooting
| Symptom | Fix |
|---|---|
| `ping` says no editor | Editor not open, or opened before the ini change → restart it. |
| Still nothing | VPN / firewall blocking multicast → disable VPN, allow UnrealEditor.exe on Private network. |
| Don't want the editor open | Headless: `UnrealEditor-Cmd.exe GTAIndia.uproject -run=pythonscript -script=<file> -unattended -nullrhi` (editor must be **closed**). |
| Security | Remote exec runs arbitrary code in your editor: only on your own machine, never on a shared network. |