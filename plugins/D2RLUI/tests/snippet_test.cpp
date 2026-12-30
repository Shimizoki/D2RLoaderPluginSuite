// The code blocks of the guide: how they are read, and that every name that a page asks for is in its source.
#include "../src/snippet.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>

static int failures = 0;
#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::printf("FAILED line %d: %s\n", __LINE__, #condition); \
			++failures; \
		} \
	} while (false)

static auto ReadFile(const std::filesystem::path& path) -> std::string {
	std::ifstream file(path, std::ios::binary);
	return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
}

int main() {
	using d2rlui::Snippet;
	const auto lines = Snippet("x\r\n\t//! a\r\n\t\tone\r\n\t\t\ttwo\r\n\t//! end\r\n//! ab\nnot\n//! end\n//! a\nthree\n//! end\n", "a");
	CHECK(lines.size() == 4);
	CHECK(lines.size() == 4 && lines[0].text == "one" && lines[0].indent == 0 && lines[1].indent == 1 && lines[2].text.empty() && lines[3].text == "three");
	CHECK(Snippet("//! a\nx\n//! end\n", "b").empty());
	CHECK(Snippet("//! a\n    //! x\n//! end\n", "a").size() == 1);

	// A long line is broken after a comma, not inside a string.
	std::string call = "Call(";
	for (int i = 0; i < 30; ++i) call += "\"a, b\", ";
	const auto wrapped = Snippet("//! a\n" + call + "end);\n//! end\n", "a");
	CHECK(wrapped.size() > 1);
	for (const auto& line : wrapped) CHECK(line.text.size() + static_cast<size_t>(line.indent) * 4 <= d2rlui::CodeWidth);
	for (const auto& line : wrapped) CHECK(!line.text.starts_with("b\""));

	// Every page file with the source that it shows.
	const std::filesystem::path                     source = SOURCE_DIR;
	const std::map<std::string, std::string>        files { { "SOURCE_GUIDE", "guide.cpp" }, { "SOURCE_PANELS", "pages/panels.cpp" }, { "SOURCE_BUTTONS", "pages/buttons.cpp" },
		{ "SOURCE_LISTS", "pages/lists.cpp" }, { "SOURCE_INPUTS", "pages/inputs.cpp" }, { "SOURCE_TEXT", "pages/text.cpp" }, { "SOURCE_APPLY", "pages/apply.cpp" }, { "SOURCE_SHELL", "samples/panel_shell.cpp" },
		{ "SOURCE_HELLO", "samples/hello_panel.cpp" }, { "SOURCE_PLUGIN", "plugin.cpp" } };
	const std::regex page(R"re(L"(SOURCE_[A-Z]+)")re");
	const std::regex used(R"re((?:Code\(|Example\("(?:[^"\\]|\\.)*", )"([a-z0-9-]+)")re");
	for (const auto& entry : std::filesystem::directory_iterator(source / "pages")) {
		if (entry.path().extension() != ".cpp") continue;
		// Each function that makes a page names its source before it asks for code.
		const std::string code = ReadFile(entry.path());
		std::string       shown;
		auto              next = std::sregex_iterator(code.begin(), code.end(), page);
		for (std::sregex_iterator name(code.begin(), code.end(), used); name != std::sregex_iterator(); ++name) {
			while (next != std::sregex_iterator() && next->position() < name->position()) shown = (*next++)[1];
			const auto file = files.find(shown);
			if (file == files.end()) continue;
			if (!Snippet(ReadFile(source / file->second), (*name)[1].str()).empty()) continue;
			std::printf("%s: no code named %s in %s\n", entry.path().filename().string().c_str(), (*name)[1].str().c_str(), file->second.c_str());
			++failures;
		}
	}
	return failures == 0 ? 0 : 1;
}
