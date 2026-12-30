// Getting started: a panel from nothing. The code is that of samples/hello_panel.cpp, and the hotkey, console command
// and menu gear are those of plugin.cpp.
#include "pages.hpp"

namespace d2rlui {

namespace {

ui::Button OpenIt { "OpenHello", "Open the panel", { 0, 0 } };

}

auto StartPage(const Services& services) -> Page {
	Guide guide { services, "GettingStarted", "Getting started: a panel", L"SOURCE_HELLO" };
	guide.Text("A panel is a layout that D2RLoader opens, controls that bind to it after every open, and a listener for\ntheir clicks. ui::PanelGroup keeps one of its panels open at a time.\nHeaders: <d2rl_ui/panel_group.hpp>, or <d2rl_ui/d2rl_ui.hpp> for all of the library.");

	guide.Section("1. State").Text("One ui::Ui for the plugin, a PanelGroup, the window (ui::PanelShell) and the controls.").Code("hello-state");
	guide.Section("2. Layout").Code("hello-layout");
	guide.Section("3. Bind").Code("hello-bind");
	guide.Section("4. Clicks").Code("hello-click");
	guide.Section("5. Register, when the plugin loads").Code("hello-services").Code("hello-register");
	guide.Section("6. Open it").Code("hello-open");

	Demo demo = DemoOf(ui::OptionsButton.height, OpenIt); // plugin.cpp handles its click
	guide.Run(std::move(demo));

	guide.From(L"SOURCE_PLUGIN");
	guide.Section("A hotkey").Text("The player can change the key in the controls of D2RLoader.").Code("hotkey");
	guide.Section("A console command").Code("console");
	guide.Section("A gear in the menu of I Hate TOMLs").Text("Optional. Header: <d2rl_ui/settings_menu.hpp>.").Code("gear");
	return guide.Page();
}

}
