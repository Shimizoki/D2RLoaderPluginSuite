// Windows, whole panels, tabs and footers. A code block in the guide is the lines between "//! name" and "//! end" here
// (the panel shell shows the code of samples/panel_shell.cpp).
#include "pages.hpp"

#include <d2rl_ui/act_tabs.hpp>
#include <d2rl_ui/border_sprites.hpp>
#include <d2rl_ui/footer.hpp>
#include <d2rl_ui/picture.hpp>
#include <d2rl_ui/tab_list.hpp>
#include <d2rl_ui/window.hpp>

#include <array>

namespace d2rlui {

namespace {

// ---- ui::WindowImage and ui::Windows

//! window-default
ui::WindowImage Basic { "Basic", { 0, 0, 760, 360 }, ui::frames::ModalXl, 1 }; // name, box, frame style, seed
//! end
//! window-style
ui::WindowImage Menu { "Menu", { 0, 0, 760, 360 }, ui::frames::Options, 1 };
//! end
//! window-seed
ui::WindowImage Worn { "Worn", { 0, 0, 760, 360 }, ui::frames::ModalXl, 7 };
//! end
//! window-size
ui::WindowImage Big { "Big", { 0, 0, 1100, 500 }, ui::frames::ModalXl, 1 };
//! end

auto WindowDemo(ui::WindowImage& window, int height) -> Demo { return DemoOf(height, window); }

//! window-live
ui::Windows Frames { ui::frames::ModalXl };                                     // builds windows of one style
ui::Picture Live { "Live", { 0, 110, 760, 360 }, R"(PANEL\Modals\modal_bg_xl)" }; // shows one. The file is a stand-in
ui::Button  Again { "Again", "New damage", { 0, 0 }, ui::SmallButton };
uint32_t    Seed = 1;

void ShowWindow(const ui::Ui& gui) {
	const std::string sprite = Frames.Sprite(760, 360, Seed); // width, height, seed. Empty if it cannot be built
	if (!sprite.empty()) Live.Set(gui, sprite, { 0, 110, 760, 360 });
}
//! end

auto WindowGuide(const Services& services) -> Page {
	//! window-load
	(void)Basic.Load(services.context, services.resources, PluginId); // once, when the plugin loads
	//! end
	for (ui::WindowImage* each : { &Menu, &Worn, &Big }) (void)each->Load(services.context, services.resources, PluginId);
	//! window-live
	(void)Frames.Load(services.context, services.resources, PluginId); // once, when the plugin loads
	//! end

	Guide guide { services, "Windows", "ui::WindowImage and ui::Windows", L"SOURCE_PANELS" };
	guide.Text("A window of any size in a frame of the game: the background of a popup or a dialog of your own.\nWindowImage is a window that stays the same. Windows builds new ones while the panel is open. Header: <d2rl_ui/window.hpp>.\nFor a whole panel with a title and a close button, use ui::PanelShell.")
	    .Params({
	        { "name", "Unique on the panel." },
	        { "box", "{ x, y, width, height }. At least twice the corners of the style." },
	        { "style", "A ui::frames style: ModalXl, Options, their NoTitle, OneSlot and TwoSlots forms." },
	        { "seed", "Of the damage on the frame: another number, another wear." },
	    });
	guide.Section("Use a WindowImage").Text("Declare it, load it once, put it in the layout first (content goes on top of it), and bind it after every open.");
	Demo used = WindowDemo(Basic, 360);
	used.json = [] {
		//! window-json
		return std::vector<std::string> { Basic.Json(), ui::TextBox("BasicText", { 0, 150, 760, 60 }, "Your content", { "$FontColorWhite", "$MediumFontSize", "center" }) };
		//! end
	};
	used.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		//! window-bind
		Basic.Bind(gui, panel);
		//! end
	};
	guide.Code("window-default").Code("window-load").Code("window-json").Code("window-bind").Run(std::move(used));

