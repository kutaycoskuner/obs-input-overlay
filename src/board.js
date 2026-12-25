// -----------------------------------------------------------------------------------------
//   author          : Kutay Coskuner
//   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
//   last update     : 2026-12-25
//   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
//                     Check outputs before relying on them.
// -----------------------------------------------------------------------------------------
// board.js -- what the keyboard (src/overlay.js) and the action history (src/history.js) share:
// the settings of config.style, the board behind the drawing, and its size. Knows nothing about
// keys or input. Needs the config and a theme loaded before it.
//
// Provides window.OverlayBoard:
//   root, stage        where to draw; the room there is
//   html(), svg()      make elements
//   reset(standard)    empties root, applies config.style, draws the board; standard.outline is
//                      used where config.style.outline is null
//   margin()           key units around the drawing
//   fit(size, unit)    sets --u and root's size: size in key units, unit in px at most; returns the
//                      px used. In a browser it is always unit, and the page scrolls.
//
// config.fitSource (set only by the addon): the source in OBS takes the size of the drawing. A page
// can't call the addon, so while its size is wrong it shows only that size, as black and white
// cells in the top left corner (showSize), and addon/src/overlay-source.cpp reads them there.
// -----------------------------------------------------------------------------------------

window.OverlayBoard = (function () {
	'use strict';

	const CARD_MARGIN = 0.75; // key units: room for a card's edge and frame
	const MAX_SOURCE = 8192; // px, the largest source in OBS
	const SIZE_MARK = 0xb5c3; // the size's first 16 bits, and SIZE_CHECK: as in overlay-source.cpp
	const SIZE_CHECK = 0x5aa5;
	const SIZE_CELL = 2; // px of one bit; 8 x 8 of them

	const config = window.OVERLAY_CONFIG;
	const root = document.getElementById('overlay');
	const stage = root.parentElement; // the room there is: the whole page in OBS
	let cells = null; // the size shown to the addon

	function html(className, text = '') {
		const el = document.createElement('div');
		el.className = className;
		el.textContent = text;
		return el;
	}

	function svg(tag, attributes) {
		const el = document.createElementNS('http://www.w3.org/2000/svg', tag);
		for (const name in attributes) el.setAttribute(name, attributes[name]);
		return el;
	}

	/** Absolute, because a relative address in a CSS variable would be looked up in themes/. */
	const textureUrl = (texture) => new URL(`textures/${texture}`, document.baseURI).href;

	/** Pictures named card...: one sheet with its own edge, stretched; others repeat. */
	const showsCard = ({ background, texture } = {}) => background === 'texture' && /^card/.test(texture || '');

	/** Sets the theme variables that config.style has a value for; null leaves the theme's own. */
	function applyStyle(standard) {
		const style = config.style || {};
		const { radius, slant, italic, gap, font, fontSize, texture, textureSize, textureColor } = style;
		const chosen = style.outline ?? standard.outline;
		const outline = chosen === 'none' ? '' : chosen;
		const { background, key, line, text, pressedKey, pressedText } = style.colors || {};
		root.dataset.background = showsCard(style) ? 'card' : style.background || '';
		root.dataset.outline = outline || '';
		const variables = {
			'--radius': radius,
			'--slant': slant,
			'--gap': gap,
			'--font': font && `${JSON.stringify(font)}, system-ui, sans-serif`,
			'--font-style': italic == null ? null : italic ? 'italic' : 'normal',
			'--font-scale': fontSize,
			'--board': background,
			'--texture': texture && `url("${textureUrl(texture)}")`,
			'--texture-size': textureSize,
			'--texture-color': textureColor || null, // the addon sends '' for none
			'--edge': outline && `rgb(${outline === 'white' ? '255 255 255' : '0 0 0'} / ${style.outlineOpacity ?? 1})`,
			'--edge-width': style.outlineWidth,
			'--fill': key,
			'--fill-solid': key && `rgb(from ${key} r g b / 1)`,
			'--mouse-fill': key,
			'--line': line,
			'--text': text,
			'--pressed-fill': pressedKey,
			'--pressed-text': pressedText
		};
		for (const name in variables) {
			if (variables[name] != null) root.style.setProperty(name, variables[name]);
		}
	}

	/**
	 * Gives a board the colour --texture-color: its picture turns grey, with more contrast, and
	 * shows through the colour. "atop" keeps the board's shape, e.g. a torn edge. Returns the SVG
	 * that holds the filter.
	 */
	function colorBoard(frame) {
		const grey = '0.34 1.14 0.12 0 0 '; // how bright red, green and blue look, times 1.6
		const filter = svg('filter', { id: 'board-color', 'color-interpolation-filters': 'sRGB' });
		filter.append(
			svg('feColorMatrix', { values: `${grey.repeat(3)}0 0 0 1 0`, result: 'grey' }),
			svg('feFlood', { class: 'board-color' }),
			svg('feComposite', { in2: 'grey', operator: 'atop' })
		);
		const holder = svg('svg', { width: 0, height: 0, style: 'position: absolute' });
		holder.append(filter);
		frame.style.filter = 'url(#board-color)';
		return holder;
	}

	/** Empties the drawing and starts it anew, from the config and theme as they are now. */
	function reset(standard = {}) {
		root.replaceChildren();
		root.removeAttribute('style');
		applyStyle(standard);
		const frame = html('frame');
		const { background, textureColor, colors } = config.style || {};
		const colored = !!textureColor && (!background || background === 'texture');
		if (colored) root.append(colorBoard(frame));
		root.toggleAttribute('data-colored', colored && !(colors && colors.key)); // colours the small mouse buttons too
		root.append(frame);
	}

	/** The free space around the drawing in key units. */
	function margin() {
		const themeMargin = parseFloat(getComputedStyle(root).getPropertyValue('--margin'));
		return config.margin ?? (showsCard(config.style) ? Math.max(themeMargin, CARD_MARGIN) : themeMargin);
	}

	/** The size in px as 64 cells, white for 1: mark, width, height, check; 16 bits each. */
	function sizeCells(width, height) {
		const canvas = document.createElement('canvas');
		canvas.width = canvas.height = 8 * SIZE_CELL;
		canvas.style.cssText = 'position: fixed; left: 0; top: 0;';
		const pen = canvas.getContext('2d');
		[SIZE_MARK, width, height, width ^ height ^ SIZE_CHECK].forEach((number, i) => {
			for (let bit = 0; bit < 16; bit++) {
				pen.fillStyle = (number >> (15 - bit)) & 1 ? '#fff' : '#000';
				pen.fillRect((bit % 8) * SIZE_CELL, (2 * i + (bit >> 3)) * SIZE_CELL, SIZE_CELL, SIZE_CELL);
			}
		});
		return canvas;
	}

	/** Shows the size instead of the drawing until the source has it. */
	function showSize(width, height) {
		const fits = window.innerWidth === width && window.innerHeight === height;
		root.style.visibility = fits ? '' : 'hidden';
		if (cells) cells.remove();
		cells = fits ? null : sizeCells(width, height);
		if (cells) document.body.append(cells);
	}

	/** Sets the key unit: `most` px, or less where the drawing wouldn't fit a source of a fixed size. */
	function fit(size, most) {
		const fixed = window.obsstudio && !config.fitSource;
		const room = fixed ? [stage.clientWidth, stage.clientHeight] : [MAX_SOURCE, MAX_SOURCE];
		const unit = Math.min(most, room[0] / size.w, room[1] / size.h);
		root.style.setProperty('--u', `${unit}px`);
		root.style.width = `${size.w * unit}px`;
		root.style.height = `${size.h * unit}px`;
		// whole px, and none more for a rounding error
		if (config.fitSource) showSize(Math.ceil(size.w * unit - 0.01), Math.ceil(size.h * unit - 0.01));
		return unit;
	}

	return { root, stage, html, svg, reset, margin, fit };
})();
