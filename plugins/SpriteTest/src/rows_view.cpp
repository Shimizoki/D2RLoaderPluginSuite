#include "rows_view.hpp"


namespace ui   = d2rl_ui;
namespace form = d2rl_ui::form;

namespace rows_view {

namespace {

ui::Mouse Mouse;

auto FormatValue(int tenths) -> std::string { return "x" + std::to_string(tenths / 10) + "." + std::to_string(tenths % 10); }

// What the rows of one column change.
struct State {
	bool enabled = true, showButton = true, leading = false, second = false, longRow = false, card = false;
	int  multiplier = 20, choice = 0, clicks = 0;
};

auto Value(bool& value) -> form::Bool { return { [&value] { return value; }, [&value](bool on) { value = on; } }; }
auto Value(int& value) -> form::Int { return { [&value] { return value; }, [&value](int next) { value = next; } }; }

auto MakePage(const char* id, int x, int width, State& s) -> form::Form {
	const auto enabled = [&s] { return s.enabled; };
	return { id, { x, -530, width, 1150 }, {
		form::Section("Section title", {
		    form::Toggle("Enable", "Enable the rows below", Value(s.enabled)).Tooltip("A tooltip on a checkbox."),
		    form::Slider("Multiplier", "Slider", { 10, 100 }, FormatValue, Value(s.multiplier)).Tooltip("A slider with a tooltip.\nIt has two lines.").Enabled(enabled),
		    form::Select("Open", "Select", { "Default", "Keep State", "Current Location" }, Value(s.choice)).Tooltip("A tooltip on a dropdown.").Enabled(enabled),
		    form::Toggle("Show", "Show the button row", Value(s.showButton)),
		    form::Action("Edit", "Button", "Edit", [&s] { ++s.clicks; }).Visible([&s] { return s.showButton; }).Enabled(enabled),
		    form::Value("Clicks", "Button clicks, read only", [&s] { return std::to_string(s.clicks); }),
		    form::Group(2, {
		        form::Toggle("Leading", "Leading", Value(s.leading)),
		        form::Toggle("Second", "Second column", Value(s.second)),
		    }).Enabled(enabled),
		    form::Toggle("Long", "A long label that has to wrap onto a second line when the panel is narrow", Value(s.longRow)),
		    form::Toggle("Card", "Card row", Value(s.card)).Card(),
		}),
	} };
}

State      Narrow, Wide;
form::Form Pages[] { MakePage("A", -1077, 815, Narrow), MakePage("B", -202, 1280, Wide) };
constexpr struct {
	int x, width;
} Columns[] { { -1077, 815 }, { -202, 1280 } };

}

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) {
	for (form::Form& page : Pages) page.Load(context, resources, pluginId);
}

auto Layout(const char* panelName) -> std::string {
	ui::PanelLayout layout { panelName, "Close", { -1120, -620, 2240, 1240 } };
	layout.Add(ui::Element("RectangleWidget", "Back", ui::Fields(ui::Box { -1120, -620, 2240, 1240 }).Raw("color", "[0.02,0.02,0.02,0.97]")));
	for (const auto& column : Columns) layout.Add(ui::TextBox("Heading" + std::to_string(column.width), { column.x, -600, column.width, 60 }, std::to_string(column.width) + " wide", ui::TitleStyle));
	layout.Add(ui::Button("RowsBack", "Back", { -1100, 550, ui::theme::ButtonScale }, ui::SmallButton).Json());
	layout.Add(ui::Button("ToText", "Long text", { -820, 550, ui::theme::ButtonScale }, ui::SmallButton).Json());
	layout.Add(ui::Button("ToScroll", "Scroll", { -540, 550, ui::theme::ButtonScale }, ui::SmallButton).Json());
	layout.Add(ui::CloseButton("Close", { 1025, -610 }).Json());
	for (const form::Form& page : Pages) layout.Add(page.Json());
	return layout.Json();
}

void Bind(const ui::Ui& gui, ui::WidgetHandle panel) {
	for (form::Form& page : Pages) page.Bind(gui, panel);
	(void)gui.Connect(panel, "RowsBack");
	(void)gui.Connect(panel, "ToText");
	(void)gui.Connect(panel, "ToScroll");
	(void)gui.Connect(panel, "Close");
	Mouse.Reset();
}

void Frame(const ui::Ui& gui) {
	Mouse.Update();
	for (form::Form& page : Pages) (void)page.Frame(gui, Mouse);
}

void Closed(const ui::Ui& gui) {
	for (form::Form& page : Pages) page.Closed(gui);
}

auto OnCommand(const ui::Ui& gui, std::string_view command) -> bool {
	for (form::Form& page : Pages) {
		if (page.OnCommand(gui, command)) return true;
	}
	return false;
}

}