	guide.Section("Change a parameter");
	guide.Example("style", "window-style", WindowDemo(Menu, 360));
	guide.Example("seed", "window-seed", WindowDemo(Worn, 360));
	guide.Example("box", "window-size", WindowDemo(Big, 500));

	Demo live;
	live.height = 470;
	live.json   = [] { return std::vector<std::string> { Again.Json(), Live.Json() }; };
	live.bind   = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		//! window-live-bind
		Again.Bind(gui, panel);
		Live.Bind(gui, panel);
		ShowWindow(gui);
		//! end
	};
	live.command = [](const ui::Ui& gui, std::string_view command) {
		//! window-live-bind
		if (command != "Again") return false;
		++Seed;
		ShowWindow(gui);
		return true;
		//! end
	};
	guide.Section("A window that changes: ui::Windows").Code("window-live").Code("window-live-bind").Run(std::move(live));

	static ui::Button Open { Go("WindowsSample"), "Playground", { 0, 0 }, ui::SmallButton };
	guide.Section("Button slots and every style").Text("The playground has every style and size, and button slots along the top edge (ui::SlotButton).").Run(DemoOf(ui::SmallButton.height, Open));
	return guide.Page();
}

// ---- ui::PanelShell: the code is that of the sample panels

std::vector<ui::Button> Opens;

auto ShellGuide(const Services& services) -> Page {
	Guide guide { services, "PanelShell", "ui::PanelShell", L"SOURCE_SHELL" };
	guide.Text("A whole panel as the game's own: frame, title, close and back, and places for tabs, body and footer.\nHeader: <d2rl_ui/shell.hpp>.")
	    .Params({
	        { "spec", "ui::shell::Side(width) for a side panel, or Dialog(width, height, y)." },
	        { "title", "Text or a string reference." },
	        { "tabs", "Keeps room for a ui::TabList in TabRow()." },
	        { "back, actions", "A button in the top left slot, and slots left of the close button (ActionSlot)." },
	        { "footer", "The height of the buttons of a ui::Footer, in FooterBox()." },
	        { "border, seed", "ui::shell::Border::Default, Gold or None; the damage of a built frame." },
	    });
	guide.Section("The settings of the four samples").Code("shell-setups");
	guide.Section("Use").Text("Make it and load it once:").Code("shell-make").Code("shell-load").Text("Layout: everything behind your content comes from it.").Code("shell-layout").Text("A page for each tab. Only that of the chosen tab is on the screen:").Code("shell-pages").Code("shell-page-json").Text("After every open, and on close:").Code("shell-bind").Code("shell-closed");

	guide.Section("A body that scrolls").Text("For content that can be higher than the panel, for example in a longer language: ui::ScrollArea.\nThe title, tabs and footer stay. A panel that fits has no scrollbar, and looks as without one.\nMake them, and add the area for the wheel once:").Code("shell-scroll-make").Code("shell-scroll-load").Text("Layout, after every open, in every update, and on close:").Code("shell-scroll-layout").Code("shell-scroll-bind").Code("shell-scroll-frame").Code("shell-scroll-closed");

	guide.Section("Open a sample").Text("Picture: Side(), the waypoint picture of the game, with tabs.\nStash: a built frame, Side(height), with a gold border, five tabs, a back button and an action.\nDialog: Dialog(width, height), any size, without tabs and with a footer.\nScrolling: a form that is higher than its dialog.");
	constexpr const char* Names[] { "Picture", "Stash", "Dialog", "Scrolling" };
	Opens.clear();
	Opens.reserve(std::size(Names));
	Demo demo;
	for (int i = 0; i < static_cast<int>(std::size(Names)); ++i) Opens.emplace_back(Go("Shell" + std::to_string(i + 1)), Names[i], ui::Position { i * 390, 0 }, ui::SmallButton);
	demo.height = 100;
	demo.json   = [] {
		std::vector<std::string> json;
		for (const ui::Button& button : Opens) json.push_back(button.Json());
		return json;
	};
	demo.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		for (ui::Button& button : Opens) button.Bind(gui, panel);
	};
	guide.Run(std::move(demo));
	return guide.Page();
}

