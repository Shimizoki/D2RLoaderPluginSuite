// A temporary plugin that shows windows that d2rl_ui builds in the game, next to the original, one at a time in the
// same place. The dropdown picks the size, "Frame" the kind of frame, "Title" the title band on or off, and "Slots"
// which top corners hold a button. The second dropdown puts button slots along the top edge. "New damage" builds them
// again from another seed. "Tabs" goes to a second view with built tabs (tabs_view.hpp), and "Panels" there to a third
// with framed, tabbed panels (frames_view.hpp). "Rows" goes to a trial of setting rows (rows_view.hpp), and "Scroll" there to the scroll
// list and area (scroll_view.hpp). "Shell" goes to the samples of the panel shell (shell_view.hpp), and "Table" to the tables (table_view.hpp). "Cards" goes to the row art at several
// sizes (cards_view.hpp), and "Buttons" there to buttons of any width (buttons_view.hpp). "Inputs" goes to the text box spike
// (inputs_view.hpp), and "Footer" to the rows of bottom buttons (footer_view.hpp). Open it with U or the console command spritetest.
#include "buttons_view.hpp"
#include "cards_view.hpp"
#include "footer_view.hpp"
#include "frames_view.hpp"
#include "inputs_view.hpp"
#include "rows_view.hpp"
#include "scroll_view.hpp"
#include "shell_view.hpp"
#include "table_view.hpp"
#include "text_view.hpp"
#include "tabs_view.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/window.hpp>

#include <D2RLPlugin/api.h>
#include <D2RLPlugin/version.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace ui = d2rl_ui;

