// The entry point: D2RLoader calls the exports at the end of this file.
//   settings    TOML config and multiplier math
//   clutter     the declutter list and its rules
//   multiplier  queues extra rollTreasureClass calls after native treasure rolls
//   panel       in-game settings panel
//   model       the rules of the game for affixes and treasure classes
//   hooks       native hooks: declutter, and observation for diagnostics and upcoming phases
//   report      diagnostic drop-log.tsv and console counters
#include "app.hpp"
#include "catalog.hpp"
#include "hooks.hpp"
#include "multiplier.hpp"
#include "panel.hpp"
#include "report.hpp"
#include "trace.hpp"

#include <string>

#include <d2rl_ui/settings_menu.hpp>

namespace {

using namespace app;

constexpr D2RL::PluginInfo Info {
	.infoSize    = D2RL::PluginInfoSize,
	.abiVersion  = D2RL_PLUGIN_ABI_VERSION,
	.id          = PluginId,
	.name        = "Drop Tweaks",
	.version     = DROP_VERSION,
	.author      = "Shimizoki",
	.description = "Configurable drop modifier system with an in-game panel.",
	.flags       = D2RL::PluginFlags::Shared | D2RL::PluginFlags::NativeHooks,
};

auto Fail(const D2RL::PluginContext* context, const char* what) -> bool {
	context->LogError((std::string("Drop Tweaks could not start: ") + what).c_str());
	return false;
}

auto NameOf(D2RL::World::TreasureSource source) -> const char* {
	switch (source) {
		case D2RL::World::TreasureSource::Monster: return "monster";
		case D2RL::World::TreasureSource::Chest: return "chest";
		case D2RL::World::TreasureSource::FindItem: return "find item";
		case D2RL::World::TreasureSource::Quest: return "quest";
		case D2RL::World::TreasureSource::Plugin: return "plugin";
	}
	return "unknown";
}

auto NameOf(D2RL::ItemInteractions::ItemSource source) -> const char* {
	using enum D2RL::ItemInteractions::ItemSource;
	switch (source) {
		case None: return "none";
		case Monster: return "monster";
		case Object: return "object";
		case Vendor: return "vendor";
		case Gamble: return "gamble";
		case Cube: return "cube";
		case Quest: return "quest";
		case Plugin: return "plugin";
		case Other: return "other";
	}
	return "unknown";
}

auto __cdecl OnTreasure(const D2RL::PluginContext* context, const D2RL::World::TreasureRollEvent* event, D2RL::World::TreasureRollDecision* decision, void*) noexcept -> D2RL::World::Result {
	report::Line(std::string("ROLL\t") + NameOf(event->source) + "\ttc=" + std::to_string(event->treasureClass) + "\tused=" + std::to_string(decision->treasureClass) + "\tilvl=" + std::to_string(event->itemLevel)
	             + "\tpicks=" + std::to_string(event->picks) + "\tlimit=" + std::to_string(event->itemLimit) + "\tunit=" + std::to_string(event->unit) + "\tplayer=" + std::to_string(event->player));
	report::Count(std::string("treasure roll, ") + NameOf(event->source));
	multiplier::OnTreasureRoll(context, event, decision);
	return D2RL::World::Result::Success;
}

// Some items do not get their quality from the quality function of drops, so the odds would not reach them.
void RollSkippedQuality(D2RL::ItemInteractions::ItemGenerationEvent& event) {
	const auto odds  = app::ReadSettings().odds;
	void**     block = nullptr; // { game, object, player }
	if (event.quality == D2RL::Items::Quality {}) {
		// Armor stands and weapon racks never call that function.
		if (rarity::ChangesQuality(odds)) block = multiplier::RackInWork();
	} else if (event.source == D2RL::ItemInteractions::ItemSource::Object && rarity::IsNever(odds, static_cast<int>(event.quality))) {
		// A chest can fix the quality of an item, and then the game does not roll.
		block = multiplier::ContainerInWork();
	}
	if (block == nullptr) return;
	const int quality = hooks::RollQuality(block[0], block[1], block[2], static_cast<int>(event.itemLevel), static_cast<int>(event.classId));
	if (quality <= 0) return;
	report::Line("ODDS\tskipped\tquality=" + std::to_string(static_cast<uint32_t>(event.quality)) + "\tused=" + std::to_string(quality));
	event.quality = static_cast<D2RL::Items::Quality>(quality);
}

void __cdecl OnGenerate(const D2RL::PluginContext* context, D2RL::ItemInteractions::ItemGenerationEvent* event, void*) noexcept {
	using enum D2RL::ItemInteractions::ItemSource;
	hooks::SetSource(NameOf(event->source), event->source != Vendor && event->source != Gamble && event->source != Cube);
	multiplier::OnItemGeneration();
	report::Line(std::string("GENERATE\t") + NameOf(event->source) + "\t" + clutter::CodeText(event->code) + "\tclass=" + std::to_string(event->classId) + "\tilvl=" + std::to_string(event->itemLevel)
	             + "\tquality=" + std::to_string(static_cast<uint32_t>(event->quality)));
	report::Count(std::string("generated, ") + NameOf(event->source));
	RollSkippedQuality(*event);
	if ((event->source == None || event->source == Other) && app::ReadSettings().logRolls) trace::Callers(context);
}

void __cdecl OnCreated(const D2RL::PluginContext* context, const D2RL::ItemInteractions::ItemChangeEvent* event, void*) noexcept {
	D2RL::Items::ItemInfo info { .structSize = D2RL::Items::ItemInfoSize };
	if (Items->getItemInfoForUnit(context, event->item, &info) != D2RL::Items::Result::Success) return;
	std::string affixes;
	for (const auto id : info.prefixIds) affixes += std::to_string(id) + " ";
	affixes += "/";
	for (const auto id : info.suffixIds) affixes += " " + std::to_string(id);
	report::Line(std::string("CREATED\t") + NameOf(event->source) + "\t" + clutter::CodeText(info.code) + "\tilvl=" + std::to_string(info.itemLevel) + "\tquality=" + std::to_string(static_cast<uint32_t>(info.quality)) + "\taffixes=" + affixes);
	report::Count(std::string("created, ") + NameOf(event->source));
}

auto __cdecl OnOperate(const D2RL::PluginContext* context, const D2RL::World::ObjectOperateEvent* event, D2RL::World::OperationEdit*, void*) noexcept -> D2RL::World::Result {
	report::Line("OPERATE\tfn=" + std::to_string(event->operateFunction) + "\tobject=" + std::to_string(event->object));
	if (app::ReadSettings().logRolls) trace::OperateFunction(context, event->operateFunction);
	return D2RL::World::Result::Success;
}

auto __cdecl OnHotkey(const D2RL::PluginContext*, const D2RL::Input::ActionEvent* event, void*) noexcept -> D2RL::Input::ActionResult {
	if (!D2RL::Input::HasActionEventField(event, D2RL::Input::ActionEventRequiredSize) || event->kind != D2RL::Input::ActionEventKind::Pressed) {
		return D2RL::Input::ActionResult::Ignored;
	}
	return drop_panel::Toggle() ? D2RL::Input::ActionResult::Handled : D2RL::Input::ActionResult::Ignored;
}

auto __cdecl OnPanelConsole(D2R::Game::Client*, const D2RL::ConsoleCommandContext* command, void*) noexcept -> D2RL::ConsoleCommandResult {
	if (command == nullptr || command->plugin == nullptr) return D2RL::ConsoleCommandResult::Failed;
	return drop_panel::Toggle() ? D2RL::ConsoleCommandResult::Handled : D2RL::ConsoleCommandResult::Failed;
}

auto __cdecl OnLogConsole(D2R::Game::Client*, const D2RL::ConsoleCommandContext* command, void*) noexcept -> D2RL::ConsoleCommandResult {
	if (command == nullptr || command->plugin == nullptr) return D2RL::ConsoleCommandResult::Failed;
	const auto text = report::Summary();
	for (size_t start = 0; start < text.size();) {
		const auto end = text.find('\n', start);
		command->plugin->WriteConsoleMessage(text.substr(start, end - start).c_str());
		start = end + 1;
	}
	return D2RL::ConsoleCommandResult::Handled;
}

}

