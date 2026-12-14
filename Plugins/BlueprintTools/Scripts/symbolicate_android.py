"""Symbolicate an Android UE crash (logcat or the game's Saved/Logs/*.log) into function names.

Usage (plain Python 3, no editor needed):
    python Plugins/BlueprintTools/Scripts/symbolicate_android.py crash.txt
    python Plugins/BlueprintTools/Scripts/symbolicate_android.py crash.txt --so path/to/libUnreal.so
    python Plugins/BlueprintTools/Scripts/symbolicate_android.py --offsets 0x314A678 0xA0A7D70

Where to get the input:
    adb logcat -d > crash.txt                                   (right after the crash)
    adb pull /sdcard/Android/data/com.Treta.GTAIndia/files/UnrealGame/GTAIndia/GTAIndia/Saved/Logs/GTAIndia.log

The symbol .so must come from the SAME build as the installed APK. UE writes it next to the APK:
    Binaries/Android/<Project>_Symbols_v<N>/<Project>arm64/libUnreal.so
The script picks the newest one and warns when it is older than Binaries/Android/*.apk.
"""
import argparse
import glob
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
NDK_VERSION = "27.2.12479018"  # UE 5.6 (Engine/Config/Android/Android_SDK.json)
OFFSET_RE = re.compile(r"libUnreal\.so\s*(?:\(|\+\s*)?(0x[0-9A-Fa-f]+)")


def find_addr2line():
    sdk = os.environ.get("ANDROID_HOME") or os.path.join(os.environ.get("LOCALAPPDATA", ""), "Android", "Sdk")
    for ndk in [os.environ.get("NDKROOT", ""), os.path.join(sdk, "ndk", NDK_VERSION)] + sorted(
            glob.glob(os.path.join(sdk, "ndk", "*")), reverse=True):
        exe = os.path.join(ndk, "toolchains", "llvm", "prebuilt", "windows-x86_64", "bin", "llvm-addr2line.exe")
        if ndk and os.path.isfile(exe):
            return exe
    sys.exit("llvm-addr2line.exe not found. Install NDK %s or set NDKROOT." % NDK_VERSION)


def find_symbols():
    cands = glob.glob(os.path.join(ROOT, "Binaries", "Android", "*_Symbols_v*", "**", "libUnreal.so"), recursive=True)
    if not cands:
        sys.exit("No Binaries/Android/*_Symbols_v*/**/libUnreal.so. Package a Development build first.")
    so = max(cands, key=os.path.getmtime)
    apks = glob.glob(os.path.join(ROOT, "Binaries", "Android", "*.apk"))
    if apks and os.path.getmtime(max(apks, key=os.path.getmtime)) - os.path.getmtime(so) > 3600:
        print("WARNING: symbols are >1 h older than the newest APK - they may not match the installed build.\n")
    return so


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("log", nargs="?", help="logcat / UE log containing '[Callstack] ... libUnreal.so(0x...)' lines")
    ap.add_argument("--so", help="libUnreal.so with symbols (default: newest Binaries/Android/*_Symbols_v*)")
    ap.add_argument("--offsets", nargs="*", default=[], help="raw offsets instead of a log file")
    args = ap.parse_args()

    offsets = list(args.offsets)
    if args.log:
        with open(args.log, encoding="utf-8", errors="replace") as f:
            text = f.read()
        # Only the LAST crash in the file (a log can hold several runs).
        start = text.rfind("Critical error")
        offsets += OFFSET_RE.findall(text[start:] if start >= 0 else text)
    if not offsets:
        sys.exit("No libUnreal.so offsets found.")

    so = args.so or find_symbols()
    print("Symbols: %s\n" % so)
    out = subprocess.run([find_addr2line(), "-f", "-C", "-e", so] + offsets,
                         capture_output=True, text=True, check=True).stdout.splitlines()
    for i, off in enumerate(offsets):
        func = out[2 * i] if 2 * i < len(out) else "?"
        print("%2d  %-12s %s" % (i, off, func))


if __name__ == "__main__":
    main()
