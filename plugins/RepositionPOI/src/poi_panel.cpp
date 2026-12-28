#include "poi_panel.hpp"

#include "mover.hpp"
#include "poi.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/panel_group.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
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

// The settings of one thing. The panel has one block for each row, which shows the thing of the current page. Positions of the controls are inside of the block, so Placeable can hide all of them.
struct Block {
	explicit Block(int blockRow)
	    : row(blockRow), number(std::to_string(blockRow)), place("Block" + number, { Inner, BlocksY + blockRow * BlockHeight, InnerWidth, BlockHeight }), name("Name" + number),
	      here("Here" + number, app::Text.Ref("Here"), { HereX, 0, HereScale }, ui::SmallButton), custom("Custom" + number, 0, 58), wander("Wander" + number, 0, 0), wanderPlace("WanderPlace" + number, { WanderX, 58, InnerWidth - WanderX, ui::Checkbox::Size }),
	      x("X" + number, { SliderX, 136, SliderScale }, {}, [](int value) { return "X:  " + std::to_string(value); }, app::Text.Ref("TooltipX")),
	      y("Y" + number, { SliderX, 196, SliderScale }, {}, [](int value) { return "Y:  " + std::to_string(value); }, app::Text.Ref("TooltipY")), status("Status" + number) {}

	static constexpr int   SliderX   = InnerWidth - 495; // the scaled width of the track
	static constexpr int   WanderX   = 510;
	static constexpr float HereScale = 0.6F;
	static constexpr int   HereX     = InnerWidth - 220; // SmallButton width at HereScale

	auto Json() const -> std::string {
		constexpr int TextX = 85;
		return place.Json({
		    ui::TextBox("Name" + number, { 0, 0, HereX - 16, 56 }, "", { "$FontColorGoldYellow", "$MediumLargeFontSize", "left" }),
		    here.Json(),
		    custom.Json(),
		    ui::TextBox("CustomText" + number, { TextX, 58, WanderX - TextX, 66 }, app::Text.Ref("UseMyPosition")),
		    x.Json(),
		    y.Json(),
		    ui::TextBox("Status" + number, { 0, 254, InnerWidth, 44 }, "", { "$FontColorWhite", "$SmallFontSize", "left" }),
		    wanderPlace.Json({ wander.Json(), ui::TextBox("WanderText" + number, { TextX, 0, InnerWidth - WanderX - TextX, 66 }, app::Text.Ref("Wander")) }),
		});
	}

	// The sliders have the range of the town.
	void SetTown(const poi::Town& now) {
		if (town == &now) return;
		town = &now;
		x.SetRange({ now.x.min, now.x.max });
		y.SetRange({ now.y.min, now.y.max });
	}

	int           row;
	std::string   number;
	ui::Placeable place;
	ui::Label     name;
	ui::Button    here;
	ui::Checkbox  custom;
	ui::Checkbox  wander;
	ui::Placeable wanderPlace;
	ui::Slider    x;
	ui::Slider    y;
	ui::Label     status;

	const poi::Town* town = nullptr;
};

