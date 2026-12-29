#include "text_view.hpp"

#include <array>

namespace ui = d2rl_ui;

namespace text_view {

namespace {

constexpr char Long[]  = "Todas las pociones de utilidad y otras cosas";
constexpr char Items[] = "Todos los tipos de monstruo";

constexpr int LabelX = -1060;
constexpr int TestX  = -560;
constexpr int Narrow = 360;
constexpr int FirstY = -470;
constexpr int Step   = 100;

// The style of a setting label, without wrapping.
constexpr const char* Style = R"({"fontColor":"$FontColorLightGold","pointSize":"$MediumFontSize","spacing":"$ReducedSpacing","alignment":{"h":"left","v":"center"}})";

auto RowY(int row) -> int { return FirstY + row * Step; }

// A frame behind a test, as wide as its box, to see where the text should end.
auto Edge(const std::string& name, int row) -> std::string {
	return ui::Element("RectangleWidget", name, ui::Fields(ui::Box { TestX, RowY(row), Narrow, 56 }).Raw("color", "[0.3,0.25,0.15,0.6]"));
}

auto Note(const std::string& name, int row, const char* text) -> std::string {
	return ui::TextBox(name, { LabelX, RowY(row), 480, 56 }, text, { "$FontColorWhite", "$SmallFontSize", "left" });
}

auto Text(const std::string& name, int row, const char* text, bool ellipsis, bool tooltip) -> std::string {
	ui::Fields fields(ui::Box { TestX, RowY(row), Narrow, 56 });
	fields.Text("text", text).Raw("style", Style);
	if (ellipsis) fields.Bool("truncateWithEllipsis", true);
	if (tooltip) fields.Tooltip(Long);
	return ui::Element("TextBoxWidget", name, fields);
}

// The closed dropdown shows its text in `color`. The open list is one shared panel of the game.
auto Fields(int row, const char* color) -> ui::Fields {
	ui::Fields fields(ui::Box { TestX, RowY(row), Narrow, 56 });
	fields.Raw("background/rect", ui::Fields::Json({ 0, 0, Narrow, 56 }))
	    .Raw("background/leftCapOffset", R"({"x":0,"y":0})")
	    .Raw("background/rightCapOffset", R"({"x":0,"y":0})")
	    .Int("pressedFrame", 1)
	    .Int("disabledFrame", 2)
	    .Int("hoveredFrame", 3)
	    .Raw("textMargin", R"({"left":24,"right":70})")
	    .Raw("textColor", color)
	    .Raw("states", "[" + ui::Quote(Items) + R"(,"Todos"])");
	return fields;
}

constexpr const char* ListText = R"({"pointSize":"$MediumFontSize","spacing":"$ReducedSpacing","alignment":{"h":"center","v":"center"}})";
constexpr const char* OneLine  = R"({"pointSize":"$MediumFontSize","spacing":"$ReducedSpacing","alignment":{"h":"center","v":"center"},"options":{"lineWrap":false}})";
constexpr const char* Gold     = R"("$FontColorLightGold")";

// way 0: as the plugins have it. 1: ellipsis, no wrap. 2: ellipsis, text box one line high. 3: both. 4: its own text is invisible.
auto Dropdown(const std::string& name, int row, int way) -> std::string {
	ui::Fields fields = Fields(row, way == 4 ? "[0,0,0,0]" : Gold);
	fields.Raw("text/style", way == 1 || way == 3 ? OneLine : ListText);
	if (way >= 1 && way <= 3) fields.Bool("text/truncateWithEllipsis", true);
	if (way == 2 || way == 3) fields.Raw("text/rect", R"({"y":8,"height":40})");
	return ui::Element("DropdownListWidget", name, fields);
}

// A text box over the closed dropdown of way 4, between its left edge and its arrow.
auto Over(int row) -> std::string {
	ui::Fields fields(ui::Box { TestX + 24, RowY(row), Narrow - 94, 56 });
	fields.Text("text", Items).Raw("style", ListText).Bool("truncateWithEllipsis", true);
	return ui::Element("TextBoxWidget", "DropText", fields);
}

ui::Label Set { "SetAtRunTime" };

}

auto Layout(const char* panelName) -> std::string {
	ui::PanelLayout layout { panelName, "Close", { -1120, -620, 2240, 1240 } };
	layout.Add(ui::Element("RectangleWidget", "Back", ui::Fields(ui::Box { -1120, -620, 2240, 1240 }).Raw("color", "[0.02,0.02,0.02,0.97]")));
	layout.Add(ui::TextBox("Heading", { -1060, -600, 1600, 60 }, "Long text: which rows end in ... on one line and show the whole text on hover?", ui::TitleStyle));

	const std::array<const char*, 10> notes { "1: plain", "2: ellipsis", "3: ellipsis, hover on the text", "4: ellipsis, hover button over it", "5: ellipsis, text set by code",
		"6: dropdown, plain", "7: dropdown, no wrap", "8: dropdown, one line high", "9: dropdown, both", "10: dropdown, text box over it" };
	for (int row = 0; row < static_cast<int>(notes.size()); ++row) {
		layout.Add(Note("Note" + std::to_string(row), row, notes[static_cast<size_t>(row)]));
		if (row < 5) layout.Add(Edge("Edge" + std::to_string(row), row));
	}
	layout.Add(Text("Plain", 0, Long, false, false));
	layout.Add(Text("Cut", 1, Long, true, false));
	layout.Add(Text("CutHover", 2, Long, true, true));
	layout.Add(Text("CutUnder", 3, Long, true, false));
	// A button without a picture, to see whether it takes the mouse and stays invisible.
	ui::Fields over(ui::Box { TestX, RowY(3), Narrow, 56 });
	over.Tooltip(Long);
	layout.Add(ui::Element("ButtonWidget", "Over", over));
	layout.Add(Text("SetAtRunTime", 4, "", true, false));
	// The lowest first, so that an open list is above the ones below it.
	for (int way = 4; way >= 0; --way) layout.Add(Dropdown("Drop" + std::to_string(way), 5 + way, way));
	layout.Add(Over(9));

	layout.Add(ui::Button("TextBack", "Back", { -1100, 550, ui::theme::ButtonScale }, ui::SmallButton).Json());
	layout.Add(ui::CloseButton("Close", { 1025, -610 }).Json());
	return layout.Json();
}

void Bind(const ui::Ui& gui, ui::WidgetHandle panel) {
	Set.Bind(gui, panel);
	Set.Set(gui, Long);
	(void)gui.Connect(panel, "TextBack");
	(void)gui.Connect(panel, "Close");
}

}
