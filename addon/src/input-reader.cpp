// -----------------------------------------------------------------------------------------
//   author          : Kutay Coskuner
//   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
//   last update     : 2026-12-25
//   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
//                     Check outputs before relying on them.
// -----------------------------------------------------------------------------------------
// input-reader.cpp -- reads the whole system's keyboard and mouse with Windows Raw Input, on a
// thread with an invisible window that receives it.
//
// Why Raw Input and not a hook (SetWindowsHookEx): Windows waits for a hook on every input, so
// a slow one delays the game; Raw Input only gets a copy. It also reports the physical key.
//
// Gotchas:
//   - Windows hides the input of programs running as administrator from ones that don't: if the
//     game does, OBS has to as well.
//   - A release can go missing (e.g. Win+L locks the screen while keys are down), so held keys
//     are compared with Windows' own state twice a second.
//   - Only which keys are down is kept, never what was typed; nothing is logged.
// -----------------------------------------------------------------------------------------

#include "input-reader.hpp"

#include <windows.h>

#include "key-codes.hpp"

namespace {

constexpr UINT_PTR CHECK_TIMER = 1;
constexpr UINT CHECK_MS = 500;
constexpr USHORT GENERIC_DESKTOP = 0x01; // HID usage page
constexpr USHORT MOUSE = 0x02;           // HID usages
constexpr USHORT KEYBOARD = 0x06;
constexpr USHORT NOT_A_KEY = 0xFF; // Raw Input's virtual key for the filler of longer sequences

struct MouseButton {
	USHORT down, up; // RAWMOUSE flags
	const char *code;
	int virtual_key;
};
constexpr MouseButton MOUSE_BUTTONS[] = {
	{RI_MOUSE_LEFT_BUTTON_DOWN, RI_MOUSE_LEFT_BUTTON_UP, "Mouse1", VK_LBUTTON},
	{RI_MOUSE_RIGHT_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_UP, "Mouse2", VK_RBUTTON},
	{RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_UP, "Mouse3", VK_MBUTTON},
	{RI_MOUSE_BUTTON_4_DOWN, RI_MOUSE_BUTTON_4_UP, "Mouse4", VK_XBUTTON1},
	{RI_MOUSE_BUTTON_5_DOWN, RI_MOUSE_BUTTON_5_UP, "Mouse5", VK_XBUTTON2},
};

/** The input thread's state: which keys are down, by code, with their virtual key. */
class Tracker {
public:
	explicit Tracker(InputReader::Listener emit) : emit_(std::move(emit)) {}

	void read(HRAWINPUT handle)
	{
		RAWINPUT input;
		UINT size = sizeof(input);
		if (GetRawInputData(handle, RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER)) == static_cast<UINT>(-1))
			return;
		if (input.header.dwType == RIM_TYPEKEYBOARD)
			read_key(input.data.keyboard);
		else if (input.header.dwType == RIM_TYPEMOUSE)
			read_mouse(input.data.mouse);
	}

	/** Releases what Windows says is up, for releases that never arrived. */
	void release_lost()
	{
		for (auto it = held_.begin(); it != held_.end();) {
			if (GetAsyncKeyState(it->second) & 0x8000) {
				++it;
				continue;
			}
			const char *code = it->first;
			it = held_.erase(it);
			emit_({InputEvent::Type::Up, code});
		}
	}

private:
	void read_key(const RAWKEYBOARD &key)
	{
		if (key.VKey == NOT_A_KEY)
			return;
		UINT scan = key.MakeCode;
		if (scan == 0) // simulated by a program (macros) without a physical key
			scan = MapVirtualKeyW(key.VKey, MAPVK_VK_TO_VSC_EX);
		if (key.Flags & RI_KEY_E0)
			scan |= 0xE000;
		if (key.Flags & RI_KEY_E1)
			scan |= 0xE100;
		const char *code = key_code(scan);
		if (!code)
			return;
		// Shift, Ctrl and Alt come without left or right; the scan code tells
		const bool sided = key.VKey == VK_SHIFT || key.VKey == VK_CONTROL || key.VKey == VK_MENU;
		const UINT side = sided ? MapVirtualKeyW(scan, MAPVK_VSC_TO_VK_EX) : 0;
		set(code, side ? static_cast<int>(side) : key.VKey, !(key.Flags & RI_KEY_BREAK));
	}

