# Development

Build the addon yourself, publish a version, and find your way in the code. Back to the [README](../README.md).

## Build and install

- **OBS 31.1+** on Windows: [Download OBS](https://obsproject.com/download)
- **Python 3.9+**: [Install Python](https://www.python.org/downloads/)
- **MSYS2**, for Clang, CMake and Ninja: [Install MSYS2](https://www.msys2.org/). Visual Studio 2022 works too: see [below](#build-with-visual-studio).

```powershell
# 1. Install the compiler (once), in the MSYS2 CLANG64 shell, on one line
pacman -S --needed mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-lld mingw-w64-clang-x86_64-cmake mingw-w64-clang-x86_64-ninja

# 2. Get the code (once), from here on in PowerShell
git clone https://github.com/kutaycoskuner/obs-input-overlay.git
cd obs-input-overlay

# 3. Create your build settings (once); if MSYS2 isn't in C:\msys64, change MSYS2_ENV in the copy
Copy-Item addon/CMakeUserPresets.json.example addon/CMakeUserPresets.json

# 4. Close OBS, then build and install. The first build downloads the OBS headers.
#    Before copying anything into OBS's plugin folder, it shows what it will copy and asks.
python scripts/tasks.py --install

# 5. Start OBS and add the source "Keyboard & Mouse Overlay" or "Action History Overlay"
```

To uninstall, close OBS and delete `C:\ProgramData\obs-studio\plugins\obs-input-overlay`. If you used the setup program, uninstall it in Windows under **Apps** instead.

## Other tasks

```powershell
python scripts/tasks.py            # show the help, do nothing else
python scripts/tasks.py --build    # only compile
python scripts/tasks.py --test     # compile, then check that the addon and the page use the same key names
```

Each task takes `--preset <name>`. Builds go to `addon/build/<preset>/`.

| Preset | Used for |
|---|---|
| `dev-release` | default; your MSYS2 Clang, from `addon/CMakeUserPresets.json` |
| `dev-debug` | the same with debug info, for `lldb` or Qt Creator |
| `vs-release` | Visual Studio 2022 |
| `release`, `debug` | the first 64-bit compiler and Ninja on `PATH` |

## Make a release

The setup program needs [Inno Setup](https://jrsoftware.org/isinfo.php) (`winget install JRSoftware.InnoSetup`). This makes it and the zip in `dist/`:

```powershell
python scripts/tasks.py --installer
```

To publish a version, set `VERSION` in `addon/CMakeLists.txt`, commit and push, then push a tag with the same number. GitHub then builds both files and creates the release; a tag that doesn't match stops it:

```powershell
git tag v0.12.0
git push origin v0.12.0
```

To try it without publishing, open **Actions > release > Run workflow** on GitHub; the files are then under **Artifacts** of that run.

The download page is the `gh-pages` branch. Its buttons find the newest release by themselves.

## Build with Visual Studio

With Visual Studio 2022 and its *Desktop development with C++*, skip steps 1 and 3 and use:

```powershell
python scripts/tasks.py --install --preset vs-release
```

## Folders

```text
index.html                  the page both sources show
config.yaml                 the settings
config.js                   generated from config.yaml, loaded by the page
src/
  keyboards.js              key and mouse positions
  board.js                  style, background and size, for both overlays
  overlay.js                the keyboard and mouse
  history.js                the action history
  obs-input.js              the addon's events, in OBS
  demo-input.js             the browser's own input, for use without OBS
  settings-panel.js         the settings panel, only in a browser
css/                        positions, and the settings panel
themes/                     looks
textures/, fonts/           pictures and fonts for the themes
keymaps/                    what the keys do
addon/                      the OBS addon (C++): reads the input and shows the page
scripts/
  tasks.py                  builds, tests, installs and packs the addon
  build_config.py           turns config.yaml into config.js
  install_addon.py          copies the addon and the page into OBS's plugin folder
packaging/                  the setup program
.github/workflows/          the builds and releases on GitHub
docs/                       these pages, and the pictures for them and the README
```

## Changes

- 2026-12-25 — taken over from the README, with the action history
