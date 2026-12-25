#!/usr/bin/env python3
# -----------------------------------------------------------------------------------------
#   author          : Kutay Coskuner
#   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
#   last update     : 2026-12-25
#   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
#                     Check outputs before relying on them.
#
#   python scripts/install_addon.py --help
# -----------------------------------------------------------------------------------------
"""
install_addon.py -- copies the built addon and the overlay page into OBS's plugin folder.

Input -> output: addon/build/<preset>/obs-input-overlay.dll, addon/data/ and the page's files
-> C:/ProgramData/obs-studio/plugins/obs-input-overlay/, where every OBS (Steam too) looks.
OBS 33 and newer expect the DLL directly in that folder, older ones in bin/64bit; which one is
installed is read from obs64.exe.

Requires: Windows, Python 3.9+, the addon built (scripts/tasks.py), OBS closed.
Asks before it writes. Replaces only this addon's own DLL, data files and page.
"""

import argparse
import ctypes
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NAME = "obs-input-overlay"
BUILD = ROOT / "addon" / "build"
ADDON_DATA = ROOT / "addon" / "data"  # what the DLL itself loads (the blur effect)
DEFAULT_PRESET = "dev-release"
PAGE_PARTS = ("index.html", "config.js", "css", "fonts", "keymaps", "src", "textures", "themes")  # what index.html loads
TARGET = Path(os.environ.get("ProgramData", "C:/ProgramData")) / "obs-studio" / "plugins" / NAME
DLL_PLACES = {"new": TARGET / f"{NAME}.dll", "old": TARGET / "bin" / "64bit" / f"{NAME}.dll"}
FIRST_NEW_VERSION = 33  # the first OBS with the new folder layout
FIRST_VERSION = 31      # the headers the addon is built with (addon/CMakeLists.txt)

EXAMPLES = """examples:
  python scripts/install_addon.py --run            install the addon (close OBS first)
  python scripts/install_addon.py --run --dry-run  show what would be copied, change nothing
  python scripts/tasks.py --install                build first, then install
"""


def find_obs() -> "Path | None":
    """obs64.exe of the installed OBS, from the registry entry its installers write."""
    import winreg
    try:
        folder = winreg.QueryValue(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\OBS Studio")
    except OSError:
        return None
    exe = Path(folder) / "bin" / "64bit" / "obs64.exe"
    return exe if exe.is_file() else None


def major_version(exe: Path) -> "int | None":
    """The first number of a program's file version."""
    api = ctypes.windll.version
    size = api.GetFileVersionInfoSizeW(str(exe), None)
    info = ctypes.create_string_buffer(size)
    if not size or not api.GetFileVersionInfoW(str(exe), 0, size, info):
        return None
    value, length = ctypes.c_void_p(), ctypes.c_uint()
    if not api.VerQueryValueW(info, "\\", ctypes.byref(value), ctypes.byref(length)):
        return None
    fixed_info = ctypes.cast(value, ctypes.POINTER(ctypes.c_uint32))
    return fixed_info[2] >> 16  # VS_FIXEDFILEINFO.dwFileVersionMS, high word


def obs_is_running() -> bool:
    result = subprocess.run(["tasklist", "/FI", "IMAGENAME eq obs64.exe", "/NH"], capture_output=True, text=True)
    return "obs64.exe" in result.stdout


def confirm(question: str) -> bool:
    """Asks y/n; no answer (e.g. no terminal) counts as no."""
    try:
        return input(f"{question} [y/n] ").strip().lower() in ("y", "yes")
    except EOFError:
        print()
        return False


def install(built: Path, layout: str) -> None:
    """Copies the DLL, its data files and the page; removes this addon's DLL of the other layout, if any."""
    dll = DLL_PLACES[layout]
    dll.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(built, dll)
    DLL_PLACES["old" if layout == "new" else "new"].unlink(missing_ok=True)  # or OBS finds two
    page = TARGET / "data" / "page"
    if page.exists():
        shutil.rmtree(page)
    page.mkdir(parents=True)
    for file in ADDON_DATA.iterdir():
        shutil.copy2(file, TARGET / "data" / file.name)
    for name in PAGE_PARTS:
        source = ROOT / name
        if source.is_dir():
            shutil.copytree(source, page / name)
        else:
            shutil.copy2(source, page / name)


def build_parser() -> argparse.ArgumentParser:
    """Defines the CLI; its help is also what a bare run prints."""
    parser = argparse.ArgumentParser(
        description="Copies the built addon and the overlay page into OBS's plugin folder.",
        epilog=EXAMPLES, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--run", action="store_true", help="install the addon")
    parser.add_argument("--dry-run", action="store_true", help="with --run: show what would happen, change nothing")
    parser.add_argument("--preset", default=DEFAULT_PRESET,
                        help=f"the build to install, a folder in addon/build (default: {DEFAULT_PRESET})")
    parser.add_argument("--layout", choices=sorted(DLL_PLACES),
                        help="folder layout: new for OBS 33 and newer, old for 31 and 32 (now: read from obs64.exe)")
    return parser


def main() -> int:
    # 1. without --run: explain and stop
    parser = build_parser()
    args = parser.parse_args()
    if not args.run:
        parser.print_help()
        if len(sys.argv) > 1:
            print("\nNothing run: add --run to start, e.g. python scripts/install_addon.py --run "
                  + " ".join(sys.argv[1:]))
            return 2
        return 0

    # 2. check that everything is there
    built = BUILD / args.preset / f"{NAME}.dll"
    missing = [str(path) for path in (built, ADDON_DATA, *(ROOT / name for name in PAGE_PARTS)) if not path.exists()]
    if missing:
        print("Error: missing, is the addon built (python scripts/tasks.py --build)?\n  " + "\n  ".join(missing), file=sys.stderr)
        return 1

    # 3. find out which folder layout OBS needs
    layout = args.layout
    if layout:
        print(f"Layout: {layout} (as asked)")
    else:
        exe = find_obs()
        version = major_version(exe) if exe else None
        if version is None:
            print("Error: can't find out the OBS version; look in OBS under Help > About, then add\n"
                  "  --layout new   for OBS 33 and newer\n  --layout old   for OBS 31 and 32", file=sys.stderr)
            return 1
        print(f"OBS {version} found: {exe}")
        if version < FIRST_VERSION:
            print(f"Error: the addon needs OBS {FIRST_VERSION}.1 or newer.", file=sys.stderr)
            return 1
        layout = "new" if version >= FIRST_NEW_VERSION else "old"

    # 4. show the plan
    print(f"\nWill copy\n  {built}\n    -> {DLL_PLACES[layout]}\n"
          f"  {ADDON_DATA} (the blur effect)\n    -> {TARGET / 'data'}\n  the page ({', '.join(PAGE_PARTS)})\n"
          f"    -> {TARGET / 'data' / 'page'} (replaces the page there)\n")
    if args.dry_run:
        print("[DRY RUN] nothing changed.")
        return 0

    # 5. install
    if obs_is_running():
        print("Error: OBS is running and holds the addon's file; close it and run this again.", file=sys.stderr)
        return 1
    if not confirm("Install?"):
        print("Nothing changed.")
        return 0
    try:
        install(built, layout)
    except PermissionError as exc:
        print(f"Error: no permission ({exc}).\nRun this from a terminal opened with \"Run as administrator\".",
              file=sys.stderr)
        return 1
    print("Installed. Start OBS and add the source \"Keyboard & Mouse Overlay\".")
    return 0


if __name__ == "__main__":
    sys.exit(main())
