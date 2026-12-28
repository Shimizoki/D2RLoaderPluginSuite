#include "../src/editor.hpp"
#include "../src/prefs.hpp"
#include "../src/treasure.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>

namespace {

int Failures = 0;

void Check(bool ok, const char* what) {
	if (ok) return;
	std::printf("FAILED: %s\n", what);
	++Failures;
}

void SaveFile() {
	kc::Progress progress;
	progress.Add({ 5, 0, false }, 22);
	progress.Add({ kc::SuperUniqueBit | 40, 2, false });
	progress.Add({ 0, 1, true }, 3);
	progress.claimed = { 1, 0x5EA7'0000'0000'0001ULL };

	const auto bytes = kc::save::Encode(progress);
	const auto back  = kc::save::Decode(bytes);
	Check(back && back->counts == progress.counts && back->claimed == progress.claimed, "save round trip");
	Check(bytes.size() == 28 + 3 * 16 + 12 + 2 * 8, "save size");
	auto broken = bytes;
	broken[30] ^= 1;
	Check(!kc::save::Decode(broken), "damaged records are refused");
	Check(!kc::save::Decode(bytes.substr(0, bytes.size() - 1)), "cut footer is refused");
	Check(progress.Sum(kc::AllDifficulties, false) == 23 && progress.Sum(1, true) == 3, "sums");
}

void Preferences() {
	kc::Prefs prefs;
	prefs.open = kc::OpenStyle::CurrentLocation, prefs.killSort = kc::KillSort::CountDesc, prefs.claimableFirst = true;
	prefs.dynamic = { true, false, true };
	prefs.last.zone = "Cold Plains", prefs.last.search = "act:2 a=b", prefs.last.act = 1, prefs.last.sort = kc::SortBy::Name;
	const auto back = kc::ParsePrefs(kc::Format(prefs));
	Check(kc::Format(back) == kc::Format(prefs) && back.last.search == "act:2 a=b", "prefs round trip");
	Check(kc::ParsePrefs("open=9\njunk\n").open == kc::OpenStyle::Default, "bad prefs keep the defaults");

	auto view = kc::OpeningView(prefs, {}, 1);
	Check(view.act == 0 && view.zone.empty() && view.search.empty() && view.sort == kc::SortBy::Kills && view.descending, "unknown place shows all");
	prefs.open = kc::OpenStyle::KeepState, prefs.killSort = kc::KillSort::KeepState;
	view = kc::OpeningView(prefs, {}, 0);
	Check(view.zone == "Cold Plains" && view.search == "act:2 a=b" && view.sort == kc::SortBy::Name, "kept state");

	struct Row {
		std::string name;
		bool        ready;
	};
	std::vector<Row> rows { { "c", false }, { "a", false }, { "d", true }, { "b", true } };
	kc::SortRewards(rows, kc::RewardSort::NameAsc, true);
	Check(rows[0].name == "b" && rows[1].name == "d" && rows[2].name == "a" && rows[3].name == "c", "claimable first");
}

void Rewards() {
	const auto table = kc::ParseRewards("Id\tkillcount\toutput\tdifficulty\trepeatable\nzombie1\t3\t\"r01,qty=2\"\tnormal\t1\ntotal\t10\tgld,amount=500\tall\t0\nbad\t0\tr01\tnormal\t0\n");
	Check(table.problem.empty() && table.rewards.size() == 2 && table.skippedLines == std::vector<size_t> { 4 }, "reward rows");
	const auto& repeat = table.rewards[0];
	const auto& total  = table.rewards[1];
	Check(repeat.repeatable && kc::IsRepeatableId(repeat.hash) && total.target == kc::Target::TotalKills && !kc::IsRepeatableId(total.hash), "reward kinds");

	kc::Progress progress;
	progress.Add({ 0, 0, false }, 7);
	auto state = kc::StateOf(progress, repeat, 0U);
	Check(state.ready && state.have == 7, "ready");
	kc::Claim(progress, repeat);
	kc::Claim(progress, repeat);
	state = kc::StateOf(progress, repeat, 0U);
	Check(!state.ready && state.have == 1 && kc::Claims(progress, repeat) == 2, "repeatable progress");
	Check(!kc::StateOf(progress, total, std::nullopt).ready, "total not reached");

	const auto output = kc::ParseOutput("\"7cr,mag,eth,sock=3,qty=2\"");
	Check(output && output->code == "7cr" && output->quality == 4 && output->ethereal && output->sockets == 3 && output->copies == 2, "output keywords");
	Check(kc::ParseOutput("tc=Baalq (H)")->treasureClass == "Baalq (H)", "treasure class output");
	Check(!kc::ParseOutput("r01,nonsense"), "unknown keyword");

	const auto settings = kc::ParseSettings("[x]\nrewards_enabled = false # no\nexcluded_monsters = [\n \"Fallen1\", # \"not\"\n \"cow\" ]\n");
	Check(!settings.rewards && settings.excluded == std::vector<std::string> { "fallen1", "cow" }, "settings");
}

void Catalog() {
	kc::GameTables files;
	files.monstats     = "Id\tNameStr\tboss\tminion1\tTreasureClass\nzombie1\tZombie\t\t\tZ\nExpansion\t\t\t\t\nfallen1\tFallen\t\t\tF\nfallen2\tFallen\t\t\tF\nboss1\tBig\t1\tzombie1\tB\n";
	files.superuniques = "Superunique\tName\tClass\thcIdx\nRakanishu\tRakanishu\tfallen1\t3\n";
	files.levels       = "Name\tId\tAct\tLevelName\tmon1\nStony Field\t4\t0\tStony Field\tboss1\nSewers\t47\t1\tSewers\tfallen2\n";

	kc::Catalog catalog;
	const auto  problem = kc::Catalog::Build(files, [](std::string_view key) { return std::string(key); }, { "cow" }, catalog);
	Check(problem.empty() && catalog.monsters.size() == 5, "monsters without the Expansion line");
	Check(catalog.Resolve("fallen1")->key == 1 && catalog.Find(kc::SuperUniqueBit | 3) != nullptr, "keys");
	Check((catalog.Resolve("zombie1")->acts & 2) != 0, "a minion shares the place of its leader");

	kc::Progress progress;
	progress.Add({ 1, 0, false }, 2);
	progress.Add({ 2, 0, false }, 5);
	kc::View view;
	view.sort       = kc::SortBy::Kills;
	view.descending = true;
	auto rows       = kc::BuildRows(catalog, progress, 0, view);
	Check(!rows.empty() && rows[0].name == "Fallen" && rows[0].kills == 7, "same names are one row");
	view.search = "zone:stony field; big";
	rows        = kc::BuildRows(catalog, progress, 0, view);
	Check(rows.size() == 1 && rows[0].name == "Big", "zone search with a name");
	view.search = "act:2";
	rows        = kc::BuildRows(catalog, progress, 0, view);
	Check(rows.size() == 1 && rows[0].kills == 5, "act search");
	const auto names = [&](const char* search) {
		view.search = search;
		std::string found;
		for (const auto& row : kc::BuildRows(catalog, progress, 0, view)) found += row.name + ",";
		return found;
	};
	Check(names("fallen1").empty() && names("id:fallen1") == "Fallen," && names("ID: fallen; fal") == "Fallen,", "ids only with the tag");
	Check(names("zone: stony field; big") == "Big," && names("zone:stony field big").empty(), "a tag ends at the semicolon");
	const auto query = kc::ParseQuery(catalog, "countess act: 2 zone:tower cellar level 4; the; id:a b");
	Check(query.act == 2 && query.byZone && query.levels.empty() && query.text == "countess the" && query.id == "a b", "parsed tags");
	const auto dynamic = kc::DynamicRewards(catalog);
	Check(dynamic.size() == 3 && dynamic[1].required == 100 && dynamic[1].monsters.size() == 2 && dynamic[2].required == 10, "one dynamic reward for a name");
	Check(dynamic[1].outputs[0].item == "tc=F" && kc::IsRepeatableId(dynamic[1].hash) && kc::StateOf(progress, dynamic[1], std::nullopt).have == 7, "dynamic progress");
	kc::Catalog once;
	(void)kc::Catalog::Build(files, [](std::string_view key) { return std::string(key); }, {}, once, { "big" });
	Check(kc::DynamicRewards(once).size() == 2, "no dynamic reward for an excluded monster");
	{
		const auto typed = kc::ParseNames(" Izual,  cow\nThe Countess,,IZUAL, \"x]\" ");
		Check(typed == std::vector<std::string> { "izual", "cow", "the countess", "x" }, "names of the panel");
		kc::Settings written;
		written.rewards  = false;
		written.excluded = typed;
		written.noRepeat = {};
		const auto back = kc::ParseSettings(kc::FormatSettings(written));
		Check(!back.rewards && back.excluded == typed && back.noRepeat.empty(), "settings written and read");
		written.excluded.assign(30, "fallen1");
		Check(kc::ParseSettings(kc::FormatSettings(written)).excluded.size() == 30 && kc::ParseNames(kc::JoinNames(typed)) == typed, "long lists");
	}
	Check(kc::ParseSettings("").noRepeat.size() == 4 && kc::ParseSettings("dynamic_repeatable_exclude = []").noRepeat.empty(), "dynamic exclude setting");

	Check(kc::ZoneNames(catalog, 2) == std::vector<std::string> { "Sewers" }, "zones of an act");
}

void Editing() {
	using namespace kc::key;
	kc::Editor editor(10);
	editor.Set("alpha, beta, gamma");
	Check(editor.Lines() == 3 && editor.Line(0) == "|alpha, " && editor.Line(1) == "beta, " && editor.Line(2) == "gamma", "wrap at spaces");
	editor.Press(End);
	editor.Press(Down);
	Check(editor.CursorLine() == 1 && editor.Line(1) == "beta,| ", "cursor down");
	editor.Press(Home);
	editor.Press(Down);
	editor.Press(Right);
	editor.Press(Up);
	Check(editor.CursorLine() == 1 && editor.Line(1) == "b|eta, ", "cursor up");
	editor.Type(U'x');
	Check(editor.Text() == "alpha, bxeta, gamma" && !editor.Type(1), "typing");
	editor.Press(Backspace);
	editor.Press(Delete);
	Check(editor.Text() == "alpha, bta, gamma", "deleting");
	editor.Set("ab\ncd");
	editor.Press(Down);
	editor.Press(Backspace);
	Check(editor.Text() == "abcd" && editor.Lines() == 1, "line break");
	editor.Press(Enter);
	Check(editor.Text() == "ab\ncd" && editor.Line(1) == "|cd", "enter");
	editor.Set("abcdefghijklmno");
	editor.Click(1, 99);
	Check(editor.Lines() == 2 && editor.Line(1) == "klmno|", "long word and click");
	editor.Set("\xC3\xA9\xE2\x82\xAC");
	editor.Press(End);
	editor.Press(Backspace);
	Check(editor.Text() == "\xC3\xA9", "characters of more than one byte");
	editor.Set("");
	editor.Press(Left);
	editor.Press(Backspace);
	editor.Press(Up);
	Check(editor.Lines() == 1 && editor.Line(0) == "|" && editor.Line(5).empty(), "empty text");
}

void NoDrop() {
	using kc::treasure::Class;
	using kc::treasure::Entry;
	const Entry first[] { { 0, 0, 2, kc::treasure::EntryIsClass, {} }, { 1, 1, 3, 0, {} } };
	const Entry second[] { { 0, 0, 1, kc::treasure::EntryIsClass, {} } }; // back to the first
	Class       rows[4] {};
	rows[1].noDrop = 100, rows[1].total = 2, rows[1].entries = first, rows[1].entryCount = 2;
	rows[2].noDrop = 60, rows[2].total = 1, rows[2].entries = second, rows[2].entryCount = 1;
	rows[3].noDrop = 7; // an item entry has this id, not a class
	{
		const kc::treasure::WithoutNoDrop certain(rows, 1);
		Check(certain.Classes() == 2 && certain.Changed() == 2, "classes of a treasure class");
		Check(rows[1].noDrop == 0 && rows[2].noDrop == 0 && rows[3].noDrop == 7, "no drop removed");
	}
	Check(rows[1].noDrop == 100 && rows[2].noDrop == 60, "no drop restored");
}

// The same character in an English and a Japanese game.
void Languages() {
	kc::GameTables files;
	files.monstats = "Id\tNameStr\tboss\tTreasureClass\nfallen1\tFallen\t\tF\nfallen2\tFallenB\t\tF\nboss1\tBig\t1\tB\n";
	files.levels   = "Name\tId\tAct\tLevelName\tmon1\nStony Field\t4\t0\tStony Field\tfallen1\n";
	// Two keys with one English name, and a translation that tells them apart.
	files.names[0] = "\xEF\xBB\xBF[{\"Key\":\"Fallen\",\"enUS\":\"Fallen\",\"jaJP\":\"\xE5\xA0\x95\xE8\x90\xBD\",\"deDE\":\"[ms]Gefallener\"},"
	                 "{\"Key\":\"FallenB\",\"enUS\":\"Fallen\",\"jaJP\":\"\xE9\xAC\xBC\"},{\"Key\":\"Big\",\"enUS\":\"Big\",\"jaJP\":\"\xE5\xA4\xA7\"}]";
	files.names[1] = "[{\"Key\":\"Stony Field\",\"enUS\":\"Stony Field\",\"jaJP\":\"\xE5\x8E\x9F\"}]";
	const auto english  = [](std::string_view key) { return std::string(key == "FallenB" ? "Fallen" : key); };
	const auto japanese = [](std::string_view key) {
		return std::string(key == "Fallen" ? "\xE5\xA0\x95\xE8\x90\xBD" : key == "FallenB" ? "\xE9\xAC\xBC" : key == "Big" ? "\xE5\xA4\xA7" : "\xE5\x8E\x9F");
	};
	kc::Catalog en, ja;
	(void)kc::Catalog::Build(files, english, { "gefallener" }, en);
	(void)kc::Catalog::Build(files, japanese, { "gefallener" }, ja);
	Check(en.monsters[0].excluded && ja.monsters[0].excluded && !ja.monsters[1].excluded, "a name of a third language excludes");
	(void)kc::Catalog::Build(files, japanese, { "fallen" }, ja);
	Check(ja.monsters[0].excluded && ja.monsters[1].excluded && !ja.monsters[2].excluded, "an English name excludes in every language");
	(void)kc::Catalog::Build(files, japanese, {}, ja);
	(void)kc::Catalog::Build(files, english, {}, en);
	Check(ja.Resolve("Fallen")->key == 0 && ja.Resolve("\xE9\xAC\xBC")->key == 1 && en.Resolve("\xE9\xAC\xBC")->key == 1, "names of any language resolve");

	const auto one = kc::DynamicRewards(en), other = kc::DynamicRewards(ja);
	bool       same = one.size() == other.size();
	for (size_t i = 0; same && i < one.size(); ++i) same = one[i].hash == other[i].hash && one[i].monsters == other[i].monsters;
	Check(same && !one.empty(), "dynamic rewards do not depend on the language");

	kc::Progress progress;
	progress.Add({ 0, 0, false }, 2);
	progress.Add({ 1, 0, false }, 3);
	kc::View view;
	const auto rows = kc::BuildRows(ja, progress, 0, view);
	Check(rows.size() == kc::BuildRows(en, progress, 0, view).size() && rows[0].kills == 5, "the same rows");
	view.search = "fallen";
	Check(kc::BuildRows(ja, progress, 0, view).size() == 1, "the English name is found");
	view.search = "zone:stony";
	Check(kc::BuildRows(ja, progress, 0, view).size() == 1, "the English zone is found");
	view.search.clear();
	view.zone = "Stony Field";
	Check(kc::ZoneKey(ja, "\xE5\x8E\x9F") == "Stony Field" && kc::ZoneName(ja, view.zone) == "\xE5\x8E\x9F" && kc::BuildRows(ja, progress, 0, view).size() == 1, "a kept zone");

	Check(kc::Lower("\xC3\x89" "A \xD0\x94") == "\xC3\xA9" "a \xD0\xB4", "lower case of other letters");
	Check(kc::Before("\xC3\x89mile", "Zed") && kc::Before("abc", "ABD"), "order of accented names");
	// What a claim is saved as must not change with the case of other letters.
	const auto upper = kc::ParseRewards("Id\tkillcount\toutput\tdifficulty\n\xC3\x89\t1\tr01\tnormal\n");
	const auto lower = kc::ParseRewards("Id\tkillcount\toutput\tdifficulty\n\xC3\xA9\t1\tr01\tnormal\n");
	Check(upper.rewards[0].hash != lower.rewards[0].hash, "reward hashes lower only A to Z");
	Check(kc::PlainName("[fs]Axt[ms]Beil") == "Axt", "gender tags");
}

}

// With a save file and a reward table as arguments, it also checks real files.
// With the excel folder of the game as a third argument, it also builds the monster list from it.
int main(int argc, char** argv) {
	SaveFile();
	Rewards();
	Preferences();
	Editing();
	NoDrop();
	Catalog();
	Languages();
	if (argc >= 3) {
		const auto read = [](const char* path) {
			std::ifstream in(path, std::ios::binary);
			return std::string(std::istreambuf_iterator<char>(in), {});
		};
		const auto progress = kc::save::Decode(read(argv[1]));
		const auto table    = kc::ParseRewards(read(argv[2]));
		Check(progress.has_value(), "the real save file loads");
		if (progress) {
			size_t found = 0;
			for (const auto& reward : table.rewards) found += static_cast<size_t>(kc::Claims(*progress, reward));
			std::printf("%zu of %zu claims belong to a row of the table. %llu kills, %llu deaths.\n", found, progress->claimed.size(),
			    static_cast<unsigned long long>(progress->Sum(kc::AllDifficulties, false)), static_cast<unsigned long long>(progress->Sum(kc::AllDifficulties, true)));
		}
	}
	if (argc == 4) {
		const auto read = [&](const char* name) {
			std::ifstream in(std::string(argv[3]) + "/" + name, std::ios::binary);
			return std::string(std::istreambuf_iterator<char>(in), {});
		};
		kc::Catalog catalog;
		const auto  problem = kc::Catalog::Build({ read("monstats.txt"), read("superuniques.txt"), read("levels.txt"), read("monpreset.txt") },
		    [](std::string_view) { return std::string {}; }, {}, catalog);
		size_t placed = 0, uniques = 0;
		for (const auto& monster : catalog.monsters) placed += !monster.levels.empty(), uniques += monster.kind == kc::Kind::SuperUnique;
		Check(problem.empty() && placed > 100, "the game's tables");
		std::printf("%zu dynamic rewards.\n", kc::DynamicRewards(catalog).size());
		std::printf("%zu monsters (%zu super uniques), %zu levels, %zu monsters with a zone. Act I zones: %zu\n", catalog.monsters.size(), uniques, catalog.levels.size(), placed, kc::ZoneNames(catalog, 1).size());
	}
	std::printf(Failures == 0 ? "OK\n" : "%d failed\n", Failures);
	return Failures == 0 ? 0 : 1;
}
