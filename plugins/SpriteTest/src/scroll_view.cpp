#include "scroll_view.hpp"

#include <array>
#include <memory>
#include <vector>

namespace ui   = d2rl_ui;
namespace form = d2rl_ui::form;

namespace scroll_view {

namespace {

constexpr int LongItems = 200;
constexpr int CardItems = 8;
constexpr int Counts[] { 3, 0, 20 }; // of the third list, one after the other

const D2RL::PluginContext* Context = nullptr;

ui::Mouse       Mouse;
ui::ScrollInput Scrolling;

ui::List Long { "Long", { -1100, -380, 815, 860 }, { .rowHeight = 76, .gap = 6 } };
ui::List Cards { "Cards", { -245, -500, 570, 390 }, { .rowHeight = ui::theme::CardHeight, .gap = 4, .card = true } };
ui::List Small { "Small", { -245, -20, 570, 500 }, { .rowHeight = 56, .gap = 4 } };

ui::ScrollArea Area { "FormArea", { 365, -500, 740, 980 } };

// More items than the popup shows, so that it needs the wheel itself, over the slider arrows of the rows.
auto OverItems() -> std::vector<std::string> {
	std::vector<std::string> items { "A long dropdown over the list" };
	for (int i = 2; i <= 40; ++i) items.push_back("Choice " + std::to_string(i));
	return items;
}

ui::Dropdown Over { "Over", -1100, -500, OverItems(), 600 };
ui::Button   Back { "ScrollBack", "Back", { -1100, 550, ui::theme::ButtonScale }, ui::SmallButton };
ui::Button   Count { "ScrollCount", "Count", { -245, 500, ui::theme::ButtonScale }, ui::SmallButton };
ui::Button   Jump { "ScrollJump", "Item 150", { 40, 500, ui::theme::ButtonScale }, ui::SmallButton };
ui::Label    Clicked { "Clicked" };

std::array<int, LongItems> Values {};
size_t                     CountAt = 0;

// ---- the long list: a text, a slider and a button, placed by flex::Columns

constexpr int ValueWidth = 100; // of the number on the left of a slider

const std::vector<ui::flex::Column> LongColumns { { .least = 150 }, { .width = ValueWidth + 280 }, { .width = 150 } };

struct Slot {
	explicit Slot(int slot, const std::vector<ui::flex::Cell>& cells)
	    : number(std::to_string(slot)), name("LongName" + number), keep("LongKeep" + number, { 16 + cells[1].x + ValueWidth, 20, 0.45F }, { 0, 100 }, [](int value) { return std::to_string(value) + "%"; }, {}, ValueWidth),
	      pick("LongPick" + number, "Pick", { 16 + cells[2].x, 18, 0.4F }, ui::SmallButton) {}
	std::string number;
	ui::Label   name;
	ui::Slider  keep;
	ui::Button  pick;
};

const std::vector<ui::flex::Cell> Cells = ui::flex::Columns(Long.RowWidth() - 32, LongColumns);

auto MakeSlots() -> std::vector<Slot> {
	std::vector<Slot> slots;
	for (int i = 0; i < Long.Slots(); ++i) slots.emplace_back(i, Cells);
	return slots;
}

std::vector<Slot> Rows = MakeSlots();

struct Line {
	explicit Line(const std::string& name) : text(name) {}
	ui::Label text;
};

auto MakeLines(const char* id, int slots) -> std::vector<Line> {
	std::vector<Line> lines;
	for (int i = 0; i < slots; ++i) lines.emplace_back(id + std::to_string(i));
	return lines;
}

std::vector<Line> CardLines  = MakeLines("CardText", Cards.Slots());
std::vector<Line> SmallLines = MakeLines("SmallText", Small.Slots());

// ---- the form in the scroll view

std::array<bool, 8> Flags {};
std::array<int, 6>  Sliders {};
int                 Choice = 0;

auto Flag(size_t i) -> form::Bool { return { [i] { return Flags[i]; }, [i](bool on) { Flags[i] = on; } }; }
auto Int(int& value) -> form::Int { return { [&value] { return value; }, [&value](int next) { value = next; } }; }
auto Percent(int value) -> std::string { return std::to_string(value) + "%"; }

auto MakeForm() -> form::Form {
	const auto slider = [](size_t i) { return form::Slider("S" + std::to_string(i), "Slider " + std::to_string(i + 1), { 0, 100 }, Percent, Int(Sliders[i])); };
	const auto toggle = [](size_t i) { return form::Toggle("T" + std::to_string(i), "Checkbox " + std::to_string(i + 1), Flag(i)).Tooltip("A tooltip in the scroll view."); };
	return { "Scrolled", { 0, 0, Area.ContentWidth(), 980 }, {
		form::Section("Top", { toggle(0), slider(0), slider(1), toggle(1), slider(2) }),
		form::Section("Middle", { form::Select("Pick", "Select", { "Default", "Keep State", "Current Location" }, Int(Choice)), toggle(2), toggle(3), slider(3) }),
		form::Section("Bottom", { slider(4), toggle(4), toggle(5), form::Select("Low", "Select near the end", { "One", "Two", "Three" }, Int(Choice)), slider(5), toggle(6), toggle(7) }),
	} };
}

form::Form Page = MakeForm();

void FillLong(const ui::Ui& gui, int slot, int item) {
	Slot& row = Rows[static_cast<size_t>(slot)];
	row.name.Set(gui, "Item " + std::to_string(item + 1));
	row.keep.Set(gui, Values[static_cast<size_t>(item)]);
}

}

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::InputService* input, const D2RL::WidgetService* widgets, const char* pluginId) {
	Context = context;
	Page.Load(context, resources, pluginId);
	Cards.Load(context, resources, pluginId);
	for (ui::List* list : { &Long, &Cards, &Small }) Scrolling.Add(*list);
	if (!Scrolling.Listen(context, input, widgets)) context->LogWarn("Could not listen to the wheel and the controller.");
}

