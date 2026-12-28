// The entry point: D2RLoader calls the exports at the end of this file.
//   model, catalog   the save file, the reward table, the monster list (no game dependencies, tested)
//   tracker          counts kills and deaths, saves, TCP/IP
//   rewards          gives the items of a claim
//   panel            the panel, built with d2rl_ui
#include "app.hpp"
#include "panel.hpp"
#include "tracker.hpp"

#include <windows.h>

#include <memory>
#include <string>

#include <d2rl_ui/settings_menu.hpp>

namespace {

using namespace app;

constexpr D2RL::PluginInfo Info {
	.infoSize    = D2RL::PluginInfoSize,
	.abiVersion  = D2RL_PLUGIN_ABI_VERSION,
	.id          = PluginId,
	.name        = "Kill Counter",
	.version     = KC_VERSION,
	.author      = "Shimizoki",
	.description = "Kills and deaths per difficulty, with rewards for them.",
	// Client for the panel, server because the host counts the kills and creates the items.
	.flags       = D2RL::PluginFlags::Client | D2RL::PluginFlags::Server,
};

constexpr const char* DefaultConfig = R"(# The panel key is set in the Controls menu of D2RLoader. It has none by default.
[kill_counter]
rewards_enabled = true
# Monsters with no dynamic repeatable reward, because they cannot be killed again and again. Same names as below.
dynamic_repeatable_exclude = ["izual", "ancientbarb1", "ancientbarb2", "ancientbarb3"]
# Monsters that are not counted: MonStats Id, superunique name, shown name, or row number.
excluded_monsters = [
	"injuredbarb1", "injuredbarb2", "injuredbarb3", "worldstoneeffect",
	"cain1", "gheed", "akara", "kashya", "rogue1", "charsi", "warriv1", "warriv2", "atma", "drognan",
	"fara", "camel", "act2male", "act2female", "act2child", "greiz", "elzix", "geglash", "jerhyn", "lysander",
	"act2guard1", "act2vendor1", "act2vendor2", "meshif1", "cain2", "cain3", "cain4", "tyrael1", "asheara", "hratli",
	"alkor", "ormus", "halbu", "meshif2", "cain5", "navi", "rogue2", "rogue3", "act3male", "act3female",
	"natalya", "act2guard2", "tyrael2", "act2guard4", "act2guard5", "jamella", "izualghost", "malachai", "larzuk", "drehya",
	"malah", "nihlathak", "qual-kehk", "cain6", "tyrael3", "drehyaiced", "ancientstatue1", "ancientstatue2", "ancientstatue3",
	"roguehire", "act2hire", "act3hire", "act5hire1", "act5hire2",
	"chicken", "rat", "bird1", "bird2", "bat", "cow", "maggot", "bug", "scorpion", "larva",
	"snake", "parrot", "fish", "minispider", "eagle", "bunny", "horse", "pig", "seagull",
	"claygolem", "bloodgolem", "irongolem", "firegolem", "bonewall", "hydra1", "hydra2", "hydra3", "dopplezon", "valkyrie",
	"necroskeleton", "necromage", "wakeofdestruction", "chargeboltsentry", "lightningsentry",
	"bladecreeper", "invisopet", "infernosentry", "deathsentry", "shadowwarrior",
	"shadowmaster", "druidhawk", "spiritwolf", "fenris", "spiritofbarbs",
	"heartofwolverine", "oaksage", "plaguepoppy", "cycleoflife", "vinecreature",
	"druidbear", "wolf", "bear", "wargoatman", "warbighead", "warputriddefiler",
	"act2guard3", "act5barb1", "act5barb2", "act5pow", "act5barb3", "act5barb4",
	"gargoyletrap", "trap-firebolt", "trap-horzmissile", "trap-vertmissile", "trap-poisoncloud",
	"trap-lightning", "trap-melee", "trap-nova",
]
)";

// What the file check has read. UI thread only.
struct Read {
	kc::GameTables  tables;
	kc::RewardTable rewards, hardcore;
	std::map<std::string, std::string, std::less<>> itemKeys; // item code to string key
};
Read Next;

const D2RL::LocalizationService* Strings = nullptr;

auto Shown(const D2RL::PluginContext* context, std::string_view key) -> std::string {
	// A key without a namespace is looked up in the plugin's own strings. These are the game's.
	const std::string full = "d2r:" + std::string(key);
	char              text[256] {};
	uint32_t          size = 0;
	if (Strings == nullptr || Strings->getStringByKey(context, full.c_str(), text, sizeof(text), &size) != D2RL::Localization::Result::Success) return {};
	return kc::PlainName(text);
}

