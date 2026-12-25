// -----------------------------------------------------------------------------------------
//   author          : Kutay Coskuner
//   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
//   last update     : 2026-12-25
//   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
//                     Check outputs before relying on them.
// -----------------------------------------------------------------------------------------
// test_key_codes.cpp -- the addon (key-codes.hpp) and the page (src/keyboards.js) must use the
// same key names: a name only one of them has is a key that never lights up.
//
// The page's names are found in the text of keyboards.js, as it writes them:
//   'Escape|Esc' or "Quote|'"   code: 'NumpadAdd'   letters('QWERTYUIOP')
//   '1234567890' (the digits)
// Run by ctest with the path of keyboards.js; exit code 1 and a list if the names differ.
// -----------------------------------------------------------------------------------------

#include <fstream>
#include <iostream>
#include <iterator>
#include <regex>
#include <set>
#include <string>

#include "key-codes.hpp"

namespace {

/** The first group of every match of `pattern` in `text`. */
std::set<std::string> find_all(const std::string &text, const std::string &pattern)
{
	const std::regex regex(pattern);
	std::set<std::string> found;
	for (std::sregex_iterator it(text.begin(), text.end(), regex), end; it != end; ++it)
		found.insert((*it)[1].str());
	return found;
}

std::set<std::string> page_codes(const std::string &script)
{
	std::set<std::string> codes = find_all(script, R"(['"]([A-Z]\w+)\|)");
	for (const std::string &code : find_all(script, R"(code: '(\w+)')")) {
		if (code.rfind("Mouse", 0) != 0 && code.rfind("Wheel", 0) != 0) // not in key-codes.hpp
			codes.insert(code);
	}
	for (const std::string &row : find_all(script, R"(letters\('([A-Z]+)'\))")) {
		for (const char letter : row)
			codes.insert(std::string("Key") + letter);
	}
	for (const std::string &digits : find_all(script, R"('(\d{10})'\.split)")) {
		for (const char digit : digits)
			codes.insert(std::string("Digit") + digit);
	}
	return codes;
}

/** Prints the names in `codes` that `others` lacks; returns whether there are none. */
bool all_in(const std::set<std::string> &codes, const std::set<std::string> &others, const char *where)
{
	bool complete = true;
	for (const std::string &code : codes) {
		if (!others.count(code)) {
			std::cout << code << " is missing in " << where << "\n";
			complete = false;
		}
	}
	return complete;
}

} // namespace

int main(int argc, char **argv)
{
	std::ifstream file(argc > 1 ? argv[1] : "");
	const std::string script((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	if (script.empty()) {
		std::cout << "usage: test_key_codes <path of keyboards.js>\n";
		return 1;
	}

	std::set<std::string> addon;
	std::set<unsigned> scans;
	bool passed = true;
	for (const KeyCode &key : KEY_CODES) {
		addon.insert(key.code);
		if (!scans.insert(key.scan).second) {
			std::cout << "scan code " << key.scan << " is listed twice in key-codes.hpp\n";
			passed = false;
		}
	}
	const std::set<std::string> page = page_codes(script);
	passed &= all_in(page, addon, "addon/src/key-codes.hpp");
	passed &= all_in(addon, page, "src/keyboards.js");
	std::cout << addon.size() << " key names in the addon, " << page.size() << " in the page\n";
	return passed ? 0 : 1;
}
