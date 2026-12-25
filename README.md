# obs-input-overlay

An OBS addon for Windows that shows live key presses and mouse buttons on stream. It adds a source, **Keyboard & Mouse Overlay**, drawn by a small web page, so its look is a CSS file that can be changed without touching code.

![The overlay in the parchment theme: a full keyboard and a mouse on a torn deep blue sheet, with W and Shift lit](docs/parchment-full.webp)

It sees the keys whichever window has the focus, opens no network port, and needs no other program or plugin. Key presses go only to the overlay's own page; nothing is stored.

Inspired by [NohBoard](https://github.com/ThoNohT/NohBoard), a keyboard visualizer that runs as its own program and is captured as a window. This project aims to make that simpler: the overlay is a source inside OBS, with nothing else to start or capture. It is written from scratch and uses no NohBoard code.

**Status:** works in OBS on Windows.

## Features

- **Live keyboard and mouse:** keys, mouse buttons and wheel light up as you use them, whichever window has the focus.
- **All inside OBS:** one source to add, with nothing else to start or capture.
- **Private by choice:** can show input [only in the programs you pick](#dont-show-what-you-type-elsewhere), so what you type elsewhere stays off the stream.
- **Three themes:** `minimal`, `parchment` and `starfield`, or [your own](#make-a-theme) in a CSS file.
- **Three layouts:** the full keyboard (ANSI or ISO, with or without numpad), a compact one, or only the left-hand side; each with or without the mouse.
- **Your own look:** size, spacing, slant, round corners, font, italics and colors, [without writing CSS](#your-own-look).
- **Backgrounds:** none, a color, a texture, or a [blur of the game behind it](#blur-what-is-behind-the-overlay), plus a white or black outline to keep characters readable.
- **Settings where you need them:** in the source's properties in OBS, with a different look per source, or in a browser with a live preview that saves to `config.yaml`.
- **Action labels:** a keymap can show what each key does in your game, also with Shift, Ctrl and Alt.

## Download

Get the newest version from the [download page](https://kutaycoskuner.github.io/obs-input-overlay) or from [Releases](https://github.com/kutaycoskuner/obs-input-overlay/releases). It needs Windows and OBS 31.1 or newer.

- **Setup** (`...-setup.exe`): close OBS, run it, start OBS and add the source **Keyboard & Mouse Overlay**. It isn't signed, so Windows may warn: click **More info**, then **Run anyway**.
- **Zip** (`...-portable.zip`): the same without a setup program; the steps are in its `README.txt`.

## Try the look without OBS

Open `index.html` in a browser, then press keys, click and scroll. Under **Settings** at the bottom, change the theme, layout, characters, shape, background and colors and see the result at once.

To keep a look, click **Download config.yaml**, replace the file in the project folder with it, and [apply it](#settings). Without that, the changes are gone after a reload.

The panel and the dark backdrop are only there in a browser; in OBS the background is transparent. Blur can only be seen in OBS.

## Build and install

Needs Windows, OBS 31.1 or newer, Python 3.9 or newer, CMake 3.24 or newer, and Clang and Ninja from [MSYS2](https://www.msys2.org/). Without MSYS2, Visual Studio 2022 works too: see [below](#build-with-visual-studio).

1. **Install the compiler** (once), in the MSYS2 CLANG64 shell:

    ```bash
    pacman -S --needed mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-lld mingw-w64-clang-x86_64-cmake mingw-w64-clang-x86_64-ninja
    ```

2. **Create your build settings** (once), from here on in PowerShell in the project folder. If MSYS2 isn't in `C:\msys64`, change `MSYS2_ENV` in the copy:

    ```powershell
    Copy-Item addon/CMakeUserPresets.json.example addon/CMakeUserPresets.json
    ```

3. **Close OBS, then build and install.** The first build downloads the OBS headers. Before copying anything into OBS's plugin folder, it shows what it will copy and asks:

    ```powershell
    python scripts/tasks.py --install
    ```

4. **Start OBS** and add the source **Keyboard & Mouse Overlay**.

To uninstall, close OBS and delete `C:\ProgramData\obs-studio\plugins\obs-input-overlay`. If you used the setup program, uninstall it in Windows under **Apps** instead.

### Other tasks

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

### Make a release

The setup program needs [Inno Setup](https://jrsoftware.org/isinfo.php) (`winget install JRSoftware.InnoSetup`). This makes it and the zip in `dist/`:

```powershell
python scripts/tasks.py --installer
```

To publish a version, set `VERSION` in `addon/CMakeLists.txt`, commit and push, then push a tag with the same number. GitHub then builds both files and creates the release; a tag that doesn't match stops it:

```powershell
git tag v0.11.0
git push origin v0.11.0
```

To try it without publishing, open **Actions > release > Run workflow** on GitHub; the files are then under **Artifacts** of that run.

The download page is the `gh-pages` branch. Its buttons find the newest release by themselves.

### Build with Visual Studio

With Visual Studio 2022 and its *Desktop development with C++*, skip steps 1 and 2 and use:

```powershell
python scripts/tasks.py --install --preset vs-release
```

### Don't show what you type elsewhere

As it comes, the overlay shows every key you press in any window, **passwords included**. To limit it to your game:

1. In OBS, open the source's properties and switch on **Only show input in these programs**.
2. Under **Open now**, choose the game and click **Add it to the list**. You can also type a file name such as `ClassicUO.exe` into the list.

In every other window, keys and mouse buttons are dropped before they reach the overlay, and keys still lit go out. If the list is empty, or the addon can't tell which program is in front, nothing is shown. Each overlay source has its own list.

It goes by program, not by what you type: a password or chat typed in the game itself is still shown.

### If no key lights up

- **Only show input in these programs** is on, and the program in front isn't in the list.
- **Only in one game:** if the game or a macro tool runs as administrator, Windows hides its input from OBS. Run OBS as administrator too.
- **The source isn't in the list:** in OBS, open **Help → Log Files → View Current Log** and look for `obs-input-overlay`.

## Settings

There are three places for them:

- **In OBS**, for one source: open the source's properties and switch on **Set the look here** (theme, layout, key size, font, background), **Set character size and key shape here**, or **Set the colors here**. The overlay redraws shortly after each change. Each source has its own settings, so two scenes can have two looks.
- **In a browser**, to try looks quickly and save one as `config.yaml`: see [above](#try-the-look-without-obs).
- **In `config.yaml`**, for every source that doesn't set its own, and for what OBS doesn't offer: ANSI or ISO, keymap, which keys to show, and labels.

Edit `config.yaml` (theme, layout, mouse, which keys to show, look, labels, size), then run this in the project folder. It checks the settings and writes `config.js`, the file the page loads:

```powershell
python scripts/build_config.py --run
```

Then reload the page (see [Work on it inside OBS](#work-on-it-inside-obs)). The script needs Python 3.9 or newer and PyYAML (`python -m pip install pyyaml`).

### Themes

| `theme` | Looks like | |
|---|---|---|
| `minimal` | thin outlines, see-through dark keys | <img src="docs/minimal.webp" width="360" alt="The minimal theme"> |
| `parchment` | deep blue parchment with torn edges, hand-drawn key lines, book letters | <img src="docs/parchment.webp" width="360" alt="The parchment theme"> |
| `starfield` | starfield, glowing cyan outlines, technical letters | <img src="docs/starfield.webp" width="360" alt="The starfield theme"> |

### Layouts

| `layout` | Shows |
|---|---|
| `full` | the whole keyboard, ANSI or ISO, with or without the numpad |
| `compact` | numbers, letters, Tab, Caps, Enter, Shift, Ctrl, Alt, Space, Esc and F1 to F4, in five short rows |
| `left` | only the left-hand side, for games |

In both short layouts, the letters sit where a real keyboard has them.

In `compact` and `left`, one Shift, Ctrl and Alt key stands for both the left and the right one. `mouse: false` hides the mouse in any layout.

### Your own look

The `style` settings change any theme without writing CSS; `null` keeps what the theme has:

```yaml
style:
  radius: 0.15          # round corners
  slant: 12             # degrees; keys, characters and mouse lean
  italic: false         # true: the characters lean, also on upright keys
  gap: 0.08             # space between keys
  font: "Bahnschrift"   # a font installed on your PC
  fontSize: 1.2         # 20% larger
  background: texture   # behind keys and mouse: none, color, texture or blur
  texture: stone.svg    # a picture in textures/
  textureSize: 4        # its width in keys before it repeats
  textureColor: "#7a1f1f"   # gives the picture this color
  outline: black        # white or black: an edge round characters and lines
  outlineWidth: 2       # its thickness in px
  outlineOpacity: 0.8   # 0 to 1
  colors:               # always in quotes
    background: "#101216d9"   # the last two digits: how solid
    key: "#0000ff"
    line: "white"
    text: "white"
    pressedKey: "#b5b08a"
    pressedText: "black"
```

`unit` is the size of a key in pixels. In OBS, the source is always as large as the drawing. For a fixed width and height instead, switch off **Fit the size to the overlay** in the source's properties; the drawing then shrinks if it doesn't fit.

A texture whose name begins with `card`, such as `card.webp`, is one sheet with its own edge and is stretched over the whole board. Other textures repeat.

To color a texture, set `textureColor`. In OBS, switch on **Color the texture** under **Set the look here** and choose the color below it. It also works on the board of `parchment` and `starfield`; other colors don't change.

If characters are hard to read over the game, switch on the `outline`.

### Blur what is behind the overlay

The addon can blur the game behind the overlay, like frosted glass. In OBS, open the source's properties:

1. Move **Blur strength** to about 30; 0 turns it off.
2. Under **Set the look here**, choose the background **Blur what is behind**. In `config.yaml` that is `background: blur`.

With another background, the blur shows wherever keys or board are see-through.

You see the blur in the scene, not in the small preview inside the properties window, and not in a browser. In OBS's Studio Mode, only the program side shows it. If the source has a filter, a crop or a special scaling or blending mode in the scene, OBS draws it separately and there is nothing behind it to blur.

## What the keys do

A keymap in `keymaps/` can give each key an action text and a colour, also for combinations with Shift, Ctrl and Alt. It uses the file format of the keyboard layout page in [imge](https://github.com/kutaycoskuner/imge); how to use a layout from there is explained at the top of `keymaps/default.js`.

## Make a theme

1. Create `themes/<name>.css`. Begin it with `@import "minimal.css";` and add only what should differ; `themes/starfield.css` is an example.
2. Preview it by adding `?theme=<name>` to the page's address.
3. To keep it, set `theme: <name>` in `config.yaml`.

Use the variables listed at the top of `src/overlay.js`, as `minimal.css` does, so that the `style` settings work with your theme too.

### Work on it inside OBS

The installed addon has its own copy of the page. To see changes in this folder without installing again, open the source's properties, choose this folder's `index.html` as **Page**, and click **Reload the page** after each change.

The classes a theme can style are listed at the top of `src/overlay.js`. Positions are in `css/base.css`.

## Files

| Path | What it is |
|---|---|
| `index.html` | the overlay page |
| `config.yaml`, `config.js` | the settings, and the generated copy the page loads |
| `keymaps/` | what the keys do |
| `themes/`, `css/base.css` | looks; positions |
| `textures/`, `fonts/` | pictures and fonts for the themes |
| `docs/` | pictures for this README |
| `src/keyboards.js` | key and mouse positions |
| `src/overlay.js` | draws the overlay and shows presses |
| `src/obs-input.js` | the addon's events, in OBS |
| `src/demo-input.js` | the browser's own input, for use without OBS |
| `src/settings-panel.js`, `css/settings-panel.css` | the settings panel, only in a browser |
| `scripts/build_config.py` | turns `config.yaml` into `config.js` |
| `scripts/tasks.py` | builds, tests and installs the addon |
| `scripts/install_addon.py` | copies the addon and the page into OBS's plugin folder |
| `addon/` | the OBS addon (C++): reads the input and shows the page |
| `packaging/`, `.github/workflows/` | the setup program; the builds and releases on GitHub |

## Contributing

Suggestions, themes, keymaps, bug reports and code are all welcome.

- **Ideas and bugs:** open an [issue](https://github.com/kutaycoskuner/obs-input-overlay/issues). For a bug, add your OBS version and the `obs-input-overlay` lines from the OBS log.
- **Themes and keymaps:** open a pull request with your file in `themes/`, `textures/` or `keymaps/`; a screenshot helps. Only include fonts, images and sounds that may be redistributed.
- **Code:** run `python scripts/tasks.py --test` before opening a pull request. For anything big, open an issue first.

Contributions are published under this project's license.

## License and credits

GPL-2.0, version 2 only: see [LICENSE](LICENSE).

- Built with the headers of [OBS Studio](https://github.com/obsproject/obs-studio) (GPL-2.0 or later), downloaded during the build.
- Fonts: [EB Garamond](https://github.com/octaviopardo/EBGaramond12) and [Oxanium](https://github.com/sevmeyer/oxanium), under the SIL Open Font License; the license texts are in `fonts/`.
- The key positions come from [imge](https://github.com/kutaycoskuner/imge) (MIT, same author).
- Idea inspired by [NohBoard](https://github.com/ThoNohT/NohBoard) by ThoNohT.
