// Windows of any size in the game's frames. Uses ui::Windows (builds the sprite of a frame style, size, seed and top
// button slots), ui::Picture to show it, ui::SlotButton for where a button goes in a slot, ui::Placeable to move the
// buttons there, and ui::Dropdown. A window that never changes is ui::WindowImage, and a whole panel is ui::PanelShell.
#include "../pages/pages.hpp"

#include <d2rl_ui/checkbox.hpp>
#include <d2rl_ui/dropdown.hpp>
#include <d2rl_ui/label.hpp>
#include <d2rl_ui/picture.hpp>
#include <d2rl_ui/placeable.hpp>
#include <d2rl_ui/window.hpp>

#include <algorithm>
#include <chrono>
#include <memory>
#include <span>

namespace d2rlui {

namespace {

// The library has no modal with only the left slot, so this makes one from the two modals.
constexpr auto LeftOnly(ui::FrameStyle style, const char* name) -> ui::FrameStyle {
	style.name  = name; // its own name: D2R keeps a sprite by its path
	style.slots = std::span { ui::frames::OptionsSlots }.subspan(1, 1);
	return style;
}
constexpr ui::FrameStyle ModalLeft        = LeftOnly(ui::frames::ModalXl, "titled-left");
constexpr ui::FrameStyle ModalNoTitleLeft = LeftOnly(ui::frames::ModalNoTitle, "plain-left");

// One for each frame style that the choices can give. A Windows object builds the windows of one of them.
struct Kind {
	const ui::FrameStyle* style;
	ui::Windows           windows;
};

std::vector<std::unique_ptr<Kind>> Kinds; // a Windows cannot be moved

struct Size {
	int         width, height; // below zero for the least size of the style
	const char* name;
};
constexpr Size Sizes[] { { -1, -1, "Smallest" }, { 520, 320, "520 x 320" }, { 800, 600, "800 x 600" }, { 560, 760, "560 x 760" }, { 1245, 515, "1245 x 515" }, { 1400, 400, "1400 x 400" } };

// Button slots along the top edge: `count` buttons, `pitch` apart, around a part of the width from 0 to 1, or left of
// the close button in the corner. The pitches are those of side by side, a divider, and slots of their own.
constexpr int Beside = 68, Thin = 72, Apart = 130, MostTops = 3;
struct Tops {
	const char* name;
	int         count;
	float       at;
	int         pitch; // 0 for half the width
	bool        corner;
};
constexpr Tops TopViews[] { { "No top slot", 0, 0, 0, false }, { "Far left", 1, 0, Apart, false }, { "Middle", 1, 0.5F, Apart, false }, { "At 25% and 75%", 2, 0.5F, 0, false },
	{ "Pair, apart", 2, 0.5F, Apart, false }, { "Pair, thin", 2, 0.5F, Thin, false }, { "Pair, side by side", 2, 0.5F, Beside, false }, { "Three, thin", 3, 0.5F, Thin, false },
	{ "By close, apart", 1, 0, Apart, true }, { "By close, thin", 1, 0, Thin, true }, { "By close, side by side", 1, 0, Beside, true }, { "Two by close, side by side", 2, 0, Beside, true } };

constexpr int CenterY = 0;
constexpr int Button  = 90; // the room of a slot button

size_t   ShownType  = 0; // 0 modal, 1 options
size_t   ShownSize  = 2;
size_t   ShownTops  = 0;
bool     ShownTitle = true;
bool     ShownBack  = false;
bool     ShownClose = true;
uint32_t Seed       = 1;

template <class Range> auto Names(const Range& range) -> std::vector<std::string> {
	std::vector<std::string> names;
	for (const auto& entry : range) names.emplace_back(entry.name);
	return names;
}

constexpr const char* TypeNames[] { "Modal", "Options" };

ui::Dropdown TypePick { "Type", -1200, -970, { std::begin(TypeNames), std::end(TypeNames) } };
ui::Dropdown SizePick { "Size", -540, -970, Names(Sizes) };
ui::Dropdown TopPick { "TopSlot", 120, -970, Names(TopViews) };

// The second row: three checkboxes, each with its word, and the button.
ui::Checkbox TitleBox { "ShowTitle", -1200, -880 };
ui::Checkbox BackBox { "ShowBack", -840, -880 };
ui::Checkbox CloseBox { "ShowClose", -480, -880 };
ui::Button   Reroll { "Reroll", "New damage", { 0, -892 }, ui::SmallButton };
ui::Label    Status { "Status" };

ui::Picture Art { "Art", { -400, -300, 800, 600 }, R"(PANEL\Modals\modal_bg_xl)" };

// A button cannot be moved on its own, so each one is in a box that is moved.
struct Slot {
	Slot(const std::string& id) : place(id + "Box", { 0, 0, Button, Button }) {}
	ui::Placeable place;
};
Slot LeftBox { "Left" }, RightBox { "Right" }, TopBoxes[MostTops] { { "TopA" }, { "TopB" }, { "TopC" } };

ui::CloseButton  RightSlot { "RightSlot", { 0, 0 }, false };
ui::SquareButton LeftSlot { "LeftSlot", { 0, 0 }, ui::BackIcon };
ui::SquareButton TopSlotButtons[MostTops] { { "TopSlotA", { 0, 0 }, ui::BackIcon }, { "TopSlotB", { 0, 0 }, ui::BackIcon }, { "TopSlotC", { 0, 0 }, ui::BackIcon } };

// The order of Kinds: the modals by title, back and close, then the options by title and back. The options picture has
// the close slot painted in, so Close only takes its button away.
auto Current() -> Kind& {
	const size_t plain = ShownTitle ? 0 : 1;
	const size_t back  = ShownBack ? 1 : 0;
	if (ShownType == 1) return *Kinds[8 + plain * 2 + back];
	return *Kinds[plain * 4 + back * 2 + (ShownClose ? 1 : 0)];
}

auto WindowBox() -> ui::Box {
	const ui::FrameStyle& style  = *Current().style;
	const Size&           size   = Sizes[ShownSize];
	const int             width  = size.width > 0 ? size.width : 2 * style.cornerWidth;
	const int             height = size.height > 0 ? size.height : style.topCorner + style.bottomCorner;
	return { -width / 2, CenterY - height / 2, width, height };
}

// The middles of the top slots, from the left side of the window. FrameArt says where slots fit.
auto TopSlots() -> std::vector<int> {
	std::vector<int> slots;
	const Tops&      tops = TopViews[ShownTops];
	const auto&      art  = Current().windows.Art();
	if (art.Style().mount.half == 0) return slots;
	const int width = WindowBox().width;
	const int pitch = tops.pitch > 0 ? tops.pitch : width / 2;
	const int span  = pitch * (tops.count - 1);
	int       left  = static_cast<int>(tops.at * static_cast<float>(width)) - span / 2;
	if (tops.corner) left = width - art.Style().mount.x - pitch - span;
	left = std::clamp(left, art.FirstSlot(), std::max(art.FirstSlot(), art.LastSlot(width) - span));
	for (int i = 0; i < tops.count; ++i) {
		slots.push_back(left + i * pitch);
		if (!art.SlotsFit(width, slots)) slots.pop_back(); // no room for it
	}
	return slots;
}

// Moves a box to a slot button's place, or off the screen.
void Put(const ui::Ui& gui, ui::Placeable& place, bool shown, const ui::Position& at = {}) {
	if (shown) place.MoveTo({ at.x, at.y, Button, Button });
	place.Show(gui, shown);
}

void Apply(const ui::Ui& gui) {
	Kind&                  kind  = Current();
	const ui::Box          box   = WindowBox();
	const std::vector<int> tops  = TopSlots();
	const auto             start = std::chrono::steady_clock::now();
	const std::string      sprite = kind.windows.Sprite(box.width, box.height, Seed, tops);
	const auto             ms     = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
	const bool             shown  = !sprite.empty() && Art.Set(gui, sprite, box);
	Art.Show(gui, shown);

	// The corner slots are part of the style; the top slots are those of the sprite.
	bool corner[2] { false, false };
	for (const ui::FrameSlot& slot : kind.style->slots) {
		if (slot.right ? !ShownClose : !ShownBack) continue;
		const int side = slot.right ? 1 : 0;
		corner[side]   = true;
		Put(gui, slot.right ? RightBox.place : LeftBox.place, true, ui::SlotButton(box, *kind.style, slot.right ? box.width - slot.x : slot.x));
	}
	if (!corner[0]) Put(gui, LeftBox.place, false);
	if (!corner[1]) Put(gui, RightBox.place, false);
	for (size_t i = 0; i < MostTops; ++i) {
		const bool on = i < tops.size();
		Put(gui, TopBoxes[i].place, on, on ? ui::SlotButton(box, *kind.style, tops[i]) : ui::Position {});
	}

	Status.Set(gui, std::string(TypeNames[ShownType]) + ": " + std::to_string(box.width) + " x " + std::to_string(box.height) + ", seed " + std::to_string(Seed)
	    + (shown ? ", ready in " + std::to_string(static_cast<int>(ms + 0.5)) + " ms" : ", not built, see the log"));
}

auto Layout(const std::string& panelName) -> std::string {
	ui::PanelLayout layout = FullPage(panelName, "Windows: ui::Windows in a ui::Picture, with buttons in its slots");
	layout.Add(Art.Json(false));
	layout.Add(ui::TextBox("Status", { -760, 940, 1800, 50 }, "", ui::TitleStyle));
	const auto boxed = [&](const Slot& slot, const std::string& button) { layout.Add(slot.place.Json({ button }, false)); };
	boxed(LeftBox, LeftSlot.Json());
	boxed(RightBox, RightSlot.Json());
	for (int i = 0; i < MostTops; ++i) boxed(TopBoxes[i], TopSlotButtons[i].Json());
	layout.Add(Reroll.Json());
	layout.Add(TitleBox.Json());
	layout.Add(BackBox.Json());
	layout.Add(CloseBox.Json());
	const auto word = [&](const std::string& name, int x, const char* text) {
		layout.Add(ui::TextBox(name, { x, -880, 260, ui::Checkbox::Size }, text, { "$FontColorWhite", "$MediumFontSize", "left" }));
	};
	word("TitleWord", -1110, "Title");
	word("BackWord", -750, "Back");
	word("CloseWord", -390, "Close");
	layout.Add(TypePick.Json()); // the dropdowns last, so their lists are above the rest
	layout.Add(SizePick.Json());
	layout.Add(TopPick.Json());
	return layout.Json();
}

void Bind(const ui::Ui& gui, ui::WidgetHandle panel) {
	BindFullPage(gui, panel);
	Art.Bind(gui, panel);
	Status.Bind(gui, panel);
	Reroll.Bind(gui, panel);
	LeftBox.place.Bind(gui, panel);
	RightBox.place.Bind(gui, panel);
	for (Slot& slot : TopBoxes) slot.place.Bind(gui, panel);
	LeftSlot.Bind(gui, panel);
	RightSlot.Bind(gui, panel);
	for (const ui::SquareButton& button : TopSlotButtons) button.Bind(gui, panel);
	TitleBox.Bind(gui, panel);
	BackBox.Bind(gui, panel);
	CloseBox.Bind(gui, panel);
	TitleBox.Set(gui, ShownTitle);
	BackBox.Set(gui, ShownBack);
	CloseBox.Set(gui, ShownClose);
	TypePick.Bind(gui, panel);
	(void)TypePick.Select(gui, static_cast<int>(ShownType));
	SizePick.Bind(gui, panel);
	(void)SizePick.Select(gui, static_cast<int>(ShownSize));
	TopPick.Bind(gui, panel);
	(void)TopPick.Select(gui, static_cast<int>(ShownTops));
	Apply(gui);
}

auto OnCommand(const ui::Ui& gui, std::string_view command) -> bool {
	if (command == "Type") {
		ShownType = static_cast<size_t>(TypePick.Selected(gui).value_or(0)) % std::size(TypeNames);
	} else if (command == "ShowTitle") {
		ShownTitle = TitleBox.Checked(gui, ShownTitle);
	} else if (command == "ShowBack") {
		ShownBack = BackBox.Checked(gui, ShownBack);
	} else if (command == "ShowClose") {
		ShownClose = CloseBox.Checked(gui, ShownClose);
	} else if (command == "Size") {
		ShownSize = static_cast<size_t>(SizePick.Selected(gui).value_or(0)) % std::size(Sizes);
	} else if (command == "TopSlot") {
		ShownTops = static_cast<size_t>(TopPick.Selected(gui).value_or(0)) % std::size(TopViews);
	} else if (command == "Reroll") {
		++Seed;
	} else if (command == "RightSlot" || command == "LeftSlot" || command.starts_with("TopSlot")) {
		gui.context->LogInfo((std::string(command) + " was clicked.").c_str());
		return true;
	} else {
		return false;
	}
	Apply(gui);
	return true;
}

}

auto WindowsSample(const Services& services) -> Page {
	namespace frames = ui::frames;
	// The order that Current() counts on.
	const ui::FrameStyle* styles[] { &frames::ModalXl, &frames::ModalXlOneSlot, &ModalLeft, &frames::ModalXlTwoSlots,
		&frames::ModalNoTitle, &frames::ModalNoTitleOneSlot, &ModalNoTitleLeft, &frames::ModalNoTitleTwoSlots,
		&frames::Options, &frames::OptionsTwoSlots, &frames::OptionsNoTitle, &frames::OptionsNoTitleTwoSlots };
	for (const ui::FrameStyle* style : styles) {
		Kinds.push_back(std::unique_ptr<Kind>(new Kind { style, ui::Windows { *style } }));
		(void)Kinds.back()->windows.Load(services.context, services.resources, PluginId); // the log says why, if not
	}
	return {
		.id     = "WindowsSample",
		.layout = Layout,
		.bind   = [](const ui::Ui& gui, ui::WidgetHandle panel, bool) { Bind(gui, panel); },
		.frame =
		    [](const ui::Ui& gui) {
			    TypePick.Update(gui);
			    SizePick.Update(gui);
			    TopPick.Update(gui);
		    },
		.closed =
		    [](const ui::Ui& gui) {
			    TypePick.Closed(gui);
			    SizePick.Closed(gui);
			    TopPick.Closed(gui);
		    },
		.command = OnCommand,
	};
}

}
