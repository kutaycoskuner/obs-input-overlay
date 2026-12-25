#!/usr/bin/env python3
# -----------------------------------------------------------------------------------------
#   author          : Kutay Coskuner
#   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
#   last update     : 2026-12-25
#   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
#                     Check outputs before relying on them.
#
#   python scripts/build_config.py --help
# -----------------------------------------------------------------------------------------
"""
build_config.py -- checks config.yaml and writes it as config.js, which the overlay loads.

Why: index.html is opened from disk, where a page can't read a .yaml file, only load scripts.

Requires: Python 3.9+, PyYAML.
Input -> output: <project>/config.yaml -> <project>/config.js (generated, never edited by hand).
Works from any folder. Asks before it overwrites config.js; exit code 1 on an invalid config.
"""

import argparse
import json
import re
import sys
from pathlib import Path
from typing import Callable

import yaml

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "config.yaml"
TARGET = ROOT / "config.js"

EXAMPLES = """examples:
  python scripts/build_config.py --run            check config.yaml, write config.js
  python scripts/build_config.py --run --dry-run  check config.yaml, show the result, write nothing
"""


def _is_number(value: object) -> bool:
    return isinstance(value, (int, float)) and not isinstance(value, bool)  # True is an int in Python


def _is_name(value: object) -> bool:
    return isinstance(value, str) and re.fullmatch(r"[A-Za-z0-9_-]+", value) is not None


def _is_bool(value: object) -> bool:
    return isinstance(value, bool)


def _is_color(value: object) -> bool:
    return isinstance(value, str) and re.fullmatch(
        r"#([0-9a-fA-F]{3,4}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})|[a-zA-Z]+|(rgb|hsl)a?\([0-9.,%/ ]+\)", value) is not None


def _in_range(low: float, high: float) -> Callable[[object], bool]:
    """A check for style numbers; null is fine too."""
    return lambda v: v is None or (_is_number(v) and low <= v <= high)


COLOR = (lambda v: v is None or _is_color(v), 'null or a colour in quotes, e.g. "#ffcc00"')

# setting -> (check, what it must be), or a group of settings
SETTINGS = {
    "theme": (_is_name, "a file name in themes/ without .css"),
    "keymap": (_is_name, "a file name in keymaps/ without its extension"),
    "layout": (lambda v: v in ("full", "compact", "left"), "full, compact or left"),
    "physical": (lambda v: v in (None, "ansi", "iso"), "ansi, iso or null"),
    "numpad": (_is_bool, "true or false"),
    "mouse": (_is_bool, "true or false"),
    "keys": (lambda v: v is None or (isinstance(v, list) and all(isinstance(k, str) for k in v)),
             "null or a list of key codes"),
    "style": {
        "radius": (_in_range(0, 0.5), "null or a number from 0 to 0.5"),
        "slant": (_in_range(-25, 25), "null or degrees from -25 to 25"),
        "italic": (lambda v: v is None or _is_bool(v), "null, true or false"),
        "gap": (_in_range(0, 0.5), "null or a number from 0 to 0.5"),
        "font": (lambda v: v is None or (isinstance(v, str) and v.strip() != ""), "null or the name of a font"),
        "fontSize": (_in_range(0.2, 4), "null or a number from 0.2 to 4"),
        "background": (lambda v: v in (None, "none", "color", "texture", "blur"),
                       "null, none, color, texture or blur"),
        "texture": (lambda v: v is None or (isinstance(v, str) and re.fullmatch(r"[\w-]+\.(svg|png|jpg|webp)", v, re.ASCII)
                                            is not None), "null or a file name in textures/, .svg, .png, .jpg or .webp"),
        "textureSize": (_in_range(0.1, 50), "null or a number from 0.1 to 50"),
        "textureColor": COLOR,
        "outline": (lambda v: v in (None, "none", "white", "black"), "null, none, white or black"),
        "outlineWidth": (_in_range(0.5, 8), "null or a number from 0.5 to 8"),
        "outlineOpacity": (_in_range(0, 1), "null or a number from 0 to 1"),
        "colors": {name: COLOR for name in ("background", "key", "line", "text", "pressedKey", "pressedText")},
    },
    "labels": (lambda v: isinstance(v, dict) and all(isinstance(x, str) for kv in v.items() for x in kv),
               'key codes with a text each, digits in quotes: { Digit1: "1" }'),
    "history": {
        "unit": (lambda v: _is_number(v) and v > 0, "a number above 0"),
        "lines": (lambda v: isinstance(v, int) and not _is_bool(v) and 1 <= v <= 30, "a whole number from 1 to 30"),
        "seconds": (lambda v: _is_number(v) and 0 <= v <= 60, "a number from 0 to 60"),
    },
    "unit": (lambda v: _is_number(v) and v > 0, "a number above 0"),
    "margin": (lambda v: v is None or (_is_number(v) and v >= 0), "null or a number, 0 or more"),
    "wheelMs": (lambda v: _is_number(v) and v >= 0, "a number, 0 or more"),
}


