#include "text_view.hpp"

#include <array>

namespace ui = d2rl_ui;

namespace text_view {

namespace {

constexpr char Long[]  = "Todas las pociones de utilidad y otras cosas";
// The dropdown grid: each text with each right margin of the closed box.
constexpr std::array<const char*, 4> Items { "Todos los tipos de monstruo", "Monstruos campeones y raros", "Todas las pociones de utilidad", "Mm Ww Mm Ww Mm Ww Mm Ww" };
constexpr std::array<int, 4>         Margins { 65, 70, 75, 80 };
constexpr int                        ColumnStep = 380;
constexpr int                        GridRow    = 6; // the first row of the grid, below its column heads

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

auto Dropdown(int text, int column) -> std::string {
	ui::Fields fields(ui::Box { TestX + column * ColumnStep, RowY(GridRow + text), Narrow, 56 });
	fields.Raw("background/rect", ui::Fields::Json({ 0, 0, Narrow, 56 }))
	    .Raw("background/leftCapOffset", R"({"x":0,"y":0})")
	    .Raw("background/rightCapOffset", R"({"x":0,"y":0})")
	    .Int("pressedFrame", 1)
	    .Int("disabledFrame", 2)
	    .Int("hoveredFrame", 3)
	    .Raw("textMargin", R"({"left":24,"right":)" + std::to_string(Margins[static_cast<size_t>(column)]) + "}")
	    .Raw("text/style", R"({"pointSize":"$MediumFontSize","spacing":"$ReducedSpacing","alignment":{"h":"center","v":"center"}})")
	    .Bool("text/truncateWithEllipsis", true)
	    .Text("textColor", "$FontColorLightGold")
	    .Raw("states", "[" + ui::Quote(Items[static_cast<size_t>(text)]) + R"(,"Todos"])");
	return ui::Element("DropdownListWidget", "Drop" + std::to_string(text) + std::to_string(column), fields);
}

ui::Label Set { "SetAtRunTime" };

}

auto Layout(const char* panelName) -> std::string {
	ui::PanelLayout layout { panelName, "Close", { -1120, -620, 2240, 1240 } };
	layout.Add(ui::Element("RectangleWidget", "Back", ui::Fields(ui::Box { -1120, -620, 2240, 1240 }).Raw("color", "[0.02,0.02,0.02,0.97]")));
	layout.Add(ui::TextBox("Heading", { -1060, -600, 1600, 60 }, "Long text: which rows end in ... on one line and show the whole text on hover?", ui::TitleStyle));

	const std::array<const char*, 5> notes { "1: plain", "2: ellipsis", "3: ellipsis, hover on the text", "4: ellipsis, hover button over it", "5: ellipsis, text set by code" };
	for (int row = 0; row < static_cast<int>(notes.size()); ++row) {
		layout.Add(Note("Note" + std::to_string(row), row, notes[static_cast<size_t>(row)]));
		layout.Add(Edge("Edge" + std::to_string(row), row));
	}
	layout.Add(Note("GridNote", GridRow - 1, "Dropdowns, right margin:"));
	for (int column = 0; column < static_cast<int>(Margins.size()); ++column) {
		layout.Add(ui::TextBox("Head" + std::to_string(column), { TestX + column * ColumnStep, RowY(GridRow - 1), Narrow, 56 }, std::to_string(Margins[static_cast<size_t>(column)]).c_str(), { "$FontColorWhite", "$SmallFontSize", "center" }));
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
	for (int text = static_cast<int>(Items.size()) - 1; text >= 0; --text) {
		for (int column = 0; column < static_cast<int>(Margins.size()); ++column) layout.Add(Dropdown(text, column));
	}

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
