#include "../src/store.hpp"

#include <cstdio>
#include <string>

namespace {

int Failed = 0;

void Check(bool ok, const char* what) {
	if (ok) return;
	std::printf("FAILED: %s\n", what);
	++Failed;
}

const std::string Base = "# top\n[multiplier]\nextra_tenths = 10 # double\nchests = true\n\n# rules\n[declutter]\nkey = 0\n\n[diagnostics]\nlog_rolls = false\n";
const std::string List = "[kill_counter]\nexcluded = [\n\t\"a\", \"b\", # two\n\t\"c]\"\n]\nrewards = true\n";

void Overlay() {
	Check(overlay::Diff(Base, Base).empty(), "no change gives an empty diff");
	Check(overlay::Apply(Base, {}) == Base, "an empty overlay keeps the text");

	const std::string mine = "[multiplier]\nextra_tenths = -10\nchests = true\n[declutter]\nhp1 = 50\n[diagnostics]\nlog_rolls = false\n";
	const auto        diff = overlay::Diff(Base, mine);
	Check(diff.size() == 3, "only the changes are stored");
	Check(diff.at({ "multiplier", "extra_tenths" }) == "-10", "a changed value");
	Check(diff.at({ "declutter", "key" }) == overlay::Removed, "a removed key");

	const auto merged = overlay::Apply(Base, overlay::Parse(overlay::Format(diff)));
	Check(overlay::Parse(merged) == overlay::Parse(mine), "base and diff give the character settings");
	Check(merged.find("# rules\n[declutter]\nhp1 = 50\n\n[diagnostics]") != std::string::npos, "a new key goes into its section, comments stay");

	const auto added = overlay::Apply(Base, { { { "new", "a" }, "1" } });
	Check(overlay::Parse(added).at({ "new", "a" }) == "1", "a section that base does not have");
	Check(overlay::Parse("name = \"a # b\" # c\n").at({ "", "name" }) == "\"a # b\"", "a # inside quotes");

	Check(overlay::Parse(List).size() == 2, "a list on more lines is one value");
	Check(overlay::Diff(List, "[kill_counter]\nexcluded = [\"a\",\"b\",\"c]\"]\nrewards = true\n").empty(), "another wrapping is no change");
	const auto changed = overlay::Diff(List, "[kill_counter]\nexcluded = [\n\t\"a\"\n]\nrewards = true\n");
	Check(changed.size() == 1, "a changed list");
	Check(overlay::Parse(overlay::Apply(List, changed)).at({ "kill_counter", "excluded" }) == "[\n\"a\"\n]", "a list is replaced as a whole");

	Check(overlay::Supported(Base) && overlay::Supported(List), "normal files");
	Check(!overlay::Supported("[[rule]]\na = 1\n"), "arrays of tables are not supported");
}

void Files() {
	namespace fs = std::filesystem;
	const auto root = fs::temp_directory_path() / "shimizoki-profiles-test";
	fs::remove_all(root);
	const store::Store files { root / "config", root / "data" };
	const auto         target = files.config / "a.toml";
	const auto         other  = files.config / "b.toml";
	const auto         text   = [](int n) { return "[s]\nn = " + std::to_string(n) + "\n"; };
	(void)store::Write(target, text(1));
	(void)store::Write(other, text(5));

	Check(files.Apply("Ann", "a.toml") && !files.Applied("a.toml"), "a character without a profile is left alone");
	Check(files.Enable("Ann") && files.Apply("Ann", "a.toml") && files.Apply("Ann", "b.toml"), "apply an empty profile");
	Check(store::Read(target) == text(1), "an empty profile changes nothing");

	(void)store::Write(target, text(2)); // the player changes a setting
	Check(files.Changes("Ann", "a.toml") == 1 && files.Changes("Ann", "b.toml") == 0, "count the changes");
	Check(files.RestoreAll() && store::Read(target) == text(1), "leaving restores the normal settings");
	Check(files.Changes("Ann", "a.toml") == 1 && !store::Exists(files.data / "active.txt"), "the change is kept for the character");

	Check(files.Apply("Ann", "a.toml") && store::Read(target) == text(2), "joining again applies it");
	Check(files.Reset("Ann") && store::Read(target) == text(1) && files.Changes("Ann", "a.toml") == 0, "reset");

	(void)store::Write(target, text(3));
	Check(files.Disable("Ann") && !files.Own("Ann") && store::Read(target) == text(1), "switching off restores");
	Check(files.Enable("Ann") && files.Changes("Ann", "a.toml") == 1, "switching on again keeps the changes");

	Check(files.Apply("Ann", "a.toml"), "apply");
	(void)store::Write(target, text(1)); // set back to the normal value
	Check(files.RestoreAll() && !store::Exists(files.Folder("Ann") / "a.toml"), "a value that is normal again is dropped");

	const auto mine = files.Folder("Ann") / "a.toml";
	Check(files.Apply("Ann", "a.toml"), "apply");
	(void)store::Write(target, text(4));
	Check(files.RestoreAll() && files.Apply("Ann", "a.toml") && files.Applied("a.toml"), "a change of the character");

	// A crash between the write of the normal settings and the mark, in apply or in restore.
	fs::remove(files.data / "applied" / "a.toml");
	(void)store::Write(target, text(1));
	Check(files.RestoreAll() && store::Exists(mine) && !files.Applied("a.toml"), "a half applied profile is not lost");

	// The settings file cannot be written.
	const auto AllWrite = fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write;
	fs::permissions(target, AllWrite, fs::perm_options::remove);
	Check(!files.Apply("Ann", "a.toml") && !files.Applied("a.toml"), "apply fails");
	Check(files.RestoreAll() && store::Exists(mine) && store::Read(target) == text(1), "a failed apply loses nothing");
	fs::permissions(target, AllWrite, fs::perm_options::add);

	// The game ended with the profile in the file.
	Check(files.Apply("Ann", "a.toml"), "apply");
	(void)store::Write(target, text(6));
	const store::Store next { files.config, files.data };
	Check(next.RestoreAll() && next.Changes("Ann", "a.toml") == 1 && store::Read(target) == text(1), "the next start recovers");

	fs::remove_all(root);
}

}

int main() {
	Overlay();
	Files();
	return Failed;
}
