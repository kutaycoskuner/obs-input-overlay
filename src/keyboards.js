// -----------------------------------------------------------------------------------------
//   author          : Kutay Coskuner
//   ai-contributors : Claude Opus 5.5 (claude-opus-5-5) in imge,
//                     Claude Opus 5.6 (claude-opus-5-6)
//   last update     : 2026-12-25
//   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
//                     Check outputs before relying on them.
// -----------------------------------------------------------------------------------------
// keyboards.js -- the physical keyboard and mouse as data: each key's code
// (KeyboardEvent.code), US label, place and size in key units (1 = one letter key), and the
// mouse's outlines. Knows nothing about looks or input.
// The keys are ported from imge (MIT, same author): src/lib/keymap/keyboards.ts.
// Provides window.OverlayKeyboards; used by src/overlay.js.
// -----------------------------------------------------------------------------------------

window.OverlayKeyboards = (function () {
	'use strict';

	/** One row of keys from x: "code|label" or "code|label|width"; "~||0.5" is a gap. */
	function row(y, x, specs) {
		const keys = [];
		for (const spec of specs) {
			const [code, label, width] = spec.split('|');
			const w = Number(width || 1);
			if (code !== '~') keys.push({ code, label, x, y, w, h: 1 });
			x += w;
		}
		return keys;
	}

	const letters = (s) => s.split('').map((c) => `Key${c}|${c}`);
	const DIGITS = ['Backquote|`', ...'1234567890'.split('').map((d) => `Digit${d}|${d}`), 'Minus|-', 'Equal|='];

	const FUNCTION_ROW = row(0, 0, [
		'Escape|Esc', '~||1', 'F1|F1', 'F2|F2', 'F3|F3', 'F4|F4', '~||0.5', 'F5|F5', 'F6|F6', 'F7|F7', 'F8|F8',
		'~||0.5', 'F9|F9', 'F10|F10', 'F11|F11', 'F12|F12'
	]);
	const BOTTOM_ROW = row(5.5, 0, [
		'ControlLeft|Ctrl|1.25', 'MetaLeft|Meta|1.25', 'AltLeft|Alt|1.25', 'Space|Space|6.25',
		'AltRight|AltGr|1.25', 'MetaRight|Meta|1.25', 'ContextMenu|Menu|1.25', 'ControlRight|Ctrl|1.25'
	]);

	const MAIN = {
		ansi: [
			...row(1.5, 0, [...DIGITS, 'Backspace|Backspace|2']),
			...row(2.5, 0, ['Tab|Tab|1.5', ...letters('QWERTYUIOP'), 'BracketLeft|[', 'BracketRight|]', 'Backslash|\\|1.5']),
			...row(3.5, 0, ['CapsLock|Caps|1.75', ...letters('ASDFGHJKL'), 'Semicolon|;', "Quote|'", 'Enter|Enter|2.25']),
			...row(4.5, 0, ['ShiftLeft|Shift|2.25', ...letters('ZXCVBNM'), 'Comma|,', 'Period|.', 'Slash|/', 'ShiftRight|Shift|2.75'])
		],
		iso: [
			...row(1.5, 0, [...DIGITS, 'Backspace|Backspace|2']),
			...row(2.5, 0, ['Tab|Tab|1.5', ...letters('QWERTYUIOP'), 'BracketLeft|[', 'BracketRight|]']),
			{ code: 'Enter', label: 'Enter', x: 13.75, y: 2.5, w: 1.25, h: 2 },
			...row(3.5, 0, ['CapsLock|Caps|1.75', ...letters('ASDFGHJKL'), 'Semicolon|;', "Quote|'", 'Backslash|#']),
			...row(4.5, 0, ['ShiftLeft|Shift|1.25', 'IntlBackslash|\\', ...letters('ZXCVBNM'), 'Comma|,', 'Period|.', 'Slash|/', 'ShiftRight|Shift|2.75'])
		]
	};

	const NAV_X = 15.25;
	const NAVIGATION = [
		...row(0, NAV_X, ['PrintScreen|PrtSc', 'ScrollLock|ScrLk', 'Pause|Pause']),
		...row(1.5, NAV_X, ['Insert|Ins', 'Home|Home', 'PageUp|PgUp']),
		...row(2.5, NAV_X, ['Delete|Del', 'End|End', 'PageDown|PgDn']),
		...row(4.5, NAV_X + 1, ['ArrowUp|↑']),
		...row(5.5, NAV_X, ['ArrowLeft|←', 'ArrowDown|↓', 'ArrowRight|→'])
	];

	const PAD_X = NAV_X + 3.25;
	const NUMPAD = [
		...row(1.5, PAD_X, ['NumLock|Num', 'NumpadDivide|/', 'NumpadMultiply|*', 'NumpadSubtract|-']),
		...row(2.5, PAD_X, ['Numpad7|7', 'Numpad8|8', 'Numpad9|9']),
		{ code: 'NumpadAdd', label: '+', x: PAD_X + 3, y: 2.5, w: 1, h: 2 },
		...row(3.5, PAD_X, ['Numpad4|4', 'Numpad5|5', 'Numpad6|6']),
		...row(4.5, PAD_X, ['Numpad1|1', 'Numpad2|2', 'Numpad3|3']),
		{ code: 'NumpadEnter', label: 'Enter', x: PAD_X + 3, y: 4.5, w: 1, h: 2 },
		...row(5.5, PAD_X, ['Numpad0|0|2', 'NumpadDecimal|.'])
	];

	// Simplified layouts: five short rows, the letters where a real keyboard has them. Shift, Ctrl and Alt are drawn once, and
	// that key also stands for its right-hand twin.
	const TWINS = { ShiftLeft: 'ShiftRight', ControlLeft: 'ControlRight', AltLeft: 'AltRight' };
	const withTwins = (list) => list.map((k) => (TWINS[k.code] ? { ...k, twin: TWINS[k.code] } : k));
	const SIMPLE = {
		compact: withTwins([
			...row(0, 0, DIGITS.slice(0, 11)),
			...row(1, 0, ['Tab|Tab|1.5', ...letters('QWERTYUIOP')]),
			...row(2, 0, ['CapsLock|Caps|1.75', ...letters('ASDFGHJKL'), 'Enter|Enter|1.5']),
			...row(3, 0, ['ShiftLeft|Shift|2.25', ...letters('ZXCVBNM'), 'Comma|,', 'Period|.', 'Slash|/']),
			...row(4, 0, ['Escape|Esc', '~||0.25', 'ControlLeft|Ctrl|1.25', 'AltLeft|Alt|1.25', 'Space|Space|4.25', '~||0.25',
				'F1|F1', 'F2|F2', 'F3|F3', 'F4|F4'])
		]),
		left: withTwins([
			...row(0, 0, DIGITS.slice(0, 6)),
			...row(1, 0, ['Tab|Tab|1.5', ...letters('QWERT')]),
			...row(2, 0, ['CapsLock|Caps|1.75', ...letters('ASDFG')]),
			...row(3, 0, ['ShiftLeft|Shift|2.25', ...letters('ZXCVB')]),
			...row(4, 0, ['ControlLeft|Ctrl|1.25', '~||1.25', 'AltLeft|Alt|1.25', 'Space|Space|3.5'])
		])
	};

	/**
	 * The keys of a layout: 'compact', 'left', or else the full keyboard, which alone uses
	 * physical ('ansi' or 'iso') and numpad. A key's `twin` is a second code it stands for.
	 */
	function keys(physical, numpad, layout) {
		if (SIMPLE[layout]) return SIMPLE[layout];
		return [...FUNCTION_ROW, ...(MAIN[physical] || MAIN.ansi), ...BOTTOM_ROW, ...NAVIGATION, ...(numpad ? NUMPAD : [])];
	}

	// The mouse from above, in its own units (w x h, an SVG viewBox), in straight lines: two big
	// buttons, the wheel between them, the body below. Drawn in this order: body, parts.
	// `text`: the box a big button's text sits in.
	const small = (code, label, x, y, w, h) => ({ code, label, rect: { x, y, w, h, r: 1 } });
	const MOUSE = {
		w: 60,
		h: 100,
		body: 'M4.5 42 L55.5 42 L59 62 L54.5 91 L46 99 L14 99 L5.5 91 L1 62 Z',
		parts: [
			{ code: 'Mouse1', label: '1', path: 'M11 1 L28.5 1 L28.5 8 L23.5 12 L23.5 34 L19 38.5 L3.5 38.5 L6 6 Z', text: { x: 6.5, y: 8, w: 16, h: 24 } },
			{ code: 'Mouse2', label: '2', path: 'M49 1 L31.5 1 L31.5 8 L36.5 12 L36.5 34 L41 38.5 L56.5 38.5 L54 6 Z', text: { x: 37.5, y: 8, w: 16, h: 24 } },
			small('WheelUp', '▲', 25.8, 13, 8.4, 5),
			small('Mouse3', '3', 25.8, 19.5, 8.4, 11),
			small('WheelDown', '▼', 25.8, 32, 8.4, 5),
			small('Mouse8', '8', 26.5, 46, 7, 11),
			small('Mouse5', '5', 1.2, 46, 5.4, 14),
			small('Mouse4', '4', 1.2, 62, 5.4, 14),
			small('Mouse6', '6', 53.4, 46, 5.4, 14),
			small('Mouse7', '7', 53.4, 62, 5.4, 14)
		]
	};

	return { keys, MOUSE };
})();