auto Layout(const char* panelName) -> std::string {
	ui::PanelLayout layout { panelName, "Close", { -1120, -620, 2240, 1240 } };
	layout.Add(ui::WheelSurface({ -1120, -620, 2240, 1240 }));
	layout.Add(ui::Element("RectangleWidget", "Back", ui::Fields(ui::Box { -1120, -620, 2240, 1240 }).Raw("color", "[0.02,0.02,0.02,0.97]")));
	layout.Add(ui::TextBox("Heading", { -1100, -600, 2200, 60 }, "Scroll list and scroll area", ui::TitleStyle));
	layout.Add(ui::TextBox("HeadName", { -1084, -440, 300, 50 }, "Item", { "$FontColorGoldYellow", "$MediumFontSize", "left" }));
	layout.Add(ui::TextBox("HeadKeep", { -1084 + Cells[1].x + ValueWidth, -440, 280, 50 }, "Keep", { "$FontColorGoldYellow", "$MediumFontSize", "center" }));
	layout.Add(Back.Json());
	layout.Add(Count.Json());
	layout.Add(Jump.Json());
	layout.Add(ui::TextBox("Clicked", { -1100, 490, 800, 44 }, "", { "$FontColorWhite", "$SmallFontSize", "left" }));
	layout.Add(ui::CloseButton("Close", { 1025, -610 }).Json());

	layout.Add(Long.Json([](int slot, const ui::Box& row) -> std::vector<std::string> {
		const Slot& controls = Rows[static_cast<size_t>(slot)];
		return { ui::Element("RectangleWidget", "LongBack" + controls.number, ui::Fields(row).Raw("color", "[0.13,0.13,0.15,0.85]")),
			ui::TextBox("LongName" + controls.number, { 16, 0, Cells[0].width, row.height }, ""), controls.keep.Json(), controls.pick.Json() };
	}));
	layout.Add(Cards.Json([](int slot, const ui::Box& row) -> std::vector<std::string> {
		return { ui::TextBox("CardText" + std::to_string(slot), { 70, 0, row.width - 100, row.height }, "") };
	}));
	layout.Add(Small.Json([](int slot, const ui::Box& row) -> std::vector<std::string> {
		const std::string number = std::to_string(slot);
		return { ui::Element("RectangleWidget", "SmallBack" + number, ui::Fields(row).Raw("color", "[0.13,0.13,0.15,0.85]")),
			ui::TextBox("SmallText" + number, { 16, 0, row.width - 32, row.height }, "") };
	}, "This list is empty"));
	layout.Add(Area.Json({ Page.Json() }, Page.Height()));
	layout.Add(Over.Json()); // last, so that its list is above the rest
	return layout.Json();
}

