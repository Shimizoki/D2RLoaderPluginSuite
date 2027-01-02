// Writes the settings file a plugin creates on its first start, so that a release zip can carry it. Each plugin with
// settings has a tools/default_config.cpp that passes the same text as its EnsureConfig call.
#pragma once

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>

namespace config_writer {

inline auto Write(int argc, char** argv, std::string_view text) -> int {
	if (argc != 2) {
		std::cerr << "usage: config_writer <file>\n";
		return 2;
	}
	const std::filesystem::path path = argv[1];
	std::filesystem::create_directories(path.parent_path());
	std::ofstream file(path, std::ios::binary | std::ios::trunc);
	file << text;
	file.close();
	if (file) return 0;
	std::cerr << "could not write " << argv[1] << "\n";
	return 1;
}

}
