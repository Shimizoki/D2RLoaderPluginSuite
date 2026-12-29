#include "shell_view.hpp"

#include <d2rl_ui/shell.hpp>

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ui = d2rl_ui;

namespace shell_view {

namespace {

constexpr const char* Names[Count] { "shimizoki-sprite-test/SpriteTestShell1", "shimizoki-sprite-test/SpriteTestShell2",
	"shimizoki-sprite-test/SpriteTestShell3", "shimizoki-sprite-test/SpriteTestShell4" };
constexpr int ListItems = 60;

ui::ScrollInput Scrolling;
ui::TabSprites  TabPictures;

struct Sample {
	Sample(int index, const ui::shell::Spec& spec, ui::ShellProps props, const char* what)
	    : shell(Names[index], spec, std::move(props)), text(what),
	      pick("Pick", shell.Body().x, shell.Body().y + 140, { "A closed dropdown", "Another choice" }),
	      next("ShellNext", "Next", { shell.Body().x, shell.Body().y + shell.Body().height - 66, 0.7F }, ui::SmallButton),
	      done("ShellDone", "Done", { shell.Body().x + shell.Body().width - 256, shell.Body().y + shell.Body().height - 66, 0.7F }, ui::SmallButton) {
		const ui::Box row = shell.TabRow();
		if (row.width > 0) {
			tabs.emplace("ShellTabs", std::vector<std::string> { "First", "Second", "Third" }, row.x, row.y, row.width);
			tabs->AddSprites(TabPictures);
		}
	}

	ui::PanelShell             shell;
	const char*                text;
	std::optional<ui::TabList> tabs;
	ui::Dropdown               pick;
	ui::Button                 next, done;
};

auto Make() -> std::array<std::unique_ptr<Sample>, Count> {
	using ui::shell::Dialog;
	using ui::shell::Side;
	return {
		std::make_unique<Sample>(0, Side(), ui::ShellProps { .title = "Side, picture", .tabs = true }, "1 of 4: the waypoint picture, gold border"),
		std::make_unique<Sample>(1, Side(1420), ui::ShellProps { .title = "Side, built frame", .tabs = true, .back = true, .actions = 1 }, "2 of 4: built frame, back and one action"),
		std::make_unique<Sample>(2, Dialog(1805, 747), ui::ShellProps { .title = "Dialog", .seed = 2 }, "3 of 4: a dialog without tabs"),
		std::make_unique<Sample>(3, Dialog(1500, 1500, -80), ui::ShellProps { .title = "Dialog with tabs and a title that is much too long to fit between the corners of its window", .tabs = true, .seed = 3 }, "4 of 4: tabs on a box, with a list"),
	};
}

std::array<std::unique_ptr<Sample>, Count> Samples = Make();

ui::SquareButton Action { "Action", Samples[1]->shell.ActionSlot(0), ui::BackIcon, "An action" };

// The list of the last sample.
auto ListBox() -> ui::Box {
	const ui::Box body = Samples[3]->shell.Body();
	return { body.x, body.y + 240, body.width, 700 };
}
ui::List Long { "ShellList", ListBox(), { .rowHeight = 60, .gap = 4 } };
std::vector<std::unique_ptr<ui::Label>> LongRows;
ui::Mouse Pointer;

}

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::InputService* input, const D2RL::WidgetService* widgets, const char* pluginId) {
	for (auto& sample : Samples) sample->shell.Load(context, resources, pluginId, Scrolling);
	(void)TabPictures.Load(context, resources, pluginId);
	for (int slot = 0; slot < Long.Slots(); ++slot) LongRows.push_back(std::make_unique<ui::Label>("ShellListName" + std::to_string(slot)));
	Scrolling.Add(Long);
	if (!Scrolling.Listen(context, input, widgets)) context->LogWarn("Could not listen to the wheel and the controller.");
}

auto Layout(int index) -> std::string {
	Sample&       sample = *Samples[static_cast<size_t>(index)];
	const ui::Box body   = sample.shell.Body();
	const ui::TextStyle left { "$FontColorLightGold", "$MediumFontSize", "left" };
	const ui::TextStyle right { "$FontColorLightGold", "$MediumFontSize", "right" };

	ui::PanelLayout layout = sample.shell.Layout();
	if (sample.tabs) layout.Add(sample.tabs->Json(TabPictures, sample.shell.Border()));
	layout.Add(ui::Element("RectangleWidget", "BodyMark", ui::Fields(body).Raw("color", "[0.2,0.5,0.9,0.12]")));
	layout.Add(ui::TextBox("Where", { body.x, body.y, body.width, 50 }, sample.text, left));
	layout.Add(ui::TextBox("Right", { body.x, body.y + 60, body.width, 50 }, "Right edge of the body", right));
	layout.Add(sample.next.Json());
	layout.Add(sample.done.Json());
	if (index == 1) layout.Add(Action.Json());
	if (index == 3) {
		layout.Add(Long.Json([](int slot, const ui::Box& row) -> std::vector<std::string> {
			return { ui::TextBox("ShellListName" + std::to_string(slot), { 0, 0, row.width, row.height }, "", { "$FontColorWhite", "$MediumFontSize", "left" }) };
		}));
	}
	layout.Add(sample.pick.Json()); // last, so its list is over the rest
	return layout.Json();
}

void Bind(int index, const ui::Ui& gui, ui::WidgetHandle panel) {
	Sample& sample = *Samples[static_cast<size_t>(index)];
	sample.shell.Bind(gui, panel);
	if (sample.tabs) {
		(void)TabPictures.Make();
		sample.tabs->Bind(gui, panel);
	}
	sample.pick.Bind(gui, panel);
	sample.next.Bind(gui, panel);
	sample.done.Bind(gui, panel);
	if (index == 1) Action.Bind(gui, panel);
	if (index == 3) {
		for (auto& row : LongRows) row->Bind(gui, panel);
		Long.SetFill([gui](int slot, int item) { LongRows[static_cast<size_t>(slot)]->Set(gui, "Row " + std::to_string(item + 1)); });
		Long.Bind(gui, panel);
		Long.SetCount(gui, ListItems);
		Pointer.Reset();
	}
}

void Frame(int index, const ui::Ui& gui) {
	if (index != 3) return;
	Pointer.Update();
	Scrolling.Frame();
	(void)Long.Frame(gui, Pointer);
}

void Closed(int index) {
	Samples[static_cast<size_t>(index)]->shell.Closed();
	if (index == 3) Long.Closed();
}

auto OnCommand(int index, const ui::Ui& gui, std::string_view command) -> bool {
	Sample& sample = *Samples[static_cast<size_t>(index)];
	if (sample.tabs) {
		if (const auto tab = sample.tabs->OnCommand(gui, command)) {
			sample.tabs->Choose(gui, *tab);
			return true;
		}
	}
	return index == 3 && Long.OnCommand(gui, command);
}

}
