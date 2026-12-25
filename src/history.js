// -----------------------------------------------------------------------------------------
//   author          : Kutay Coskuner
//   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
//   last update     : 2026-12-25
//   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
//                     Check outputs before relying on them.
// -----------------------------------------------------------------------------------------
// history.js -- the action history: a list of the last key presses, clicks and wheel turns, the
// newest at the bottom, like Blender's screencast keys. index.html loads it instead of
// src/overlay.js; it provides the same window.Overlay, so the input sources don't differ.
// Needs the config, src/keyboards.js and src/board.js loaded before it; places: css/history.css.
//
// One line per action: "Ctrl + Shift + Z". The same one again adds to its count: "Q x3". Shift,
// Ctrl, Alt and Meta alone get no line. A line fades config.history.seconds after its key went up.
// Only keys of the chosen layout (and config.keys) are listed, the mouse if config.mouse is on.
//
// Lines exist only while they are shown: nothing is kept, stored or logged.
//
// What a theme can style, besides .frame and the variables (src/overlay.js):
//   .key  .key-label          a key, as on the keyboard; .is-pressed, .is-released
//   .history-row              one line; .is-gone while it fades
//   .history-sign             the "+" between keys and the count
//   #overlay[data-empty]      no lines: css/history.css hides the board
//   --line-board              what is behind each line; none in a theme that draws a .frame
// -----------------------------------------------------------------------------------------

