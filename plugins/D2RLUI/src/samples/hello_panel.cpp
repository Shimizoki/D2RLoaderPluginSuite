// The least that a panel needs: a ui::PanelGroup with one view, its window (ui::PanelShell), what it binds after an
// open, and its clicks. It has its own group and click target, so it is complete and does not lean on the rest of D2RLUI. The
// "Getting started" page shows the lines between "//! name" and "//! end" of this file, and opens the panel.
#include "../pages/pages.hpp"

#include <d2rl_ui/footer.hpp>
#include <d2rl_ui/label.hpp>
#include <d2rl_ui/shell.hpp>

#include <atomic>
#include <cstring>
#include <optional>

namespace d2rlui {

namespace {

std::function<void()> Closed; // the guide opens its page again

//! hello-state
// The clicks of this panel arrive for this target. A plugin with one PanelGroup uses its plugin ID.
constexpr char Target[] = "shimizoki-d2rlui.hello";

ui::Ui                        Gui;
std::atomic_bool              Changed = false; // set it from any thread to have refresh() called
std::optional<ui::PanelGroup> Group;
ui::ScrollInput*              Scrolling = nullptr; // one for the plugin, for the mouse wheel

// The window of the game with a title and a close button, 900 x 560, and room for a row of bottom buttons.
ui::PanelShell Shell { "shimizoki-d2rlui/Hello", ui::shell::Dialog(900, 560), { .title = "Hello", .footer = ui::SmallButton.height } };
ui::Footer     Bottom { Shell.FooterBox(), ui::SmallButton, { { "Greet", "Greet" } } };
ui::Label      Greeting { "Greeting" };
int            Greeted = 0;
//! end

//! hello-layout
auto Layout() -> std::string {
	ui::PanelLayout layout = Shell.Layout(); // the window, its title and its close button
	const ui::Box   body   = Shell.Body();   // where the content goes, from the middle of the screen
	layout.Add(ui::TextBox("Greeting", { body.x, body.y + body.height / 2 - 30, body.width, 60 }, "", ui::TitleStyle));
	layout.Add(Bottom.Json());
	return layout.Json();
}
//! end

//! hello-bind
// After every open: a new panel has new widgets.
void Bind(ui::WidgetHandle panel) {
	Shell.Bind(Gui, panel); // the close button sends "Close", which the group handles
	Bottom.Bind(Gui, panel);
	Greeting.Bind(Gui, panel);
	Greeting.Set(Gui, "Hello");
}
//! end

//! hello-click
// Every click arrives here, with the name of the control as the command.
auto __cdecl OnClick(const D2RL::PluginContext*, const D2RL::SharedEvents::UiMessageEvent* event, void*) noexcept -> D2RL::SharedEvents::UiMessageAction {
	using D2RL::SharedEvents::UiMessageAction;
	if (event->target == nullptr || event->command == nullptr || std::strcmp(event->target, Target) != 0) return UiMessageAction::Continue;
	const std::string_view command = event->command;
	if (command == "Greet") Greeting.Set(Gui, "Hello, " + std::to_string(++Greeted) + " times");
	else (void)Group->OnCommand(command); // "Close"
	return UiMessageAction::Consume;
}
//! end

}

auto LoadHello(const Services& services, std::function<void()> closed) -> bool {
	Closed                                       = std::move(closed);
	const D2RL::PluginContext*       context     = services.context;
	//! hello-services
	// In D2RLoaderLoadPlugin: ask D2RLoader for the services.
	const D2RL::PanelService*       panels  = nullptr;
	const D2RL::ThreadService*      threads = nullptr;
	const D2RL::SharedEventService* events  = nullptr;
	if (context->QueryService(&panels) != D2RL::ServiceQueryResult::Success || context->QueryService(&threads) != D2RL::ServiceQueryResult::Success
	    || context->QueryService(&events) != D2RL::ServiceQueryResult::Success) {
		return false;
	}
	//! end

	//! hello-register
	Gui       = { context, services.widgets, Target };
	Scrolling = services.scrolling;
	Shell.Load(context, services.resources, PluginId, *Scrolling); // before the group builds the layout

	std::vector<ui::PanelView> views { {
		.id     = "Hello",
		.name   = "shimizoki-d2rlui/Hello",                                    // plugin ID and id
		.path   = "data/global/ui/layouts/shimizoki-d2rlui/Hellohd.json",
		.layout = Layout,
		.bind   = [](ui::WidgetHandle panel, bool) { Bind(panel); },
		.frame  = [] { Scrolling->Frame(); },                                  // in every UI update
		.closed = [] {
			Shell.Closed();
			if (Closed) Closed(); // only D2RLUI needs this: it opens its guide again
		},
	} };
	// Nothing here needs Apply. See the Apply page for changes that do.
	const ui::PanelChanges none { .has = [](bool) { return false; }, .apply = [] {}, .discard = [](bool) {}, .ask = [](bool) {} };
	Group.emplace(std::move(views), none, Changed);
	if (!Group->Register(Gui, { .panels = panels, .threads = threads, .resources = services.resources, .inGame = []() noexcept { return false; } })) return false;

	const D2RL::SharedEvents::UiMessageListener listener { .structSize = D2RL::SharedEvents::UiMessageListenerSize, .callback = OnClick };
	D2RL::SharedEvents::ListenerHandle          handle = D2RL::SharedEvents::InvalidHandle;
	if (events->registerUiMessageListener(context, &listener, &handle) != D2RL::SharedEvents::Result::Success) return false;
	//! end
	return true;
}

//! hello-open
// For a button, a hotkey or a console command. Toggle() opens the first view, or closes what is open.
void OpenHello() {
	if (Group) (void)Group->Toggle();
}
//! end

}
