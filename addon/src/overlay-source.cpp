// -----------------------------------------------------------------------------------------
//   author          : Kutay Coskuner
//   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
//   last update     : 2026-12-25
//   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
//                     Check outputs before relying on them.
// -----------------------------------------------------------------------------------------
// overlay-source.cpp -- the two sources, "Keyboard & Mouse Overlay" and "Action History Overlay".
// Each holds a Browser source of its own (private: not in any list) that shows our page, draws it,
// and passes input on to it. They differ only in what the page shows (View), in a few settings and
// in their start values.
//
// The page gets a window event "overlay-input" per input, with event.detail one of:
//   { "type": "down" | "up", "code": "KeyW" }      { "type": "wheel", "direction": "up" | "down" }
//   { "type": "clear" }   nothing is held any more, e.g. another program came to the front
// (received by src/obs-input.js). Only this page gets them, no other Browser source.
//
// Settings: the page (empty: the one installed with the addon; or this project's index.html
// while working on themes), whether the source takes the size of the drawing (or a fixed width and
// height), the blur behind the keys, and a button that reloads the page. The groups that can be switched on ("Set the look here" ...) take
// the place of the same settings in config.yaml, for this source only. The page gets them in
// the CSS that the Browser source adds to every page it has loaded, as a comment that index.html
// reads:   /*obs-input-overlay {"layout":"compact","style":{"radius":0.15}}*/
//
// "Only in these programs": input is dropped here, before the page, unless the window in front
// belongs to a listed program. When that can't be found out, nothing is shown. The history starts
// with this on, because a list of keys can be read like a text, passwords included.
//
// The blur is done here because the page can't see what is behind it in the scene: OBS draws the
// sources from the bottom up, so when it is this one's turn, the canvas holds all that is behind.
// Requires OBS's own browser addon (obs-browser), which the Windows version of OBS includes.
// -----------------------------------------------------------------------------------------

#include "overlay-source.hpp"

#include <obs-module.h>

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>

#include "input-reader.hpp"

namespace {

constexpr char PAGE[] = "page";
constexpr char FIT[] = "fit_size"; // the source is as large as the drawing
constexpr char WIDTH[] = "width";     // with FIT: the last size, to start with
constexpr char HEIGHT[] = "height";
constexpr char BLUR[] = "blur";
constexpr int MAX_BLUR = 100;               // px on the canvas
constexpr float BLUR_SAMPLES = 24;          // to each side, as in blur.effect
constexpr uint32_t BLUR_DOWNSCALE = 2;      // blurred at half size: nobody sees it, a quarter of the work
constexpr char BLUR_EFFECT[] = "blur.effect"; // in the addon's data folder
constexpr char ONLY_PROGRAMS[] = "only_programs"; // the switch
constexpr char PROGRAMS[] = "programs";           // the list; an entry's text is its "value"
constexpr char OPEN_PROGRAM[] = "open_program";   // the one chosen to be added
constexpr float FRONT_CHECK_SECONDS = 0.1f;       // how soon lit keys go out in another window
constexpr char OWN_LOOK[] = "own_look"; // the switches of the three groups
constexpr char OWN_SHAPE[] = "own_shape";
constexpr char OWN_COLORS[] = "own_colors";
constexpr char COLOR_TEXTURE[] = "color_the_texture"; // the switch
constexpr char TEXTURE_COLOR[] = "texture_color";
constexpr float SIZE_CHECK_SECONDS = 0.5f; // how often the page's size is looked at,
constexpr float SIZE_WATCH_SECONDS = 10;   // and how long at every frame after a change
constexpr float SETTLE_SECONDS = 0.3f; // a change restarts the page, so wait until a slider rests
constexpr char LINES[] = "history_lines";
constexpr char SECONDS[] = "history_seconds";
constexpr char INSTALLED_PAGE[] = "page/index.html"; // in the addon's data folder

// until the page has told its size, or without FIT: about the full keyboard with mouse at 64 px a key
constexpr int DEFAULT_WIDTH = 1754;
constexpr int DEFAULT_HEIGHT = 448;
// the same for the history: 8 lines
constexpr int DEFAULT_HISTORY_WIDTH = 286;
constexpr int DEFAULT_HISTORY_HEIGHT = 374;
constexpr int MAX_SIZE = 8192; // the Browser source's own limit

/** What a source shows. */
enum class View { Keyboard, History };

std::string utf8(const std::wstring &text)
{
	const int length = static_cast<int>(text.size());
	const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr);
	std::string result(size, '\0');
	WideCharToMultiByte(CP_UTF8, 0, text.data(), length, result.data(), size, nullptr, nullptr);
	return result;
}

std::wstring wide(const std::string &text)
{
	const int length = static_cast<int>(text.size());
	const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), length, nullptr, 0);
	std::wstring result(size, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, text.data(), length, result.data(), size);
	return result;
}

/** The file name of the program a window belongs to, e.g. "ClassicUO.exe"; empty if unknown. */
std::wstring program_of(HWND window)
{
	DWORD id = 0;
	if (!window || !GetWindowThreadProcessId(window, &id))
		return {};
	HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
	if (!process)
		return {};
	wchar_t path[32768]; // the longest path Windows has
	DWORD size = static_cast<DWORD>(std::size(path));
	const bool found = QueryFullProcessImageNameW(process, 0, path, &size);
	CloseHandle(process);
	if (!found)
		return {};
	const std::wstring full(path, size);
	return full.substr(full.find_last_of(L'\\') + 1);
}

