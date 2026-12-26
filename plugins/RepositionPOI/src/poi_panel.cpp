#include "poi_panel.hpp"

#include "mover.hpp"
#include "poi.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/panel_group.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace poi_panel {

namespace {

using app::Gui;

constexpr char Id[]   = "RepositionPoi";
constexpr char Name[] = "shimizoki-reposition-poi/RepositionPoi";
constexpr char Path[] = "data/global/ui/layouts/shimizoki-reposition-poi/RepositionPoihd.json";

// The frame and the tabs are from the waypoint panel, as in Allowed Terror Zones.
constexpr ui::Box Frame { -581, -874, 1'162, 1'507 };
constexpr int     Inner       = Frame.x + 175; // the content starts here
constexpr int     InnerWidth  = 815;
constexpr int     TownY       = Frame.y + 282;
constexpr int     BlocksY     = Frame.y + 372;
constexpr int     BlockHeight = 328;
constexpr int     PageRows    = 3;
constexpr int     ArrowWidth  = 72;
constexpr float   SliderScale = 0.8F;

// The settings of one thing. Positions of the controls are inside of the block, so Placeable can hide all of them.
struct Block {
	// `row` counts the things of the same act.
	Block(size_t poiIndex, int row)
	    : index(poiIndex), page(row / PageRows), number(std::to_string(poiIndex)), place("Block" + number, { Inner, BlocksY + row % PageRows * BlockHeight, InnerWidth, BlockHeight }),
	      here("Here" + number, "Here", { HereX, 0, HereScale }, ui::SmallButton), custom("Custom" + number, 0, 58), wander("Wander" + number, WanderX, 58),
	      x("X" + number, { SliderX, 136, SliderScale }, { -poi::MaxOffset, poi::MaxOffset }, [](int value) { return "X:  " + std::to_string(value); }, "Distance from the stash.\nHigher is down and to the right on the screen."),
	      y("Y" + number, { SliderX, 196, SliderScale }, { -poi::MaxOffset, poi::MaxOffset }, [](int value) { return "Y:  " + std::to_string(value); }, "Distance from the stash.\nHigher is down and to the left on the screen."), status("Status" + number) {}

	static constexpr int   SliderX   = InnerWidth - 495; // the scaled width of the track
	static constexpr int   WanderX   = 510;
	static constexpr float HereScale = 0.6F;
	static constexpr int   HereX     = InnerWidth - 220; // SmallButton width at HereScale

	auto Json() const -> std::string {
		constexpr int            TextX = 85;
		std::vector<std::string> parts {
		    ui::TextBox("Name" + number, { 0, 0, HereX - 16, 56 }, poi::Pois[index].name, { "$FontColorGoldYellow", "$MediumLargeFontSize", "left" }),
		    here.Json(),
		    custom.Json(),
		    ui::TextBox("CustomText" + number, { TextX, 58, WanderX - TextX, 66 }, "Use my position"),
		    x.Json(),
		    y.Json(),
		    ui::TextBox("Status" + number, { 0, 254, InnerWidth, 44 }, "", { "$FontColorWhite", "$SmallFontSize", "left" }),
		};
		if (CanWander()) {
			parts.push_back(wander.Json());
			parts.push_back(ui::TextBox("WanderText" + number, { WanderX + TextX, 58, InnerWidth - WanderX - TextX, 66 }, "Wander"));
		}
		return place.Json(parts);
	}

	auto CanWander() const -> bool { return poi::Pois[index].kind == poi::Kind::Npc; }

