// D2RLUI: a living reference of the d2rl_ui library. Open it with U or the console command d2rlui. It changes nothing
// in the game and is never released.
//
// This file is what every plugin with a panel does once:
//   1. ask D2RLoader for its services,
//   2. load the pages (they load their art),
//   3. register the panels with a ui::PanelGroup,
//   4. pass the clicks, the hotkey and the shoulder buttons on.
// The pages are in pages/, and page.hpp says what a page is.
#include "pages/pages.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/settings_menu.hpp>

#include <D2RLPlugin/version.h>

#include <atomic>
#include <cstring>
#include <optional>

using namespace d2rlui;

namespace {

constexpr D2RL::PluginInfo Info {
	.infoSize    = D2RL::PluginInfoSize,
	.abiVersion  = D2RL_PLUGIN_ABI_VERSION,
	.id          = PluginId,
	.name        = "D2RLUI",
	.version     = "0.2.0",
	.author      = "Shimizoki",
	.description = "Developer reference of the d2rl_ui library. Not for release.",
	.flags       = D2RL::PluginFlags::Client,
};

ui::Ui          Gui;
ui::Strings     Text { PluginId };
ui::ScrollInput Scrolling;
ui::Bumpers     Shoulders;
std::atomic_bool Changed = false;

std::vector<Page>             Pages;
std::vector<std::string>      PanelNames, LayoutPaths; // a PanelView points into these
std::optional<ui::PanelGroup> Group;

auto Find(std::string_view id) -> std::optional<size_t> {
	for (size_t i = 0; i < Pages.size(); ++i) {
		if (Pages[i].id == id) return i;
	}
	return std::nullopt;
}

auto OpenPage() -> std::optional<size_t> {
	for (size_t i = 0; Group && i < Pages.size(); ++i) {
		if (Group->IsOpen(i)) return i;
	}
	return std::nullopt;
}

void Show(std::string_view id) {
	const auto page = Find(id);
	if (!page) return;
	Group->Show(*page);
	Group->Update();
}

void LoadPages(const Services& services) {
	const auto add = [](std::vector<Page> more) {
		for (Page& page : more) Pages.push_back(std::move(page));
	};
	Pages.push_back(IndexPage(services));
	Pages.push_back(StartPage(services));
	add(PanelPages(services));
	add(ButtonPages(services));
	add(ListPages(services));
	add(InputPages(services));
	add(TextPages(services));
	Pages.push_back(WindowsSample(services));
	add(PanelShellSamples(services));
}

// The PanelViews of a PanelGroup are the pages, with a name and a layout path of the plugin for each.
auto MakeGroup(ui::PanelChanges changes) -> void {
	for (const Page& page : Pages) {
		PanelNames.push_back(std::string(PluginId) + "/" + page.id);
		LayoutPaths.push_back(std::string("data/global/ui/layouts/") + PluginId + "/" + page.id + "hd.json");
	}
	std::vector<ui::PanelView> views;
	for (size_t i = 0; i < Pages.size(); ++i) {
		const Page& page = Pages[i];
		views.push_back({
		    .id        = page.id.c_str(),
		    .name      = PanelNames[i].c_str(),
		    .path      = LayoutPaths[i].c_str(),
		    .layout    = [i] { return Pages[i].layout(PanelNames[i]); },
		    .bind      = [i](ui::WidgetHandle panel, bool keepChanges) { Pages[i].bind(Gui, panel, keepChanges); },
		    .refresh   = {},
		    .frame     = [i] { if (Pages[i].frame) Pages[i].frame(Gui); },
		    .closed    = [i] { if (Pages[i].closed) Pages[i].closed(Gui); },
		    .textEntry = page.textEntry,
		});
	}
	Group.emplace(std::move(views), std::move(changes), Changed);
}

// Every click of a control arrives here, with the name of the control as the command.
auto __cdecl OnUiMessage(const D2RL::PluginContext*, const D2RL::SharedEvents::UiMessageEvent* event, void*) noexcept -> D2RL::SharedEvents::UiMessageAction {
	using D2RL::SharedEvents::UiMessageAction;
	if (event->target == nullptr || event->command == nullptr || std::strcmp(event->target, PluginId) != 0) return UiMessageAction::Continue;

	const std::string_view command = event->command;
	const auto             open    = OpenPage();
	if (command.starts_with("Go_")) Show(command.substr(3));
	else if (command == "OpenHello") {
		(void)Group->Toggle(); // closes the guide, so that only the small panel is open
		OpenHello();
	}
	else if (command == "Back") Show("PanelShell"); // the back button of a sample panel
	// A sample is a part of the guide: its close button, and Escape, go back to the page that opened it.
	else if (command == "Close" && open && Pages[*open].id.starts_with("Shell")) Show("PanelShell");
	else if (command == "Close" && open && Pages[*open].id == "WindowsSample") Show("Windows");
	else if (open && Pages[*open].command && Pages[*open].command(Gui, command)) {}
	else (void)Group->OnCommand(command); // "Close", and the answers of the popup
	return UiMessageAction::Consume;
}

//! hotkey
auto __cdecl OnHotkey(const D2RL::PluginContext*, const D2RL::Input::ActionEvent* event, void*) noexcept -> D2RL::Input::ActionResult {
	if (!D2RL::Input::HasActionEventField(event, D2RL::Input::ActionEventRequiredSize) || event->kind != D2RL::Input::ActionEventKind::Pressed) return D2RL::Input::ActionResult::Ignored;
	return Group->Toggle() ? D2RL::Input::ActionResult::Handled : D2RL::Input::ActionResult::Ignored;
}

//! end

//! console
auto __cdecl OnConsole(D2R::Game::Client*, const D2RL::ConsoleCommandContext* command, void*) noexcept -> D2RL::ConsoleCommandResult {
	if (command == nullptr || command->plugin == nullptr) return D2RL::ConsoleCommandResult::Failed;
	return Group->Toggle() ? D2RL::ConsoleCommandResult::Handled : D2RL::ConsoleCommandResult::Failed;
}

//! end

auto __cdecl InGame() noexcept -> bool { return false; } // the changes of the Apply page do not belong to a game

}