/** A program's name for comparing: no path or spaces around it, small letters, with ".exe". */
std::wstring plain_name(std::wstring name)
{
	name.erase(0, name.find_last_of(L"\\/") + 1); // npos + 1 is 0
	name.erase(0, name.find_first_not_of(L" \t\""));
	name.erase(name.find_last_not_of(L" \t\"") + 1);
	if (name.empty())
		return name;
	CharLowerBuffW(name.data(), static_cast<DWORD>(name.size()));
	if (name.size() < 4 || name.compare(name.size() - 4, 4, L".exe") != 0)
		name += L".exe";
	return name;
}

/** Whether input may be shown: always, or only while a listed program is in front. */
class ProgramFilter {
public:
	void update(obs_data_t *settings)
	{
		std::set<std::wstring> names;
		if (obs_data_array_t *list = obs_data_get_array(settings, PROGRAMS)) {
			for (size_t i = 0; i < obs_data_array_count(list); i++) {
				obs_data_t *entry = obs_data_array_item(list, i);
				const std::wstring name = plain_name(wide(obs_data_get_string(entry, "value")));
				if (!name.empty())
					names.insert(name);
				obs_data_release(entry);
			}
			obs_data_array_release(list);
		}
		std::lock_guard<std::mutex> lock(mutex_);
		on_ = obs_data_get_bool(settings, ONLY_PROGRAMS);
		names_ = std::move(names);
	}

	bool allows_now() const
	{
		std::lock_guard<std::mutex> lock(mutex_);
		return !on_ || names_.count(plain_name(program_of(GetForegroundWindow()))) > 0;
	}

private:
	mutable std::mutex mutex_; // changed by OBS, asked by the input thread
	bool on_ = false;
	std::set<std::wstring> names_;
};

/** The colours: setting in OBS, name in config.yaml (style.colors), text, start value as ABGR. */
struct ColorSetting {
	const char *id;
	const char *name;
	const char *text;
	uint32_t start;
};

constexpr ColorSetting COLORS[] = { // the start values are those of themes/minimal.css
	{"color_background", "background", "Background (when set to Color or Texture)", 0xd9161210},
	{"color_key", "key", "Keys", 0x73000000},
	{"color_line", "line", "Key lines", 0x99ffffff},
	{"color_text", "text", "Characters", 0xffffffff},
	{"color_pressed_key", "pressedKey", "Pressed key", 0xffffffff},
	{"color_pressed_text", "pressedText", "Characters on a pressed key", 0xff000000},
};

/** OBS keeps a colour as 0xAABBGGRR; CSS writes #rrggbbaa. */
std::string css_color(long long abgr)
{
	char text[10];
	const auto part = [abgr](int shift) { return static_cast<unsigned>((abgr >> shift) & 0xff); };
	snprintf(text, sizeof text, "#%02x%02x%02x%02x", part(0), part(8), part(16), part(24));
	return text;
}

/** The switched-on settings with the names and values of config.yaml, as JSON. */
std::string page_settings(obs_data_t *settings, View view)
{
	obs_data_t *page = obs_data_create();
	obs_data_t *style = obs_data_create();
	if (view == View::History)
		obs_data_set_string(page, "view", "history");
	if (obs_data_get_bool(settings, FIT))
		obs_data_set_bool(page, "fitSource", true);
	if (obs_data_get_bool(settings, OWN_LOOK)) {
		for (const char *name : {"numpad", "mouse"})
			obs_data_set_bool(page, name, obs_data_get_bool(settings, name));
		for (const char *name : {"theme", "layout"})
			obs_data_set_string(page, name, obs_data_get_string(settings, name));
		for (const char *name : {"font", "background", "texture", "outline"})
			obs_data_set_string(style, name, obs_data_get_string(settings, name));
		const bool colored = obs_data_get_bool(settings, COLOR_TEXTURE); // else "": the texture's own colours
		obs_data_set_string(style, "textureColor",
				    colored ? css_color(obs_data_get_int(settings, TEXTURE_COLOR) | 0xff000000).c_str() : "");
		for (const char *name : {"textureSize", "outlineWidth", "outlineOpacity"})
			obs_data_set_double(style, name, obs_data_get_double(settings, name));
		if (view == View::History) {
			obs_data_t *history = obs_data_create();
			obs_data_set_int(history, "unit", obs_data_get_int(settings, "unit"));
			obs_data_set_int(history, "lines", obs_data_get_int(settings, LINES));
			obs_data_set_double(history, "seconds", obs_data_get_double(settings, SECONDS));
			obs_data_set_obj(page, "history", history);
			obs_data_release(history);
		} else {
			obs_data_set_int(page, "unit", obs_data_get_int(settings, "unit"));
		}
	}
	if (obs_data_get_bool(settings, OWN_SHAPE)) {
		for (const char *name : {"radius", "gap", "fontSize"})
			obs_data_set_double(style, name, obs_data_get_double(settings, name));
		obs_data_set_int(style, "slant", obs_data_get_int(settings, "slant"));
		obs_data_set_bool(style, "italic", obs_data_get_bool(settings, "italic"));
	}
	if (obs_data_get_bool(settings, OWN_COLORS)) {
		obs_data_t *colors = obs_data_create();
		for (const ColorSetting &color : COLORS)
			obs_data_set_string(colors, color.name, css_color(obs_data_get_int(settings, color.id)).c_str());
		obs_data_set_obj(style, "colors", colors);
		obs_data_release(colors);
	}
	obs_data_set_obj(page, "style", style);
	const char *json = obs_data_get_json(page);
	std::string text = json ? json : "{}";
	obs_data_release(style);
	obs_data_release(page);
	return text;
}

