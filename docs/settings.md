# Settings

All settings of both overlays, and how to make a theme or a keymap. Back to the [README](../README.md).

There are three places for them:

- **In OBS**, for one source: open the source's properties and switch on **Set the look here** (scale, theme, layout, font, background), **Set character size and key shape here**, or **Set the colors here**. The overlay redraws shortly after each change. Each source has its own settings, so two scenes can have two looks.
- **In a browser**, to try looks quickly and save one as `config.yaml`: see [Try the look without OBS](../README.md#try-the-look-without-obs).
- **In `config.yaml`**, for every source that doesn't set its own, and for what OBS doesn't offer: ANSI or ISO, keymap, which keys to show, and labels.

Edit `config.yaml` (theme, layout, mouse, which keys to show, look, action history, labels, size), then run this in the project folder. It checks the settings and writes `config.js`, the file the page loads:

```powershell
python scripts/build_config.py --run
```

Then reload the page (see [Work on it inside OBS](#work-on-it-inside-obs)). The script needs Python 3.9 or newer and PyYAML (`python -m pip install pyyaml`).

## Themes

| `theme` | Looks like | |
|---|---|---|
| `minimal` | thin outlines, see-through dark keys | <img src="minimal.webp" width="360" alt="The minimal theme"> |
| `parchment` | deep blue parchment with torn edges, hand-drawn key lines, book letters | <img src="parchment.webp" width="360" alt="The parchment theme"> |
| `starfield` | starfield, glowing cyan outlines, technical letters | <img src="starfield.webp" width="360" alt="The starfield theme"> |

## Layouts

| `layout` | Shows |
|---|---|
| `full` | the whole keyboard, ANSI or ISO, with or without the numpad |
| `compact` | numbers, letters, Tab, Caps, Enter, Shift, Ctrl, Alt, Space, Esc and F1 to F4, in five short rows |
| `left` | only the left-hand side, for games |

In both short layouts, the letters sit where a real keyboard has them.

In `compact` and `left`, one Shift, Ctrl and Alt key stands for both the left and the right one. `mouse: false` hides the mouse in any layout.

## Action history

```yaml
history:
  unit: 44          # its scale: px of one key
  lines: 8          # how many actions at most, 1 to 30
  seconds: 4        # how long one stays after its key went up, 0 to 60; 0: until newer ones push it out
```

In OBS, these are under **Set the look here**. The history lists the keys of the chosen `layout` and `keys`, and the mouse if `mouse` is on.

So that it can be read over any game, it has a black outline, and a dark plate behind each line in themes without a board of their own. `outline: none` and `background: none` switch them off; another `background` takes the plate's place.

## Your own look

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
  texture: stars.svg    # a picture in textures/
  textureSize: 8        # its width in keys before it repeats
  textureColor: "#7a1f1f"   # gives the picture this color
  outline: black        # white, black or none: an edge round characters and lines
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

`unit` is the scale: the size of a key in pixels, and everything else grows with it (**Scale** in OBS and in the browser). `fontSize` changes only the characters. In OBS, the source is always as large as the drawing. For a fixed width and height instead, switch off **Fit the size to the overlay** in the source's properties; the drawing then shrinks if it doesn't fit.

A texture whose name begins with `card`, such as `card.webp`, is one sheet with its own edge and is stretched over the whole board. Other textures repeat.

To color a texture, set `textureColor`. In OBS, switch on **Color the texture** under **Set the look here** and choose the color below it. It also works on the board of `parchment` and `starfield`; other colors don't change.

If characters are hard to read over the game, switch on the `outline`.

## Blur what is behind the overlay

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

The classes a theme can style are listed at the top of `src/overlay.js`. Positions are in `css/base.css`, and for the action history in `css/history.css`.

## Changes

- 2026-12-25 — taken over from the README; action history added; the example texture is now `stars.svg`, because `stone.svg` was removed