void Bind(const ui::Ui& gui, ui::WidgetHandle panel) {
	for (ui::Button* button : { &Back, &Count, &Jump }) button->Bind(gui, panel);
	(void)gui.Connect(panel, "Close");
	Clicked.Bind(gui, panel);
	for (Slot& row : Rows) {
		row.name.Bind(gui, panel);
		row.keep.Bind(gui, panel);
		row.pick.Bind(gui, panel);
	}
	for (Line& line : CardLines) line.text.Bind(gui, panel);
	for (Line& line : SmallLines) line.text.Bind(gui, panel);

	Long.SetFill([gui](int slot, int item) { FillLong(gui, slot, item); });
	Cards.SetFill([gui](int slot, int item) { CardLines[static_cast<size_t>(slot)].text.Set(gui, "Card " + std::to_string(item + 1)); });
	Small.SetFill([gui](int slot, int item) { SmallLines[static_cast<size_t>(slot)].text.Set(gui, "Row " + std::to_string(item + 1)); });
	for (ui::List* list : { &Long, &Cards, &Small }) list->Bind(gui, panel);
	Long.SetCount(gui, LongItems);
	Cards.SetCount(gui, CardItems);
	Small.SetCount(gui, Counts[CountAt]);

	Page.Bind(gui, panel);
	Area.Bind(gui, panel);
	Over.Bind(gui, panel);
	Mouse.Reset();
}

void Frame(const ui::Ui& gui) {
	Mouse.Update();
	Scrolling.Frame();
	Over.Update(gui);
	// Any open dropdown counts, because D2R has one list for all of them. The rows stay, and take no mouse.
	const bool covered = Over.IsOpen(gui);
	if (covered != Long.Covered()) {
		if (!covered) Mouse.Swallow(); // the press that chose from the list must not also move a slider below it
		for (ui::List* list : { &Long, &Cards, &Small }) list->SetCovered(covered);
		for (Slot& row : Rows) row.pick.SetEnabled(gui, true, !covered);
	}

	bool moved = false;
	for (ui::List* list : { &Long, &Cards, &Small }) moved = list->Frame(gui, Mouse) || moved;
	// A press that moved a list must not go on to a control in it.
	for (int slot = 0; slot < Long.Slots(); ++slot) {
		const auto item = Long.ItemOf(slot);
		if (moved || !item || covered) continue;
		ui::Slider& keep  = Rows[static_cast<size_t>(slot)].keep;
		int&        value = Values[static_cast<size_t>(*item)];
		if (keep.Drag(gui, Mouse, value)) keep.Set(gui, value);
	}

	ui::Mouse inArea = Mouse;
	if (!Area.Contains(gui, inArea)) inArea.Swallow();
	(void)Page.Frame(gui, inArea);
}

void Closed(const ui::Ui& gui) {
	for (ui::List* list : { &Long, &Cards, &Small }) list->Closed();
	Page.Closed(gui);
	Over.Closed(gui);
}

auto OnCommand(const ui::Ui& gui, std::string_view command) -> bool {
	if (command == "Over") {
		(void)Over.Selected(gui); // the dropdown shows its selection only after this
		return true;
	}
	if (command == "ScrollCount") {
		CountAt = (CountAt + 1) % std::size(Counts);
		Small.SetCount(gui, Counts[CountAt]);
		return true;
	}
	if (command == "ScrollJump") {
		Long.EnsureVisible(gui, 149);
		return true;
	}
	for (ui::List* list : { &Long, &Cards, &Small }) {
		if (list->OnCommand(gui, command)) return true;
	}
	for (int slot = 0; slot < Long.Slots(); ++slot) {
		Slot&      row  = Rows[static_cast<size_t>(slot)];
		const auto item = Long.ItemOf(slot);
		if (command == "LongPick" + row.number) {
			if (item && !Long.Covered()) {
				const std::string text = "Picked item " + std::to_string(*item + 1);
				Clicked.Set(gui, text);
				if (Context != nullptr) Context->LogInfo(text.c_str());
			}
			return true;
		}
		int value = item ? Values[static_cast<size_t>(*item)] : 0;
		if (row.keep.OnCommand(command, value)) {
			if (item && !Long.Covered()) {
				Values[static_cast<size_t>(*item)] = value;
				row.keep.Set(gui, value);
			}
			return true;
		}
	}
	return Page.OnCommand(gui, command);
}

}