/**
 * Draws a blurred copy of what is already on the canvas, in the shape of a source.
 * Everything but the constructor needs OBS's graphics context.
 */
class BackgroundBlur {
public:
	BackgroundBlur() = default;
	BackgroundBlur(const BackgroundBlur &) = delete;
	BackgroundBlur &operator=(const BackgroundBlur &) = delete;

	~BackgroundBlur()
	{
		gs_texture_destroy(canvas_);
		gs_texrender_destroy(sideways_);
		gs_texrender_destroy(blurred_);
		gs_texrender_destroy(shape_);
		gs_effect_destroy(effect_);
	}

	/** `radius` in canvas px; `shape` is drawn width x height, blurred where it isn't transparent. */
	void render(obs_source_t *shape, uint32_t width, uint32_t height, int radius)
	{
		// none when drawn straight into a window, e.g. the preview in the source's properties
		gs_texture_t *target = gs_get_render_target();
		if (!target || !width || !height || !load())
			return;

		// the colours are copied as they are stored, without converting them to linear and back
		const bool srgb = gs_framebuffer_srgb_enabled();
		gs_enable_framebuffer_srgb(false);
		gs_blend_state_push();
		gs_enable_blending(false);
		const uint32_t cx = gs_texture_get_width(target);
		const uint32_t cy = gs_texture_get_height(target);
		const bool blurred = copy(target, cx, cy) &&
				     blur(sideways_, canvas_, cx, cy, radius / BLUR_SAMPLES / cx, 0) &&
				     blur(blurred_, gs_texrender_get_texture(sideways_), cx, cy, 0, radius / BLUR_SAMPLES / cy);
		gs_enable_framebuffer_srgb(srgb);
		gs_blend_state_pop();
		if (!blurred || !draw_shape(shape, width, height))
			return;

		gs_enable_framebuffer_srgb(false);
		gs_blend_state_push();
		gs_enable_blending(true);
		gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
		gs_effect_set_texture(image_, gs_texrender_get_texture(shape_));
		gs_effect_set_texture(background_, gs_texrender_get_texture(blurred_));
		while (gs_effect_loop(effect_, "Behind"))
			gs_draw_sprite(nullptr, 0, width, height);
		gs_blend_state_pop();
		gs_enable_framebuffer_srgb(srgb);
	}

private:
	/** Loads the effect the first time; a missing or broken one is logged once. */
	bool load()
	{
		if (tried_)
			return effect_ != nullptr;
		tried_ = true;
		char *path = obs_module_file(BLUR_EFFECT);
		char *error = nullptr;
		if (path)
			effect_ = gs_effect_create_from_file(path, &error);
		if (effect_) {
			image_ = gs_effect_get_param_by_name(effect_, "image");
			background_ = gs_effect_get_param_by_name(effect_, "background");
			tap_ = gs_effect_get_param_by_name(effect_, "tap");
			shape_ = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
		} else {
			blog(LOG_ERROR, "[obs-input-overlay] no blur, cannot load %s: %s", BLUR_EFFECT,
			     error ? error : "the file is missing");
		}
		bfree(error);
		bfree(path);
		return effect_ != nullptr;
	}

	/** Copies the canvas: a texture can't be read while it is drawn on. */
	bool copy(gs_texture_t *target, uint32_t cx, uint32_t cy)
	{
		const gs_color_format format = gs_texture_get_color_format(target);
		if (!canvas_ || cx != cx_ || cy != cy_ || format != format_) {
			gs_texture_destroy(canvas_);
			gs_texrender_destroy(sideways_);
			gs_texrender_destroy(blurred_);
			canvas_ = gs_texture_create(cx, cy, format, 1, nullptr, 0);
			sideways_ = gs_texrender_create(format, GS_ZS_NONE);
			blurred_ = gs_texrender_create(format, GS_ZS_NONE);
			cx_ = cx;
			cy_ = cy;
			format_ = format;
		}
		if (canvas_)
			gs_copy_texture(canvas_, target);
		return canvas_ != nullptr;
	}

	/** One direction of the blur; x, y: from one sample to the next, as a part of the picture. */
	bool blur(gs_texrender_t *into, gs_texture_t *from, uint32_t cx, uint32_t cy, float x, float y)
	{
		cx = cx / BLUR_DOWNSCALE + 1; // never 0
		cy = cy / BLUR_DOWNSCALE + 1;
		gs_texrender_reset(into);
		if (!gs_texrender_begin(into, cx, cy))
			return false;
		gs_ortho(0, static_cast<float>(cx), 0, static_cast<float>(cy), -100, 100);
		vec2 tap;
		vec2_set(&tap, x, y);
		gs_effect_set_vec2(tap_, &tap);
		gs_effect_set_texture(image_, from);
		while (gs_effect_loop(effect_, "Blur"))
			gs_draw_sprite(nullptr, 0, cx, cy);
		gs_texrender_end(into);
		return true;
	}

