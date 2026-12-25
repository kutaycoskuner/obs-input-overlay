// -----------------------------------------------------------------------------------------
//   author          : Kutay Coskuner
//   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
//   last update     : 2026-12-25
//   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
//                     Check outputs before relying on them.
// -----------------------------------------------------------------------------------------
// input-reader.hpp -- reads the keyboard and mouse of the whole system, whichever window has
// the focus, and tells its listeners. Knows nothing about OBS. See input-reader.cpp.
// -----------------------------------------------------------------------------------------

#pragma once

#include <condition_variable>
#include <functional>
#include <map>
#include <mutex>
#include <thread>

struct InputEvent {
	enum class Type { Down, Up, WheelUp, WheelDown };
	Type type;
	const char *code; // "KeyW", "Mouse1" ... (key-codes.hpp); nullptr for the wheel
};

/**
 * One reader for all overlays: Windows allows one Raw Input receiver per device type in a
 * program. Its thread runs only while there is a listener.
 */
class InputReader {
public:
	using Listener = std::function<void(const InputEvent &)>;

	static InputReader &instance();

	/** Calls `listener` for every input, on the reader's thread. Returns an id to remove it. */
	int add_listener(Listener listener);

	/** After this returns, the listener isn't called any more. Not to be called from a listener. */
	void remove_listener(int id);

private:
	InputReader() = default;
	void run();
	void emit(const InputEvent &event);

	std::mutex lifecycle_; // starting and stopping the thread
	std::thread thread_;

	std::mutex mutex_; // guards the members below
	std::condition_variable started_;
	std::map<int, Listener> listeners_;
	int next_id_ = 1;
	unsigned long thread_id_ = 0; // 0: the thread can't take messages yet
};
