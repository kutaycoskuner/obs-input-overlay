// -----------------------------------------------------------------------------------------
//   author          : Kutay Coskuner
//   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
//   last update     : 2026-12-25
//   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
//                     Check outputs before relying on them.
// -----------------------------------------------------------------------------------------
// settings-panel.js -- try settings live in a browser, then save them as config.yaml. A page
// opened from disk can't write files, so the file is a download that replaces the project's own.
// Changes are gone after a reload. index.html loads this only in a browser, never in OBS.
// Needs src/overlay.js or src/history.js; looks: css/settings-panel.css.
// -----------------------------------------------------------------------------------------

(function () {
	'use strict';

	const OPEN_FROM_HEIGHT = 700; // px of the window; lower ones start with the panel closed

	// A page on disk can't list its folders, so these are the files the project comes with.
	const THEMES = ['minimal', 'parchment', 'starfield'];
	const TEXTURES = ['card.webp', 'stars.svg'];
	const FONTS = ['Bahnschrift', 'Segoe UI', 'Consolas', 'Georgia', 'Cambria', 'Impact', 'Arial'];

	// key: place in the config. css: the theme's own value, shown while the setting is null.
	// solid: a colour without opacity. optional: may be null, "as the theme has it". Limits as in scripts/build_config.py.
	const isHistory = window.OverlayPage.isHistory;
	const SCALE = { key: isHistory ? 'history.unit' : 'unit', label: 'Scale (px per key)', type: 'range', min: 16, max: 160, step: 1 };
	const GROUPS = {
		...(isHistory && {
			History: [
				SCALE,
				{ key: 'history.lines', label: 'Lines', type: 'range', min: 1, max: 30, step: 1 },
				{ key: 'history.seconds', label: 'Seconds (0: stay)', type: 'range', min: 0, max: 60, step: 1 }
			]
		}),
		Layout: [
			...(isHistory ? [] : [SCALE]),
			{ key: 'theme', label: 'Theme', type: 'select', options: THEMES },
			{ key: 'layout', label: 'Layout', type: 'select', options: ['full', 'compact', 'left'] },
			{ key: 'numpad', label: 'Numpad (full only)', type: 'checkbox' },
			{ key: 'mouse', label: 'Mouse', type: 'checkbox' }
		],
		Characters: [
			{ key: 'style.font', label: 'Font', type: 'text', list: FONTS, optional: true },
			{ key: 'style.fontSize', label: 'Character size', type: 'range', min: 0.2, max: 3, step: 0.05, css: '--font-scale', optional: true },
			{ key: 'style.italic', label: 'Italic', type: 'checkbox', optional: true }
		],
		Shape: [
			{ key: 'style.radius', label: 'Corners', type: 'range', min: 0, max: 0.5, step: 0.01, css: '--radius', optional: true },
			{ key: 'style.slant', label: 'Slant', type: 'range', min: -25, max: 25, step: 1, css: '--slant', optional: true },
			{ key: 'style.gap', label: 'Space between', type: 'range', min: 0, max: 0.5, step: 0.01, css: '--gap', optional: true },
			{ key: 'margin', label: 'Space around', type: 'range', min: 0, max: 2, step: 0.05, css: '--margin', optional: true }
		],
		Background: [
			{ key: 'style.background', label: 'Background', type: 'select', options: ['none', 'color', 'texture', 'blur'], optional: true },
			{ key: 'style.colors.background', label: 'Color', type: 'color', css: '--board', optional: true },
			{ key: 'style.texture', label: 'Texture', type: 'select', options: TEXTURES },
			{ key: 'style.textureSize', label: 'Texture size', type: 'range', min: 0.5, max: 20, step: 0.5, css: '--texture-size', optional: true },
			{ key: 'style.textureColor', label: 'Texture color', type: 'color', css: '--texture-color', solid: true, optional: true }
		],
		Outline: [
			{ key: 'style.outline', label: 'Outline', type: 'select', options: isHistory ? ['none', 'white', 'black'] : ['white', 'black'], optional: true, none: isHistory ? 'standard (black)' : 'none' },
			{ key: 'style.outlineWidth', label: 'Thickness (px)', type: 'range', min: 0.5, max: 8, step: 0.5 },
			{ key: 'style.outlineOpacity', label: 'Opacity', type: 'range', min: 0, max: 1, step: 0.05 }
		],
		Colors: [
			{ key: 'style.colors.key', label: 'Keys', type: 'color', css: '--fill', optional: true },
			{ key: 'style.colors.line', label: 'Key lines', type: 'color', css: '--line', optional: true },
			{ key: 'style.colors.text', label: 'Characters', type: 'color', css: '--text', optional: true },
			{ key: 'style.colors.pressedKey', label: 'Pressed key', type: 'color', css: '--pressed-fill', optional: true },
			{ key: 'style.colors.pressedText', label: 'Pressed characters', type: 'color', css: '--pressed-text', optional: true }
		]
	};

	const config = window.OVERLAY_CONFIG;
	const overlay = document.getElementById('overlay');
	const rows = []; // { show } per setting
	let status;

	// --- the config ------------------------------------------------------------------------

	/** The object that holds a dotted key, and the last part of the key. */
	function place(key) {
		const path = key.split('.');
		const last = path.pop();
		return [path.reduce((at, name) => at[name], config), last];
	}

	function get(key) {
		const [holder, name] = place(key);
		return holder[name];
	}

	async function set(key, value) {
		const [holder, name] = place(key);
		holder[name] = value;
		status.textContent = '';
		if (key === 'theme' && !(await window.OverlayPage.loadTheme(value))) {
			status.textContent = `There is no themes/${value}.css`;
		}
		window.Overlay.refresh();
		rows.forEach((row) => row.show());
	}

	// --- colours ---------------------------------------------------------------------------

	/** Any CSS colour as { rgb: '#rrggbb', alpha: 0..1 }, read back from the browser. */
	function parseColor(css) {
		const canvas = document.createElement('canvas');
		canvas.width = canvas.height = 1;
		const context = canvas.getContext('2d');
		context.fillStyle = css;
		const solid = context.fillStyle; // "#rrggbb" or "rgba(r, g, b, a)"
		if (solid.startsWith('#')) return { rgb: solid, alpha: 1 };
		const [r, g, b, alpha] = solid.match(/[\d.]+/g).map(Number);
		return { rgb: `#${[r, g, b].map((v) => v.toString(16).padStart(2, '0')).join('')}`, alpha };
	}

	const withAlpha = (rgb, alpha) => rgb + Math.round(alpha * 255).toString(16).padStart(2, '0');

	// --- the panel -------------------------------------------------------------------------

	function make(tag, properties = {}, ...children) {
		const el = Object.assign(document.createElement(tag), properties);
		el.append(...children);
		return el;
	}

	/** The theme's value of a setting that is null: the variable without the settings on top. */
	function themeValue(css) {
		return css ? getComputedStyle(overlay).getPropertyValue(css).trim() : '';
	}

	/** One setting: its inputs, and a button back to the theme's value if it may be null. */
	function drawRow(setting) {
		const { key, label, type, optional, css } = setting;
		const change = (value) => set(key, value);
		const inputs = [];
		let show;

		if (type === 'select') {
			// the value from config.yaml may be a file of your own, which isn't in the options
			const names = [...new Set([...(optional ? [''] : []), ...setting.options, get(key) ?? setting.options[0]])];
			const input = make('select', { onchange: () => change(input.value || null) },
				...names.map((name) => make('option', { value: name, textContent: name || setting.none || 'as the theme' })));
			show = () => { input.value = get(key) ?? ''; };
			inputs.push(input);
		} else if (type === 'text') {
			const id = `list-${key.replaceAll('.', '-')}`;
			const input = make('input', { type: 'text', placeholder: 'as the theme', spellcheck: false });
			input.setAttribute('list', id);
			input.onchange = () => change(input.value.trim() || null);
			input.onfocus = () => input.select(); // or the list offers only what matches the old value
			show = () => { input.value = get(key) ?? ''; };
			inputs.push(input, make('datalist', { id }, ...setting.list.map((value) => make('option', { value }))));
		} else if (type === 'checkbox') {
			const input = make('input', { type, onchange: () => change(input.checked) });
			show = () => {
				input.checked = !!get(key);
				input.indeterminate = get(key) == null;
			};
			inputs.push(input);
		} else if (type === 'range') {
			const number = make('output');
			const input = make('input', { type, min: setting.min, max: setting.max, step: setting.step });
			input.oninput = () => change(Number(input.value));
			show = () => {
				input.value = get(key) ?? parseFloat(themeValue(css));
				number.textContent = input.value;
			};
			inputs.push(input, number);
		} else {
			const color = make('input', { type: 'color' });
			const alpha = make('input', { type: 'range', min: 0, max: 1, step: 0.01, title: 'How solid' });
			color.oninput = alpha.oninput = () => change(setting.solid ? color.value : withAlpha(color.value, Number(alpha.value)));
			show = () => {
				const now = parseColor(get(key) ?? themeValue(css));
				color.value = now.rgb;
				alpha.value = now.alpha;
			};
			inputs.push(color, ...(setting.solid ? [] : [alpha]));
		}

		inputs[0].setAttribute('aria-label', label);
		const reset = make('button', { type: 'button', textContent: '↺', title: 'Back to the theme’s', onclick: () => change(null) });
		const row = make('div', { className: 'panel-row' }, make('span', { textContent: label }), make('span', { className: 'panel-inputs' }, ...inputs), reset);
		rows.push({
			show: () => {
				show();
				reset.style.visibility = optional && get(key) != null ? 'visible' : 'hidden';
			}
		});
		return row;
	}

	// --- config.yaml -----------------------------------------------------------------------

	/** A value on one line. Text is always in quotes, or YAML would read "#fff" as a comment. */
	function yamlValue(value) {
		if (Array.isArray(value)) return `[${value.map(yamlValue).join(', ')}]`;
		if (value && typeof value === 'object') {
			return `{${Object.entries(value).map(([k, v]) => `${JSON.stringify(k)}: ${yamlValue(v)}`).join(', ')}}`;
		}
		return JSON.stringify(value ?? null);
	}

	function yamlLines(settings, indent = '') {
		return Object.entries(settings).flatMap(([name, value]) => (['style', 'colors', 'history'].includes(name)
			? [`${indent}${name}:`, ...yamlLines(value, `${indent}  `)]
			: [`${indent}${name}: ${yamlValue(value)}`]));
	}

	function toYaml() {
		return [
			'# Settings for the overlay, saved from the settings panel in index.html. Put this file in the',
			'# project folder as config.yaml, then: python scripts/build_config.py --run',
			'# null: as the theme has it. What each setting means: docs/settings.md.',
			'',
			...yamlLines(config),
			''
		].join('\n');
	}

	function download() {
		const link = make('a', { href: URL.createObjectURL(new Blob([toYaml()], { type: 'text/yaml' })), download: 'config.yaml' });
		link.click();
		setTimeout(() => URL.revokeObjectURL(link.href), 1000);
		status.textContent = 'Saved to your downloads. Move it to the project folder, then run scripts/build_config.py --run.';
	}

	async function copy() {
		try {
			await navigator.clipboard.writeText(toYaml());
			status.textContent = 'Copied. Paste it over everything in config.yaml.';
		} catch {
			status.textContent = 'The browser did not allow copying: use Download.';
		}
	}

	// --- start -----------------------------------------------------------------------------

	status = make('span', { className: 'panel-status' });
	status.setAttribute('role', 'status');
	const panel = make('details', { id: 'settings-panel', open: window.innerHeight >= OPEN_FROM_HEIGHT },
		make('summary', { textContent: 'Settings' }),
		make('div', { className: 'panel-groups' }, ...Object.entries(GROUPS).map(([title, settings]) => make('section', {},
			make('h2', { textContent: title }), ...settings.map(drawRow),
			...(title === 'Background' ? [make('p', { textContent: 'Blur shows only in OBS; its strength is in the source’s properties.' })] : []),
			...(title === 'History' ? [make('p', { textContent: 'Press keys to fill the list. It lists the keys of the layout.' })] : [])))),
		make('div', { className: 'panel-actions' },
			make('button', { type: 'button', textContent: 'Download config.yaml', onclick: download }),
			make('button', { type: 'button', textContent: 'Copy as YAML', onclick: copy }),
			make('a', { href: isHistory ? '?' : '?view=history', textContent: isHistory ? 'Show the keyboard' : 'Show the action history' }),
			status));

	// what happens in the panel is not input for the overlay (src/demo-input.js listens on window)
	for (const type of ['keydown', 'keyup', 'mousedown', 'mouseup', 'contextmenu', 'wheel']) {
		panel.addEventListener(type, (event) => event.stopPropagation());
	}
	// a click outside gives the keyboard back to the overlay
	window.addEventListener('mousedown', (event) => {
		if (!panel.contains(event.target)) document.activeElement.blur();
	}, true);

	document.body.append(panel);
	rows.forEach((row) => row.show());

	window.OverlayPanel = { toYaml }; // for tests
})();