	size_t        index;
	int           page;
	std::string   number;
	ui::Placeable place;
	ui::Button    here;
	ui::Checkbox  custom;
	ui::Checkbox  wander;
	ui::Slider    x;
	ui::Slider    y;
	ui::Label     status;
};

auto MakeBlocks() -> std::vector<Block> {
	std::vector<Block>                      blocks;
	std::array<int, poi::Towns.size() + 1> rows {};
	for (size_t i = 0; i < poi::Pois.size(); ++i) blocks.emplace_back(i, rows[static_cast<size_t>(poi::Pois[i].act)]++);
	return blocks;
}

ui::CloseButton    Close { "Close", { Frame.x + Frame.width - 87, Frame.y + 9 } };
ui::ActTabs        Tabs { { Frame.x + 148, Frame.y + 201 } };
// The arrows next to the name of the town. A town with more than PageRows things has more than one page.
ui::SquareButton   Previous { "PreviousPage", { 0, 0, 0.8F }, ui::BackIcon };
ui::SquareButton   Next { "NextPage", { 0, 0, 0.8F }, { R"(PauseMenu\RightArrow)", ui::BackIcon.at } };
ui::Placeable      PreviousPlace { "PreviousPlace", { Inner, TownY, ArrowWidth, 71 } };
ui::Placeable      NextPlace { "NextPlace", { Inner + InnerWidth - ArrowWidth, TownY, ArrowWidth, 71 } };
ui::Label          Town { "Town" };
ui::Label          Empty { "Empty" };
std::vector<Block> Blocks = MakeBlocks();
ui::Mouse          Mouse;

int  ShownAct = 1;
int  Page     = 0;
bool Unsaved  = false; // the mouse still drags a slider

auto IsShown(const Block& block) -> bool { return poi::Pois[block.index].act == ShownAct && block.page == Page; }

auto LastPage() -> int {
	int last = 0;
	for (const auto& block : Blocks) {
		if (poi::Pois[block.index].act == ShownAct) last = std::max(last, block.page);
	}
	return last;
}

auto BuildLayout() -> std::string {
	ui::PanelLayout layout(Name, "Close", Frame);
	layout.Add(ui::Image("Frame", { Frame.x, Frame.y }, R"(PANEL\Waypoints\Waypoints_Base)"));
	layout.Add(ui::TextBox("Heading", { Frame.x + 91, Frame.y + 64, 972, 71 }, "Reposition POI", ui::TitleStyle));
	layout.Add(Close.Json());
	layout.Add(Tabs.Json());
	layout.Add(ui::TextBox("Town", { Inner + ArrowWidth, TownY, InnerWidth - 2 * ArrowWidth, 71 }, "", { "$FontColorGoldYellow", "$XMediumLargeFontSize", "center" }));
	layout.Add(PreviousPlace.Json({ Previous.Json() }));
	layout.Add(NextPlace.Json({ Next.Json() }));
	layout.Add(ui::TextBox("Empty", { Inner, BlocksY, InnerWidth, 66 }, "", { "$FontColorWhite", "$MediumFontSize", "center" }));
	for (const auto& block : Blocks) layout.Add(block.Json());
	return layout.Json();
}

void Refresh() {
	const auto now   = mover::Read();
	bool       empty = true;
	Tabs.Set(Gui, ShownAct);
	const int last = LastPage();
	Town.Set(Gui, poi::Towns[static_cast<size_t>(ShownAct - 1)].name + (last > 0 ? "  " + std::to_string(Page + 1) + "/" + std::to_string(last + 1) : std::string {}));
	PreviousPlace.Show(Gui, Page > 0);
	NextPlace.Show(Gui, Page < last);
	for (auto& block : Blocks) {
		const bool shown = IsShown(block);
		block.place.Show(Gui, shown);
		if (!shown) continue;
		empty                = false;
		const auto& settings = now.settings[block.index];
		block.here.SetEnabled(Gui, now.player[static_cast<size_t>(ShownAct - 1)].has_value());
		block.custom.Set(Gui, settings.custom);
		if (block.CanWander()) block.wander.Set(Gui, settings.wander);
		block.x.Set(Gui, settings.x);
		block.y.Set(Gui, settings.y);
		const auto& status = now.status[block.index];
		block.status.Set(Gui, status.empty() ? "Changes show in a game that you host." : status);
	}
	Empty.Set(Gui, empty ? "Nothing can be moved in this town yet." : "");
}

void Bind(ui::WidgetHandle panel) {
	Close.Bind(Gui, panel);
	Tabs.Bind(Gui, panel);
	Previous.Bind(Gui, panel);
	Next.Bind(Gui, panel);
	PreviousPlace.Bind(Gui, panel);
	NextPlace.Bind(Gui, panel);
	Town.Bind(Gui, panel);
	Empty.Bind(Gui, panel);
	for (auto& block : Blocks) {
		block.place.Bind(Gui, panel);
		block.here.Bind(Gui, panel);
		block.custom.Bind(Gui, panel);
		if (block.CanWander()) block.wander.Bind(Gui, panel);
		block.x.Bind(Gui, panel);
		block.y.Bind(Gui, panel);
		block.status.Bind(Gui, panel);
	}
	Mouse.Reset();
	Refresh();
}

void SaveChanges() {
	if (std::exchange(Unsaved, false)) mover::Save(Gui.context);
}

void OnFrame() {
	Mouse.Update();
	for (auto& block : Blocks) {
		if (!IsShown(block)) continue;
		auto       settings = mover::Read().settings[block.index];
		const bool x        = block.x.Drag(Gui, Mouse, settings.x);
		const bool y        = block.y.Drag(Gui, Mouse, settings.y);
		if (!x && !y) continue;
		settings.custom = true;
		mover::Change(block.index, settings);
		Unsaved = true;
	}
	if (!Mouse.Down()) SaveChanges();
}

// Returns false if the command is not from a setting.
auto OnSetting(std::string_view command) -> bool {
	for (const auto& block : Blocks) {
		const auto now      = mover::Read();
		auto       settings = now.settings[block.index];
		if (command == "Custom" + block.number) settings.custom = !settings.custom;
		else if (command == "Wander" + block.number) settings.wander = !settings.wander;
		else if (command == "Here" + block.number) {
			const auto player = now.player[static_cast<size_t>(poi::Pois[block.index].act - 1)];
			if (!player) return true;
			settings.custom = true;
			settings.x      = player->x;
			settings.y      = player->y;
		} else if (block.x.OnCommand(command, settings.x) || block.y.OnCommand(command, settings.y)) settings.custom = true;
		else continue;
		mover::Change(block.index, settings);
		Unsaved = true;
		SaveChanges();
		return true;
	}
	return false;
}

// Returns false if the command is not from a tab or an arrow.
auto OnPage(std::string_view command) -> bool {
	if (command == "PreviousPage") Page = std::max(Page - 1, 0);
	else if (command == "NextPage") Page = std::min(Page + 1, LastPage());
	else if (ui::ActTabs::OnCommand(command, ShownAct)) Page = 0;
	else return false;
	return true;
}

ui::PanelGroup Group {
	{
	    {
	        .id      = Id,
	        .name    = Name,
	        .path    = Path,
	        .layout  = BuildLayout,
	        .bind    = [](ui::WidgetHandle panel, bool) { Bind(panel); },
	        .refresh = Refresh,
	        .frame   = OnFrame,
	        .closed  = SaveChanges,
	    },
	},
	{
	    // Nothing waits for Apply.
	    .has     = [](bool) { return false; },
	    .apply   = [] {},
	    .discard = [](bool) {},
	    .ask     = [](bool) {},
	},
	app::Dirty,
};

}

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings) -> bool {
	return Group.Register(Gui, { .panels = app::Panels, .threads = app::Threads, .resources = resources, .strings = strings, .inGame = app::IsInGame });
}

auto Toggle() -> bool { return Group.Toggle(); }

auto __cdecl OnUiMessage(const D2RL::PluginContext*, const D2RL::SharedEvents::UiMessageEvent* event, void*) noexcept -> D2RL::SharedEvents::UiMessageAction {
	using D2RL::SharedEvents::UiMessageAction;
	if (event->target == nullptr || event->command == nullptr || std::strcmp(event->target, app::PluginId) != 0) return UiMessageAction::Continue;

	const std::string_view command = event->command;
	if (!Group.OnCommand(command) && !OnSetting(command)) (void)OnPage(command);
	Group.Update();
	return UiMessageAction::Consume;
}

}
