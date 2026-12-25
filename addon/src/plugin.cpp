// -----------------------------------------------------------------------------------------
//   author          : Kutay Coskuner
//   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
//   last update     : 2026-12-25
//   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
//                     Check outputs before relying on them.
// -----------------------------------------------------------------------------------------
// plugin.cpp -- the addon's entry points: what OBS asks an addon for when it loads it.
// Everything it does is in the source it registers (overlay-source.cpp).
// -----------------------------------------------------------------------------------------

#include <obs-module.h>

#include "overlay-source.hpp"

OBS_DECLARE_MODULE()

MODULE_EXPORT const char *obs_module_name(void)
{
	return "Keyboard & Mouse Overlay";
}

MODULE_EXPORT const char *obs_module_description(void)
{
	return "Shows key presses and mouse buttons live, drawn by a web page that can be restyled.";
}

bool obs_module_load(void)
{
	register_overlay_source();
	blog(LOG_INFO, "[obs-input-overlay] loaded");
	return true;
}