auto KeepTable(std::string kc::GameTables::* member) {
	return [member](const std::string& text) {
		Next.tables.*member = text;
		return std::string {};
	};
}

auto KeepRewards(kc::RewardTable Read::* member) {
	return [member](const std::string& text) {
		Next.*member = kc::ParseRewards(text);
		return (Next.*member).problem;
	};
}

auto ReadItemNames(const std::string& text) -> std::string {
	d2rl_data::Table table(text);
	const auto       code = table.Column("code");
	const auto       name = table.Column("namestr");
	if (!table.Problem().empty()) return table.Problem();
	for (size_t row = 0; row < table.RowCount(); ++row) {
		if (!table.Text(row, code).empty()) Next.itemKeys.insert_or_assign(std::string(table.Text(row, code)), std::string(table.Text(row, name)));
	}
	return {};
}

void AddFiles() {
	Check.File("data/global/excel/monstats.txt", KeepTable(&kc::GameTables::monstats));
	Check.OptionalFile("data/global/excel/superuniques.txt", KeepTable(&kc::GameTables::superuniques), "Super uniques are not listed.");
	Check.OptionalFile("data/global/excel/levels.txt", KeepTable(&kc::GameTables::levels), "The act and zone filters are empty.");
	Check.OptionalFile("data/global/excel/monpreset.txt", KeepTable(&kc::GameTables::monpreset), "Some monsters have no act.");
	// The first file with a name gives the English one.
	constexpr const char* NameFiles[] { "monsters", "npcs", "levels", "ui", "objects", "skills", "item-names" };
	static_assert(std::size(NameFiles) == std::tuple_size_v<decltype(kc::GameTables::names)>);
	for (size_t i = 0; i < std::size(NameFiles); ++i) {
		Check.OptionalFile(std::string("data/local/lng/strings/") + NameFiles[i] + ".json",
		    [i](const std::string& text) {
			    Next.tables.names[i] = text;
			    return std::string {};
		    },
		    "Names in other languages may not match.");
	}
	for (const char* items : { "data/global/excel/weapons.txt", "data/global/excel/armor.txt", "data/global/excel/misc.txt" }) {
		Check.OptionalFile(items, ReadItemNames, "Rewards show item codes.");
	}
	Check.OptionalFile("data/global/excel/d2rloader/shimizoki-kill-counter/rewards.txt", KeepRewards(&Read::rewards), "There are no rewards.");
	Check.OptionalFile("data/global/excel/d2rloader/shimizoki-kill-counter/rewardshc.txt", KeepRewards(&Read::hardcore), "There are no hardcore rewards.");
}

// Runs after every check of the game files that found a change, on the UI thread.
void OnChecked(const D2RL::PluginContext* context) {
	std::vector<std::string> excluded, noRepeat;
	{
		const std::scoped_lock guard(Lock);
		excluded = Now.settings.excluded;
		noRepeat = Now.settings.noRepeat;
	}
	kc::Catalog catalog;
	const auto  problem = kc::Catalog::Build(Next.tables, [context](std::string_view key) { return Shown(context, key); }, excluded, catalog, noRepeat);
	if (!problem.empty()) context->LogError(("monstats.txt has a new format: " + problem).c_str());

	std::map<std::string, std::string, std::less<>> names;
	for (const auto& [code, key] : Next.itemKeys) {
		if (auto name = Shown(context, key); !name.empty()) names.emplace(code, std::move(name));
	}

	for (const auto* table : { &Next.rewards, &Next.hardcore }) {
		for (const auto line : table->skippedLines) context->LogWarn(("Rewards: line " + std::to_string(line) + " is not used. It needs Id, killcount, output and a known difficulty.").c_str());
		for (const auto& reward : table->rewards) {
			if (reward.target == kc::Target::Monster && catalog.Resolve(reward.id) == nullptr && !catalog.monsters.empty()) context->LogWarn(("Rewards: there is no monster " + reward.id).c_str());
		}
	}
	context->LogInfo((std::to_string(catalog.monsters.size()) + " monsters, " + std::to_string(catalog.levels.size()) + " levels, " + std::to_string(Next.rewards.rewards.size()) + " rewards.").c_str());
	{
		const std::scoped_lock guard(Lock);
		Now.dynamic         = kc::DynamicRewards(catalog);
		Now.catalog         = std::move(catalog);
		Now.rewards         = Next.rewards;
		Now.hardcoreRewards = Next.hardcore;
		Now.itemNames       = std::move(names);
	}
	if (!panel::UpdateLayouts()) context->LogError("Could not update the panel with the game data.");
	Dirty = true;
}