def _check_group(values: dict, settings: dict, prefix: str = "") -> list[str]:
    """The problems of one group of settings and the groups in it."""
    problems = [f"{prefix}{name}: unknown setting" for name in values if name not in settings]
    for name, setting in settings.items():
        is_group = isinstance(setting, dict)
        expected = "a group of settings" if is_group else setting[1]
        if name not in values:
            problems.append(f"{prefix}{name}: missing, must be {expected}")
        elif is_group and isinstance(values[name], dict):
            problems += _check_group(values[name], setting, f"{prefix}{name}.")
        elif is_group or not setting[0](values[name]):
            problems.append(f"{prefix}{name}: {values[name]!r} is not valid, must be {expected}")
    return problems


def find_problems(config: object, text: str) -> list[str]:
    """Returns one line per invalid, missing or unknown setting; empty when all is well."""
    if not isinstance(config, dict):
        return ["the file holds no settings"]
    problems = _check_group(config, SETTINGS)
    # YAML reads  key: #fff  as an empty setting with a comment, so the colour would be lost silently
    for name, color in re.findall(r"^\s*(\w+):[ \t]+(#[0-9a-fA-F]{3,8})[ \t]*(?:#.*)?$", text, re.MULTILINE):
        problems.append(f'{name}: put the colour in quotes: "{color}"')
    if _is_name(config.get("theme")) and not (ROOT / "themes" / f"{config['theme']}.css").is_file():
        problems.append(f"theme: there is no themes/{config['theme']}.css")
    style = config.get("style")
    if not problems and style["background"] == "texture":
        if style["texture"] is None:
            problems.append("style.texture: background: texture needs a file name in textures/")
        elif not (ROOT / "textures" / style["texture"]).is_file():
            problems.append(f"style.texture: there is no textures/{style['texture']}")
    return problems


def render(config: dict) -> str:
    """The text of config.js."""
    settings = json.dumps(config, indent="\t", ensure_ascii=False)
    return ("// GENERATED from config.yaml by scripts/build_config.py -- do not edit, changes here are lost.\n"
            f"window.OVERLAY_CONFIG = {settings};\n")


def confirm(question: str) -> bool:
    """Asks y/n; no answer (e.g. no terminal) counts as no."""
    try:
        return input(f"{question} [y/n] ").strip().lower() in ("y", "yes")
    except EOFError:
        print()
        return False


def build_parser() -> argparse.ArgumentParser:
    """Defines the CLI; its help is also what a bare run prints."""
    parser = argparse.ArgumentParser(
        description="Checks config.yaml and writes it as config.js, which the overlay loads.",
        epilog=EXAMPLES, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--run", action="store_true", help="check config.yaml and write config.js")
    parser.add_argument("--dry-run", action="store_true", help="with --run: show the result, write nothing")
    return parser


def main() -> int:
    # 1. without --run: explain and stop
    parser = build_parser()
    args = parser.parse_args()
    if not args.run:
        parser.print_help()
        if args.dry_run:
            print("\nNothing run: add --run to start, e.g. python scripts/build_config.py --run --dry-run")
            return 2
        return 0

    # 2. read and check the settings
    try:
        source = SOURCE.read_text(encoding="utf-8")
        config = yaml.safe_load(source)
    except (OSError, yaml.YAMLError) as exc:
        print(f"Error: cannot read {SOURCE}:\n{exc}", file=sys.stderr)
        return 1
    problems = find_problems(config, source)
    if problems:
        print("Error: config.yaml is not valid, nothing written:", file=sys.stderr)
        for problem in problems:
            print(f"  - {problem}", file=sys.stderr)
        return 1

    # 3. write config.js, if it would change
    text = render(config)
    if TARGET.exists() and TARGET.read_text(encoding="utf-8") == text:
        print("config.js is already up to date.")
        return 0
    if args.dry_run:
        print(f"[DRY RUN] would write {TARGET}:\n\n{text}")
        return 0
    if TARGET.exists() and not confirm("config.yaml is valid. Overwrite config.js?"):
        print("Nothing written.")
        return 0
    TARGET.write_text(text, encoding="utf-8")
    print(f"Written: {TARGET}\nReload the page to see the change.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