	bool draw_shape(obs_source_t *shape, uint32_t width, uint32_t height)
	{
		gs_texrender_reset(shape_);
		if (!gs_texrender_begin(shape_, width, height))
			return false;
		vec4 transparent;
		vec4_zero(&transparent);
		gs_clear(GS_CLEAR_COLOR, &transparent, 0, 0);
		gs_ortho(0, static_cast<float>(width), 0, static_cast<float>(height), -100, 100);
		obs_source_video_render(shape);
		gs_texrender_end(shape_);
		return true;
	}

	bool tried_ = false;
	gs_effect_t *effect_ = nullptr;
	gs_eparam_t *image_ = nullptr;
	gs_eparam_t *background_ = nullptr;
	gs_eparam_t *tap_ = nullptr;
	gs_texture_t *canvas_ = nullptr;
	gs_texrender_t *sideways_ = nullptr;
	gs_texrender_t *blurred_ = nullptr;
	gs_texrender_t *shape_ = nullptr;
	uint32_t cx_ = 0;
	uint32_t cy_ = 0;
	gs_color_format format_ = GS_UNKNOWN;
};

/** A size in px. */
struct Size {
	uint32_t width;
	uint32_t height;
};

/**
 * Reads the size the page asks for. A page in the Browser source can't call an addon, so while
 * the source has another size, it shows the wanted one as 8 x 8 black and white cells in its top
 * left corner (showSize in src/overlay.js): mark, width, height, check, 16 bits each.
 * Everything but the constructor needs OBS's graphics context.
 */
class SizeReader {
public:
	SizeReader() = default;
	SizeReader(const SizeReader &) = delete;
	SizeReader &operator=(const SizeReader &) = delete;

	~SizeReader()
	{
		gs_texrender_destroy(corner_);
		gs_stagesurface_destroy(pixels_);
	}

	/** The size shown now; none if the page shows its drawing, or nothing yet. */
	std::optional<Size> read(obs_source_t *page)
	{
		if (!corner_) {
			corner_ = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
			pixels_ = gs_stagesurface_create(SIDE, SIDE, GS_RGBA);
		}
		gs_texrender_reset(corner_);
		if (!pixels_ || !gs_texrender_begin(corner_, SIDE, SIDE))
			return {};
		vec4 transparent;
		vec4_zero(&transparent);
		gs_clear(GS_CLEAR_COLOR, &transparent, 0, 0);
		gs_ortho(0, SIDE, 0, SIDE, -100, 100);
		obs_source_video_render(page);
		gs_texrender_end(corner_);

		gs_stage_texture(pixels_, gs_texrender_get_texture(corner_));
		uint8_t *data = nullptr;
		uint32_t line = 0; // bytes in a row
		if (!gs_stagesurface_map(pixels_, &data, &line))
			return {};
		const std::optional<Size> size = decode(data, line);
		gs_stagesurface_unmap(pixels_);
		return size;
	}

private:
	static constexpr uint32_t CELL = 2; // px; these four as in src/overlay.js
	static constexpr uint32_t SIDE = 8 * CELL;
	static constexpr uint32_t MARK = 0xb5c3;
	static constexpr uint32_t CHECK = 0x5aa5;

	static std::optional<Size> decode(const uint8_t *data, uint32_t line)
	{
		uint32_t numbers[4] = {};
		for (uint32_t i = 0; i < 64; i++) {
			const uint8_t *pixel = data + (i / 8) * CELL * line + (i % 8) * CELL * 4;
			if (pixel[3] != 255) // see-through: not a cell
				return {};
			numbers[i / 16] = numbers[i / 16] * 2 + (pixel[0] > 127 ? 1 : 0);
		}
		const auto [mark, width, height, check] = numbers;
		if (mark != MARK || check != (width ^ height ^ CHECK) || !width || !height || width > MAX_SIZE ||
		    height > MAX_SIZE)
			return {};
		return Size{width, height};
	}

	gs_texrender_t *corner_ = nullptr;
	gs_stagesurf_t *pixels_ = nullptr;
};

class OverlaySource {
public:
	OverlaySource(obs_data_t *settings, obs_source_t *source, View view) : source_(source), view_(view)
	{
		update(settings);
		listener_ = InputReader::instance().add_listener([this](const InputEvent &event) { send(event); });
	}

	~OverlaySource()
	{
		InputReader::instance().remove_listener(listener_); // no send() after this
		if (browser_) {
			obs_source_remove_active_child(source_, browser_);
			obs_source_release(browser_);
		}
		obs_enter_graphics();
		blur_.reset();
		size_reader_.reset();
		obs_leave_graphics();
	}

	OverlaySource(const OverlaySource &) = delete;
	OverlaySource &operator=(const OverlaySource &) = delete;

	void update(obs_data_t *settings)
	{
		blur_radius_ = static_cast<int>(obs_data_get_int(settings, BLUR)); // these two at once
		filter_.update(settings);
		wanted_.fit = obs_data_get_bool(settings, FIT);
		wanted_.width = static_cast<uint32_t>(obs_data_get_int(settings, WIDTH));
		wanted_.height = static_cast<uint32_t>(obs_data_get_int(settings, HEIGHT));
		wanted_.page = page_path(settings);
		wanted_.css = "/*obs-input-overlay " + page_settings(settings, view_) + "*/";
		wait_ = SETTLE_SECONDS;
		if (!browser_)
			apply();
	}

	/** Every frame: passes changed settings on once they have rested. OBS calls update() in between. */
	void tick(float seconds)
	{
		put_out_elsewhere(seconds);
		follow_page_size(seconds);
		if (wait_ <= 0)
			return;
		wait_ -= seconds;
		if (wait_ <= 0 && !(wanted_ == shown_))
			apply();
	}

