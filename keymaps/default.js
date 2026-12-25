// -----------------------------------------------------------------------------------------
//   author          : Kutay Coskuner
//   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
//   last update     : 2026-12-25
//   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
//                     Check outputs before relying on them.
// -----------------------------------------------------------------------------------------
// default.js -- what the keys do: an imge-keymap (version 1), the format imge's keyboard
// layout page downloads. To use a layout made there: copy this file to keymaps/<name>.js,
// replace everything after the "=" with the downloaded .json, and set `keymap` in the config.
//
// binding:  { "key": "KeyQ", "mods": ["shift"], "action": "Heal", "category": "magic" }
//           mods: any of ctrl, shift, alt; category: an id below, or null
// category: { "id": "magic", "name": "Magic", "color": "#8e4ec6" }
// -----------------------------------------------------------------------------------------

window.OVERLAY_KEYMAP = {
	"metadata": { "format": "imge-keymap", "version": 1, "name": "Default", "physical": "ansi" },
	"data": {
		"categories": [],
		"bindings": []
	}
};