D2RL_PLUGIN_EXPORT auto D2RLoaderGetPluginInfo() noexcept -> const D2RL::PluginInfo* {
	return &Info;
}

D2RL_PLUGIN_EXPORT auto D2RLoaderLoadPlugin(const D2RL::PluginContext* context) noexcept -> bool {
	if (context == nullptr) return false;
	const auto fail = [&](const char* what) {
		context->LogError((std::string("D2RLUI could not start: ") + what).c_str());
		return false;
	};

	const D2RL::WidgetService*       widgets      = nullptr;
	const D2RL::ResourceService*     resources    = nullptr;
	const D2RL::PanelService*        panels       = nullptr;
	const D2RL::ThreadService*       threads      = nullptr;
	const D2RL::SharedEventService*  events       = nullptr;
	const D2RL::InputService*        input        = nullptr;
	const D2RL::LocalizationService* localization = nullptr;
	if (context->QueryService(&widgets) != D2RL::ServiceQueryResult::Success || context->QueryService(&panels) != D2RL::ServiceQueryResult::Success
	    || context->QueryService(&threads) != D2RL::ServiceQueryResult::Success || context->QueryService(&resources) != D2RL::ServiceQueryResult::Success
	    || context->QueryService(&events) != D2RL::ServiceQueryResult::Success || context->QueryService(&input) != D2RL::ServiceQueryResult::Success) {
		return fail("a service is missing.");
	}
	// Without it, text that code sets is in English.
	if (context->QueryService(&localization) != D2RL::ServiceQueryResult::Success) localization = nullptr;

	Gui = { context, widgets, PluginId };
	if (!Gui.Usable() || !D2RL::HasWidgetServiceField(widgets, D2RL::WidgetServiceSetImageSpriteFieldEnd)) return fail("widget functions.");
	if (!Text.Load(context, resources, localization)) return fail("strings.");

	const Services services { context, resources, input, widgets, &Scrolling, &Text };
	LoadPages(services);
	ApplyPageParts apply = ApplyPage(services);
	apply.changes.view   = Pages.size();
	Pages.push_back(std::move(apply.page));
	MakeGroup(std::move(apply.changes));

	if (!Scrolling.Listen(context, input, widgets)) context->LogWarn("Could not listen to the wheel and the controller.");
	if (!Group->Register(Gui, { .panels = panels, .threads = threads, .resources = resources, .strings = localization, .inGame = InGame })) return fail("panel.");

	const D2RL::SharedEvents::UiMessageListener listener {
		.structSize = D2RL::SharedEvents::UiMessageListenerSize,
		.callback   = OnUiMessage,
	};
	D2RL::SharedEvents::ListenerHandle listenerHandle = D2RL::SharedEvents::InvalidHandle;
	if (events->registerUiMessageListener(context, &listener, &listenerHandle) != D2RL::SharedEvents::Result::Success) return fail("button listener.");

	//! hotkey
	// When the plugin loads.
	const D2RL::Input::ActionRegistration action {
		.structSize       = D2RL::Input::ActionRegistrationSize,
		.logicalId        = "toggle-panel",
		.displayName      = "D2RLUI",
		.category         = "Shimizoki Suite",
		.defaultPrimary   = { .key = D2RL::Input::Key::U },
		.defaultSecondary = { .key = D2RL::Input::Key::None },
		.callback         = OnHotkey,
	};
	D2RL::Input::ActionHandle actionHandle = D2RL::Input::InvalidHandle;
	if (input->registerAction(context, &action, &actionHandle) != D2RL::Input::Result::Success) context->LogWarn("Could not register the hotkey. Use the console command d2rlui.");
	//! end

	const bool listening = Shoulders.Listen(context, input, [](int direction) {
		const auto open = OpenPage();
		if (!open || !Pages[*open].step) return false;
		Pages[*open].step(Gui, direction);
		return true;
	});
	if (!listening) context->LogWarn("Could not listen to the controller.");

	//! gear
	// The gear of the plugin in the menu of I Hate TOMLs, if that is installed.
	ui::settings_menu::Start(context, [] { (void)Group->Reveal(); });
	//! end

	if (!LoadHello(services, [] { Show("GettingStarted"); })) context->LogWarn("Could not set up the small panel of Getting started.");

	context->LogInfo("D2RLUI loaded.");
	//! console
	// When the plugin loads. It returns false if the command cannot be registered.
	return context->RegisterConsoleCommand("d2rlui", OnConsole, "Open or close the D2RLUI panel.");
	//! end
}

//! gear
D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept { ui::settings_menu::Stop(); }
//! end