	void reload()
	{
		if (!browser_)
			return;
		size_watch_ = SIZE_WATCH_SECONDS;
		obs_properties_t *properties = obs_source_properties(browser_);
		if (obs_property_t *button = obs_properties_get(properties, "refreshnocache"))
			obs_property_button_clicked(button, browser_);
		obs_properties_destroy(properties);
	}

	void render() const
	{
		if (!browser_ || resizing_)
			return;
		if (const int radius = blur_radius_)
			blur_->render(browser_, shown_.width, shown_.height, radius);
		obs_source_video_render(browser_);
	}

	obs_source_t *browser() const { return browser_; }
	obs_source_t *source() const { return source_; }
	const std::string &page() const { return shown_.page; }
	uint32_t width() const { return shown_.width; }
	uint32_t height() const { return shown_.height; }

	/** The page chosen in the settings, or the installed one. */
	static std::string page_path(obs_data_t *settings)
	{
		const char *chosen = obs_data_get_string(settings, PAGE);
		if (chosen && *chosen)
			return chosen;
		char *installed = obs_module_file(INSTALLED_PAGE);
		std::string path = installed ? installed : "";
		bfree(installed);
		if (path.empty())
			blog(LOG_ERROR, "[obs-input-overlay] %s is missing from the addon's data folder", INSTALLED_PAGE);
		return path;
	}

private:
	/** What the Browser source is told. */
	struct PageState {
		std::string page;
		std::string css;
		bool fit = false; // then the page decides the size
		uint32_t width = 0;
		uint32_t height = 0;

		bool operator==(const PageState &other) const
		{
			return page == other.page && css == other.css && fit == other.fit &&
			       (fit || (width == other.width && height == other.height));
		}
	};

	/** Gives the Browser source the wanted state; creates it the first time. */
	void apply()
	{
		const Size before{shown_.width, shown_.height};
		shown_ = wanted_;
		if (shown_.fit && browser_) { // stays until the page asks for another
			shown_.width = before.width;
			shown_.height = before.height;
		}
		resizing_ = false;
		size_watch_ = SIZE_WATCH_SECONDS;
		update_browser();
	}

	/** Passes shown_ on. A new size alone doesn't reload the page. */
	void update_browser()
	{
		obs_data_t *browser = obs_data_create();
		obs_data_set_bool(browser, "is_local_file", true);
		obs_data_set_string(browser, "local_file", shown_.page.c_str());
		obs_data_set_int(browser, "width", shown_.width);
		obs_data_set_int(browser, "height", shown_.height);
		obs_data_set_string(browser, "css", shown_.css.c_str());
		obs_data_set_int(browser, "webpage_control_level", 0); // the page needs no control of OBS
		if (browser_) {
			obs_source_update(browser_, browser);
		} else {
			browser_ = obs_source_create_private("browser_source", "Keyboard & Mouse Overlay page", browser);
			if (browser_)
				obs_source_add_active_child(source_, browser_); // shown and hidden with this source
			else
				blog(LOG_ERROR, "[obs-input-overlay] cannot create the browser source");
		}
		obs_data_release(browser);
	}

	/** Gives the source the size the page asks for. Until it has it, the page shows no drawing. */
	void follow_page_size(float seconds)
	{
		if (!shown_.fit || !browser_ || !obs_source_showing(source_)) // unseen pages aren't drawn
			return;
		size_watch_ -= seconds;
		size_check_ -= seconds;
		if (size_watch_ <= 0 && size_check_ > 0 && !resizing_)
			return;
		size_check_ = SIZE_CHECK_SECONDS;
		obs_enter_graphics();
		const std::optional<Size> size = size_reader_->read(browser_);
		obs_leave_graphics();
		resizing_ = size.has_value();
		if (!size || (size->width == shown_.width && size->height == shown_.height))
			return;
		shown_.width = size->width;
		shown_.height = size->height;
		update_browser();
		keep_size(*size);
	}

	/** Stores the size with the scene, so that the source has it at the next start of OBS. */
	void keep_size(Size size) const
	{
		struct Task {
			obs_weak_source_t *source;
			Size size;
		};
		const auto store = [](void *data) { // in the window's thread, like all other changes
			const std::unique_ptr<Task> task(static_cast<Task *>(data));
			if (obs_source_t *source = obs_weak_source_get_source(task->source)) {
				obs_data_t *settings = obs_source_get_settings(source);
				obs_data_set_int(settings, WIDTH, task->size.width);
				obs_data_set_int(settings, HEIGHT, task->size.height);
				obs_data_release(settings);
				obs_source_release(source);
			}
			obs_weak_source_release(task->source);
		};
		obs_queue_task(OBS_TASK_UI, store, new Task{obs_source_get_weak_source(source_), size}, false);
	}

	/** Keys still lit when another program comes to the front go out: their release isn't sent. */
	void put_out_elsewhere(float seconds)
	{
		front_check_ -= seconds;
		if (front_check_ > 0)
			return;
		front_check_ = FRONT_CHECK_SECONDS;
		if (lit_ && !filter_.allows_now()) {
			lit_ = false;
			send_json(R"({"type":"clear"})");
		}
	}

