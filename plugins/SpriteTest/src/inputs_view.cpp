#include "inputs_view.hpp"

#include <d2rl_ui/game_art.hpp>
#include <d2rl_ui/input_art.hpp>
#include <d2rl_ui/text_area.hpp>

#include <array>
#include <vector>

namespace ui    = d2rl_ui;
namespace art   = d2rl_ui::input_art;

namespace inputs_view {

namespace {

ui::card_art::Source Source;

constexpr ui::TextStyle Note { "$FontColorGoldYellow", "$SmallFontSize", "left" };
constexpr ui::TextStyle Read { "$FontColorWhite", "$MediumFontSize", "left" };
constexpr const char*   White = R"({"r":255,"g":255,"b":255,"a":255})";
constexpr const char*   Faint = R"({"r":255,"g":255,"b":255,"a":84})"; // the placeholder of the Chronicle search

constexpr char Hint[] = "Search monsters...";
constexpr char Hang[] = "Spear, jqgy";
constexpr char Long[] = "Andariel, Duriel, Mephisto, Diablo, Baal, Blood Raven, The Countess, Radament, Summoner, Nihlathak";
constexpr char Lines[]  = "Andariel, Duriel, Mephisto, Diablo, Baal, Blood Raven, The Countess, Radament, The Summoner, Nihlathak,\n"
                          "Izual, Hephasto, Shenk, Eldritch, Pindleskin, Thresh Socket, Frozenstein, Bonebreak, Coldcrow, Rakanishu,\n"
                          "Treehead Woodfist, Griswold, Corpsefire, Bishibosh, Pitspawn Fouldog, Fire Eye, Dark Elder,\n\n"
                          "Ancient Kaa the Soulless, Fangskin, Witch Doctor Endugu, Stormtree, Sarina the Battlemaid,\n"
                          "Icehawk Riftwing, Ismail Vilehand, Geleb Flamefinger, Bremm Sparkfist, Toorc Icefist, Wyand Voidbringer,\n"
                          "Maffer Dragonhand, Winged Death, The Tormentor, Taintbreeder, Riftwraith the Cannibal,\n"
                          "Infector of Souls, Lord De Seis, Grand Vizier of Chaos, Colenzo, Achmel, Bartuc, Ventar, Lister\n"
                          "line 9\nline 10\nline 11\nlast line";

// ------------------------------------------------------------ the boxes

struct Spec {
	const char* id;
	ui::Box     at;
	int         size; // of the text, in points
	const char* text     = "";
	bool        disabled = false;
};

constexpr int Left = -1560, Middle = -640;
constexpr int Third = 310, Narrow = 290; // the columns of the grid

// Single-line: the heights that can hold the text with each size, 24 between the two candidates, then a long text, the disabled state and the placeholder.
constexpr Spec Boxes[] {
	{ "G0", { Left, -890, Narrow, 102 }, 32, Hang }, { "G1", { Left + Third, -890, Narrow, 102 }, 26, Hang }, { "G2", { Left + 2 * Third, -890, Narrow, 102 }, 22, Hang },
	{ "G3", { Left, -736, Narrow, 88 }, 32, Hang }, { "G4", { Left + Third, -736, Narrow, 88 }, 26, Hang }, { "G5", { Left + 2 * Third, -736, Narrow, 88 }, 22, Hang },
	{ "G6", { Left, -596, Narrow, 80 }, 32, Hang }, { "G7", { Left + Third, -596, Narrow, 80 }, 26, Hang }, { "G8", { Left + 2 * Third, -596, Narrow, 80 }, 22, Hang },
	{ "G9", { Left, -464, Narrow, 88 }, 26, Hang }, { "G10", { Left + Third, -464, Narrow, 88 }, 24, Hang }, { "G11", { Left + 2 * Third, -464, Narrow, 88 }, 22, Hang },
	{ "Long", { Left, -100, 900, 102 }, 32, Long },
	{ "OffEmpty", { Left, 60, 440, 102 }, 32, "", true }, { "OffFull", { Left + 460, 60, 440, 102 }, 32, Hang, true },
	{ "Placeholder", { Left, 190, 900, 88 }, 24 },
};

struct Words {
	const char* name;
	const char* text;
	ui::Box     at;
};
constexpr Words Notes[] {
	{ "C32", "text 32", { Left, -980, Narrow, 34 } }, { "C26", "text 26", { Left + Third, -980, Narrow, 34 } }, { "C22", "text 22", { Left + 2 * Third, -980, Narrow, 34 } },
	{ "H102", "102 high", { Left, -930, 400, 34 } }, { "H88", "88 high", { Left, -776, 400, 34 } }, { "H80", "80 high", { Left, -636, 400, 34 } },
	{ "H24", "88 high: text 26, then 24, then 22", { Left, -504, 900, 34 } },
	{ "D1Note", "Open this list and pick: no box below may take the click", { Left, -260, 900, 34 } },
	{ "A1Note", "11: type, Enter, Up and Down, Shift to select, Ctrl+A C X V, double click, drag", { Middle, -970, 1500, 34 } },
	{ "A2Note", "12: more text than fits. Do the letters that hang stay inside at the bottom?", { Middle, -550, 1500, 34 } },
	{ "D2Note", "The same with this list, over the boxes below", { Middle, -150, 900, 34 } },
	{ "A3Note", "13: a low box with three lines", { Middle, 0, 640, 34 } },
	{ "A4Note", "14: disabled on purpose, it takes no click", { Middle + 670, 0, 640, 34 } },
};

constexpr char Names[] = "Monster names, separated by commas";
ui::TextArea   Empty { "A1", { Middle, -930, 1310, 352 }, Names };
ui::TextArea   Full { "A2", { Middle, -510, 1310, 352 }, Names };
ui::TextArea   Low { "A3", { Middle, 40, 640, 162 }, Names };
ui::TextArea   Off { "A4", { Middle + 670, 40, 640, 162 }, Names };

auto Areas() -> std::array<ui::TextArea*, 4> { return { &Empty, &Full, &Low, &Off }; }

ui::ScrollInput Scrolling;

struct State {
	int              changes = 0;
	ui::WidgetHandle input = ui::NoItem, frame = ui::NoItem;
};
std::array<State, std::size(Boxes)> States;

ui::Dropdown OverSingle { "OverSingle", Left, -220, { "All types", "Boss", "Champion", "Unique", "Minion" }, 440 };
ui::Dropdown OverMulti { "OverMulti", Middle, -110, { "All types", "Boss", "Champion", "Unique", "Minion" }, 440 };

ui::Label Readout { "Readout" };
ui::Mouse Pointer;
bool      Listed = false; // a dropdown list was open in the last update

auto Input(const Spec& spec) -> std::string {
	const std::string font = R"({"fontFace":"BlizzardGlobal","alignment":{"v":"center"},"pointSize":)" + std::to_string(spec.size) + R"(,"fontColor":)";
	ui::Fields fields(ui::Box { spec.at.x + 32, spec.at.y, spec.at.width - 48, spec.at.height });
	fields.Raw("backgroundColor", R"({"r":0,"g":0,"b":0,"a":0})").Bool("imeEnabled", true).Int("maxStringLength", 120).Text("fontType", "12ptF");
	fields.Raw("fontStyle", font + White + "}");
	fields.Raw("hint", std::string(R"({"text":)") + ui::Quote(Hint) + R"(,"style":)" + font + Faint + "}}");
	return ui::Element("InputTextBoxWidget", spec.id, fields);
}

void AddBox(ui::PanelLayout& layout, const Spec& spec) {
	const std::string id = spec.id;
	// The picture is set after the panel opens, when the game's files can be read.
	layout.Add(ui::Image(id + "Frame", { spec.at.x, spec.at.y }, R"(PANEL\Loot_Filter\LootFilter_InputSlot)", 0, false));
	layout.Add(Input(spec));
	if (spec.disabled) layout.Add(ui::Element("RectangleWidget", id + "Shade", ui::Fields(spec.at).Raw("color", "[0,0,0,0.55]")));
}

// The registered picture of a frame, or empty.
auto Sprite(const Spec& spec) -> std::string {
	const ui::Box&    at   = spec.at;
	const std::string name = "slot_" + std::to_string(at.width) + "x" + std::to_string(at.height);
	const ui::Bitmap  slot = art::Slot(ui::DecodeSprite(ui::game_art::ReadFile(Source.context, Source.resources, art::SlotFile), true), at.width, at.height);
	if (slot.width == 0) {
		Source.context->LogWarn(("Inputs: no slot art at " + name).c_str());
		return {};
	}
	return ui::game_art::Register(Source.context, Source.resources, Source.pluginId, name, slot);
}

void BindBox(const ui::Ui& gui, ui::WidgetHandle panel, const Spec& spec, State& state) {
	const std::string id = spec.id;
	state.changes        = 0;
	state.input          = gui.Connect(panel, id, D2RL::Widgets::EventKind::InputChanged);
	state.frame          = gui.Find(panel, id + "Frame");
	const std::string sprite = Sprite(spec);
	if (!sprite.empty()) {
		// The picture reaches a little further than the box, for the shadow and the ornaments.
		const D2RL::Widgets::Rect rect { spec.at.x - art::MarginX / 2, spec.at.y - art::MarginY / 2, spec.at.width + art::MarginX, spec.at.height + art::MarginY };
		if (gui.widgets->setImageSprite(gui.context, state.frame, sprite.c_str(), &rect) != ui::Ok || gui.widgets->setWidgetVisible(gui.context, state.frame, true) != ui::Ok) {
			gui.context->LogWarn(("Inputs: could not show the frame of " + id).c_str());
		}
	}
	(void)gui.widgets->setInputText(gui.context, state.input, spec.text);
	if (spec.disabled) (void)gui.widgets->setWidgetEnabled(gui.context, state.input, false);
}

auto InFrame(const ui::Ui& gui, const State& state) -> bool {
	D2RL::Widgets::ScreenRect box {};
	const auto                point = Pointer.Position(gui);
	return point && gui.widgets->getWidgetScreenRect(gui.context, state.frame, &box) == ui::Ok && point->x >= box.x && point->x < box.x + box.width && point->y >= box.y
	    && point->y < box.y + box.height;
}

auto Focused(const ui::Ui& gui, const State& state) -> bool {
	D2RL::Widgets::State widget {};
	return gui.widgets->getWidgetState(gui.context, state.input, &widget) == ui::Ok && widget.focused;
}

// A press outside the frame of the focused input takes the keyboard from it, and a press in a frame gives it.
void Click(const ui::Ui& gui) {
	for (size_t i = 0; i < std::size(Boxes); ++i) {
		if (Focused(gui, States[i]) && !InFrame(gui, States[i]) && D2RL::HasWidgetServiceField(gui.widgets, D2RL::WidgetServiceClearFocusFieldEnd)) {
			(void)gui.widgets->clearFocus(gui.context);
		}
	}
	for (size_t i = 0; i < std::size(Boxes); ++i) {
		if (!Boxes[i].disabled && InFrame(gui, States[i])) (void)gui.widgets->focusWidget(gui.context, States[i].input);
	}
}

// What is in the focused input, or an empty text.
auto Describe(const ui::Ui& gui, const Spec& spec, const State& state) -> std::string {
	if (!Focused(gui, state)) return {};
	char     text[4096] {};
	uint32_t size = 0;
	if (gui.widgets->getInputText(gui.context, state.input, text, sizeof(text), &size) != ui::Ok) return std::string("Focus: ") + spec.id + ", text not read";
	return std::string("Focus: ") + spec.id + ". " + std::to_string(std::string_view(text).size()) + " bytes, " + std::to_string(state.changes) + " change events";
}

}

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::InputService* input, const D2RL::WidgetService* widgets, const char* pluginId) {
	Source = { context, resources, pluginId };
	for (ui::TextArea* area : Areas()) {
		area->Load(context, resources, input, pluginId);
		Scrolling.Add(area->Lines());
	}
	if (!Scrolling.Listen(context, input, widgets)) context->LogWarn("Inputs: could not listen to the wheel.");
}

