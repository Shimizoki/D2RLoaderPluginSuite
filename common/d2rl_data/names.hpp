#pragma once

#include <string>
#include <string_view>

namespace d2rl_data {

// The game's name without its grammar tags: "[fs]Axt[ms]Beil" gives "Axt".
inline auto PlainName(std::string_view text) -> std::string {
	if (text.starts_with('[')) {
		if (const auto end = text.find(']'); end != std::string_view::npos) text.remove_prefix(end + 1);
	}
	return std::string(text.substr(0, text.find('[')));
}

}
