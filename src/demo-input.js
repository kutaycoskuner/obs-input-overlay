// -----------------------------------------------------------------------------------------
//   author          : Kutay Coskuner
//   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
//   last update     : 2026-12-25
//   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
//                     Check outputs before relying on them.
// -----------------------------------------------------------------------------------------
// demo-input.js -- drives the overlay from the page's own keyboard and mouse events, to work on
// themes without OBS. Off inside OBS (window.obsstudio exists there). Works only while the page
// has focus; keys Windows or the browser keep (Win, Ctrl+W ...) may not arrive.
// Needs src/overlay.js loaded before it.
// -----------------------------------------------------------------------------------------

(function () {
	'use strict';
	if (window.obsstudio) return;

	const { press, release, wheel, clear } = window.Overlay;
	const BUTTONS = ['Mouse1', 'Mouse3', 'Mouse2', 'Mouse4', 'Mouse5']; // by MouseEvent.button
	const BROWSER_KEYS = ['F5', 'F11', 'F12']; // still reload, full screen, developer tools
	const PRINT_SCREEN_MS = 150;

	document.documentElement.classList.add('is-preview'); // a backdrop: css/base.css

	window.addEventListener('keydown', (event) => {
		if (!BROWSER_KEYS.includes(event.code)) event.preventDefault();
		press(event.code);
	});
	window.addEventListener('keyup', (event) => {
		event.preventDefault(); // Alt would focus the browser's menu
		if (event.code === 'PrintScreen') { // browsers on Windows report only its release
			press(event.code);
			setTimeout(() => release(event.code), PRINT_SCREEN_MS);
			return;
		}
		release(event.code);
		// with both Shifts held, Windows may report only one release
		if (event.key === 'Shift' && !event.shiftKey) ['ShiftLeft', 'ShiftRight'].forEach(release);
	});

	window.addEventListener('mousedown', (event) => {
		event.preventDefault();
		if (BUTTONS[event.button]) press(BUTTONS[event.button]);
	});
	window.addEventListener('mouseup', (event) => {
		event.preventDefault(); // the side buttons would go back or forward a page
		if (BUTTONS[event.button]) release(BUTTONS[event.button]);
	});
	window.addEventListener('contextmenu', (event) => event.preventDefault());
	window.addEventListener('wheel', (event) => {
		event.preventDefault(); // Ctrl + wheel would zoom
		const delta = event.deltaY || event.deltaX; // Shift + wheel is sideways in some browsers
		if (delta) wheel(delta < 0 ? 'up' : 'down');
	}, { passive: false });

	// releases that happen in another window never arrive
	window.addEventListener('blur', clear);
})();
