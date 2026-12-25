// -----------------------------------------------------------------------------------------
//   author          : Kutay Coskuner
//   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
//   last update     : 2026-12-25
//   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
//                     Check outputs before relying on them.
// -----------------------------------------------------------------------------------------
// overlay.js -- draws the keyboard and mouse once, then only sets state on them. It decides no
// looks: css/base.css places things, themes/<name>.css styles them. Needs the config, a keymap,
// src/keyboards.js and src/board.js (the board behind it, the size) loaded before it.
// src/history.js takes its place, with the same functions, in the action history.
//
// Input sources (src/demo-input.js, later the OBS plugin connection) call:
//   Overlay.press(code)    Overlay.release(code)    Overlay.wheel('up' | 'down')
//   Overlay.clear()        everything up, e.g. when the connection drops
//   Overlay.refresh()      draw again, after OVERLAY_CONFIG or the theme changed
//
// What a theme can style:
//   .key  .key-label  .key-action       a keyboard key; .key-line: empty, to draw its outline with
//   .mouse-body                         the mouse below its buttons
//   .frame                              the board behind it all; empty unless the theme draws one
//   .part  .part-label  .part-text      a mouse button or wheel end (SVG; .part-text is HTML)
//   .is-pressed    down now
//   .is-released   went up since it was last pressed (for a release animation)
//   .is-bound      does something in the shown layer; .is-colored: has a category, --key-col
//   [data-code]    one key, e.g. [data-code="Space"]; #overlay[data-layer]: "ctrl+shift" ...
//   --u            px of one key unit; --gap: key units between keys
//
// config.style overrides these variables of the theme, so a theme should use them:
//   --radius (key units)  --slant (degrees)  --gap  --font  --font-style  --font-scale
//   --margin (key units around the drawing, here config.margin)
//   --fill, --fill-solid (the same, opaque; for what lies over other parts), --mouse-fill
//   --line  --text  --pressed-fill  --pressed-text
//   --board (colour of the board)  --edge-shadow (for box-shadow: the outline round a key)
//   --texture-color colours the theme's .frame or the texture by itself (src/board.js)
// config.style.background replaces the theme's .frame: css/base.css, #overlay[data-background].
// -----------------------------------------------------------------------------------------