D2RL_PLUGIN_EXPORT auto D2RLoaderGetPluginInfo() noexcept -> const D2RL::PluginInfo* {
	return &Info;
}

D2RL_PLUGIN_EXPORT auto D2RLoaderLoadPlugin(const D2RL::PluginContext* context) noexcept -> bool {
	if (context == nullptr) return false;

	const D2RL::WidgetService*       widgets     = nullptr;
	const D2RL::ResourceService*     resources   = nullptr;
	const D2RL::SharedEventService*  events      = nullptr;
	const D2RL::InputService*        input       = nullptr;
	const D2RL::LocalizationService* strings     = nullptr;
	const D2RL::MutationService*     mutations   = nullptr;
	const D2RL::DiagnosticsService*  diagnostics = nullptr;
	const D2RL::DataTableService*    tables      = nullptr;
	const D2RL::LifecycleService*    lifecycle   = nullptr;

	Check.Export(IsInGame, D2RL::CoreExports::CoreDllName, D2RL::CoreExports::IsInGameInfo.name);
	Check.Service(context, widgets, D2RL::WidgetServiceSetButtonFrameFieldEnd, "widget service");
	Check.Service(context, Panels, D2RL::PanelServiceClosePanelFieldEnd, "panel service");
	Check.Service(context, Threads, D2RL::ThreadServiceRegisterHostFrameCallbackFieldEnd, "thread service");
	Check.Service(context, Units, D2RL::UnitServiceGetUnitInfoFieldEnd, "unit service");
	Check.Service(context, World, D2RL::WorldServiceRequiredSize, "world service");
	Check.Service(context, Interactions, D2RL::ItemInteractionServiceItemGenerationFieldEnd, "item interaction service");
	Check.Service(context, Items, static_cast<uint32_t>(offsetof(D2RL::ItemService, getItemInfoForUnit) + sizeof(D2RL::Items::GetItemInfoForUnitFn)), "item service");
	Check.Service(context, resources, d2rl_validate::ResourceFields, "resource service");
	Check.Service(context, events, D2RL::SharedEventServiceRequiredSize, "event service");
	Check.Service(context, input, D2RL::InputServiceRequiredSize, "input service");
	Check.Service(context, mutations, D2RL::MutationServiceRevertTransactionFieldEnd, "mutation service");
	Check.OptionalService(context, strings, D2RL::LocalizationServiceRequiredSize, "This D2RLoader has no localization service.");
	Check.OptionalService(context, diagnostics, D2RL::DiagnosticsServiceGetFunctionInfoFieldEnd, "This D2RLoader has no diagnostics service.");
	Check.Service(context, tables, D2RL::DataTableServiceReadColumnFieldEnd, "data table service");
	Check.Service(context, lifecycle, D2RL::LifecycleServiceRequiredSize, "lifecycle service");
	if (!Check.Passed(context)) return false;

	(void)report::Open(context);
	app::LoadSettings(context);

	Gui = { context, widgets, PluginId };
	if (!Gui.Usable()) return Fail(context, "widget functions.");
	if (!multiplier::Register(context)) return Fail(context, "host frame callback.");
	if (!Text.Load(context, resources, strings)) return Fail(context, "strings.");
	if (!drop_panel::Register(resources, strings, input)) return Fail(context, "panel.");

	const D2RL::SharedEvents::UiMessageListener uiListener {
		.structSize = D2RL::SharedEvents::UiMessageListenerSize,
		.callback   = drop_panel::OnUiMessage,
	};
	D2RL::SharedEvents::ListenerHandle uiHandle = D2RL::SharedEvents::InvalidHandle;
	if (events->registerUiMessageListener(context, &uiListener, &uiHandle) != D2RL::SharedEvents::Result::Success) return Fail(context, "UI listener.");

	// Last, to see what other plugins decided for the treasure class.
	const D2RL::World::TreasureRollListenerRegistration treasure { .structSize = D2RL::World::TreasureRollListenerRegistrationSize, .priority = -1000, .callback = OnTreasure };
	const D2RL::ItemInteractions::ItemGenerationListener generation { .structSize = D2RL::ItemInteractions::ItemGenerationListenerSize, .priority = -1000, .callback = OnGenerate };
	const D2RL::ItemInteractions::ItemChangeListener     created {
		.structSize = D2RL::ItemInteractions::ItemChangeListenerSize,
		.callback   = OnCreated,
		.kindMask   = 1U << static_cast<uint32_t>(D2RL::ItemInteractions::ItemChangeKind::Created),
		.sideMask   = 1U << static_cast<uint32_t>(D2RL::ItemInteractions::ItemSide::Host),
	};
	D2RL::World::ListenerHandle            treasureHandle {};
	D2RL::ItemInteractions::ListenerHandle generationHandle {};
	D2RL::ItemInteractions::ListenerHandle createdHandle {};
	if (World->registerTreasureRollListener(context, &treasure, &treasureHandle) == D2RL::World::Result::Success) multiplier::SeesRolls();
	else context->LogWarn("Drop Tweaks cannot see treasure rolls.");
	if (Interactions->registerItemGenerationListener(context, &generation, &generationHandle) != D2RL::ItemInteractions::Result::Success) context->LogWarn("Drop Tweaks cannot see new items before their rolls.");
	if (Interactions->registerItemChangeListener(context, &created, &createdHandle) != D2RL::ItemInteractions::Result::Success) context->LogWarn("Drop Tweaks cannot see new items.");
	if (!catalog::Register(context, tables, lifecycle)) context->LogWarn("Drop Tweaks cannot read the item types, so the Types tab does nothing.");
	hooks::Register(context, *mutations, diagnostics);

	if (World->serviceSize >= D2RL::WorldServiceRegisterObjectOperateListenerFieldEnd && World->registerObjectOperateListener != nullptr) {
		const D2RL::World::ObjectOperateListenerRegistration operate { .structSize = D2RL::World::ObjectOperateListenerRegistrationSize, .priority = -1000, .callback = OnOperate };
		D2RL::World::ListenerHandle operateHandle {};
		(void)World->registerObjectOperateListener(context, &operate, &operateHandle);
	}

	const D2RL::Input::ActionRegistration action {
		.structSize       = D2RL::Input::ActionRegistrationSize,
		.logicalId        = "toggle-panel",
		.displayName      = "Drop Tweaks",
		.category         = "Shimizoki Suite",
		.defaultPrimary   = { .key = D2RL::Input::Key::L },
		.defaultSecondary = { .key = D2RL::Input::Key::None },
		.callback         = OnHotkey,
	};
	const std::string                     actionKey = Text.Ref("Title"); // the at sign is needed
	D2RL::Input::ActionRegistration       named     = action;
	named.displayNameKey                            = actionKey.c_str();
	D2RL::Input::ActionHandle actionHandle = D2RL::Input::InvalidHandle;
	if (input->registerAction(context, &named, &actionHandle) != D2RL::Input::Result::Success) {
		context->LogWarn("Could not register the hotkey. Use the console command drops.");
	}

	(void)context->RegisterConsoleCommand("droplog", OnLogConsole, "Show what Drop Tweaks counted since the start.");
	d2rl_ui::settings_menu::Start(context, [] { (void)drop_panel::Reveal(); });
	context->LogInfo("Drop Tweaks loaded.");
	return context->RegisterConsoleCommand("drops", OnPanelConsole, "Open or close the Drop Tweaks panel.");
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept { d2rl_ui::settings_menu::Stop(); }
