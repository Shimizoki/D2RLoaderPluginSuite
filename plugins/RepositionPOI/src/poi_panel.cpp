#include "poi_panel.hpp"

#include "mover.hpp"
#include "poi.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/form.hpp>
#include <d2rl_ui/panel_group.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace poi_panel {

namespace {

using app::Gui;
namespace form = d2rl_ui::form;

constexpr char Id[]   = "RepositionPoi";
constexpr char Name[] = "shimizoki-reposition-poi/RepositionPoi";
constexpr char Path[] = "data/global/ui/layouts/shimizoki-reposition-poi/RepositionPoihd.json";

// The frame and the tabs are from the waypoint panel, as in Allowed Terror Zones.
constexpr ui::Box Frame { -581, -874, 1'162, 1'507 };
constexpr int     Inner       = Frame.x + 175; // the content starts here
constexpr int     InnerWidth  = 815;
constexpr int     TownY       = Frame.y + 282;
constexpr int     BlocksY     = Frame.y + 362;
constexpr int     BlockHeight = 338;
constexpr int     PageRows    = 3;
constexpr int     ArrowWidth  = 72;
constexpr int     ArrowOut    = 50; // the page arrows stand this far outside the content, to leave room for the town name

// The index of the thing that a block shows now.
auto ShownIn(int blockRow) -> std::optional<size_t>;

int ShownAct = 1;
int Page     = 0;
bool Unsaved = false; // the mouse still drags a slider

auto SettingsOf(int blockRow) -> poi::Settings {
	const auto shown = ShownIn(blockRow);
	return shown ? mover::Read().settings[*shown] : poi::Settings {};
}

// Changes the settings of the thing that a block shows. They are saved when the mouse button is up.
template <class Change> void Edit(int blockRow, Change change) {
	const auto shown = ShownIn(blockRow);
	if (!shown) return;
	auto settings = mover::Read().settings[*shown];
	change(settings);
	mover::Change(*shown, settings);
	Unsaved = true;
}

auto TownNow() -> const poi::Town& { return poi::Towns[static_cast<size_t>(ShownAct - 1)]; }

auto Flag(int row, bool poi::Settings::* member) -> form::Bool {
	return { [row, member] { return SettingsOf(row).*member; }, [row, member](bool value) { Edit(row, [=](poi::Settings& settings) { settings.*member = value; }); } };
}

// A distance from the stash. Moving it turns on the own position.
auto Axis(int row, const char* id, int poi::Settings::* member, const char* tooltip, std::function<ui::Range()> range) -> form::Node {
	return form::Slider(id, id, {}, [](int value) { return std::to_string(value); },
	    { [row, member] { return SettingsOf(row).*member; },
	        [row, member](int value) {
		        Edit(row, [=](poi::Settings& settings) {
			        settings.*member = value;
			        settings.custom  = true;
		        });
	        } })
	    .Tooltip(tooltip)
	    .Limits(std::move(range))
	    .ValueWidth(100);
}

auto StatusOf(int row) -> std::string;

// The settings of one thing. The panel has one block for each row, which shows the thing of the current page. Positions of the controls are inside of the block, so Placeable can hide all of them.
struct Block {
	explicit Block(int blockRow)
	    : row(blockRow), number(std::to_string(blockRow)), place("Block" + number, { Inner, BlocksY + blockRow * BlockHeight, InnerWidth, BlockHeight }), name("Name" + number),
	      here("Here" + number, app::Text.Ref("Here"), { HereX, 0, HereScale }, ui::SmallButton),
	      rows("Poi" + number, { 0, HeadHeight, InnerWidth, BlockHeight - HeadHeight }, {
	          form::Group(2, {
	              form::Toggle("Custom", "Enable", Flag(blockRow, &poi::Settings::custom)),
	              form::Toggle("Wander", "Wander", Flag(blockRow, &poi::Settings::wander)).Visible([blockRow] {
		              const auto shown = ShownIn(blockRow);
		              return shown && poi::CanWander(poi::Pois[*shown]);
	              }),
	          }),
	          Axis(blockRow, "X", &poi::Settings::x, "TooltipX",
	              [] { return ui::Range { TownNow().x.min, TownNow().x.max }; }),
	          Axis(blockRow, "Y", &poi::Settings::y, "TooltipY",
	              [] { return ui::Range { TownNow().y.min, TownNow().y.max }; }),
	          form::Text("Status", "HostOnly").Title([blockRow] { return StatusOf(blockRow); }).LabelLines(2), // room for a long one
	      }, { 64, 64, 0 }) {}