// ---- ui::TabList and ui::ActTabs

//! tabs-make
ui::TabSprites Art; // one for all tab lists
ui::TabList    Three { "Three", { "Personal", "Shared", "Gems" }, 0, 0, 865 }; // name, texts, x, y, width
//! end
//! tabs-two
ui::TabList Two { "Two", { "Equipment", "Items" }, 0, 0, 865 };
//! end
//! tabs-low
ui::TabList Low { "Low", { "Personal", "Shared", "Gems", "Materials", "Runes" }, 0, 0, 865, 44 }; // height
//! end
ui::TabList Locked { "Locked", { "One", "Two", "Three" }, 0, 0, 865 };

constexpr ui::Box Around { 0, 0, 865, 260 };
constexpr ui::Box Inner = ui::Inside(ui::BorderStyle::Stone, Around);
constexpr ui::Box Panel { Inner.x, Inner.y + ui::TabArt::Height - 1, Inner.width, Inner.height - ui::TabArt::Height + 1 };

ui::BorderSprites Borders;
ui::TabList       Paged { "Paged", { "I", "II" }, Inner.x, Inner.y, Inner.width };

constexpr ui::Box SwapAround { 0, 0, 665, 260 };
constexpr ui::Box SwapInner = ui::Inside(ui::BorderStyle::Gold, SwapAround);
constexpr ui::Box SwapPanel { SwapInner.x, SwapInner.y + ui::TabArt::Height - 1, SwapInner.width, SwapInner.height - ui::TabArt::Height + 1 };
ui::TabList       Swap { "Swap", { "I", "II" }, SwapInner.x, SwapInner.y, SwapInner.width };

ui::ActTabs Acts { { 0, 0 } };
int         Act = 1;

auto TabDemo(ui::TabList& tabs, int height) -> Demo {
	Demo demo;
	demo.height = height;
	demo.json   = [&tabs] {
		return std::vector<std::string> { tabs.Json(Art) };
	};
	demo.bind = [&tabs](const ui::Ui& gui, ui::WidgetHandle panel) {
		(void)Art.Make();
		tabs.Bind(gui, panel);
	};
	demo.command = [&tabs](const ui::Ui& gui, std::string_view command) {
		return tabs.OnCommand(gui, command).has_value();
	};
	return demo;
}

