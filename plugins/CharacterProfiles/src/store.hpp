// The files of the profiles. Pure C++, no SDK calls, so tests can use it.
//
// data folder: profiles/<character>/<file>  the differences of a character. A character without a folder is left alone.
//              profiles/<character>.off/    a profile that is switched off
//              bases/<file>                 the normal settings, while a profile is in the settings file
//              applied/<file>               the profile is all in the settings file, so changes in it are the character's
//              active.txt                   the character of that profile
//
// A file is a settings file of a plugin, by its name in the config folder. While bases/ has it, the config folder
// may hold the settings of the character.
#pragma once

#include "overlay.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace store {

namespace fs = std::filesystem;

inline auto Path(std::string_view utf8) -> fs::path { return fs::path(std::u8string(utf8.begin(), utf8.end())); }

inline auto Read(const fs::path& path) -> std::optional<std::string> {
	std::ifstream in(path, std::ios::binary);
	if (!in) return std::nullopt;
	std::string text { std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
	if (in.bad()) return std::nullopt;
	return text;
}

// Replaces "to" in one step, and returns when that is on the disk.
inline auto Move(const fs::path& from, const fs::path& to) -> bool {
	return MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
}

// Through a second file that is flushed first, so a crash or a power cut does not leave half a file.
inline auto Write(const fs::path& path, std::string_view text) -> bool {
	std::error_code error;
	fs::create_directories(path.parent_path(), error);
	fs::path next = path;
	next += ".new";
	const HANDLE file = CreateFileW(next.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE) return false;
	DWORD      written = 0;
	const bool ok      = WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) != FALSE && written == text.size()
	    && FlushFileBuffers(file) != FALSE;
	CloseHandle(file);
	return ok && Move(next, path);
}

inline auto Exists(const fs::path& path) -> bool {
	std::error_code error;
	return fs::exists(path, error);
}

inline void Remove(const fs::path& path) {
	std::error_code error;
	fs::remove(path, error);
}

struct Store {
	fs::path config; // the config folder of the plugins
	fs::path data;

	auto Folder(std::string_view character, bool off = false) const -> fs::path {
		std::string safe(character);
		for (char& c : safe) {
			if (static_cast<unsigned char>(c) < 32 || std::string_view("<>:\"/\\|?*.").find(c) != std::string_view::npos) c = '_';
		}
		return data / "profiles" / Path(off ? safe + ".off" : safe);
	}

	auto Own(std::string_view character) const -> bool { return !character.empty() && Exists(Folder(character)); }
	auto Applied(std::string_view file) const -> bool { return Exists(data / "bases" / Path(file)); }
	auto Active() const -> std::string { return Read(data / "active.txt").value_or(""); }

	// Gives the character its own settings, with those it had before it was switched off.
	auto Enable(std::string_view character) const -> bool {
		std::error_code error;
		if (Own(character)) return true;
		if (Exists(Folder(character, true))) fs::rename(Folder(character, true), Folder(character), error);
		else fs::create_directories(Folder(character), error);
		return !error;
	}

	auto Disable(std::string_view character) const -> bool {
		if (!Own(character)) return true;
		if (Active() == character && !RestoreAll()) return false;
		std::error_code error;
		fs::remove_all(Folder(character, true), error);
		fs::rename(Folder(character), Folder(character, true), error);
		return !error;
	}

	// Puts the profile into the settings file. The normal settings are saved first.
	auto Apply(std::string_view character, std::string_view file) const -> bool {
		if (!Own(character) || Applied(file)) return true;
		const auto target = config / Path(file);
		const auto base   = Read(target);
		if (!base) return !Exists(target);
		if (!overlay::Supported(*base)) return false;
		const auto mark = data / "applied" / Path(file);
		Remove(mark);
		if (Exists(mark) || !Write(data / "active.txt", character) || !Write(data / "bases" / Path(file), *base)) return false;
		const auto mine = Read(Folder(character) / Path(file));
		if ((mine && !Write(target, overlay::Apply(*base, overlay::Parse(*mine)))) || !Write(mark, "")) {
			(void)Restore(file); // without the mark, this keeps what the character has
			return false;
		}
		return true;
	}

	// Saves what the character changed, then puts the normal settings back.
	auto Restore(std::string_view file) const -> bool {
		if (!Applied(file)) return true;
		const auto saved  = data / "bases" / Path(file);
		const auto target = config / Path(file);
		const auto base   = Read(saved);
		if (!base) return false;
		const auto current = Read(target);
		const auto name    = Active();
		const auto mark    = data / "applied" / Path(file);
		if (Exists(mark) && current && Own(name)) {
			const auto changes = overlay::Diff(*base, *current);
			const auto mine    = Folder(name) / Path(file);
			if (changes.empty()) Remove(mine);
			else if (!Write(mine, overlay::Format(changes))) return false;
		}
		// The changes are saved. From here a second restore must only put the normal settings back.
		Remove(mark);
		if (Exists(mark)) return false;
		if (current == base) {
			Remove(saved);
			return true;
		}
		std::error_code error;
		fs::last_write_time(saved, fs::file_time_type::clock::now(), error); // so that it counts as a change
		return Move(saved, target);
	}

	auto AppliedFiles() const -> std::vector<std::string> {
		std::vector<std::string> files;
		std::error_code          error;
		for (fs::directory_iterator it(data / "bases", error), end; !error && it != end; it.increment(error)) {
			if (it->path().extension() != ".toml") continue;
			const auto name = it->path().filename().u8string();
			files.emplace_back(name.begin(), name.end());
		}
		return files;
	}

	auto RestoreAll() const -> bool {
		bool all = true;
		for (const auto& file : AppliedFiles()) all = Restore(file) && all;
		if (AppliedFiles().empty()) Remove(data / "active.txt");
		return all;
	}

	// Forgets what the character changed.
	auto Reset(std::string_view character) const -> bool {
		if (!Own(character)) return true;
		bool all = true;
		if (Active() == character) {
			for (const auto& file : AppliedFiles()) {
				const auto base = Read(data / "bases" / Path(file));
				all             = base && Write(config / Path(file), *base) && all;
			}
		}
		std::error_code error;
		fs::remove_all(Folder(character), error);
		fs::create_directories(Folder(character), error);
		return all && !error;
	}

	// The number of settings of the file that the character has changed.
	auto Changes(std::string_view character, std::string_view file) const -> size_t {
		if (!Own(character)) return 0;
		if (Active() == character && Applied(file)) {
			const auto base    = Read(data / "bases" / Path(file));
			const auto current = Read(config / Path(file));
			return base && current ? overlay::Diff(*base, *current).size() : 0;
		}
		const auto mine = Read(Folder(character) / Path(file));
		return mine ? overlay::Parse(*mine).size() : 0;
	}
};

}