window.Overlay = (function () {
	'use strict';

	const MOUSE_GAP = 0.5; // key units between keyboard and mouse
	const MOUSE_MIN_H = 4; // key units: the mouse stays readable beside a cropped keyboard
	const MODIFIERS = { // in the order a layer is written, as in imge
		ctrl: ['ControlLeft', 'ControlRight'],
		shift: ['ShiftLeft', 'ShiftRight'],
		alt: ['AltLeft', 'AltRight']
	};

	const config = window.OVERLAY_CONFIG;
	const keymap = readKeymap(window.OVERLAY_KEYMAP);
	const board = window.OverlayBoard;
	const { root, html, svg } = board;

	const mainCodes = new Map(); // the code of a twin -> the code of the key drawn for both
	const elements = new Map(); // code -> its elements (a big mouse button has two)
	const held = new Set(); // codes down now
	const wheelTimers = {};
	let shownLayer = null;
	let mouseScale = 1; // the mouse picture's units in one key unit

	/** "ctrl+shift" for modifiers in any order; "" for none. */
	function layerId(mods) {
		return Object.keys(MODIFIERS).filter((m) => mods.includes(m)).join('+');
	}

	/** The parts of the keymap the overlay uses; without a usable one, keys show only labels. */
	function readKeymap(raw) {
		const metadata = (raw && raw.metadata) || {};
		if (metadata.format !== 'imge-keymap' || metadata.version !== 1) {
			console.warn('Overlay: no usable keymap (imge-keymap version 1), keys show only their labels.');
			return { physical: 'ansi', colors: new Map(), layers: new Map() };
		}
		const { categories = [], bindings = [] } = raw.data || {};
		const layers = new Map(); // layer id -> (key code -> binding)
		for (const binding of bindings) {
			const id = layerId(binding.mods || []);
			if (!layers.has(id)) layers.set(id, new Map());
			layers.get(id).set(binding.key, binding);
		}
		return { physical: metadata.physical, colors: new Map(categories.map((c) => [c.id, c.color])), layers };
	}

	// --- drawing -------------------------------------------------------------------------

	/** Sets --x, --y, --w, --h (key units); css/base.css turns them into a place on the page. */
	function place(el, box) {
		for (const name of ['x', 'y', 'w', 'h']) el.style.setProperty(`--${name}`, box[name]);
	}

	function register(code, el) {
		el.dataset.code = code;
		if (!elements.has(code)) elements.set(code, []);
		elements.get(code).push(el);
	}

	const labelOf = (item) => config.labels[item.code] || item.label;

	function drawKey(key) {
		const el = html('key');
		place(el, key);
		el.append(html('key-line'), html('key-label', labelOf(key)), html('key-action'));
		register(key.code, el);
		if (key.twin) mainCodes.set(key.twin, key.code);
		return el;
	}

	/** A shape of the mouse, with a copy under it that css/base.css shows as its outline. */
	const withEdge = (tag, attributes) => [svg(tag, { ...attributes, class: 'edge' }), svg(tag, attributes)];

	function drawPart(part) {
		const g = svg('g', { class: 'part' });
		if (part.path) {
			g.append(...withEdge('path', { d: part.path })); // its text: drawPartText
		} else {
			const { x, y, w, h, r } = part.rect;
			const label = svg('text', { class: 'part-label', x: x + w / 2, y: y + h / 2, 'text-anchor': 'middle', 'dominant-baseline': 'central' });
			label.textContent = labelOf(part);
			g.append(...withEdge('rect', { x, y, width: w, height: h, rx: r }), label);
		}
		register(part.code, g);
		return g;
	}

	/** A big button's label and action: HTML over the picture, because SVG text doesn't wrap. */
	function drawPartText(part, mouse) {
		const el = html('part-text');
		const { x, y, w, h } = part.text;
		Object.assign(el.style, {
			left: `${(x / mouse.w) * 100}%`,
			top: `${(y / mouse.h) * 100}%`,
			width: `${(w / mouse.w) * 100}%`,
			height: `${(h / mouse.h) * 100}%`
		});
		el.append(html('key-label', labelOf(part)), html('key-action'));
		register(part.code, el);
		return el;
	}

	function drawMouse(mouse, box) {
		const el = html('mouse');
		place(el, box);
		const picture = svg('svg', { viewBox: `0 0 ${mouse.w} ${mouse.h}` });
		picture.append(
			svg('path', { class: 'edge', d: mouse.body }),
			svg('path', { class: 'mouse-body', d: mouse.body }),
			...mouse.parts.map(drawPart)
		);
		el.append(picture, ...mouse.parts.filter((p) => p.text).map((p) => drawPartText(p, mouse)));
		return el;
	}

	/** Draws everything, cropped to the keys shown; returns the size in key units with margin. */
	function draw() {
		const { keys: allKeys, MOUSE } = window.OverlayKeyboards;
		const margin = board.margin();
		const all = allKeys(config.physical || keymap.physical, config.numpad, config.layout);
		const keys = config.keys ? all.filter((k) => config.keys.includes(k.code)) : all;
		const left = keys.length ? Math.min(...keys.map((k) => k.x)) : 0;
		const top = keys.length ? Math.min(...keys.map((k) => k.y)) : 0;
		let w = Math.max(0, ...keys.map((k) => k.x + k.w - left));
		let h = Math.max(0, ...keys.map((k) => k.y + k.h - top));

		root.append(...keys.map((k) => drawKey({ ...k, x: k.x - left + margin, y: k.y - top + margin })));
		if (config.mouse) {
			h = Math.max(h, MOUSE_MIN_H);
			const mouseW = (h * MOUSE.w) / MOUSE.h;
			// leaning, its top and bottom stick out to the sides: css/base.css turns it round its middle
			const slant = parseFloat(getComputedStyle(root).getPropertyValue('--slant'));
			const lean = (Math.abs(Math.tan((slant * Math.PI) / 180)) * h) / 2;
			const x = (w ? w + MOUSE_GAP : 0) + lean;
			mouseScale = MOUSE.w / mouseW;
			root.append(drawMouse(MOUSE, { x: x + margin, y: margin, w: mouseW, h }));
			w = x + mouseW + lean;
		}
		return { w: w + 2 * margin, h: h + 2 * margin };
	}

	/** Fits the drawing to the page. */
	function fit() {
		const unit = board.fit(size, config.unit);
		root.style.setProperty('--mouse-px', mouseScale / unit); // one screen px in the mouse picture's units
	}

	// --- state ---------------------------------------------------------------------------

	/**
	 * Shows what the keys do with the modifiers held now. A combination the keymap has no
	 * bindings for shows the plain layer, so an unused Shift doesn't blank the keyboard.
	 */
	function showLayer() {
		const mods = Object.keys(MODIFIERS).filter((m) => MODIFIERS[m].some((code) => held.has(code)));
		const wanted = layerId(mods);
		const id = keymap.layers.has(wanted) ? wanted : '';
		if (id === shownLayer) return;
		shownLayer = id;
		root.dataset.layer = id;
		const bindings = keymap.layers.get(id) || new Map();
		elements.forEach((els, code) => {
			const binding = bindings.get(code);
			const color = binding && keymap.colors.get(binding.category);
			for (const el of els) {
				el.classList.toggle('is-bound', !!binding);
				el.classList.toggle('is-colored', !!color);
				if (color) el.style.setProperty('--key-col', color);
				else el.style.removeProperty('--key-col');
				const action = el.querySelector('.key-action');
				if (action) action.textContent = binding ? binding.action : '';
			}
		});
	}

	const mainCode = (code) => mainCodes.get(code) || code;

	/** A key or button went down. The repeats of a held key change nothing. */
	function press(code) {
		if (held.has(code)) return;
		held.add(code);
		for (const el of elements.get(mainCode(code)) || []) {
			el.classList.remove('is-released');
			el.classList.add('is-pressed');
		}
		showLayer();
	}

	/** A key or button went up. A key drawn for two stays lit while the other one is down. */
	function release(code) {
		if (!held.delete(code)) return;
		const main = mainCode(code);
		const twinHeld = [...held].some((other) => mainCode(other) === main);
		for (const el of twinHeld ? [] : elements.get(main) || []) {
			el.classList.remove('is-pressed');
			el.classList.add('is-released');
		}
		showLayer();
	}

	/** One wheel step, 'up' or 'down': lit for config.wheelMs, longer while it keeps turning. */
	function wheel(direction) {
		const code = direction === 'up' ? 'WheelUp' : 'WheelDown';
		press(code);
		clearTimeout(wheelTimers[code]);
		wheelTimers[code] = setTimeout(() => release(code), config.wheelMs);
	}

	/** Everything up, without release animations. */
	function clear() {
		held.clear();
		elements.forEach((els) => els.forEach((el) => el.classList.remove('is-pressed', 'is-released')));
		showLayer();
	}

	/** Draws everything from the config and theme as they are now, with nothing pressed. */
	function refresh() {
		held.clear();
		elements.clear();
		mainCodes.clear();
		shownLayer = null;
		board.reset();
		size = draw();
		fit();
		showLayer();
	}

	let size;
	refresh();
	new ResizeObserver(fit).observe(board.stage);

	return { press, release, wheel, clear, refresh };
})();