auto TabGuide(const Services& services) -> Page {
	for (const ui::TabList* tabs : { &Three, &Two, &Low, &Locked, &Paged, &Swap }) {
		//! tabs-load
		tabs->AddSprites(Art); // every list first
		//! end
	}
	//! tabs-load
	(void)Art.Load(services.context, services.resources, PluginId); // then once
	//! end
	//! tabs-page-load
	Paged.SetPanel(Panel);
	Borders.Add(ui::BorderStyle::Stone, Around);
	Borders.Add(ui::BorderStyle::Gold, Panel);
	Swap.SetPanel(SwapPanel);
	Borders.Add(ui::BorderStyle::Gold, SwapAround);
	Borders.Add(ui::BorderStyle::Inlay, SwapPanel);
	(void)Borders.Load(services.context, services.resources, PluginId); // after every Add
	//! end
	Acts.Load(services.context, services.resources, PluginId);

	Guide guide { services, "Tabs", "ui::TabList and ui::ActTabs", L"SOURCE_PANELS" };
	guide.Text("Tabs of any count and width, with or without pages. Headers: <d2rl_ui/tab_list.hpp>, <d2rl_ui/act_tabs.hpp>.\nThe shoulder buttons of a controller step through tabs with TabList::Step (ui::Bumpers).")
	    .Params({
	        { "name", "Unique on the panel." },
	        { "texts", "One for each tab." },
	        { "x, y, width", "Of the row. The tabs share the width." },
	        { "height", "ui::TabArt::Height by default." },
	    });
	guide.Section("Use").Code("tabs-load").Code("tabs-json").Code("tabs-bind").Code("tabs-command");
	guide.Section("Change a parameter");
	Demo three = TabDemo(Three, 70);
	three.json = [] {
		//! tabs-json
		return std::vector<std::string> { Three.Json(Art) };
		//! end
	};
	three.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		//! tabs-bind
		(void)Art.Make(); // only if it did not happen at load
		Three.Bind(gui, panel);
		//! end
	};
	three.command = [](const ui::Ui& gui, std::string_view command) {
		//! tabs-command
		return Three.OnCommand(gui, command).has_value(); // the tab that was chosen
		//! end
	};
	guide.Example("Default: three tabs", "tabs-make", std::move(three));
	guide.Example("Two tabs", "tabs-two", TabDemo(Two, 70));
	guide.Example("height 44", "tabs-low", TabDemo(Low, 60));

	Demo locked = TabDemo(Locked, 70);
	locked.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		(void)Art.Make();
		Locked.Bind(gui, panel);
		//! tabs-state
		Locked.SetEnabled(gui, 1, false); // gray
		Locked.SetShown(gui, 2, false);   // gone
		//! end
	};
	guide.Example("A disabled and a hidden tab", "tabs-state", std::move(locked));

	Demo paged;
	paged.height = Around.height;
	paged.json   = [] {
		//! tabs-page-json
		return std::vector<std::string> {
			Borders.Image(ui::BorderStyle::Stone, "Outer", Around),
			Paged.Json(Art, { Borders.Image(ui::BorderStyle::Gold, "Edge", Panel) }),
			Paged.PageJson(0, { ui::TextBox("PageOne", { 30, 30, 500, 40 }, "The page of tab I") }),
			Paged.PageJson(1, { ui::TextBox("PageTwo", { 30, 30, 500, 40 }, "The page of tab II") }),
		};
		//! end
	};
	paged.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		(void)Art.Make();
		(void)Borders.Make();
		Paged.Bind(gui, panel); // shows the page of the chosen tab
	};
	paged.command = [](const ui::Ui& gui, std::string_view command) { return Paged.OnCommand(gui, command).has_value(); };
	guide.Example("Pages and borders", "tabs-page-load", { .height = 0 });
	guide.Code("tabs-page-json").Run(std::move(paged));

	Demo swap;
	swap.height = SwapAround.height;
	swap.json   = [] {
		//! tabs-swap
		// The weapon swap: gold around everything, and the pages in a stone inlay.
		return std::vector<std::string> {
			Borders.Image(ui::BorderStyle::Gold, "SwapOuter", SwapAround),
			Swap.Json(Art, { Borders.Image(ui::BorderStyle::Inlay, "SwapInlay", SwapPanel) }),
			Swap.PageJson(0, { ui::TextBox("SwapOne", { 30, 30, 500, 40 }, "Weapon set I") }),
			Swap.PageJson(1, { ui::TextBox("SwapTwo", { 30, 30, 500, 40 }, "Weapon set II") }),
		};
		//! end
	};
	swap.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		(void)Art.Make();
		(void)Borders.Make();
		Swap.Bind(gui, panel);
	};
	swap.command = [](const ui::Ui& gui, std::string_view command) { return Swap.OnCommand(gui, command).has_value(); };
	guide.Example("Other border styles", "tabs-swap", std::move(swap));

	Demo acts;
	acts.height = 150;
	acts.json   = [] { return std::vector<std::string> { Acts.Json() }; };
	acts.bind   = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		//! acts
		Acts.Bind(gui, panel);
		Acts.Set(gui, Act); // from 1
		//! end
	};
	acts.command = [](const ui::Ui& gui, std::string_view command) {
		//! acts
		return Acts.OnCommand(gui, command, Act); // changes Act
		//! end
	};
	guide.Section("ui::ActTabs").Text("The five act tabs of the waypoint panel, with their border.");
	guide.Example("Act tabs", "acts", std::move(acts));
	return guide.Page();
}

