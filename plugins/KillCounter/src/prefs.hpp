// The settings of the panel: what the Settings tab sets, and the view as it was last closed. Pure.
#pragma once

#include "catalog.hpp"

#include <algorithm>
#include <charconv>

namespace kc {

enum class OpenStyle { Default, KeepState, CurrentLocation };
enum class KillSort { Default, KeepState, NameAsc, NameDesc, CountAsc, CountDesc };
enum class RewardSort { Default, NameAsc, NameDesc };

struct Prefs {
	OpenStyle  open           = OpenStyle::Default;
	KillSort   killSort       = KillSort::Default;
	RewardSort rewardSort     = RewardSort::Default;
	bool       otherClaimable = false; // also list what can be claimed on another difficulty
	bool       claimableFirst = false;
	std::array<bool, 3> dynamic {};     // by Kind: also list a reward for every monster of that kind
	View       last;
};

inline auto Format(const Prefs& prefs) -> std::string {
	std::string text;
	const auto  add = [&](const char* key, const std::string& value) { text += std::string(key) + "=" + value + "\n"; };
	const auto  number = [&](const char* key, int value) { add(key, std::to_string(value)); };
	number("open", static_cast<int>(prefs.open));
	number("kill_sort", static_cast<int>(prefs.killSort));
	number("reward_sort", static_cast<int>(prefs.rewardSort));
	number("other_claimable", prefs.otherClaimable);
	number("claimable_first", prefs.claimableFirst);
	number("dynamic_normal", prefs.dynamic[static_cast<size_t>(Kind::Normal)]);
	number("dynamic_super_unique", prefs.dynamic[static_cast<size_t>(Kind::SuperUnique)]);
	number("dynamic_boss", prefs.dynamic[static_cast<size_t>(Kind::Boss)]);
	number("type", static_cast<int>(prefs.last.type));
	number("act", prefs.last.act);
	add("zone", prefs.last.zone);
	add("search", prefs.last.search);
	number("sort", static_cast<int>(prefs.last.sort));
	number("descending", prefs.last.descending);
	return text;
}

// A key that is missing or out of range keeps its default.
inline auto ParsePrefs(std::string_view text) -> Prefs {
	Prefs prefs;
	while (!text.empty()) {
		const auto end  = text.find('\n');
		auto       line = text.substr(0, end);
		text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
		if (line.ends_with('\r')) line.remove_suffix(1);
		const auto split = line.find('=');
		if (split == std::string_view::npos) continue;
		const auto key   = line.substr(0, split);
		const auto value = line.substr(split + 1);
		int        n     = 0;
		(void)std::from_chars(value.data(), value.data() + value.size(), n);
		const auto in = [&](int most) { return n >= 0 && n <= most ? n : 0; };
		if (key == "open") prefs.open = static_cast<OpenStyle>(in(2));
		else if (key == "kill_sort") prefs.killSort = static_cast<KillSort>(in(5));
		else if (key == "reward_sort") prefs.rewardSort = static_cast<RewardSort>(in(2));
		else if (key == "other_claimable") prefs.otherClaimable = n == 1;
		else if (key == "claimable_first") prefs.claimableFirst = n == 1;
		else if (key == "dynamic_normal") prefs.dynamic[static_cast<size_t>(Kind::Normal)] = n == 1;
		else if (key == "dynamic_super_unique") prefs.dynamic[static_cast<size_t>(Kind::SuperUnique)] = n == 1;
		else if (key == "dynamic_boss") prefs.dynamic[static_cast<size_t>(Kind::Boss)] = n == 1;
		else if (key == "type") prefs.last.type = static_cast<TypeFilter>(in(3));
		else if (key == "act") prefs.last.act = in(5);
		else if (key == "zone") prefs.last.zone = value;
		else if (key == "search") prefs.last.search = value;
		else if (key == "sort") prefs.last.sort = static_cast<SortBy>(in(2));
		else if (key == "descending") prefs.last.descending = n == 1;
	}
	return prefs;
}

// The view for a newly opened panel. `levelId` is the level of the player, or 0 if it is not known.
inline auto OpeningView(const Prefs& prefs, const Catalog& catalog, int levelId) -> View {
	View view;
	if (prefs.open == OpenStyle::KeepState) view = prefs.last;
	if (prefs.open == OpenStyle::CurrentLocation) {
		for (const auto& level : catalog.levels) {
			if (level.id != levelId) continue;
			// A town has no monsters, so it is not in the list of zones.
			const auto zones = ZoneNames(catalog, level.act);
			if (std::find(zones.begin(), zones.end(), level.name) != zones.end()) view.act = level.act, view.zone = level.raw;
			break;
		}
	}

	if (!view.zone.empty()) view.zone = ZoneKey(catalog, view.zone);
	view.sort       = SortBy::None;
	view.descending = false;
	switch (prefs.killSort) {
		case KillSort::Default: break;
		case KillSort::KeepState: view.sort = prefs.last.sort, view.descending = prefs.last.descending; break;
		case KillSort::NameAsc: view.sort = SortBy::Name; break;
		case KillSort::NameDesc: view.sort = SortBy::Name, view.descending = true; break;
		case KillSort::CountAsc: view.sort = SortBy::Kills; break;
		case KillSort::CountDesc: view.sort = SortBy::Kills, view.descending = true; break;
	}
	return view;
}

// The order of the rewards list. T has `name` and `ready`. Without a sort it stays in the order of the table.
template <class T>
void SortRewards(std::vector<T>& rows, RewardSort sort, bool claimableFirst) {
	if (sort != RewardSort::Default) {
		std::stable_sort(rows.begin(), rows.end(), [&](const T& a, const T& b) { return sort == RewardSort::NameAsc ? Before(a.name, b.name) : Before(b.name, a.name); });
	}
	if (claimableFirst) std::stable_partition(rows.begin(), rows.end(), [](const T& row) { return row.ready; });
}

}