auto Layout(const char* panelName) -> std::string {
	ui::PanelLayout layout { panelName, "Close", { -1650, -1060, 3300, 2120 } };
	layout.Add(ui::Element("RectangleWidget", "Back", ui::Fields(ui::Box { -1650, -1060, 3300, 2120 }).Raw("color", "[0.09,0.08,0.07,0.98]")));
	layout.Add(ui::WheelSurface({ -1650, -1060, 3300, 2120 }));
	layout.Add(ui::TextBox("Heading", { Left, -1050, 1800, 60 }, "Text boxes: click into a box and type", ui::TitleStyle));
	for (const Spec& spec : Boxes) AddBox(layout, spec);
	for (const Words& note : Notes) layout.Add(ui::TextBox(note.name, note.at, note.text, Note));
	for (ui::TextArea* area : Areas()) layout.Add(area->Json());
	layout.Add(ui::TextBox("Readout", { Middle, 260, 2000, 50 }, "", Read));
	layout.Add(ui::Button("InputsBack", "Back", { Left, 760, ui::theme::ButtonScale }, ui::SmallButton).Json());
	layout.Add(ui::CloseButton("Close", { 1550, -1040 }).Json());
	layout.Add(OverSingle.Json()); // the dropdowns last, so their lists are above the rest
	layout.Add(OverMulti.Json());
	return layout.Json();
}

