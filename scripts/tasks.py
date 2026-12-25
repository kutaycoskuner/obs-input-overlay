#!/usr/bin/env python3
# -----------------------------------------------------------------------------------------
#   author          : Kutay Coskuner
#   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
#   last update     : 2026-12-25
#   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
#                     Check outputs before relying on them.
#
#   python scripts/tasks.py --help
# -----------------------------------------------------------------------------------------
"""
tasks.py -- runs the addon's developer tasks: configure, build, test, install, installer.

A thin layer over the CMake presets, so compiler paths and build settings stay in
addon/CMakePresets.json (shared) and addon/CMakeUserPresets.json (yours, not in git; copied
from CMakeUserPresets.json.example). Same idea as scripts/tasks.py in alternum.

Requires: Python 3.9+ (standard library only), CMake 3.24+ on PATH, and the preset's compiler.
--installer also needs Inno Setup 6.3+ (winget install JRSoftware.InnoSetup).
Output: addon/build/<preset>/. --install then runs scripts/install_addon.py, which shows what it
copies and asks before it does. --installer makes the downloads in dist/, replacing earlier ones
of the same version: obs-input-overlay-<v>-win-x64-setup.exe and ...-portable.zip.
"""

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

from install_addon import ADDON_DATA, BUILD, NAME, PAGE_PARTS

ROOT = Path(__file__).resolve().parent.parent
ADDON = ROOT / "addon"
USER_PRESETS = "CMakeUserPresets.json"
PRESET_FILES = ("CMakePresets.json", USER_PRESETS)
DEFAULT_PRESET = "dev-release"

DIST = ROOT / "dist"
INSTALLER_SCRIPT = ROOT / "packaging" / "windows" / "obs-input-overlay.iss"
# where the Inno Setup installer and winget put it (all users / current user); any version
ISCC_PLACES = (
    ("ProgramFiles(x86)", "Inno Setup*/ISCC.exe"),
    ("ProgramFiles", "Inno Setup*/ISCC.exe"),
    ("LOCALAPPDATA", "Programs/Inno Setup*/ISCC.exe"),
)
ZIP_README = """OBS Input Overlay {version}

1. Close OBS.
2. Copy the folder obs-input-overlay from this zip into
   C:\\ProgramData\\obs-studio\\plugins   (create the folder if it is missing)
3. Only for OBS 31 and 32: in the copied folder, create the folders bin\\64bit and move
   obs-input-overlay.dll into it.
4. Start OBS and add the source "Keyboard & Mouse Overlay".

To uninstall, close OBS and delete the copied folder.
https://github.com/kutaycoskuner/obs-input-overlay
"""

EXAMPLES = """examples:
  python scripts/tasks.py --build                        compile the addon
  python scripts/tasks.py --test                         compile, then run the tests
  python scripts/tasks.py --install                      compile, then copy it into OBS (close OBS first)
  python scripts/tasks.py --install --preset vs-release  the same with Visual Studio 2022
  python scripts/tasks.py --installer                    test, then make the setup .exe and the zip in dist/
"""


def build_parser() -> argparse.ArgumentParser:
    """Defines the CLI; its help is also what a bare run prints."""
    parser = argparse.ArgumentParser(
        description="Developer tasks for the OBS addon. Without a task, only this help is shown.",
        epilog=EXAMPLES, formatter_class=argparse.RawDescriptionHelpFormatter)
    tasks = parser.add_argument_group("tasks (choose one)").add_mutually_exclusive_group()
    for name, text in (
        ("configure", "find the compiler, download the OBS headers (once), write the build files"),
        ("build", "configure, then compile"),
        ("test", "build, then run the tests"),
        ("install", "build, then copy the addon and the page into OBS; asks first"),
        ("installer", "test, then make the setup .exe and the portable zip in dist/"),
    ):
        tasks.add_argument(f"--{name}", dest="task", action="store_const", const=name, help=text)
    parser.add_argument("--preset", default=DEFAULT_PRESET,
                        help=f"CMake preset to use (default: {DEFAULT_PRESET}; "
                             f"available: {', '.join(available_presets())})")
    return parser


def available_presets() -> list[str]:
    """The visible configure presets of both preset files."""
    names = []
    for filename in PRESET_FILES:
        path = ADDON / filename
        if path.exists():
            presets = json.loads(path.read_text(encoding="utf-8")).get("configurePresets", [])
            names += [preset["name"] for preset in presets if not preset.get("hidden")]
    return names