// ---- ui::Footer

ui::card_art::Source Source;

//! footer-one
ui::Footer One { { 0, 0, 822, ui::SmallButton.height }, ui::SmallButton, { { "Back1", "Back" } } };
//! end
//! footer-two
ui::Footer Pair { { 0, 0, 822, ui::SmallButton.height }, ui::SmallButton, { { "Save2", "Save" }, { "Back2", "Back" } } };
//! end
//! footer-long
// The words are given so that Fit can measure them. The rows go up from the bottom of the box.
ui::Footer Long { { 0, 270, 822, ui::SmallButton.height }, ui::SmallButton,
	{ { "A3", "Alle Änderungen übernehmen", "Alle Änderungen übernehmen" },
	    { "B3", "Auf Standardwerte zurücksetzen", "Auf Standardwerte zurücksetzen" },
	    { "C3", "Änderungen verwerfen", "Änderungen verwerfen" } } };
//! end
//! footer-art
ui::Footer Larger { { 0, 0, 1600, ui::OptionsButton.height }, ui::OptionsButton, { { "Apply4", "Apply" }, { "Discard4", "Discard" } } };
//! end
ui::Footer Some { { 0, 0, 822, ui::SmallButton.height }, ui::SmallButton, { { "Save5", "Save" }, { "Back5", "Back" } } };

auto FooterDemo(ui::Footer& footer, int height) -> Demo {
	Demo demo    = DemoOf(height, footer);
	demo.command = [](const ui::Ui&, std::string_view command) { return command.ends_with('1') || command.ends_with('2') || command.ends_with('3') || command.ends_with('4') || command.ends_with('5'); };
	return demo;
}

auto FooterGuide(const Services& services) -> Page {
	Source = { services.context, services.resources, PluginId };
	Guide guide { services, "Footer", "ui::Footer", L"SOURCE_PANELS" };
	guide.Text("The row of bottom buttons: one width for all, centered, the main button first. A click is the button's name.\nHeader: <d2rl_ui/footer.hpp>. In a PanelShell, use PanelShell::FooterBox().")
	    .Params({
	        { "room", "The box for the bottom row." },
	        { "style", "A ui::ButtonStyle." },
	        { "buttons", "{ name, label, words }. words, if given, are measured by Fit()." },
	    });
	guide.Example("One button", "footer-one", FooterDemo(One, 100));
	guide.Example("Two buttons", "footer-two", FooterDemo(Pair, 100));
	guide.Example("Long words", "footer-long", { .height = 0 });
	Demo longer = FooterDemo(Long, 270 + ui::SmallButton.height);
	longer.json = [] {
		//! footer-fit
		// In the layout: Fit reads the art of the game. It makes the buttons narrower, and more rows if it must.
		Long.Fit(Source, d2rl_ui::button_art::Small);
		return std::vector<std::string> { Long.Json() };
		//! end
	};
	guide.Code("footer-fit").Run(std::move(longer));
	guide.Example("Another button art", "footer-art", FooterDemo(Larger, 124));

	Demo some = FooterDemo(Some, 100);
	some.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		Some.Bind(gui, panel);
		//! footer-off
		Some.SetEnabled(gui, "Save5", false); // by name
		//! end
	};
	guide.Example("A disabled button", "footer-off", std::move(some));
	return guide.Page();
}

}

auto PanelPages(const Services& services) -> std::vector<Page> {
	std::vector<Page> pages;
	pages.push_back(WindowGuide(services));
	pages.push_back(ShellGuide(services));
	pages.push_back(TabGuide(services));
	pages.push_back(FooterGuide(services));
	return pages;
}

}