void Bind(const ui::Ui& gui, ui::WidgetHandle panel) {
	for (size_t i = 0; i < std::size(Boxes); ++i) BindBox(gui, panel, Boxes[i], States[i]);
	OverSingle.Bind(gui, panel);
	OverMulti.Bind(gui, panel);
	Listed = false;
	Readout.Bind(gui, panel);
	for (const char* name : { "InputsBack", "Close" }) (void)gui.Connect(panel, name);
	for (ui::TextArea* area : Areas()) area->Bind(gui, panel);
	Full.SetText(gui, Lines);
	Full.Lines().ScrollToTop(gui);
	Low.SetText(gui, "Andariel, Duriel, Mephisto\nDiablo, Baal, Blood Raven\nPindleskin, jqgy");
	Off.SetText(gui, "Andariel, Duriel, Mephisto");
	Off.SetEnabled(gui, false);
	Pointer.Reset();
}

void Frame(const ui::Ui& gui) {
	Pointer.Update();
	std::string focus = "No box has the keyboard";
	// A press on an open dropdown list is not for the boxes under it.
	const bool open = ui::Dropdown::OpenList(gui) != ui::NoItem;
	if (Pointer.Pressed() && !open && !Listed) Click(gui);
	Listed = open;
	for (size_t i = 0; i < std::size(Boxes); ++i) {
		if (const std::string found = Describe(gui, Boxes[i], States[i]); !found.empty()) focus = found;
	}
	const char* names[] { "11", "12", "13", "14" };
	int         index = 0;
	for (ui::TextArea* area : Areas()) {
		area->Frame(gui, Pointer);
		if (area->Typing()) focus = std::string("Box ") + names[index] + " has the keyboard. " + std::to_string(area->Text().size()) + " bytes";
		if (area->Refusal() != D2RL::Input::Result::Success) focus += std::string(". Box ") + names[index] + " was refused the keyboard: " + std::to_string(static_cast<uint32_t>(area->Refusal()));
		++index;
	}
	Scrolling.Frame();
	Readout.Set(gui, focus);
}

void Closed() {
	for (ui::TextArea* area : Areas()) area->Closed();
}

auto OnCommand(const ui::Ui& gui, std::string_view command) -> bool {
	for (ui::TextArea* area : Areas()) {
		if (area->OnCommand(gui, command)) return true;
	}
	for (size_t i = 0; i < std::size(Boxes); ++i) {
		if (command != Boxes[i].id) continue;
		++States[i].changes;
		return true;
	}
	return false;
}

}