namespace {

constexpr char PluginId[]   = "shimizoki-sprite-test";
constexpr char PanelName[]  = "shimizoki-sprite-test/SpriteTest";
constexpr char LayoutPath[] = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTesthd.json";
constexpr char TabsName[]   = "shimizoki-sprite-test/SpriteTestTabs";
constexpr char TabsPath[]   = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestTabshd.json";

constexpr char FramesName[] = "shimizoki-sprite-test/SpriteTestFrames";
constexpr char FramesPath[] = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestFrameshd.json";

constexpr char RowsName[] = "shimizoki-sprite-test/SpriteTestRows";
constexpr char RowsPath[] = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestRowshd.json";
constexpr char ScrollName[] = "shimizoki-sprite-test/SpriteTestScroll";
constexpr char ScrollPath[] = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestScrollhd.json";
constexpr char TextName[] = "shimizoki-sprite-test/SpriteTestText";
constexpr char TextPath[] = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestTexthd.json";

constexpr D2RL::PluginInfo Info {
	.infoSize    = D2RL::PluginInfoSize,
	.abiVersion  = D2RL_PLUGIN_ABI_VERSION,
	.id          = PluginId,
	.name        = "Sprite Test",
	.version     = "0.1.0",
	.author      = "Shimizoki",
	.description = "Temporary. Shows windows built at run time.",
	.flags       = D2RL::PluginFlags::Client,
};

ui::Ui                       Gui;
const D2RL::ResourceService* Resources = nullptr;
const D2RL::PanelService*    Panels    = nullptr;
const D2RL::ThreadService*   Threads   = nullptr;
std::atomic_bool             Changed   = false;
ui::Bumpers                  Shoulders; // of a controller, for the tabs

// The frames, each with the game's own picture of it and the time that taking it apart took. The first of a family,
// title and slot setting has title and the game's own slots.
struct Kind {
	d2rl_ui::Windows           windows;
	const d2rl_ui::FrameStyle* style;
	const char*                original;
	int                        family;
	bool                       title;
	int                        slots; // which setting of the family
	int                        loadMs = -1; // until the art is taken apart
};
constexpr const char* Families[] { "Modal", "Options" };
constexpr int         SlotSettings[] { 3, 2 }; // of each family: none, right and both corners; right and both

auto MakeKind(const d2rl_ui::FrameStyle& style, const char* original, int family, bool title, int slots) -> Kind { return { d2rl_ui::Windows { style }, &style, original, family, title, slots }; }

constexpr char ModalArt[]        = R"(PANEL\Modals\modal_bg_xl)";
constexpr char ModalNoTitleArt[] = R"(PANEL\Modals\modal_no_title_bg)";
constexpr char OptionsArt[]      = R"(PANEL\Options\frontendoptionsbg)";

Kind Kinds[] {
	MakeKind(d2rl_ui::frames::ModalXl, ModalArt, 0, true, 0),
	MakeKind(d2rl_ui::frames::ModalNoTitle, ModalNoTitleArt, 0, false, 0),
	MakeKind(d2rl_ui::frames::ModalXlOneSlot, ModalArt, 0, true, 1),
	MakeKind(d2rl_ui::frames::ModalNoTitleOneSlot, ModalNoTitleArt, 0, false, 1),
	MakeKind(d2rl_ui::frames::ModalXlTwoSlots, ModalArt, 0, true, 2),
	MakeKind(d2rl_ui::frames::ModalNoTitleTwoSlots, ModalNoTitleArt, 0, false, 2),
	MakeKind(d2rl_ui::frames::Options, OptionsArt, 1, true, 0),
	MakeKind(d2rl_ui::frames::OptionsNoTitle, OptionsArt, 1, false, 0),
	MakeKind(d2rl_ui::frames::OptionsTwoSlots, OptionsArt, 1, true, 1),
	MakeKind(d2rl_ui::frames::OptionsNoTitleTwoSlots, OptionsArt, 1, false, 1),
};
int  Family = 0;
bool Title  = true;
int  Slots  = 0;

auto Current() -> Kind& {
	for (Kind& kind : Kinds) {
		if (kind.family == Family && kind.title == Title && kind.slots == Slots) return kind;
	}
	return Kinds[0];
}

// The sizes of the dropdown. A width of zero stands for the game's own picture, and below zero for the least size.
struct View {
	int         width, height;
	const char* name;
};
constexpr View Views[] { { 0, 0, "Original" }, { -1, -1, "Smallest" }, { 520, 320, "520 x 320" }, { 800, 600, "800 x 600" }, { 560, 760, "560 x 760" }, { 1245, 515, "1245 x 515" }, { 1400, 400, "1400 x 400" } };

// What the second dropdown puts along the top: `count` buttons, `pitch` apart, around a part of the width from 0 to 1,
// or left of the close button in the corner. The pitches are those of side by side, a divider and slots of their own.
constexpr int Beside = 68, Thin = 72, Apart = 130, MostTops = 3;
struct Tops {
	const char* name;
	int         count;
	float       at;
	int         pitch; // 0 for half the width
	bool        corner;
};
constexpr Tops TopViews[] { { "No top slot", 0, 0, 0, false }, { "Far left", 1, 0, Apart, false }, { "Middle", 1, 0.5f, Apart, false }, { "At 25% and 75%", 2, 0.5f, 0, false },
	{ "Pair, apart", 2, 0.5f, Apart, false }, { "Pair, thin", 2, 0.5f, Thin, false }, { "Pair, side by side", 2, 0.5f, Beside, false }, { "Three, thin", 3, 0.5f, Thin, false },
	{ "By close, apart", 1, 0, Apart, true }, { "By close, thin", 1, 0, Thin, true }, { "By close, side by side", 1, 0, Beside, true }, { "Two by close, side by side", 2, 0, Beside, true } };

constexpr int CenterY = -30; // the views are centered above the buttons

// The close button and the square button that looks like it, as they are on the screen.
constexpr int ButtonMiddleX = 41, ButtonMiddleY = 35;

size_t      Shown  = 0;
size_t      Top    = 0;
uint32_t    Seed   = 1;
std::string Status = "";

auto ViewNames() -> std::vector<std::string> {
	std::vector<std::string> names;
	for (const View& view : Views) names.emplace_back(view.name);
	return names;
}

auto TopNames() -> std::vector<std::string> {
	std::vector<std::string> names;
	for (const Tops& tops : TopViews) names.emplace_back(tops.name);
	return names;
}

ui::Dropdown     Size { "Size", -790, -468, ViewNames() };
ui::Dropdown     TopSlot { "TopSlot", -150, -468, TopNames() };
ui::Button       Frame { "Frame", "Frame", { -771, 365 }, ui::SmallButton };
ui::Button       Band { "Title", "Title", { -379, 365 }, ui::SmallButton };
ui::Button       Corners { "Slots", "Slots", { 13, 365 }, ui::SmallButton };
ui::Button       Reroll { "Reroll", "New damage", { 405, 365 }, ui::SmallButton };
ui::Button       ToRows { "ToRows", "Rows", { -796, 458, 0.7F }, ui::SmallButton };
ui::Button       ToTabs { "ToTabs", "Tabs", { 540, 458, 0.7F }, ui::SmallButton };
ui::Button       ToShell { "ToShell", "Shell", { 540, 540, 0.7F }, ui::SmallButton };
ui::CloseButton  Close { "Close", { 640, -470 } };
constexpr size_t ShellViews = 6; // the index of the first sample
constexpr size_t TableViews = ShellViews + shell_view::Count; // the table, and then its styles
ui::Button       ToTable { "ToTable", "Table", { -796, 540, 0.7F }, ui::SmallButton };
ui::Button       ToCards { "ToCards", "Cards", { -536, 540, 0.7F }, ui::SmallButton };
constexpr size_t CardViews = TableViews + 2;
ui::Button       ToInputs { "ToInputs", "Inputs", { -276, 540, 0.7F }, ui::SmallButton };
constexpr size_t InputViews = CardViews + 2;
ui::Button       ToFooter { "ToFooter", "Footer", { -16, 540, 0.7F }, ui::SmallButton };
constexpr size_t FooterViews = InputViews + 1;
ui::CloseButton  RightSlot { "RightSlot", { 0, 0 }, false };
ui::SquareButton LeftSlot { "LeftSlot", { 0, 0 }, ui::BackIcon };
ui::SquareButton TopSlotA { "TopSlotA", { 0, 0 }, ui::BackIcon };
ui::SquareButton TopSlotB { "TopSlotB", { 0, 0 }, ui::BackIcon };
ui::SquareButton TopSlotC { "TopSlotC", { 0, 0 }, ui::BackIcon };
ui::WidgetHandle Art     = ui::NoItem;
ui::WidgetHandle Label   = ui::NoItem;
ui::WidgetHandle SlotBox[2] { ui::NoItem, ui::NoItem }; // left and right
ui::WidgetHandle TopBox[MostTops] { ui::NoItem, ui::NoItem, ui::NoItem };

auto Place(const View& view) -> ui::Box {
	const ui::FrameStyle& style  = *Current().style;
	const int             width  = view.width > 0 ? view.width : view.width == 0 ? style.width : 2 * style.cornerWidth;
	const int             height = view.height > 0 ? view.height : view.height == 0 ? style.height : style.topCorner + style.bottomCorner;
	return { -width / 2, CenterY - height / 2, width, height };
}

// The middles of the top slots of the shown window, from its left side. None in the game's own picture.
auto TopSlots() -> std::vector<int> {
	std::vector<int> slots;
	const View&      view = Views[Shown];
	const Tops&      tops = TopViews[Top];
	const auto&      art  = Current().windows.Art();
	if (view.width == 0 || art.Style().mount.half == 0) return slots;
	const int width = Place(view).width;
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

// Puts the buttons into the corner slots of the shown window, and the others off the screen.
void PlaceSlots(const D2RL::PluginContext* context) {
	const ui::Box at = Place(Views[Shown]);
	for (const bool right : { false, true }) {
		D2RL::Widgets::Rect rect { 10'000, 0, 90, 90 };
		for (const d2rl_ui::FrameSlot& slot : Current().style->slots) {
			// The game's own picture has only its own slot, and the modals have none.
			if (slot.right != right || (Views[Shown].width == 0 && (!right || Current().style->cup.inner > 0))) continue;
			rect.x = (right ? at.x + at.width - slot.x : at.x + slot.x) - ButtonMiddleX;
			rect.y = at.y + slot.y - ButtonMiddleY;
		}
		(void)Gui.widgets->setWidgetRect(context, SlotBox[right ? 1 : 0], &rect);
	}
	const std::vector<int> tops = TopSlots();
	for (size_t i = 0; i < MostTops; ++i) {
		D2RL::Widgets::Rect rect { 10'000, 0, 90, 90 };
		if (i < tops.size()) {
			rect.x = at.x + tops[i] - ButtonMiddleX;
			rect.y = at.y + Current().style->mount.y - ButtonMiddleY;
		}
		(void)Gui.widgets->setWidgetRect(context, TopBox[i], &rect);
	}
}

// The name of the picture of the shown view. Built on first use, and the status says how long that took.
auto Picture(const D2RL::PluginContext* context) -> std::string {
	Kind& kind = Current();
	if (kind.loadMs < 0) {
		const auto start = std::chrono::steady_clock::now();
		if (kind.windows.Ready()) {
			kind.loadMs = static_cast<int>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() + 0.5);
			context->LogInfo(("Window art taken apart in " + std::to_string(kind.loadMs) + " ms.").c_str());
		}
	}
	const View& view = Views[Shown];
	const ui::Box size = Place(view);
	if (view.width == 0) {
		Status = "The game's own picture. " + (kind.loadMs < 0 ? std::string("The art could not be read, see the log") : "Art taken apart in " + std::to_string(kind.loadMs) + " ms");
		return kind.original;
	}
	const auto        start = std::chrono::steady_clock::now();
	const std::string name  = kind.windows.Sprite(size.width, size.height, Seed, TopSlots());
	const auto        ms    = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
	Status                  = "Seed " + std::to_string(Seed) + ", ready in " + std::to_string(static_cast<int>(ms + 0.5)) + " ms";
	context->LogInfo(Status.c_str());
	return name;
}

void Apply(const D2RL::PluginContext* context) {
	const View&               view = Views[Shown];
	const ui::Box             at   = Place(view);
	const D2RL::Widgets::Rect box { at.x, at.y, at.width, at.height };
	const std::string         name   = Picture(context);
	const auto                result = Gui.widgets->setImageSprite(context, Art, name.c_str(), &box);
	if (result != D2RL::Widgets::Result::Success) context->LogWarn(("setImageSprite result " + std::to_string(static_cast<uint32_t>(result))).c_str());

	PlaceSlots(context);
	Corners.SetEnabled(Gui, SlotSettings[Family] > 1);
	const size_t      slots = Current().style->slots.size();
	const std::string title = std::string(Families[Family]) + (Title ? ", title" : ", no title") + (slots == 0 ? "" : slots == 1 ? ", 1 slot" : ", 2 slots") + ": "
	    + std::to_string(at.width) + " x " + std::to_string(at.height);
	if (Label != ui::NoItem) (void)Gui.widgets->setText(context, Label, (title + ". " + Status).c_str());
}

auto Layout() -> std::string {
	ui::PanelLayout layout { PanelName, "Close", { -800, -470, 1600, 1080 } };
	layout.Add(ui::Element("ImageWidget", "Art", ui::Fields(Place(Views[0])).Text("filename", ModalArt)));
	layout.Add(ui::TextBox("Label", { -622, 465, 1245, 40 }, "", ui::TitleStyle));
	layout.Add(ui::Container("LeftSlotBox", { 10'000, 0, 90, 90 }, { LeftSlot.Json() }));
	layout.Add(ui::Container("RightSlotBox", { 10'000, 0, 90, 90 }, { RightSlot.Json() }));
	layout.Add(ui::Container("TopSlotBoxA", { 10'000, 0, 90, 90 }, { TopSlotA.Json() }));
	layout.Add(ui::Container("TopSlotBoxB", { 10'000, 0, 90, 90 }, { TopSlotB.Json() }));
	layout.Add(ui::Container("TopSlotBoxC", { 10'000, 0, 90, 90 }, { TopSlotC.Json() }));
	layout.Add(Frame.Json());
	layout.Add(Band.Json());
	layout.Add(Corners.Json());
	layout.Add(Reroll.Json());
	layout.Add(ToRows.Json());
	layout.Add(ToTabs.Json());
	layout.Add(ToShell.Json());
	layout.Add(ToTable.Json());
	layout.Add(ToCards.Json());
	layout.Add(ToInputs.Json());
	layout.Add(ToFooter.Json());
	layout.Add(Close.Json());
	layout.Add(Size.Json()); // the dropdowns last, so their lists are above the rest
	layout.Add(TopSlot.Json());
	return layout.Json();
}

ui::PanelGroup Group {
	{ {
	    .id     = "SpriteTest",
	    .name   = PanelName,
	    .path   = LayoutPath,
	    .layout = Layout,
	    .bind =
	        [](ui::WidgetHandle panel, bool) {
			        Art     = Gui.Find(panel, "Art");
			        Label   = Gui.Find(panel, "Label");
			        SlotBox[0] = Gui.Find(panel, "LeftSlotBox");
			        SlotBox[1] = Gui.Find(panel, "RightSlotBox");
			        TopBox[0] = Gui.Find(panel, "TopSlotBoxA");
			        TopBox[1] = Gui.Find(panel, "TopSlotBoxB");
			        TopBox[2] = Gui.Find(panel, "TopSlotBoxC");
			        LeftSlot.Bind(Gui, panel);
			        TopSlotA.Bind(Gui, panel);
			        TopSlotB.Bind(Gui, panel);
			        TopSlotC.Bind(Gui, panel);
			        TopSlot.Bind(Gui, panel);
			        (void)TopSlot.Select(Gui, static_cast<int>(Top));
			        RightSlot.Bind(Gui, panel);
			        Size.Bind(Gui, panel);
			        (void)Size.Select(Gui, static_cast<int>(Shown));
			        Frame.Bind(Gui, panel);
			        Band.Bind(Gui, panel);
			        Corners.Bind(Gui, panel);
			        Reroll.Bind(Gui, panel);
			        ToRows.Bind(Gui, panel);
			        ToTabs.Bind(Gui, panel);
			        ToShell.Bind(Gui, panel);
			        ToTable.Bind(Gui, panel);
			        ToCards.Bind(Gui, panel);
			        ToInputs.Bind(Gui, panel);
			        ToFooter.Bind(Gui, panel);
			        Close.Bind(Gui, panel);
			        Apply(Gui.context);
		        },
		    .refresh = [] {},
	    .frame   = {},
	    .closed  = {},
	},
	{
	    .id      = "SpriteTestTabs",
	    .name    = TabsName,
	    .path    = TabsPath,
	    .layout  = [] { return tabs_view::Layout(TabsName); },
	    .bind    = [](ui::WidgetHandle panel, bool) { tabs_view::Bind(Gui, panel); },
	    .refresh = [] {},
	    .frame   = {},
	    .closed  = {},
	},
	{
	    .id      = "SpriteTestFrames",
	    .name    = FramesName,
	    .path    = FramesPath,
	    .layout  = [] { return frames_view::Layout(FramesName); },
	    .bind    = [](ui::WidgetHandle panel, bool) { frames_view::Bind(Gui, panel); },
	    .refresh = [] {},
	    .frame   = {},
	    .closed  = {},
	},
	{
	    .id      = "SpriteTestRows",
	    .name    = RowsName,
	    .path    = RowsPath,
	    .layout  = [] { return rows_view::Layout(RowsName); },
	    .bind    = [](ui::WidgetHandle panel, bool) { rows_view::Bind(Gui, panel); },
	    .refresh = [] {},
	    .frame   = [] { rows_view::Frame(Gui); },
	    .closed  = [] { rows_view::Closed(Gui); },
	},
	{
	    .id      = "SpriteTestText",
	    .name    = TextName,
	    .path    = TextPath,
	    .layout  = [] { return text_view::Layout(TextName); },
	    .bind    = [](ui::WidgetHandle panel, bool) { text_view::Bind(Gui, panel); },
	    .refresh = [] {},
	    .frame   = {},
	    .closed  = {},
	},
	{
	    .id      = "SpriteTestScroll",
	    .name    = ScrollName,
	    .path    = ScrollPath,
	    .layout  = [] { return scroll_view::Layout(ScrollName); },
	    .bind    = [](ui::WidgetHandle panel, bool) { scroll_view::Bind(Gui, panel); },
	    .refresh = [] {},
	    .frame   = [] { scroll_view::Frame(Gui); },
	    .closed  = [] { scroll_view::Closed(Gui); },
	},
	{
	    .id      = "SpriteTestShell1",
	    .name    = "shimizoki-sprite-test/SpriteTestShell1",
	    .path    = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestShell1hd.json",
	    .layout  = [] { return shell_view::Layout(0); },
	    .bind    = [](ui::WidgetHandle panel, bool) { shell_view::Bind(0, Gui, panel); },
	    .refresh = [] {},
	    .frame   = [] { shell_view::Frame(0, Gui); },
	    .closed  = [] { shell_view::Closed(0); },
	},
	{
	    .id      = "SpriteTestShell2",
	    .name    = "shimizoki-sprite-test/SpriteTestShell2",
	    .path    = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestShell2hd.json",
	    .layout  = [] { return shell_view::Layout(1); },
	    .bind    = [](ui::WidgetHandle panel, bool) { shell_view::Bind(1, Gui, panel); },
	    .refresh = [] {},
	    .frame   = [] { shell_view::Frame(1, Gui); },
	    .closed  = [] { shell_view::Closed(1); },
	},
	{
	    .id      = "SpriteTestShell3",
	    .name    = "shimizoki-sprite-test/SpriteTestShell3",
	    .path    = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestShell3hd.json",
	    .layout  = [] { return shell_view::Layout(2); },
	    .bind    = [](ui::WidgetHandle panel, bool) { shell_view::Bind(2, Gui, panel); },
	    .refresh = [] {},
	    .frame   = [] { shell_view::Frame(2, Gui); },
	    .closed  = [] { shell_view::Closed(2); },
	},
	{
	    .id      = "SpriteTestShell4",
	    .name    = "shimizoki-sprite-test/SpriteTestShell4",
	    .path    = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestShell4hd.json",
	    .layout  = [] { return shell_view::Layout(3); },
	    .bind    = [](ui::WidgetHandle panel, bool) { shell_view::Bind(3, Gui, panel); },
	    .refresh = [] {},
	    .frame   = [] { shell_view::Frame(3, Gui); },
	    .closed  = [] { shell_view::Closed(3); },
	},
	{
	    .id      = "SpriteTestTable",
	    .name    = "shimizoki-sprite-test/SpriteTestTable",
	    .path    = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestTablehd.json",
	    .layout  = [] { return table_view::Layout("shimizoki-sprite-test/SpriteTestTable"); },
	    .bind    = [](ui::WidgetHandle panel, bool) { table_view::Bind(Gui, panel); },
	    .refresh = [] {},
	    .frame   = [] { table_view::Frame(Gui); },
	    .closed  = [] { table_view::Closed(Gui); },
	},
	{
	    .id      = "SpriteTestTableStyles",
	    .name    = "shimizoki-sprite-test/SpriteTestTableStyles",
	    .path    = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestTableStyleshd.json",
	    .layout  = [] { return table_view::StylesLayout("shimizoki-sprite-test/SpriteTestTableStyles"); },
	    .bind    = [](ui::WidgetHandle panel, bool) { table_view::BindStyles(Gui, panel); },
	    .refresh = [] {},
	    .frame   = {},
	    .closed  = {},
	},
	{
	    .id      = "SpriteTestCards",
	    .name    = "shimizoki-sprite-test/SpriteTestCards",
	    .path    = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestCardshd.json",
	    .layout  = [] { return cards_view::Layout("shimizoki-sprite-test/SpriteTestCards"); },
	    .bind    = [](ui::WidgetHandle panel, bool) { cards_view::Bind(Gui, panel); },
	    .refresh = [] {},
	    .frame   = [] { cards_view::Frame(Gui); },
	    .closed  = [] { cards_view::Closed(Gui); },
	},
	{
	    .id      = "SpriteTestButtons",
	    .name    = "shimizoki-sprite-test/SpriteTestButtons",
	    .path    = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestButtonshd.json",
	    .layout  = [] { return buttons_view::Layout("shimizoki-sprite-test/SpriteTestButtons"); },
	    .bind    = [](ui::WidgetHandle panel, bool) { buttons_view::Bind(Gui, panel); },
	    .refresh = [] {},
	    .frame   = {},
	    .closed  = {},
	},
	{
	    .id        = "SpriteTestInputs",
	    .name      = "shimizoki-sprite-test/SpriteTestInputs",
	    .path      = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestInputshd.json",
	    .layout    = [] { return inputs_view::Layout("shimizoki-sprite-test/SpriteTestInputs"); },
	    .bind      = [](ui::WidgetHandle panel, bool) { inputs_view::Bind(Gui, panel); },
	    .refresh   = [] {},
	    .frame     = [] { inputs_view::Frame(Gui); },
	    .closed    = [] { inputs_view::Closed(); },
	    .textEntry = true,
	},
	{
	    .id      = "SpriteTestFooter",
	    .name    = "shimizoki-sprite-test/SpriteTestFooter",
	    .path    = "data/global/ui/layouts/shimizoki-sprite-test/SpriteTestFooterhd.json",
	    .layout  = [] { return footer_view::Layout("shimizoki-sprite-test/SpriteTestFooter"); },
	    .bind    = [](ui::WidgetHandle panel, bool) { footer_view::Bind(Gui, panel); },
	    .refresh = [] {},
	    .frame   = {},
	    .closed  = {},
	} },
	{
	    .has     = [](bool) { return false; },
	    .apply   = [] {},
	    .discard = [](bool) {},
	    .ask     = [](bool) {},
	},
	Changed,
};

auto ShellCommand(std::string_view command) -> bool {
	for (size_t i = 0; i < shell_view::Count; ++i) {
		if (Group.IsOpen(ShellViews + i)) return shell_view::OnCommand(static_cast<int>(i), Gui, command);
	}
	return false;
}

auto __cdecl OnUiMessage(const D2RL::PluginContext* context, const D2RL::SharedEvents::UiMessageEvent* event, void*) noexcept -> D2RL::SharedEvents::UiMessageAction {
	using D2RL::SharedEvents::UiMessageAction;
	if (event->target == nullptr || event->command == nullptr || std::strcmp(event->target, PluginId) != 0) return UiMessageAction::Continue;

	const std::string_view command = event->command;
	if (Group.IsOpen(InputViews) && inputs_view::OnCommand(Gui, command)) {
		// a change event of a text box, or an arrow of a scrollbar
	} else if (command == "ToInputs") {
		Group.Show(InputViews);
		Group.Update();
	} else if (Group.IsOpen(FooterViews) && footer_view::OnCommand(command)) {
		// a sample button
	} else if (command == "ToFooter") {
		Group.Show(FooterViews);
		Group.Update();
	} else if (command == "InputsBack" || command == "FooterBack") {
		Group.Show(0);
		Group.Update();
	} else if (command == "Size") {
		Shown = static_cast<size_t>(Size.Selected(Gui).value_or(0)) % std::size(Views);
		Apply(context);
	} else if (command == "TopSlot") {
		Top = static_cast<size_t>(TopSlot.Selected(Gui).value_or(0)) % std::size(TopViews);
		Apply(context);
	} else if (command == "Frame") {
		Family = (Family + 1) % static_cast<int>(std::size(Families));
		Slots  = 0;
		Apply(context);
	} else if (command == "Title") {
		Title = !Title;
		Apply(context);
	} else if (command == "Slots") {
		Slots = (Slots + 1) % SlotSettings[Family];
		Apply(context);
	} else if (command == "Reroll") {
		++Seed;
		Apply(context);
	} else if (command == "ToTable" || command == "StylesBack") {
		Group.Show(TableViews);
		Group.Update();
	} else if (command == "TableStyles") {
		Group.Show(TableViews + 1);
		Group.Update();
	} else if (command == "TableBack") {
		Group.Show(0);
		Group.Update();
	} else if ((Group.IsOpen(TableViews) || Group.IsOpen(TableViews + 1)) && table_view::OnCommand(Gui, command)) {
		// a control of a table view
	} else if (command == "ToCards") {
		Group.Show(CardViews);
		Group.Update();
	} else if (command == "ToButtons") {
		Group.Show(CardViews + 1);
		Group.Update();
	} else if (command == "ButtonsBack") {
		Group.Show(CardViews);
		Group.Update();
	} else if (Group.IsOpen(CardViews + 1) && buttons_view::OnCommand(Gui, command)) {
		// a control of the buttons view
	} else if (command == "CardsBack") {
		Group.Show(0);
		Group.Update();
	} else if (Group.IsOpen(CardViews) && cards_view::OnCommand(Gui, command)) {
		// a control of the cards view
	} else if (command == "ToTabs") {
		Group.Show(1);
		Group.Update();
	} else if (command == "ToShell") {
		Group.Show(ShellViews);
		Group.Update();
	} else if (command == "ShellDone" || command == "Back") {
		Group.Show(0);
		Group.Update();
	} else if (command == "ShellNext") {
		for (size_t i = 0; i < shell_view::Count; ++i) {
			if (!Group.IsOpen(ShellViews + i)) continue;
			Group.Show(ShellViews + (i + 1) % shell_view::Count);
			Group.Update();
			break;
		}
	} else if (command == "Action") {
		context->LogInfo("Action was clicked.");
	} else if (command == "ToRows") {
		Group.Show(3);
		Group.Update();
	} else if (command == "ToText") {
		Group.Show(4);
		Group.Update();
	} else if (command == "TextBack") {
		Group.Show(3);
		Group.Update();
	} else if (command == "ToScroll") {
		Group.Show(5);
		Group.Update();
	} else if (command == "ScrollBack") {
		Group.Show(3);
		Group.Update();
	} else if (Group.IsOpen(5) && scroll_view::OnCommand(Gui, command)) {
		// a control of the sixth view
	} else if (ShellCommand(command)) {
		// a tab or the list of a shell sample
	} else if (command == "RowsBack") {
		Group.Show(0);
		Group.Update();
	} else if (rows_view::OnCommand(Gui, command)) {
		// a control of the fourth view
	} else if (command == "ToFrames") {
		Group.Show(2);
		Group.Update();
	} else if (command == "FramesBack") {
		Group.Show(1);
		Group.Update();
	} else if (frames_view::OnCommand(Gui, command)) {
		// a tab of the third view
	} else if (command == "TabsBack") {
		Group.Show(0);
		Group.Update();
	} else if (tabs_view::OnCommand(Gui, command)) {
		// a tab of the second view
	} else if (command == "RightSlot") {
		(void)Group.OnCommand("Close"); // the close button of the window
	} else if (command == "LeftSlot" || command == "TopSlotA" || command == "TopSlotB" || command == "TopSlotC") {
		context->LogInfo((std::string(command) + " was clicked.").c_str());
	} else {
		(void)Group.OnCommand(command);
	}
	return UiMessageAction::Consume;
}

auto __cdecl OnHotkey(const D2RL::PluginContext*, const D2RL::Input::ActionEvent* event, void*) noexcept -> D2RL::Input::ActionResult {
	if (!D2RL::Input::HasActionEventField(event, D2RL::Input::ActionEventRequiredSize) || event->kind != D2RL::Input::ActionEventKind::Pressed) return D2RL::Input::ActionResult::Ignored;
	return Group.Toggle() ? D2RL::Input::ActionResult::Handled : D2RL::Input::ActionResult::Ignored;
}

auto __cdecl OnConsole(D2R::Game::Client*, const D2RL::ConsoleCommandContext* command, void*) noexcept -> D2RL::ConsoleCommandResult {
	if (command == nullptr || command->plugin == nullptr) return D2RL::ConsoleCommandResult::Failed;
	return Group.Toggle() ? D2RL::ConsoleCommandResult::Handled : D2RL::ConsoleCommandResult::Failed;
}

auto __cdecl InGame() noexcept -> bool { return false; } // there are no changes to keep

}

D2RL_PLUGIN_EXPORT auto D2RLoaderGetPluginInfo() noexcept -> const D2RL::PluginInfo* {
	return &Info;
}

D2RL_PLUGIN_EXPORT auto D2RLoaderLoadPlugin(const D2RL::PluginContext* context) noexcept -> bool {
	if (context == nullptr) return false;
	const auto fail = [&](const char* what) {
		context->LogError((std::string("Sprite Test could not start: ") + what).c_str());
		return false;
	};

	const D2RL::WidgetService*      widgets = nullptr;
	const D2RL::SharedEventService* events  = nullptr;
	const D2RL::InputService*       input   = nullptr;
	if (context->QueryService(&widgets) != D2RL::ServiceQueryResult::Success || context->QueryService(&Panels) != D2RL::ServiceQueryResult::Success
	    || context->QueryService(&Threads) != D2RL::ServiceQueryResult::Success || context->QueryService(&Resources) != D2RL::ServiceQueryResult::Success
	    || context->QueryService(&events) != D2RL::ServiceQueryResult::Success || context->QueryService(&input) != D2RL::ServiceQueryResult::Success) {
		return fail("a service is missing.");
	}
	Gui = { context, widgets, PluginId };
	if (!Gui.Usable() || !D2RL::HasWidgetServiceField(widgets, D2RL::WidgetServiceSetImageSpriteFieldEnd)) return fail("widget functions.");

	for (Kind& kind : Kinds) {
		if (!kind.windows.Load(context, Resources, PluginId)) return fail("window art.");
	}
	if (!tabs_view::Load(context, Resources, PluginId)) return fail("tab art.");
	if (!frames_view::Load(context, Resources, PluginId)) return fail("border art.");
	rows_view::Load(context, Resources, PluginId);
	scroll_view::Load(context, Resources, input, widgets, PluginId);
	shell_view::Load(context, Resources, input, widgets, PluginId);
	table_view::Load(context, Resources, input, widgets, PluginId);
	cards_view::Load(context, Resources, PluginId);
	buttons_view::Load(context, Resources, PluginId);
	inputs_view::Load(context, Resources, input, widgets, PluginId);
	footer_view::Load(context, Resources, PluginId);
	if (!Group.Register(Gui, { .panels = Panels, .threads = Threads, .resources = Resources, .strings = nullptr, .inGame = InGame })) return fail("panel.");

	const D2RL::SharedEvents::UiMessageListener listener {
		.structSize = D2RL::SharedEvents::UiMessageListenerSize,
		.callback   = OnUiMessage,
	};
	D2RL::SharedEvents::ListenerHandle listenerHandle = D2RL::SharedEvents::InvalidHandle;
	if (events->registerUiMessageListener(context, &listener, &listenerHandle) != D2RL::SharedEvents::Result::Success) return fail("button listener.");

	const D2RL::Input::ActionRegistration action {
		.structSize       = D2RL::Input::ActionRegistrationSize,
		.logicalId        = "toggle-panel",
		.displayName      = "Sprite Test",
		.category         = "Shimizoki Suite",
		.defaultPrimary   = { .key = D2RL::Input::Key::U },
		.defaultSecondary = { .key = D2RL::Input::Key::None },
		.callback         = OnHotkey,
	};
	D2RL::Input::ActionHandle actionHandle = D2RL::Input::InvalidHandle;
	if (input->registerAction(context, &action, &actionHandle) != D2RL::Input::Result::Success) context->LogWarn("Could not register the hotkey. Use the console command spritetest.");

	const bool listening = Shoulders.Listen(context, input, [](int direction) {
		if (Group.IsOpen(1)) tabs_view::Step(Gui, direction);
		else if (Group.IsOpen(2)) frames_view::Step(Gui, direction);
		else return false;
		return true;
	});
	if (!listening) context->LogWarn("Could not listen to the controller.");

	context->LogInfo("Sprite Test loaded.");
	return context->RegisterConsoleCommand("spritetest", OnConsole, "Open or close the Sprite Test panel.");
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept {}