	void read_mouse(const RAWMOUSE &mouse)
	{
		const USHORT flags = mouse.usButtonFlags;
		if (!flags)
			return; // only moved
		for (const MouseButton &button : MOUSE_BUTTONS) {
			if (flags & button.down)
				set(button.code, button.virtual_key, true);
			if (flags & button.up)
				set(button.code, button.virtual_key, false);
		}
		if (flags & RI_MOUSE_WHEEL) {
			const bool up = static_cast<SHORT>(mouse.usButtonData) > 0; // away from the user
			emit_({up ? InputEvent::Type::WheelUp : InputEvent::Type::WheelDown, nullptr});
		}
	}

	void set(const char *code, int virtual_key, bool down)
	{
		if (down) {
			if (held_.emplace(code, virtual_key).second) // not for the repeats of a held key
				emit_({InputEvent::Type::Down, code});
		} else if (held_.erase(code)) {
			emit_({InputEvent::Type::Up, code});
		}
	}

	InputReader::Listener emit_;
	std::map<const char *, int, CodeLess> held_;
};

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	auto *tracker = reinterpret_cast<Tracker *>(GetWindowLongPtrW(window, GWLP_USERDATA));
	if (tracker && message == WM_INPUT)
		tracker->read(reinterpret_cast<HRAWINPUT>(lparam));
	else if (tracker && message == WM_TIMER && wparam == CHECK_TIMER)
		tracker->release_lost();
	return DefWindowProcW(window, message, wparam, lparam); // WM_INPUT needs it for cleanup
}

/** Starts or stops (window == nullptr) receiving the system's keyboard and mouse input. */
bool receive_input(HWND window)
{
	const DWORD flags = window ? RIDEV_INPUTSINK : RIDEV_REMOVE; // INPUTSINK: without focus too
	const RAWINPUTDEVICE devices[] = {
		{GENERIC_DESKTOP, KEYBOARD, flags, window},
		{GENERIC_DESKTOP, MOUSE, flags, window},
	};
	return RegisterRawInputDevices(devices, 2, sizeof(RAWINPUTDEVICE)) == TRUE;
}

/** This DLL, not the program it is loaded into. */
HINSTANCE this_module()
{
	HMODULE module = nullptr;
	GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			   reinterpret_cast<LPCWSTR>(&window_proc), &module);
	return module;
}

} // namespace

InputReader &InputReader::instance()
{
	static InputReader reader;
	return reader;
}

int InputReader::add_listener(Listener listener)
{
	std::lock_guard<std::mutex> lifecycle(lifecycle_);
	std::unique_lock<std::mutex> lock(mutex_);
	const int id = next_id_++;
	listeners_.emplace(id, std::move(listener));
	if (!thread_.joinable()) {
		thread_ = std::thread([this] { run(); });
		started_.wait(lock, [this] { return thread_id_ != 0; });
	}
	return id;
}

void InputReader::remove_listener(int id)
{
	std::lock_guard<std::mutex> lifecycle(lifecycle_);
	{
		std::lock_guard<std::mutex> lock(mutex_); // waits for a call in progress
		listeners_.erase(id);
		if (!listeners_.empty() || !thread_.joinable())
			return;
		PostThreadMessageW(thread_id_, WM_QUIT, 0, 0);
	}
	thread_.join();
	thread_id_ = 0;
}

void InputReader::emit(const InputEvent &event)
{
	std::lock_guard<std::mutex> lock(mutex_);
	for (const auto &[id, listener] : listeners_)
		listener(event);
}

void InputReader::run()
{
	MSG message;
	PeekMessageW(&message, nullptr, WM_USER, WM_USER, PM_NOREMOVE); // creates the message queue
	{
		std::lock_guard<std::mutex> lock(mutex_);
		thread_id_ = GetCurrentThreadId();
	}
	started_.notify_all();

	Tracker tracker([this](const InputEvent &event) { emit(event); });

	WNDCLASSW window_class = {};
	window_class.lpfnWndProc = window_proc;
	window_class.hInstance = this_module();
	window_class.lpszClassName = L"obs-input-overlay-reader";
	RegisterClassW(&window_class);
	HWND window = CreateWindowW(window_class.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
				    window_class.hInstance, nullptr);
	if (window) {
		SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&tracker));
		receive_input(window);
		SetTimer(window, CHECK_TIMER, CHECK_MS, nullptr);
	}

	while (GetMessageW(&message, nullptr, 0, 0) > 0)
		DispatchMessageW(&message);

	if (window) {
		receive_input(nullptr);
		DestroyWindow(window);
	}
	UnregisterClassW(window_class.lpszClassName, window_class.hInstance);
}
