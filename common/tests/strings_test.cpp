// Tests d2rl_ui/strings.hpp, and the strings.json of each plugin against its source.
#include <d2rl_ui/strings.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>
#include <string>

namespace strings = d2rl_ui::strings;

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

// Every key is in the source, and every key that the source asks for by name is in the file.
static void CheckPlugin(const std::filesystem::path& source) {
	const auto table = strings::Merge({ ReadFile(source / "strings.json") });
	if (!table.problem.empty()) std::printf("%s: %s\n", source.string().c_str(), table.problem.c_str());
	CHECK(table.problem.empty());

	std::string code;
	for (const auto& entry : std::filesystem::recursive_directory_iterator(source)) {
		const auto extension = entry.path().extension();
		if (extension == ".cpp" || extension == ".hpp") code += ReadFile(entry.path());
	}
	for (const auto& [key, english] : table.english) {
		if (code.find('"' + key + '"') != std::string::npos) continue;
		std::printf("%s: %s is not used\n", source.string().c_str(), key.c_str());
		CHECK(false);
	}
	const std::regex asked(R"rx(Text\.(?:Get|Ref)\("([^"]+)")rx");
	for (std::sregex_iterator match(code.begin(), code.end(), asked), end; match != end; ++match) {
		if (table.english.contains((*match)[1].str())) continue;
		std::printf("%s: %s is not in strings.json\n", source.string().c_str(), (*match)[1].str().c_str());
		CHECK(false);
	}
}

int main() {
	CHECK(strings::Fill("{0} is at {1}, {2}", { "Akara", "3", "-4" }) == "Akara is at 3, -4");
	CHECK(strings::Fill("{1} {0}", { "a", "b" }) == "b a");
	CHECK(strings::Fill("{2} {x} {", { "a" }) == "{2} {x} {");

	const auto table = strings::Merge({ R"([{ "Key": "A", "enUS": "one {0}", "deDE": "eins {0}" }])", R"([{ "Key": "B", "enUS": "say \"two\"\n" }])" });
	CHECK(table.problem.empty() && table.english.at("B") == "say \"two\"\n");
	const auto json = d2rl_data::json::Parse(table.json);
	CHECK(json && json->items.size() == 2);
	for (const char* language : strings::Languages) CHECK(json->items[0].Get(language) != nullptr && json->items[1].Get(language)->text == "say \"two\"\n");
	CHECK(json->items[0].Get("deDE")->text == "eins {0}" && json->items[0].Get("jaJP")->text == "one {0}");

	CHECK(!strings::Merge({ "{}" }).problem.empty());
	CHECK(!strings::Merge({ R"([{ "enUS": "a" }])" }).problem.empty());
	CHECK(!strings::Merge({ R"([{ "Key": "A", "deDE": "a" }])" }).problem.empty());
	CHECK(!strings::Merge({ R"([{ "Key": "A", "enUS": "a" }])", R"([{ "Key": "A", "enUS": "b" }])" }).problem.empty());
	CHECK(!strings::Merge({ R"([{ "Key": "A", "enUS": "a", "dede": "a" }])" }).problem.empty());
	CHECK(!strings::Merge({ R"([{ "Key": "A", "enUS": "{0}", "deDE": "{1}" }])" }).problem.empty());
	CHECK(!strings::Merge({ R"([{ "Key": "A", "enUS": "\u00e9" }])" }).problem.empty());

	for (const auto& plugin : std::filesystem::directory_iterator(PLUGINS_DIR)) {
		if (std::filesystem::exists(plugin.path() / "src" / "strings.json")) CheckPlugin(plugin.path() / "src");
	}

	if (failures == 0) std::printf("All tests passed.\n");
	return failures == 0 ? 0 : 1;
}
