#include "tabs_view.hpp"

#include <array>

namespace ui = d2rl_ui;

namespace tabs_view {

namespace {

constexpr int StripX = -432, StripWidth = 865; // five tabs of the game without a scale

struct Strip {
	const char* caption;
	int         y, height;
	ui::TabList tabs;
};

auto MakeStrip(const char* name, const char* caption, int y, std::vector<std::string> texts, int height = ui::TabArt::Height) -> Strip {
	return { caption, y, height, { name, std::move(texts), StripX, y, StripWidth, height } };
}

std::array Strips {
	MakeStrip("Five", "5 tabs, changed by the buttons below", -330, { "I", "II", "III", "IV", "V" }),
	MakeStrip("Two", "2 tabs", -200, { "Equipment (520)", "Items (112)" }),
	MakeStrip("Three", "3 tabs, the last one disabled", -70, { "Personal", "Shared", "Locked" }),
	MakeStrip("Low", "5 tabs, 44 high", 60, { "Personal", "Shared", "Gems", "Materials", "Runes" }, 44),
};

// The tabs of the game, to compare with the first row.
ui::TabStrip Original {
	{ { "Original0", "I" }, { "Original1", "II" }, { "Original2", "III" }, { "Original3", "IV" }, { "Original4", "V" } },
	{ StripX, 330 },
};

ui::Button Hide { "TabsHide", "Hide tab", { -400, 180, 0.7F }, ui::SmallButton };
ui::Button Disable { "TabsDisable", "Disable III", { -128, 180, 0.7F }, ui::SmallButton };
ui::Button Rename { "TabsRename", "Rename", { 144, 180, 0.7F }, ui::SmallButton };

ui::TabSprites Sprites;
bool           Disabled = false;
int            Found    = 0; // by the renames

auto Caption(const std::string& name, int y, const char* text) -> std::string {
	return ui::TextBox(name, { StripX, y, StripWidth, 36 }, text, { "$FontColorWhite", "$SmallFontSize", "center" });
}

// Hides the chosen tab of the first row, and shows all again when one is left.
void HideOne(const ui::Ui& gui) {
	static int hidden = 0;
	ui::TabList& tabs  = Strips[0].tabs;
	if (hidden < 4 && tabs.Chosen()) {
		tabs.SetShown(gui, *tabs.Chosen(), false);
		++hidden;
		return;
	}
	for (size_t i = 0; i < 5; ++i) tabs.SetShown(gui, i, true);
	hidden = 0;
}

}

auto Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) -> bool {
	Strips[2].tabs.SetEnabled({}, 2, false); // the panel does not exist yet, so only the state changes
	for (const Strip& strip : Strips) strip.tabs.AddSprites(Sprites);
	return Sprites.Load(context, resources, pluginId);
}

auto Layout(const char* panelName) -> std::string {
	ui::PanelLayout layout { panelName, "Close", { -520, -470, 1040, 940 } };
	layout.Add(ui::Element("RectangleWidget", "Back", ui::Fields(ui::Box { -520, -470, 1040, 940 }).Raw("color", "[0.02,0.02,0.02,0.97]")));
	layout.Add(ui::TextBox("Heading", { -432, -450, 865, 60 }, "Tabs", ui::TitleStyle));

	for (size_t i = 0; i < Strips.size(); ++i) {
		const Strip&      strip = Strips[i];
		const std::string row   = std::to_string(i);
		layout.Add(Caption("Caption" + row, strip.y - 40, strip.caption));
		// Stands for the border of the panel below the tabs, which closes the inactive ones.
		layout.Add(strip.tabs.Json(Sprites, { ui::Element("RectangleWidget", "Line" + row, ui::Fields(ui::Box { StripX, strip.y + strip.height - 1, StripWidth, 2 }).Raw("color", "[0.45,0.36,0.18,0.9]")) }));
	}
	layout.Add(Hide.Json());
	layout.Add(Disable.Json());
	layout.Add(Rename.Json());
	layout.Add(Caption("CaptionOriginal", 290, "The tabs of the game, for comparison"));
	layout.Add(Original.Json(0));
	layout.Add(ui::Button("TabsBack", "Back", { -380, 420 }, ui::SmallButton).Json());
	layout.Add(ui::Button("ToFrames", "Panels", { 14, 420 }, ui::SmallButton).Json());
	layout.Add(ui::CloseButton("Close", { 430, -460 }).Json());
	return layout.Json();
}

void Bind(const ui::Ui& gui, ui::WidgetHandle panel) {
	(void)Sprites.Make(); // only if it did not happen at startup
	for (Strip& strip : Strips) strip.tabs.Bind(gui, panel);
	Hide.Bind(gui, panel);
	Disable.Bind(gui, panel);
	Rename.Bind(gui, panel);
	(void)gui.Connect(panel, "TabsBack");
	(void)gui.Connect(panel, "ToFrames");
	(void)gui.Connect(panel, "Close");
}

void Step(const ui::Ui& gui, int direction) { (void)Strips[0].tabs.Step(gui, direction); }

auto OnCommand(const ui::Ui& gui, std::string_view command) -> bool {
	for (Strip& strip : Strips) {
		if (strip.tabs.OnCommand(gui, command)) return true;
	}
	if (command == "TabsHide") {
		HideOne(gui);
	} else if (command == "TabsDisable") {
		Disabled = !Disabled;
		Strips[0].tabs.SetEnabled(gui, 2, !Disabled);
	} else if (command == "TabsRename") {
		++Found;
		Strips[1].tabs.SetText(gui, 0, "Equipment (" + std::to_string(520 + Found) + ")");
		Strips[1].tabs.SetText(gui, 1, "Items (" + std::to_string(112 + Found) + ")");
	} else {
		return command.starts_with("Original"); // only to look at
	}
	return true;
}

}
