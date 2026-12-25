<h1 align="center">
    OBS Input Overlay
</h1>

<p align="center">
    An OBS addon for Windows that shows your keyboard and mouse, or a list of your last keys and clicks, live on stream.
</p>

<p align="center">
    <a href="https://kutaycoskuner.github.io/obs-input-overlay">Download page</a>
</p>

<p align="right">
    <img alt="Version" src="https://img.shields.io/badge/Version-0.12.0-24414f" />
    <img alt="C++17" src="https://img.shields.io/badge/C%2B%2B-17-243746" />
    <img alt="OBS 31.1 or newer" src="https://img.shields.io/badge/OBS-31.1%2B-302e31" />
    <img alt="Last Update" src="https://img.shields.io/github/last-commit/kutaycoskuner/obs-input-overlay" />
</p>

<p align="center">
    <img alt="The overlay in the parchment theme: a full keyboard and a mouse on a torn deep blue sheet, with W and Shift lit" src="docs/parchment-full.webp" />
    <br>
    <sub><i>The keyboard and mouse overlay in the parchment theme</i></sub>
</p>

<p align="center">
    <img alt="The action history in the themes minimal, parchment and starfield: a line per action such as Ctrl + Z, Q times 3 and Shift + Left click, the newest at the bottom and lit" src="docs/history.webp" width="720" />
    <br>
    <sub><i>The action history in the themes minimal, parchment and starfield</i></sub>
</p>

------------------------------------------------------------------------------------------

## Features

