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
constexpr auto    WindowSpec  = ui::shell::Side();
constexpr auto    Content     = ui::shell::PlacesOf(WindowSpec, true).body;
constexpr int     Inner       = Content.x; // the content starts here
constexpr int     InnerWidth  = Content.width;
constexpr int     TownY       = Content.y;
constexpr int     BlocksY     = Content.y + 72;
constexpr int     BlockHeight = 333;
constexpr int     PageRows    = 3; // blocks on the screen
constexpr int     ListWidth   = InnerWidth; // the rows and their scrollbar
constexpr int     BlockWidth  = ListWidth - ui::List::Gutter - ui::scroll::Width;
constexpr int     ValueRoom   = 74; // for the number left of a slider
// Stacked sliders are higher than a block, and the blocks then cover each other.
static_assert(BlocksY + 3 * BlockHeight <= Content.y + Content.height);
static_assert(ui::flex::Resolve(BlockWidth, ValueRoom + ui::Scaled(ui::slider::Width, ui::theme::SliderScale), ValueRoom + ui::Scaled(ui::slider::Width, ui::theme::SliderMinScale)).variant == ui::flex::Variant::Inline);

// The index of the thing that a block shows now. The blocks are the slots of a list of everything in the act.
auto ShownIn(int blockRow) -> std::optional<size_t>;

int ShownAct = 1;
ui::List        Things { "Things", { Inner, BlocksY, ListWidth, PageRows * BlockHeight }, { .rowHeight = BlockHeight, .gap = 0 } };
ui::ScrollInput Scrolling;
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
	    .ValueWidth(ValueRoom);
}

auto StatusOf(int row) -> std::string;

// The settings of one thing. There is one block for each slot of the list. Positions of the controls are inside of the block.
struct Block {
	explicit Block(int blockRow)
	    : row(blockRow), number(std::to_string(blockRow)), name("Name" + number),
	      here("Here" + number, app::Text.Ref("Here"), { HereX, 0, HereScale }, ui::SmallButton),
	      rows("Poi" + number, { 0, HeadHeight, BlockWidth, BlockHeight - HeadHeight }, {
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
	      }, { 64, 0 }) {}

	static constexpr int   HeadHeight = 58;
	static constexpr float HereScale  = 0.6F;
	static constexpr int   HereX      = BlockWidth - 220; // SmallButton width at HereScale

	auto Json() const -> std::vector<std::string> {
		return {
		    ui::TextBox("Name" + number, { 0, 0, HereX - 16, 56 }, "", { "$FontColorGoldYellow", "$MediumLargeFontSize", "left" }),
		    here.Json(),
		    rows.Json(),
		};
	}

	int           row;
	std::string   number;
	ui::Label     name;
	ui::Button    here;
	form::Form    rows;
};

auto MakeBlocks() -> std::vector<Block> {
	std::vector<Block> blocks;
	for (int row = 0; row < PageRows; ++row) blocks.emplace_back(row);
	return blocks;
}

// The act tabs draw the gold border of their page themselves.
ui::PanelShell     Shell { Name, WindowSpec, { .title = app::Text.Ref("Title"), .tabs = true, .border = ui::shell::Border::None } };
ui::ActTabs        Tabs { { Shell.TabRow().x, Shell.TabRow().y } };
ui::Label          Town { "Town" };
std::vector<Block> Blocks = MakeBlocks();
ui::Mouse          Mouse;

auto ShownIn(int blockRow) -> std::optional<size_t> {
	const auto item = Things.ItemOf(blockRow);
	if (!item) return std::nullopt;
	int skip = *item;
	for (size_t i = 0; i < poi::Pois.size(); ++i) {
		if (poi::Pois[i].act == ShownAct && skip-- == 0) return i;
	}
	return std::nullopt;
}

auto InAct() -> int { return static_cast<int>(std::ranges::count(poi::Pois, ShownAct, &poi::Poi::act)); }

auto BuildLayout() -> std::string {
	ui::PanelLayout layout = Shell.Layout();
	layout.Add(Tabs.Json());
	layout.Add(ui::TextBox("Town", { Inner, TownY, InnerWidth, 71 }, "", { "$FontColorGoldYellow", "$XMediumLargeFontSize", "center", true }));
	for (auto& block : Blocks) block.rows.Localize(app::Text);
	layout.Add(Things.Json([](int slot, const ui::Box&) { return Blocks[static_cast<size_t>(slot)].Json(); }));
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

void FillBlock(int slot) {
	auto&      block = Blocks[static_cast<size_t>(slot)];
	const auto shown = ShownIn(slot);
	if (!shown) return;
	block.name.Set(Gui, Shown(poi::NameKey(poi::Pois[*shown]), poi::Pois[*shown].name));
	block.here.SetEnabled(Gui, mover::Read().player[static_cast<size_t>(ShownAct - 1)].has_value());
	block.rows.Refresh(Gui);
}

void Refresh() {
	const auto& town = TownNow();
	Tabs.Set(Gui, ShownAct);
	Town.Set(Gui, app::Text.Game(town.nameKey, town.name));
	Things.SetCount(Gui, InAct()); // fills the blocks
}

void Bind(ui::WidgetHandle panel) {
	Shell.Bind(Gui, panel);
	Tabs.Bind(Gui, panel);
	Town.Bind(Gui, panel);
	for (auto& block : Blocks) {
		block.name.Bind(Gui, panel);
		block.here.Bind(Gui, panel);
		block.rows.Bind(Gui, panel);
	}
	Things.SetFill([](int slot, int) { FillBlock(slot); });
	Things.Bind(Gui, panel);
	Mouse.Reset();
	Refresh();
}

void SaveChanges() {
	if (std::exchange(Unsaved, false)) mover::Save(Gui.context);
}

void OnFrame() {
	Mouse.Update();
	Scrolling.Frame();
	if (Things.Frame(Gui, Mouse)) Mouse.Reset(); // a press that moved the list must not go on to a slider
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

// Returns false if the command is not from a tab or an arrow of the list.
auto OnPage(std::string_view command) -> bool {
	if (Things.OnCommand(Gui, command)) return true;
	if (!Tabs.OnCommand(Gui, command, ShownAct)) return false;
	Things.ScrollToTop(Gui);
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
	        .closed  =
	            [] {
		            Things.Closed();
		            Shell.Closed();
		            SaveChanges();
	            },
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

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings, const D2RL::InputService* input) -> bool {
	Tabs.Load(Gui.context, resources, app::PluginId);
	Scrolling.Add(Things);
	Shell.Load(Gui.context, resources, app::PluginId, Scrolling);
	if (!Scrolling.Listen(Gui.context, input, Gui.widgets)) Gui.context->LogInfo("This D2RLoader cannot scroll the panel with the mouse wheel.");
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