void ReadSettings(const D2RL::PluginContext* context) {
	if (!context->EnsureConfig(DefaultConfig)) context->LogWarn("Could not create the config file.");
	uint32_t size = 0;
	(void)context->ReadConfig(nullptr, 0, &size);
	std::string text(size, '\0');
	const bool  read = size != 0 && context->ReadConfig(text.data(), size);
	auto        settings = kc::ParseSettings(read ? text.c_str() : DefaultConfig);
	const std::scoped_lock guard(Lock);
	Now.settings = std::move(settings);
}

auto __cdecl OnHotkey(const D2RL::PluginContext*, const D2RL::Input::ActionEvent* event, void*) noexcept -> D2RL::Input::ActionResult {
	if (!D2RL::Input::HasActionEventField(event, D2RL::Input::ActionEventRequiredSize) || event->kind != D2RL::Input::ActionEventKind::Pressed) return D2RL::Input::ActionResult::Ignored;
	return panel::Toggle() ? D2RL::Input::ActionResult::Handled : D2RL::Input::ActionResult::Ignored;
}

auto __cdecl OnPanelCommand(D2R::Game::Client*, const D2RL::ConsoleCommandContext* command, void*) noexcept -> D2RL::ConsoleCommandResult {
	if (command == nullptr || command->plugin == nullptr) return D2RL::ConsoleCommandResult::Failed;
	return panel::Toggle() ? D2RL::ConsoleCommandResult::Handled : D2RL::ConsoleCommandResult::Failed;
}

auto __cdecl OnCountsCommand(D2R::Game::Client*, const D2RL::ConsoleCommandContext* command, void*) noexcept -> D2RL::ConsoleCommandResult {
	if (command == nullptr || command->plugin == nullptr) return D2RL::ConsoleCommandResult::Failed;
	std::vector<std::string>                   lines;
	std::vector<std::pair<uint64_t, uint64_t>> counts; // kills and deaths of each difficulty
	{
		const std::scoped_lock guard(Lock);
		for (int difficulty = 0; difficulty < kc::DifficultyCount && !Now.character.empty(); ++difficulty) {
			counts.emplace_back(Now.progress.Sum(difficulty, false), Now.progress.Sum(difficulty, true));
		}
	}
	if (counts.empty()) lines.push_back(Text.Get("NoCharacter"));
	const std::string names[] { Text.Get("DifficultyNormal"), Text.Get("DifficultyNightmare"), Text.Get("DifficultyHell") };
	for (size_t difficulty = 0; difficulty < counts.size(); ++difficulty) {
		lines.push_back(Text.Get("CountsLine", { names[difficulty], std::to_string(counts[difficulty].first), std::to_string(counts[difficulty].second) }));
	}
	for (const auto& line : lines) command->plugin->WriteConsoleMessage(line.c_str());
	return D2RL::ConsoleCommandResult::Handled;
}

auto Fail(const D2RL::PluginContext* context, const char* what) -> bool {
	context->LogError((std::string("Kill Counter could not start: ") + what).c_str());
	return false;
}

}

D2RL_PLUGIN_EXPORT auto D2RLoaderGetPluginInfo() noexcept -> const D2RL::PluginInfo* {
	return &Info;
}