	/** Passes one input on to the page, if it may be shown. Runs on the input thread. */
	void send(const InputEvent &event)
	{
		if (!filter_.allows_now())
			return;
		if (event.type == InputEvent::Type::Down)
			lit_ = true;
		// codes are fixed names from key-codes.hpp, so nothing needs escaping
		std::string json;
		switch (event.type) {
		case InputEvent::Type::Down:
			json = std::string(R"({"type":"down","code":")") + event.code + R"("})";
			break;
		case InputEvent::Type::Up:
			json = std::string(R"({"type":"up","code":")") + event.code + R"("})";
			break;
		case InputEvent::Type::WheelUp:
			json = R"({"type":"wheel","direction":"up"})";
			break;
		case InputEvent::Type::WheelDown:
			json = R"({"type":"wheel","direction":"down"})";
			break;
		}
		send_json(json);
	}

	/** Sends an event's detail to the page; OBS queues it, so any thread may. */
	void send_json(const std::string &json) const
	{
		if (!browser_)
			return;
		calldata_t parameters;
		calldata_init(&parameters);
		calldata_set_string(&parameters, "eventName", "overlay-input");
		calldata_set_string(&parameters, "jsonString", json.c_str());
		proc_handler_call(obs_source_get_proc_handler(browser_), "javascript_event", &parameters);
		calldata_free(&parameters);
	}

	obs_source_t *source_;
	const View view_;
	obs_source_t *browser_ = nullptr; // set once, in the constructor
	PageState wanted_; // as in the settings
	PageState shown_;  // as the Browser source has it
	float wait_ = 0;   // seconds until wanted_ is applied
	int listener_ = 0;
	ProgramFilter filter_;
	std::atomic<bool> lit_{false}; // a key was sent as pressed since the last "clear"
	float front_check_ = 0;        // seconds until the window in front is looked at again
	bool resizing_ = false; // the page shows the size it wants instead of the drawing
	float size_watch_ = 0;  // seconds left of looking at every frame
	float size_check_ = 0;  // seconds until the next look otherwise
	std::unique_ptr<SizeReader> size_reader_ = std::make_unique<SizeReader>();
	std::atomic<int> blur_radius_{0}; // set by the window, read while drawing
	std::unique_ptr<BackgroundBlur> blur_ = std::make_unique<BackgroundBlur>();
};

OverlaySource *overlay(void *data)
{
	return static_cast<OverlaySource *>(data);
}

void get_defaults(obs_data_t *settings)
{
	obs_data_set_default_bool(settings, FIT, true);
	obs_data_set_default_int(settings, WIDTH, DEFAULT_WIDTH);
	obs_data_set_default_int(settings, HEIGHT, DEFAULT_HEIGHT);

	// the minimal theme as it comes, so switching a group on changes nothing yet
	obs_data_set_default_string(settings, "theme", "minimal");
	obs_data_set_default_string(settings, "layout", "full");
	obs_data_set_default_bool(settings, "numpad", true);
	obs_data_set_default_bool(settings, "mouse", true);
	obs_data_set_default_int(settings, "unit", 64);
	obs_data_set_default_int(settings, "slant", 4);
	obs_data_set_default_double(settings, "gap", 0.08);
	obs_data_set_default_double(settings, "fontSize", 1);
	obs_data_set_default_string(settings, "texture", "card.webp");
	obs_data_set_default_double(settings, "textureSize", 4);
	obs_data_set_default_int(settings, TEXTURE_COLOR, 0xff1f1f7a); // dark red
	obs_data_set_default_double(settings, "outlineWidth", 2);
	obs_data_set_default_double(settings, "outlineOpacity", 0.8);
	for (const ColorSetting &color : COLORS)
		obs_data_set_default_int(settings, color.id, color.start);
}

void get_history_defaults(obs_data_t *settings)
{
	get_defaults(settings);
	obs_data_set_default_int(settings, WIDTH, DEFAULT_HISTORY_WIDTH);
	obs_data_set_default_int(settings, HEIGHT, DEFAULT_HISTORY_HEIGHT);
	obs_data_set_default_bool(settings, ONLY_PROGRAMS, true);
	obs_data_set_default_int(settings, "unit", 44);
	obs_data_set_default_string(settings, "outline", "black");
	obs_data_set_default_int(settings, LINES, 8);
	obs_data_set_default_double(settings, SECONDS, 4);
}

/** The names of the installed fonts, sorted. */
std::set<std::string> installed_fonts()
{
	std::set<std::string> names;
	LOGFONTW every = {};
	every.lfCharSet = DEFAULT_CHARSET;
	const auto add = [](const LOGFONTW *font, const TEXTMETRICW *, DWORD, LPARAM into) -> int {
		if (font->lfFaceName[0] != L'@') // the same font turned, for vertical text
			reinterpret_cast<std::set<std::string> *>(into)->insert(utf8(font->lfFaceName));
		return 1;
	};
	HDC screen = GetDC(nullptr);
	EnumFontFamiliesExW(screen, &every, add, reinterpret_cast<LPARAM>(&names), 0);
	ReleaseDC(nullptr, screen);
	return names;
}

/** The files of these types in a folder beside the page, sorted; with or without their ending. */
std::set<std::string> page_files(const std::string &page, const char *subfolder, const std::set<std::wstring> &types,
				 bool with_ending)
{
	std::set<std::string> names;
	std::error_code error; // a missing folder: an empty list
	const auto folder = std::filesystem::u8path(page).parent_path() / subfolder;
	for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
		const std::filesystem::path file = it->path();
		if (types.count(file.extension().wstring()))
			names.insert(utf8((with_ending ? file.filename() : file.stem()).wstring()));
	}
	return names;
}

obs_property_t *add_list(obs_properties_t *group, const char *name, const char *text)
{
	return obs_properties_add_list(group, name, text, OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
}

/** The programs that have a window open now, sorted. */
std::set<std::string> open_programs()
{
	std::set<std::string> names;
	const auto add = [](HWND window, LPARAM into) -> BOOL {
		if (IsWindowVisible(window) && GetWindowTextLengthW(window) > 0) {
			const std::wstring name = program_of(window);
			if (!name.empty())
				reinterpret_cast<std::set<std::string> *>(into)->insert(utf8(name));
		}
		return TRUE;
	};
	EnumWindows(add, reinterpret_cast<LPARAM>(&names));
	return names;
}

/** Button: moves the chosen open program into the list. True: the window shows the settings anew. */
bool add_open_program(obs_properties_t *, obs_property_t *, void *data)
{
	if (!data)
		return false;
	obs_source_t *source = overlay(data)->source();
	obs_data_t *settings = obs_source_get_settings(source);
	const std::string name = obs_data_get_string(settings, OPEN_PROGRAM);
	if (!name.empty()) {
		obs_data_array_t *list = obs_data_get_array(settings, PROGRAMS);
		if (!list)
			list = obs_data_array_create();
		obs_data_t *entry = obs_data_create();
		obs_data_set_string(entry, "value", name.c_str());
		obs_data_array_push_back(list, entry);
		obs_data_set_array(settings, PROGRAMS, list);
		obs_data_set_string(settings, OPEN_PROGRAM, "");
		obs_data_release(entry);
		obs_data_array_release(list);
		obs_source_update(source, settings);
	}
	obs_data_release(settings);
	return !name.empty();
}

void add_program_filter(obs_properties_t *properties)
{
	obs_properties_t *group = obs_properties_create();
	obs_property_t *open = add_list(group, OPEN_PROGRAM, "Open now");
	obs_property_list_add_string(open, "Choose a program", "");
	for (const std::string &name : open_programs())
		obs_property_list_add_string(open, name.c_str(), name.c_str());
	obs_properties_add_button(group, "add_program", "Add it to the list", add_open_program);
	obs_property_t *list = obs_properties_add_editable_list(group, PROGRAMS, "Programs", OBS_EDITABLE_LIST_TYPE_STRINGS,
								nullptr, nullptr);
	obs_property_set_long_description(list, "File names such as ClassicUO.exe. With an empty list, no input is shown at all.");
	obs_properties_add_group(properties, ONLY_PROGRAMS, "Only show input in these programs", OBS_GROUP_CHECKABLE, group);
}

/** The groups that replace settings of config.yaml; limits as in scripts/build_config.py. */
void add_look(obs_properties_t *properties, const std::string &page, View view)
{
	obs_properties_t *look = obs_properties_create();
	obs_property_t *unit = obs_properties_add_int_slider(look, "unit", "Scale (px per key)", 16, 256, 1);
	obs_property_set_long_description(unit, "Makes all of it larger or smaller. With a fixed width and height, it never grows past the source.");
	obs_property_t *theme = add_list(look, "theme", "Theme");
	for (const std::string &name : page_files(page, "themes", {L".css"}, false))
		obs_property_list_add_string(theme, name.c_str(), name.c_str());
	if (view == View::History) {
		obs_properties_add_int_slider(look, LINES, "Lines", 1, 30, 1);
		obs_property_t *seconds = obs_properties_add_float_slider(look, SECONDS, "Seconds until a line fades", 0, 60, 0.5);
		obs_property_set_long_description(seconds, "Counted from when its key goes up. 0: lines stay until newer ones push them out.");
	}
	obs_property_t *layout = add_list(look, "layout", view == View::History ? "Keys to list" : "Layout");
	obs_property_list_add_string(layout, "Full keyboard", "full");
	obs_property_list_add_string(layout, "Compact, five short rows", "compact");
	obs_property_list_add_string(layout, "Left hand only", "left");
	obs_properties_add_bool(look, "numpad", "Numpad (full keyboard only)");
	obs_properties_add_bool(look, "mouse", "Mouse");
	obs_property_t *font = add_list(look, "font", "Font");
	obs_property_list_add_string(font, "As the theme has it", "");
	for (const std::string &name : installed_fonts())
		obs_property_list_add_string(font, name.c_str(), name.c_str());
	obs_property_t *background = add_list(look, "background", "Background");
	obs_property_list_add_string(background, "As the theme has it", "");
	obs_property_list_add_string(background, "None", "none");
	obs_property_list_add_string(background, "Color", "color");
	obs_property_list_add_string(background, "Texture", "texture");
	obs_property_list_add_string(background, "Blur what is behind (set its strength above)", "blur");
	obs_property_t *texture = add_list(look, "texture", "Texture");
	for (const std::string &name : page_files(page, "textures", {L".svg", L".png", L".jpg", L".webp"}, true))
		obs_property_list_add_string(texture, name.c_str(), name.c_str());
	obs_properties_add_float_slider(look, "textureSize", "Texture size (keys)", 0.5, 20, 0.5);
	obs_property_t *colored = obs_properties_add_bool(look, COLOR_TEXTURE, "Color the texture");
	obs_property_set_long_description(colored, "Works on a texture chosen here and on the board of a theme that has one.");
	obs_properties_add_color(look, TEXTURE_COLOR, "Texture color");
	obs_property_t *outline = add_list(look, "outline", "Outline");
	obs_property_list_add_string(outline, "None", "");
	obs_property_list_add_string(outline, "White", "white");
	obs_property_list_add_string(outline, "Black", "black");
	obs_properties_add_float_slider(look, "outlineWidth", "Outline thickness (px)", 0.5, 8, 0.5);
	obs_properties_add_float_slider(look, "outlineOpacity", "Outline opacity", 0, 1, 0.05);
	obs_properties_add_group(properties, OWN_LOOK, "Set the look here (off: as in config.yaml)", OBS_GROUP_CHECKABLE, look);

	obs_properties_t *shape = obs_properties_create();
	obs_properties_add_float_slider(shape, "fontSize", "Character size", 0.2, 4, 0.05);
	obs_properties_add_bool(shape, "italic", "Italic characters");
	obs_properties_add_float_slider(shape, "radius", "Round corners", 0, 0.5, 0.01);
	obs_properties_add_int_slider(shape, "slant", "Slant (degrees)", -25, 25, 1);
	obs_properties_add_float_slider(shape, "gap", "Space between keys", 0, 0.5, 0.01);
	obs_properties_add_group(properties, OWN_SHAPE, "Set character size and key shape here (off: as in the theme)",
				 OBS_GROUP_CHECKABLE, shape);

	obs_properties_t *colors = obs_properties_create();
	for (const ColorSetting &color : COLORS)
		obs_properties_add_color_alpha(colors, color.id, color.text);
	obs_properties_add_group(properties, OWN_COLORS, "Set the colors here (off: as in the theme)", OBS_GROUP_CHECKABLE,
				 colors);
}

obs_properties_t *get_properties(void *data, View view)
{
	obs_properties_t *properties = obs_properties_create();
	obs_property_t *page = obs_properties_add_path(properties, PAGE, "Page (empty: the installed one)", OBS_PATH_FILE,
						       "Web page (*.html)", nullptr);
	obs_property_set_long_description(
		page, "While working on a theme, choose index.html in the project folder: changes there show after a reload.");
	obs_property_t *fit = obs_properties_add_bool(properties, FIT, "Fit the size to the overlay");
	obs_property_set_long_description(
		fit, "The source is as large as the drawing; Scale makes it bigger. Off: a fixed width and height.");
	obs_property_set_modified_callback(fit, [](obs_properties_t *all, obs_property_t *, obs_data_t *settings) {
		for (const char *name : {WIDTH, HEIGHT})
			obs_property_set_visible(obs_properties_get(all, name), !obs_data_get_bool(settings, FIT));
		return true; // show the change
	});
	obs_properties_add_int(properties, WIDTH, "Width", 1, MAX_SIZE, 1);
	obs_properties_add_int(properties, HEIGHT, "Height", 1, MAX_SIZE, 1);
	obs_property_t *blur =
		obs_properties_add_int_slider(properties, BLUR, "Blur strength (0: off)", 0, MAX_BLUR, 1);
	obs_property_set_long_description(
		blur, "Blurs what is behind the overlay: all of the board with the background Blur, else where keys or board are see-through.");
	add_program_filter(properties);
	add_look(properties, data ? overlay(data)->page() : "", view);
	obs_properties_add_button(properties, "reload", "Reload the page",
				  [](obs_properties_t *, obs_property_t *, void *data) {
					  if (data)
						  overlay(data)->reload();
					  return false; // the settings shown don't change
				  });
	return properties;
}

/** What both sources have in common; the rest is in register_overlay_source. */
obs_source_info common_info()
{
	obs_source_info info = {};
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW | OBS_SOURCE_SRGB | OBS_SOURCE_DO_NOT_DUPLICATE;
	info.icon_type = OBS_ICON_TYPE_GAME_CAPTURE;
	info.destroy = [](void *data) { delete overlay(data); };
	info.update = [](void *data, obs_data_t *settings) { overlay(data)->update(settings); };
	info.get_width = [](void *data) { return overlay(data)->width(); };
	info.get_height = [](void *data) { return overlay(data)->height(); };
	info.video_tick = [](void *data, float seconds) { overlay(data)->tick(seconds); };
	info.video_render = [](void *data, gs_effect_t *) { overlay(data)->render(); };
	info.enum_active_sources = [](void *data, obs_source_enum_proc_t callback, void *param) {
		if (overlay(data)->browser())
			callback(overlay(data)->source(), overlay(data)->browser(), param);
	};
	return info;
}

} // namespace

void register_overlay_source()
{
	obs_source_info keyboard = common_info();
	keyboard.id = "obs_input_overlay"; // saved in every scene that has one: never change it
	keyboard.get_name = [](void *) { return "Keyboard & Mouse Overlay"; };
	keyboard.create = [](obs_data_t *settings, obs_source_t *source) -> void * {
		return new OverlaySource(settings, source, View::Keyboard);
	};
	keyboard.get_defaults = get_defaults;
	keyboard.get_properties = [](void *data) { return get_properties(data, View::Keyboard); };
	obs_register_source(&keyboard);

	obs_source_info history = common_info();
	history.id = "obs_input_history"; // the same
	history.get_name = [](void *) { return "Action History Overlay"; };
	history.create = [](obs_data_t *settings, obs_source_t *source) -> void * {
		return new OverlaySource(settings, source, View::History);
	};
	history.get_defaults = get_history_defaults;
	history.get_properties = [](void *data) { return get_properties(data, View::History); };
	obs_register_source(&history);
}