auto MakeBlocks() -> std::vector<Block> {
	std::vector<Block> blocks;
	for (int row = 0; row < PageRows; ++row) blocks.emplace_back(row);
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
std::vector<Block> Blocks = MakeBlocks();
ui::Mouse          Mouse;

int  ShownAct = 1;
int  Page     = 0;
bool Unsaved  = false; // the mouse still drags a slider

// The index of the thing that the block shows now.
auto ShownIn(const Block& block) -> std::optional<size_t> {
	int skip = Page * PageRows + block.row;
	for (size_t i = 0; i < poi::Pois.size(); ++i) {
		if (poi::Pois[i].act == ShownAct && skip-- == 0) return i;
	}
	return std::nullopt;
}

auto LastPage() -> int {
	return static_cast<int>(std::ranges::count(poi::Pois, ShownAct, &poi::Poi::act) - 1) / PageRows;
}

auto BuildLayout() -> std::string {
	ui::PanelLayout layout(Name, "Close", Frame);
	layout.Add(ui::Image("Frame", { Frame.x, Frame.y }, R"(PANEL\Waypoints\Waypoints_Base)"));
	layout.Add(ui::TextBox("Heading", { Frame.x + 91, Frame.y + 64, 972, 71 }, app::Text.Ref("Title"), ui::TitleStyle));
	layout.Add(Close.Json());
	layout.Add(Tabs.Json());
	layout.Add(ui::TextBox("Town", { Inner + ArrowWidth, TownY, InnerWidth - 2 * ArrowWidth, 71 }, "", { "$FontColorGoldYellow", "$XMediumLargeFontSize", "center" }));
	layout.Add(PreviousPlace.Json({ Previous.Json() }));
	layout.Add(NextPlace.Json({ Next.Json() }));
	for (const auto& block : Blocks) layout.Add(block.Json());
	return layout.Json();
}

// A name, from the game or from the plugin.
auto Shown(const std::string& key, const char* english) -> std::string {
	return key.starts_with("d2r:") ? app::Text.Game(key, english) : app::Text.Get(key);
}

auto StatusText(const poi::Status& status, const std::string& name) -> std::string {
	if (status.main.key.empty()) return app::Text.Get("HostOnly");
	const auto text = [&](const poi::Message& message) { return app::Text.Get(message.key, { name, std::to_string(message.x), std::to_string(message.y) }); };
	return status.extra.key.empty() ? text(status.main) : text(status.main) + " " + text(status.extra);
}

void Refresh() {
	const auto  now  = mover::Read();
	const auto& town = poi::Towns[static_cast<size_t>(ShownAct - 1)];
	Tabs.Set(Gui, ShownAct);
	const int last = LastPage();
	Town.Set(Gui, app::Text.Game(town.nameKey, town.name) + (last > 0 ? " " + std::to_string(Page + 1) + "/" + std::to_string(last + 1) : std::string {}));
	PreviousPlace.Show(Gui, Page > 0);
	NextPlace.Show(Gui, Page < last);
	for (auto& block : Blocks) {
		const auto shown = ShownIn(block);
		block.place.Show(Gui, shown.has_value());
		if (!shown) continue;
		const auto& settings = now.settings[*shown];
		const auto  name     = Shown(poi::NameKey(poi::Pois[*shown]), poi::Pois[*shown].name);
		block.name.Set(Gui, name);
		block.here.SetEnabled(Gui, now.player[static_cast<size_t>(ShownAct - 1)].has_value());
		block.custom.Set(Gui, settings.custom);
		block.wanderPlace.Show(Gui, poi::CanWander(poi::Pois[*shown]));
		block.wander.Set(Gui, settings.wander);
		block.SetTown(town);
		block.x.Set(Gui, settings.x);
		block.y.Set(Gui, settings.y);
		block.status.Set(Gui, StatusText(now.status[*shown], name));
	}
}

void Bind(ui::WidgetHandle panel) {
	Close.Bind(Gui, panel);
	Tabs.Bind(Gui, panel);
	Previous.Bind(Gui, panel);
	Next.Bind(Gui, panel);
	PreviousPlace.Bind(Gui, panel);
	NextPlace.Bind(Gui, panel);
	Town.Bind(Gui, panel);
	for (auto& block : Blocks) {
		block.place.Bind(Gui, panel);
		block.name.Bind(Gui, panel);
		block.here.Bind(Gui, panel);
		block.custom.Bind(Gui, panel);
		block.wanderPlace.Bind(Gui, panel);
		block.wander.Bind(Gui, panel);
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
	const auto now = mover::Read();
	for (auto& block : Blocks) {
		const auto shown = ShownIn(block);
		if (!shown) continue;
		auto       settings = now.settings[*shown];
		const bool x        = block.x.Drag(Gui, Mouse, settings.x);
		const bool y        = block.y.Drag(Gui, Mouse, settings.y);
		if (!x && !y) continue;
		settings.custom = true;
		mover::Change(*shown, settings);
		Unsaved = true;
	}
	if (!Mouse.Down()) SaveChanges();
}

// Returns false if the command is not from a setting.
auto OnSetting(std::string_view command) -> bool {
	for (const auto& block : Blocks) {
		const auto shown = ShownIn(block);
		if (!shown) continue;
		const auto now      = mover::Read();
		auto       settings = now.settings[*shown];
		if (command == "Custom" + block.number) settings.custom = !settings.custom;
		else if (command == "Wander" + block.number) settings.wander = !settings.wander;
		else if (command == "Here" + block.number) {
			const auto player = now.player[static_cast<size_t>(ShownAct - 1)];
			if (!player) return true;
			settings.custom = true;
			settings.x      = player->x;
			settings.y      = player->y;
		} else if (block.x.OnCommand(command, settings.x) || block.y.OnCommand(command, settings.y)) settings.custom = true;
		else continue;
		mover::Change(*shown, settings);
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
	else if (Tabs.OnCommand(Gui, command, ShownAct)) Page = 0;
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
	Tabs.Load(Gui.context, resources, app::PluginId);
	return Group.Register(Gui, { .panels = app::Panels, .threads = app::Threads, .resources = resources, .strings = strings, .inGame = app::IsInGame });
}

auto Toggle() -> bool { return Group.Toggle(); }
auto Reveal() -> bool { return Group.Reveal(); }

auto __cdecl OnUiMessage(const D2RL::PluginContext*, const D2RL::SharedEvents::UiMessageEvent* event, void*) noexcept -> D2RL::SharedEvents::UiMessageAction {
	using D2RL::SharedEvents::UiMessageAction;
	if (event->target == nullptr || event->command == nullptr || std::strcmp(event->target, app::PluginId) != 0) return UiMessageAction::Continue;

	const std::string_view command = event->command;
	if (!Group.OnCommand(command) && !OnSetting(command)) (void)OnPage(command);
	Group.Update();
	return UiMessageAction::Consume;
}

}