	static constexpr int   HeadHeight = 58;
	static constexpr float HereScale  = 0.6F;
	static constexpr int   HereX      = InnerWidth - 220; // SmallButton width at HereScale

	auto Json() const -> std::string {
		return place.Json({
		    ui::TextBox("Name" + number, { 0, 0, HereX - 16, 56 }, "", { "$FontColorGoldYellow", "$MediumLargeFontSize", "left" }),
		    here.Json(),
		    rows.Json(),
		});
	}

	int           row;
	std::string   number;
	ui::Placeable place;
	ui::Label     name;
	ui::Button    here;
	form::Form    rows;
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
ui::Placeable      PreviousPlace { "PreviousPlace", { Inner - ArrowOut, TownY, ArrowWidth, 71 } };
ui::Placeable      NextPlace { "NextPlace", { Inner + InnerWidth - ArrowWidth + ArrowOut, TownY, ArrowWidth, 71 } };
ui::Label          Town { "Town" };
std::vector<Block> Blocks = MakeBlocks();
ui::Mouse          Mouse;

auto ShownIn(int blockRow) -> std::optional<size_t> {
	int skip = Page * PageRows + blockRow;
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
	layout.Add(ui::TextBox("Town", { Inner + ArrowWidth - ArrowOut, TownY, InnerWidth - 2 * (ArrowWidth - ArrowOut), 71 }, "", { "$FontColorGoldYellow", "$XMediumLargeFontSize", "center", true }));
	layout.Add(PreviousPlace.Json({ Previous.Json() }));
	layout.Add(NextPlace.Json({ Next.Json() }));
	for (auto& block : Blocks) {
		block.rows.Localize(app::Text);
		layout.Add(block.Json());
	}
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

auto StatusOf(int row) -> std::string {
	const auto shown = ShownIn(row);
	if (!shown) return {};
	return StatusText(mover::Read().status[*shown], Shown(poi::NameKey(poi::Pois[*shown]), poi::Pois[*shown].name));
}

void Refresh() {
	const auto  now  = mover::Read();
	const auto& town = TownNow();
	Tabs.Set(Gui, ShownAct);
	const int last = LastPage();
	Town.Set(Gui, app::Text.Game(town.nameKey, town.name) + (last > 0 ? " " + std::to_string(Page + 1) + "/" + std::to_string(last + 1) : std::string {}));
	PreviousPlace.Show(Gui, Page > 0);
	NextPlace.Show(Gui, Page < last);
	for (auto& block : Blocks) {
		const auto shown = ShownIn(block.row);
		block.place.Show(Gui, shown.has_value());
		if (!shown) continue;
		const auto name = Shown(poi::NameKey(poi::Pois[*shown]), poi::Pois[*shown].name);
		block.name.Set(Gui, name);
		block.here.SetEnabled(Gui, now.player[static_cast<size_t>(ShownAct - 1)].has_value());
		block.rows.Refresh(Gui);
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
		block.rows.Bind(Gui, panel);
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
		if (ShownIn(block.row)) (void)block.rows.Frame(Gui, Mouse);
	}
	if (!Mouse.Down()) SaveChanges();
}

// Returns false if the command is not from a setting.
auto OnSetting(std::string_view command) -> bool {
	for (auto& block : Blocks) {
		if (!ShownIn(block.row)) continue;
		if (command == "Here" + block.number) {
			const auto player = mover::Read().player[static_cast<size_t>(ShownAct - 1)];
			if (!player) return true;
			Edit(block.row, [&](poi::Settings& settings) {
				settings.custom = true;
				settings.x      = player->x;
				settings.y      = player->y;
			});
		} else if (!block.rows.OnCommand(Gui, command)) {
			continue;
		}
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
