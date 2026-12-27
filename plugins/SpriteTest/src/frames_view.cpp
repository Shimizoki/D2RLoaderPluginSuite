#include "frames_view.hpp"

#include <vector>

namespace ui = d2rl_ui;

namespace frames_view {

namespace {

// A border starts at the last row of the tabs, so that its top line is where the chosen tab has its own.
constexpr int Overlap = ui::TabArt::Height - 1;

// The waypoint panel: stone around everything, and a gold border around the pages.
constexpr ui::Box WayAt { -432, -385, 865, 440 };
constexpr ui::Box WayTabs = ui::Inside(ui::BorderStyle::Stone, WayAt);
constexpr ui::Box WayPanel { WayTabs.x, WayTabs.y + Overlap, WayTabs.width, WayTabs.height - Overlap };

// The weapon swap: gold around everything, and pages in a stone inlay.
constexpr ui::Box SwapAt { -332, 75, 665, 330 };
constexpr ui::Box SwapTabs = ui::Inside(ui::BorderStyle::Gold, SwapAt);
constexpr ui::Box SwapPanel { SwapTabs.x, SwapTabs.y + Overlap, SwapTabs.width, SwapTabs.height - Overlap };

ui::TabList Way { "Way", { "I", "II", "III", "IV", "V" }, WayTabs.x, WayTabs.y, WayTabs.width };
ui::TabList Swap { "Swap", { "I", "II" }, SwapTabs.x, SwapTabs.y, SwapTabs.width };

ui::TabSprites    Tabs;
ui::BorderSprites Borders;

// A line of text in the middle of a page, and one near its lower edge to show how far the page goes.
auto Page(const std::string& name, const ui::Box& panel, const std::string& text) -> std::vector<std::string> {
	return { ui::TextBox(name + "Middle", { 0, panel.height / 2 - 20, panel.width, 40 }, text, { "$FontColorWhite", "$MediumFontSize", "center" }),
		ui::TextBox(name + "Bottom", { 0, panel.height - 50, panel.width, 40 }, "bottom of the panel", { "$FontColorGrey", "$SmallFontSize", "center" }) };
}

}

auto Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) -> bool {
	Way.SetPanel(WayPanel);
	Swap.SetPanel(SwapPanel);
	Way.AddSprites(Tabs);
	Swap.AddSprites(Tabs);
	Borders.Add(ui::BorderStyle::Stone, WayAt);
	Borders.Add(ui::BorderStyle::Gold, WayPanel);
	Borders.Add(ui::BorderStyle::Gold, SwapAt);
	Borders.Add(ui::BorderStyle::Inlay, SwapPanel);
	return Tabs.Load(context, resources, pluginId) && Borders.Load(context, resources, pluginId);
}

auto Layout(const char* panelName) -> std::string {
	ui::PanelLayout layout { panelName, "Close", { -520, -470, 1040, 940 } };
	layout.Add(ui::Element("RectangleWidget", "Back", ui::Fields(ui::Box { -520, -470, 1040, 940 }).Raw("color", "[0.02,0.02,0.02,0.97]")));
	layout.Add(ui::TextBox("Heading", { -432, -450, 865, 60 }, "Framed tabs", ui::TitleStyle));

	// The outer borders before the tabs, and the borders of the panels with them (TabList::Json).
	layout.Add(Borders.Image(ui::BorderStyle::Stone, "WayStone", WayAt));
	layout.Add(Borders.Image(ui::BorderStyle::Gold, "SwapOuter", SwapAt));
	layout.Add(Way.Json(Tabs, { Borders.Image(ui::BorderStyle::Gold, "WayBorder", WayPanel) }));
	layout.Add(Swap.Json(Tabs, { Borders.Image(ui::BorderStyle::Inlay, "SwapInlay", SwapPanel) }));

	const char* acts[] { "I", "II", "III", "IV", "V" };
	for (size_t i = 0; i < 5; ++i) layout.Add(Way.PageJson(i, Page("WayPage" + std::to_string(i), WayPanel, std::string("The waypoints of act ") + acts[i])));
	for (size_t i = 0; i < 2; ++i) layout.Add(Swap.PageJson(i, Page("SwapPage" + std::to_string(i), SwapPanel, i == 0 ? "Weapon set I" : "Weapon set II")));

	layout.Add(ui::Button("FramesBack", "Back", { -183, 420 }, ui::SmallButton).Json());
	layout.Add(ui::CloseButton("Close", { 430, -460 }).Json());
	return layout.Json();
}

void Bind(const ui::Ui& gui, ui::WidgetHandle panel) {
	(void)Tabs.Make(); // only if it did not happen at startup
	(void)Borders.Make();
	Way.Bind(gui, panel);
	Swap.Bind(gui, panel);
	(void)gui.Connect(panel, "FramesBack");
	(void)gui.Connect(panel, "Close");
}

void Step(const ui::Ui& gui, int direction) { (void)Way.Step(gui, direction); }

auto OnCommand(const ui::Ui& gui, std::string_view command) -> bool { return Way.OnCommand(gui, command).has_value() || Swap.OnCommand(gui, command).has_value(); }

}