def task_commands(task: str, preset: str) -> list[list[str]]:
    """The commands a task consists of, in order. Configuring again is quick, so it always runs."""
    configure = ["cmake", "--preset", preset]
    build = ["cmake", "--build", "--preset", preset]
    test = ["ctest", "--preset", preset]
    install = [sys.executable, str(ROOT / "scripts" / "install_addon.py"), "--run", "--preset", preset]
    return {
        "configure": [configure],
        "build": [configure, build],
        "test": [configure, build, test],
        "install": [configure, build, install],
        "installer": [configure, build, test],  # then package()
    }[task]


def find_iscc() -> "Path | None":
    """Inno Setup's compiler: from PATH, else the newest in its usual folders."""
    on_path = shutil.which("ISCC.exe")
    if on_path:
        return Path(on_path)
    found = [path for variable, pattern in ISCC_PLACES if os.environ.get(variable)
             for path in Path(os.environ[variable]).glob(pattern)]
    return sorted(found)[-1] if found else None


def project_version() -> str:
    text = (ADDON / "CMakeLists.txt").read_text(encoding="utf-8")
    return re.search(rf"project\({NAME} VERSION ([0-9.]+)", text).group(1)


def package(preset: str, iscc: Path) -> int:
    """Makes the portable folder, its zip and the setup .exe from the built addon."""
    version = project_version()
    base = f"{NAME}-{version}-win-x64"
    portable = DIST / f"{base}-portable"
    if portable.exists():
        shutil.rmtree(portable)
    addon = portable / NAME  # laid out for OBS 33 and newer
    page = addon / "data" / "page"
    page.mkdir(parents=True)
    shutil.copy2(BUILD / preset / f"{NAME}.dll", addon)
    shutil.copytree(ADDON_DATA, addon / "data", dirs_exist_ok=True)
    for name in PAGE_PARTS:
        source = ROOT / name
        shutil.copytree(source, page / name) if source.is_dir() else shutil.copy2(source, page / name)
    shutil.copy2(ROOT / "LICENSE", addon / "data" / "LICENSE.txt")
    (portable / "README.txt").write_text(ZIP_README.format(version=version), encoding="utf-8")
    archive = Path(shutil.make_archive(str(portable), "zip", portable))

    setup = DIST / f"{base}-setup.exe"
    values = {"AppVersion": version, "PackageDir": addon, "OutputDir": DIST, "OutputName": setup.stem}
    command = [str(iscc), "/Q", *(f"/D{key}={value}" for key, value in values.items()), str(INSTALLER_SCRIPT)]
    print(f"> {' '.join(command)}", flush=True)
    code = subprocess.run(command).returncode
    if code != 0:
        print(f"Error: Inno Setup failed, exit code {code}", file=sys.stderr)
        return code
    print(f"\n=== INSTALLER {version} ===")
    for path in (setup, archive):
        print(f"{path}  ({path.stat().st_size / 1e6:.1f} MB)")
    return 0


def main() -> int:
    # 1. without a task: explain and stop
    parser = build_parser()
    args = parser.parse_args()
    if not args.task:
        parser.print_help()
        if len(sys.argv) > 1:
            print("\nNothing run: add a task, e.g. python scripts/tasks.py --build " + " ".join(sys.argv[1:]))
            return 2
        return 0

    # 2. check the preset
    if args.preset not in available_presets():
        print(f"Error: there is no preset {args.preset}; available: {', '.join(available_presets())}", file=sys.stderr)
        if not (ADDON / USER_PRESETS).exists():
            print(f"The dev- presets are in your own addon/{USER_PRESETS}, which doesn't exist yet. Create it with\n"
                  f"  Copy-Item addon/{USER_PRESETS}.example addon/{USER_PRESETS}", file=sys.stderr)
        return 1

    # 3. for the installer: check its tool before the long build
    iscc = find_iscc() if args.task == "installer" else None
    if args.task == "installer" and not iscc:
        print("Error: ISCC.exe (Inno Setup) not found; install it with: winget install JRSoftware.InnoSetup", file=sys.stderr)
        return 1

    # 4. run the commands, stop at the first failure
    for command in task_commands(args.task, args.preset):
        print(f"> {' '.join(command)}", flush=True)
        try:
            code = subprocess.run(command, cwd=ADDON).returncode
        except FileNotFoundError:
            print(f"Error: {command[0]} was not found on PATH", file=sys.stderr)
            return 1
        if code != 0:
            print(f"Error: exit code {code}", file=sys.stderr)
            return code

    # 5. for the installer: pack what was built
    return package(args.preset, iscc) if iscc else 0


if __name__ == "__main__":
    sys.exit(main())