window.Overlay = (function () {
	'use strict';

	const LINE_WIDTH = 6; // key units; a longer line is drawn smaller
	const FADE_MS = 500; // as in css/history.css
	// in the order they are written
	const MODIFIERS = ['ControlLeft', 'ControlRight', 'ShiftLeft', 'ShiftRight', 'AltLeft', 'AltRight', 'MetaLeft', 'MetaRight'];
	const MOUSE_LABELS = { // the numbers on the drawn mouse would look like digit keys
		Mouse1: 'Left click',
		Mouse2: 'Right click',
		Mouse3: 'Middle click',
		Mouse4: 'Mouse 4',
		Mouse5: 'Mouse 5',
		WheelUp: 'Wheel ↑',
		WheelDown: 'Wheel ↓'
	};

	const config = window.OVERLAY_CONFIG;
	const board = window.OverlayBoard;
	const { root, html } = board;

	const list = html('history');
	const held = new Set(); // codes down now
	const lit = new Map(); // code -> the line it lights
	const wheelTimers = {};
	let labels = new Map(); // code -> text, only for what is listed
	let rows = []; // { el, text, count, countEl, timer }, oldest first
	let size;

	/** The texts of everything that is listed, by code. */
	function readLabels() {
		const { keys, MOUSE } = window.OverlayKeyboards;
		const { physical } = (window.OVERLAY_KEYMAP && window.OVERLAY_KEYMAP.metadata) || {};
		const found = new Map();
		const add = (code, label) => {
			if (!config.keys || config.keys.includes(code)) found.set(code, config.labels[code] || label);
		};
		for (const { code, label, twin } of keys(config.physical || physical, config.numpad, config.layout)) {
			add(code, /^Numpad/.test(code) ? `Num ${label}` : label);
			if (twin && found.has(code)) found.set(twin, found.get(code));
		}
		if (config.mouse) MOUSE.parts.forEach(({ code }) => MOUSE_LABELS[code] && add(code, MOUSE_LABELS[code]));
		return found;
	}

	/** The texts of an action: the modifiers held now, then the key. */
	function textsOf(code) {
		const modifiers = MODIFIERS.filter((m) => held.has(m) && labels.has(m)
			// Windows adds a left Ctrl to AltGr
			&& !(m === 'ControlLeft' && held.has('AltRight')));
		return [...new Set(modifiers.map((m) => labels.get(m))), labels.get(code)];
	}

	// --- lines ---------------------------------------------------------------------------

	function light(row, on) {
		for (const key of row.el.querySelectorAll('.key')) {
			key.classList.toggle('is-pressed', on);
			key.classList.toggle('is-released', !on);
		}
	}

	/** Draws a line that is too long for the list smaller. */
	function shrink(row) {
		row.el.style.zoom = '';
		const room = list.clientWidth;
		if (row.el.offsetWidth > room) row.el.style.zoom = room / row.el.offsetWidth;
	}

	function remove(row) {
		clearTimeout(row.timer);
		row.el.remove();
		rows = rows.filter((other) => other !== row);
		root.toggleAttribute('data-empty', !rows.length);
	}

	/** Lets a line fade after its time; 0 seconds: it stays until newer ones push it out. */
	function expire(row) {
		clearTimeout(row.timer);
		if (!config.history.seconds) return;
		row.timer = setTimeout(() => {
			row.el.classList.add('is-gone');
			row.timer = setTimeout(remove, FADE_MS, row);
		}, config.history.seconds * 1000);
	}

	function addRow(texts) {
		const el = html('history-row');
		texts.forEach((text, i) => {
			const key = html('key');
			key.append(html('key-line'), html('key-label', text));
			if (i) el.append(html('history-sign key-label', '+'));
			el.append(key);
		});
		const countEl = html('history-sign key-label');
		el.append(countEl);
		list.append(el);
		const row = { el, countEl, text: texts.join('\n'), count: 1, timer: 0 };
		rows.push(row);
		root.removeAttribute('data-empty');
		while (rows.length > config.history.lines) remove(rows[0]);
		return row;
	}

	/** Lists an action: one more of the newest line if it is the same, else a new line. */
	function record(code) {
		const texts = textsOf(code);
		let row = rows[rows.length - 1];
		if (row && row.text === texts.join('\n')) {
			clearTimeout(row.timer);
			row.el.classList.remove('is-gone');
			row.count++;
			row.countEl.textContent = `×${row.count}`;
		} else {
			row = addRow(texts);
		}
		shrink(row);
		light(row, true);
		lit.set(code, row);
	}

	// --- input: the same functions as in src/overlay.js --------------------------------------

	/** A key or button went down. The repeats of a held key change nothing. */
	function press(code) {
		if (held.has(code)) return;
		held.add(code);
		if (labels.has(code) && !MODIFIERS.includes(code)) record(code);
	}

	function release(code) {
		if (!held.delete(code)) return;
		const row = lit.get(code);
		lit.delete(code);
		if (!row || [...lit.values()].includes(row)) return; // e.g. both Enter keys on one line
		light(row, false);
		expire(row);
	}

	/** One wheel step, 'up' or 'down': counted each time, lit for config.wheelMs. */
	function wheel(direction) {
		const code = direction === 'up' ? 'WheelUp' : 'WheelDown';
		release(code);
		press(code);
		clearTimeout(wheelTimers[code]);
		wheelTimers[code] = setTimeout(() => release(code), config.wheelMs);
	}

	/** Everything up; the lines stay until their time is over. */
	function clear() {
		[...held].forEach(release);
	}

	/** Draws everything from the config and theme as they are now, with the lines so far. */
	function refresh() {
		clear();
		labels = readLabels();
		while (rows.length > config.history.lines) remove(rows[0]);
		board.reset({ outline: 'black' }); // it stands over the game, mostly without a board
		root.append(list);
		root.toggleAttribute('data-empty', !rows.length);
		const margin = board.margin();
		root.style.setProperty('--around', margin);
		const scale = Math.max(1, parseFloat(getComputedStyle(root).getPropertyValue('--font-scale')));
		root.style.setProperty('--line-height', scale);
		size = { w: LINE_WIDTH * scale + 2 * margin, h: config.history.lines * scale + 2 * margin };
		fit();
		rows.forEach(expire); // the time may have changed
	}

	function fit() {
		board.fit(size, config.history.unit);
		rows.forEach(shrink);
	}

	// src/obs-input.js holds back the release of a short tap, so that it is seen. A modifier has to
	// go up at once, or the next key of a fast macro would be listed with it.
	window.addEventListener('overlay-input', ({ detail }) => {
		if (detail.type === 'up' && MODIFIERS.includes(detail.code)) release(detail.code);
	});

	refresh();
	new ResizeObserver(fit).observe(board.stage);

	return { press, release, wheel, clear, refresh };
})();