D2RL_PLUGIN_EXPORT auto D2RLoaderLoadPlugin(const D2RL::PluginContext* context) noexcept -> bool {
	if (context == nullptr) return false;
	// Both would write the same character files.
	if (GetModuleHandleW(L"d2rl-monster-kill-counter.dll") != nullptr) return Fail(context, "Monster Kill Counter is also installed. Remove d2rl-monster-kill-counter.dll.");

	const D2RL::WidgetService*      widgets   = nullptr;
	const D2RL::ResourceService*    resources = nullptr;
	const D2RL::SharedEventService* events    = nullptr;
	const D2RL::LifecycleService*   lifecycle = nullptr;

	Check.Export(IsInGame, D2RL::CoreExports::CoreDllName, D2RL::CoreExports::IsInGameInfo.name);
	Check.Service(context, widgets, D2RL::WidgetServiceSetInputTextFieldEnd, "widget service");
	Check.Service(context, Panels, D2RL::PanelServiceClosePanelFieldEnd, "panel service");
	Check.Service(context, Threads, D2RL::ThreadServiceRunOnUiThreadAfterFieldEnd, "thread service");
	Check.Service(context, resources, d2rl_validate::ResourceFields, "resource service");
	Check.Service(context, events, D2RL::SharedEventServiceRequiredSize, "event service");
	Check.Service(context, app::Input, D2RL::InputServiceEndTextSessionFieldEnd, "input service");
	Check.Service(context, lifecycle, D2RL::LifecycleServiceRequiredSize, "lifecycle service");
	Check.Service(context, Units, D2RL::UnitServiceRequiredSize, "unit service");
	Check.Service(context, Inventory, D2RL::InventoryServiceGroundItemsFieldEnd, "inventory service");
	Check.Service(context, Items, D2RL::ItemServiceRequiredSize, "item service");
	Check.Service(context, Tables, D2RL::DataTableServiceFindRowByNameFieldEnd, "data table service");
	Check.OptionalService(context, World, D2RL::WorldServiceRollTreasureClassFieldEnd, "This D2RLoader has no treasure roll, so tc= rewards do not work.");
	Check.OptionalService(context, Network, D2RL::NetworkServiceRequiredSize, "This D2RLoader has no network service, so players who join a game get no kills.");
	Check.OptionalService(context, Strings, D2RL::LocalizationServiceRequiredSize, "This D2RLoader has no localization service, so the panel is in English and the names are the ids of the tables.");
	if (!Check.Passed(context)) return false;

	Gui     = { context, widgets, PluginId };
	Rebuild = OnChecked;
	if (!Gui.Usable()) return Fail(context, "widget functions.");
	ReadSettings(context);
	AddFiles();
	if (!Check.Watch(context, { lifecycle, Threads, resources }, IsInGame, OnChecked)) return Fail(context, "table listener.");

	if (!Text.Load(context, resources, Strings)) return Fail(context, "strings.");
	if (!panel::Register(context, resources)) return Fail(context, "panel.");

	const D2RL::SharedEvents::UiMessageListener listener {
		.structSize = D2RL::SharedEvents::UiMessageListenerSize,
		.callback   = panel::OnUiMessage,
	};
	D2RL::SharedEvents::ListenerHandle listenerHandle = D2RL::SharedEvents::InvalidHandle;
	if (events->registerUiMessageListener(context, &listener, &listenerHandle) != D2RL::SharedEvents::Result::Success) return Fail(context, "button listener.");
	if (!tracker::Start(context, lifecycle)) return Fail(context, "kill listener.");

	D2RL::Input::ListenerHandle wheelHandle = D2RL::Input::InvalidListenerHandle;
	const D2RL::Input::InputListenerRegistration wheel {
		.structSize = D2RL::Input::InputListenerRegistrationSize,
		.stage      = D2RL::Input::InputStage::First,
		.devices    = static_cast<uint32_t>(D2RL::Input::InputDeviceMask::Mouse),
		.events     = static_cast<uint32_t>(D2RL::Input::InputEventMask::Wheel),
		.callback   = panel::OnWheel,
	};
	if (!D2RL::HasInputServiceField(app::Input, D2RL::InputServiceRegisterInputListenerFieldEnd) || app::Input->registerInputListener(context, &wheel, &wheelHandle) != D2RL::Input::Result::Success) {
		context->LogWarn("Could not use the mouse wheel. Scroll the lists with the scrollbar.");
	}

	const D2RL::Input::ActionRegistration action {
		.structSize       = D2RL::Input::ActionRegistrationSize,
		.logicalId        = "toggle-panel",
		.displayName      = "Kill Counter",
		.category         = "Shimizoki Suite",
		.defaultPrimary   = { .key = D2RL::Input::Key::None },
		.defaultSecondary = { .key = D2RL::Input::Key::None },
		.callback         = OnHotkey,
	};
	const std::string               actionKey = Text.Ref("Name"); // the at sign is needed
	D2RL::Input::ActionRegistration named     = action;
	named.displayNameKey                      = actionKey.c_str();
	D2RL::Input::ActionHandle actionHandle = D2RL::Input::InvalidHandle;
	if (app::Input->registerAction(context, &named, &actionHandle) != D2RL::Input::Result::Success) context->LogWarn("Could not register the hotkey. Use the console command killcounter.");

	(void)context->RegisterConsoleCommand("killcounter", OnPanelCommand, "Open or close the Kill Counter panel.");
	(void)context->RegisterConsoleCommand("killcounts", OnCountsCommand, "Print the kills and deaths of each difficulty.");
	d2rl_ui::settings_menu::Start(context, [] { (void)panel::Reveal(); });
	context->LogInfo("Kill Counter loaded.");
	return true;
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept { d2rl_ui::settings_menu::Stop(); }
