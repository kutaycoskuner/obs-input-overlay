// -----------------------------------------------------------------------------------------
//   author          : Kutay Coskuner
//   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
//   last update     : 2026-12-25
//   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
//                     Check outputs before relying on them.
// -----------------------------------------------------------------------------------------
// obs-input.js -- drives the overlay inside OBS from our addon, which sends every input to this
// page as a window event "overlay-input" (addon/src/overlay-source.cpp), event.detail one of:
//   { type: 'down' | 'up', code: 'KeyW' }      { type: 'wheel', direction: 'up' | 'down' }
//   { type: 'clear' }   everything up: another program came to the front, whose input isn't sent
// Does nothing in a normal browser, where demo-input.js takes over.
// Needs src/overlay.js loaded before it.
// -----------------------------------------------------------------------------------------

(function () {
	'use strict';
	if (!window.obsstudio) return;

	const MIN_LIT_MS = 50; // a macro's tap can be shorter than a video frame: keep it visible
	const { press, release, wheel, clear } = window.Overlay;
	const pressedAt = new Map(); // code -> when it went down
	const timers = new Map(); // code -> its delayed release

	function down(code) {
		clearTimeout(timers.get(code));
		release(code); // still lit from a tap just before: show the new press as one of its own
		pressedAt.set(code, performance.now());
		press(code);
	}

	function up(code) {
		const wait = (pressedAt.get(code) || 0) + MIN_LIT_MS - performance.now();
		if (wait > 0) timers.set(code, setTimeout(() => release(code), wait));
		else release(code);
	}

	function allUp() {
		timers.forEach(clearTimeout);
		timers.clear();
		pressedAt.clear();
		clear();
	}

	window.addEventListener('overlay-input', ({ detail }) => {
		if (detail.type === 'down') down(detail.code);
		else if (detail.type === 'up') up(detail.code);
		else if (detail.type === 'wheel') wheel(detail.direction);
		else if (detail.type === 'clear') allUp();
	});
})();