- **Live keyboard and mouse:** keys, mouse buttons and wheel light up as you use them, whichever window has the focus.
- **[Action history](#action-history):** a list of your last keys, combinations and clicks, as a source of its own.
- **All inside OBS:** nothing else to start or capture, no other plugin, no open network port.
- **Private by choice:** can show input [only in the programs you pick](#dont-show-what-you-type-elsewhere), so what you type elsewhere stays off the stream. Key presses go only to the overlay's own page and are never saved.
- **Three themes:** `minimal`, `parchment` and `starfield`, or [your own](docs/settings.md#make-a-theme) in a CSS file.
- **Three layouts:** the full keyboard (ANSI or ISO, with or without numpad), a compact one, or only the left-hand side; each with or without the mouse.
- **Your own look:** size, spacing, slant, round corners, font, italics and colors, [without writing CSS](docs/settings.md#your-own-look).
- **Backgrounds:** none, a color, a texture, or a [blur of the game behind it](docs/settings.md#blur-what-is-behind-the-overlay), plus a white or black outline to keep characters readable.
- **Settings where you need them:** in the source's properties in OBS, with a different look per source, or in a browser with a live preview that saves to `config.yaml`.
- **Action labels:** a keymap can show what each key does in your game, also with Shift, Ctrl and Alt.

------------------------------------------------------------------------------------------

## Download

Get the newest version from the [download page](https://kutaycoskuner.github.io/obs-input-overlay) or from [Releases](https://github.com/kutaycoskuner/obs-input-overlay/releases). It needs Windows and OBS 31.1 or newer.

- **Setup** (`...-setup.exe`): close OBS, run it, start OBS and add the source **Keyboard & Mouse Overlay** or **Action History Overlay**. It isn't signed, so Windows may warn: click **More info**, then **Run anyway**.
- **Zip** (`...-portable.zip`): the same without a setup program; the steps are in its `README.txt`.

------------------------------------------------------------------------------------------

## Usage

In OBS, click **+** in the Sources panel and add **Keyboard & Mouse Overlay** or **Action History Overlay**. They see the keys whichever window has the focus.

### Action history

The source **Action History Overlay** lists what you just did, the newest at the bottom. Use it alone or beside the keyboard.

- **One line per action:** combinations are written together (`Ctrl + Shift + Z`), and the same action again is counted (`Q ×3`). Mouse buttons and the wheel are listed too. Shift, Ctrl, Alt or Meta alone is not.
- **Fading:** a line fades 4 seconds after its key goes up, and there are at most 8 lines. To change that, switch on **Set the look here** in the source's properties, or edit `history` in `config.yaml`.
- **Which keys:** it lists the keys of the chosen layout. With **Left hand only**, for example, the rest of the keyboard never appears. Switch off **Mouse** to leave out clicks and the wheel.
- **Look:** the themes, colors, fonts and backgrounds of the keyboard work here too. A board shows only while there are lines on it; without one, each line has a dark plate behind it.

**It shows nothing until you add your game.** A list of keys can be read like a text, passwords included, so [Only show input in these programs](#dont-show-what-you-type-elsewhere) is switched on from the start.

### Don't show what you type elsewhere

As it comes, the keyboard overlay shows every key you press in any window, **passwords included**. To limit it to your game:

1. In OBS, open the source's properties and switch on **Only show input in these programs**.
2. Under **Open now**, choose the game and click **Add it to the list**. You can also type a file name such as `ClassicUO.exe` into the list.

In every other window, keys and mouse buttons are dropped before they reach the overlay, and keys still lit go out. If the list is empty, or the addon can't tell which program is in front, nothing is shown. Each overlay source has its own list.

It goes by program, not by what you type: a password or chat typed in the game itself is still shown.

### If no key lights up

- **Only show input in these programs** is on, and the program in front isn't in the list. In the action history it is on from the start.
- **Only in one game:** if the game or a macro tool runs as administrator, Windows hides its input from OBS. Run OBS as administrator too.
- **The sources aren't in OBS's list:** in OBS, open **Help → Log Files → View Current Log** and look for `obs-input-overlay`.

### Try the look without OBS

Open `index.html` in a browser, then press keys, click and scroll. Under **Settings** at the bottom, change the theme, layout, characters, shape, background and colors and see the result at once. **Show the action history** at the bottom switches to the list.

To keep a look, click **Download config.yaml**, replace the file in the project folder with it, and [apply it](docs/settings.md). Without that, the changes are gone after a reload.

The panel and the dark backdrop are only there in a browser; in OBS the background is transparent. Blur can only be seen in OBS.

------------------------------------------------------------------------------------------

## Docs

- [Settings](docs/settings.md): in OBS, in a browser or in `config.yaml`
    - [Themes](docs/settings.md#themes) and [layouts](docs/settings.md#layouts)
    - [Action history](docs/settings.md#action-history)
    - [Your own look](docs/settings.md#your-own-look): shape, font, colors, texture, outline
    - [Blur what is behind the overlay](docs/settings.md#blur-what-is-behind-the-overlay)
    - [What the keys do](docs/settings.md#what-the-keys-do): keymaps
    - [Make a theme](docs/settings.md#make-a-theme)
- [Development](docs/development.md): for changing the addon
    - [Build and install](docs/development.md#build-and-install), also [with Visual Studio](docs/development.md#build-with-visual-studio)
    - [Make a release](docs/development.md#make-a-release)
    - [Folders](docs/development.md#folders)

------------------------------------------------------------------------------------------

## Contributing

Suggestions, themes, keymaps, bug reports and code are all welcome.

- **Ideas and bugs:** open an [issue](https://github.com/kutaycoskuner/obs-input-overlay/issues). For a bug, add your OBS version and the `obs-input-overlay` lines from the OBS log.
- **Themes and keymaps:** open a pull request with your file in `themes/`, `textures/` or `keymaps/`; a screenshot helps. Only include fonts, images and sounds that may be redistributed.
- **Code:** run `python scripts/tasks.py --test` before opening a pull request. For anything big, open an issue first.

Contributions are published under this project's license.

------------------------------------------------------------------------------------------

## License and credits

GPL-2.0, version 2 only: see [LICENSE](LICENSE).

- Built with the headers of [OBS Studio](https://github.com/obsproject/obs-studio) (GPL-2.0 or later), downloaded during the build.
- Fonts: [EB Garamond](https://github.com/octaviopardo/EBGaramond12) and [Oxanium](https://github.com/sevmeyer/oxanium), under the SIL Open Font License; the license texts are in `fonts/`.
- The key positions come from [imge](https://github.com/kutaycoskuner/imge) (MIT, same author).
- The keyboard is inspired by [NohBoard](https://github.com/ThoNohT/NohBoard) by ThoNohT, a keyboard visualizer that runs as its own program and is captured as a window. This project aims to make that simpler: a source inside OBS.
- The action history is inspired by [Screencast Keys](https://github.com/nutti/Screencast-Keys) by nutti, the Blender add-on that lists the keys you press.

It is written from scratch and uses no code of NohBoard or Screencast Keys.
