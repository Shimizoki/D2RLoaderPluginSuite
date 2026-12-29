#include "cards_view.hpp"

#include <d2rl_ui/card_art.hpp>
#include <d2rl_ui/game_art.hpp>

#include <algorithm>
#include <set>
#include <vector>

namespace ui   = d2rl_ui;
namespace card = d2rl_ui::card;

namespace cards_view {

namespace {

ui::card_art::Source Source;
ui::WidgetHandle     Panel = ui::NoItem;

constexpr ui::TextStyle Note { "$FontColorWhite", "$SmallFontSize", "left" };

// The sizes on the screen. A width of zero stands for the size of the art.
struct Sample {
	ui::Box     at;
	const char* use;
};
constexpr Sample Samples[] {
	{ { -1090, -450, 0, 0 }, "size of the art" },
	{ { -1090, -210, 1266, 126 }, "Kill Counter row" },
	{ { -1090, -30, 1600, 100 }, "wide" },
	{ { -1090, 125, 771, 70 }, "Drop Tweaks row" },
	{ { -280, 125, 400, 54 }, "low" },
	{ { 160, 125, 240, 126 }, "narrow" },
	{ { -1090, 300, 500, 220 }, "tall" },
	{ { -550, 300, 900, 180 }, "large" },
};

size_t   Shown = 0;
int      State = 0;
int      Box   = 0;
int      Title = 0;
uint32_t Seed  = 1;

// For the log: the sprites made so far and their size. D2RLoader allows a plugin 256 MiB of files at once.
std::set<std::string> Made;
uint64_t              MadeBytes = 0;

constexpr int BoxWidths[] { 0, 72, 280, -1 };  // as card::Options::wellWidth
constexpr int Titles[] { 0, 36, 90, -1 };      // as card::Options::title

auto ArtNames() -> std::vector<std::string> {
	std::vector<std::string> names;
	for (const card::Art* art : card::arts::All) names.emplace_back(art->name);
	return names;
}

ui::Dropdown Arts { "CardArtPick", -1090, -545, ArtNames() };
ui::Dropdown States { "CardState", -430, -545, { "Frame 1", "Frame 2", "Frame 3" }, 300 };
ui::Dropdown Boxes { "CardBox", -110, -545, { "Square box", "Narrow box", "Wide box", "No box" }, 340 };
ui::Dropdown Bands { "CardTitle", 250, -545, { "Art's title", "Low title", "High title", "No title" }, 340 };
ui::Button   Wear { "CardWear", "New wear", { 520, 540, ui::theme::ButtonScale }, ui::SmallButton };
ui::Button   Buttons { "ToButtons", "Buttons", { 210, 540, ui::theme::ButtonScale }, ui::SmallButton };
ui::Button   Back { "CardsBack", "Back", { 830, 540, ui::theme::ButtonScale }, ui::SmallButton };

// The size of one frame of an art, from the header of its file.
struct Size {
	int width = 0, height = 0;
};

auto SizeOf(const ui::Ui& gui, const card::Art& art) -> Size {
	const auto bytes = ui::game_art::ReadFile(Source.context, Source.resources, art.file);
	if (bytes.size() < ui::SpriteHeaderSize) {
		gui.context->LogWarn((std::string("Cards: could not read ") + art.file).c_str());
		return {};
	}
	return { bytes[6] | (bytes[7] << 8), bytes[12] | (bytes[13] << 8) };
}

void Apply(const ui::Ui& gui) {
	const card::Art& art    = *card::arts::All[Shown];
	const int        frames = ui::card_art::Frames(Source, art);
	const int        frame  = std::clamp(State, 0, std::max(frames - 1, 0));
	const Size       native = SizeOf(gui, art);
	for (size_t i = 0; i < std::size(Samples); ++i) {
		const Sample& sample = Samples[i];
		const int     width  = sample.at.width > 0 ? sample.at.width : native.width;
		const int     height = sample.at.height > 0 ? sample.at.height : native.height;
		const std::string number = std::to_string(i);
		const auto        widget = gui.Find(Panel, "Card" + number);
		const std::string sprite = ui::card_art::Sprite(Source, art, frame, width, height, { .seed = Seed, .wellWidth = BoxWidths[Box], .title = Titles[Title] });
		const D2RL::Widgets::Rect box { sample.at.x, sample.at.y, width, height };
		const bool shown = !sprite.empty() && gui.widgets->setImageSprite(gui.context, widget, sprite.c_str(), &box) == ui::Ok;
		(void)gui.widgets->setWidgetVisible(gui.context, widget, shown);
		const std::string note = std::string(sample.use) + ": " + std::to_string(width) + " x " + std::to_string(height) + (shown ? "" : " (not built, see the log)");
		(void)gui.widgets->setText(gui.context, gui.Find(Panel, "CardNote" + number), note.c_str());
		if (!sprite.empty() && Made.insert(sprite).second) MadeBytes += static_cast<uint64_t>(width) * static_cast<uint64_t>(height) * 5; // and its half size
		gui.context->LogInfo(("Cards: " + note + ", sprite " + (sprite.empty() ? "none" : sprite)).c_str());
	}
	const std::string heading = std::string(art.name) + ": frame " + std::to_string(frame + 1) + " of " + std::to_string(frames) + ", wear " + std::to_string(Seed);
	(void)gui.widgets->setText(gui.context, gui.Find(Panel, "CardHeading"), heading.c_str());
	gui.context->LogInfo(("Cards: " + heading + ", box " + std::to_string(BoxWidths[Box]) + ", title " + std::to_string(Titles[Title]) + "; " + std::to_string(Made.size()) + " sprites, " + std::to_string(MadeBytes / (1024 * 1024)) + " MiB so far").c_str());
}

}

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) {
	Source = { context, resources, pluginId };
}

auto Layout(const char* panelName) -> std::string {
	ui::PanelLayout layout { panelName, "Close", { -1120, -620, 2240, 1240 } };
	layout.Add(ui::Element("RectangleWidget", "Back", ui::Fields(ui::Box { -1120, -620, 2240, 1240 }).Raw("color", "[0.02,0.02,0.02,0.97]")));
	layout.Add(ui::TextBox("CardHeading", { -1090, 545, 1180, 56 }, "", ui::TitleStyle));
	layout.Add(ui::CloseButton("Close", { 1025, -610 }).Json());
	for (size_t i = 0; i < std::size(Samples); ++i) {
		const std::string number = std::to_string(i);
		layout.Add(ui::TextBox("CardNote" + number, { Samples[i].at.x, Samples[i].at.y - 34, 420, 32 }, "", Note));
		layout.Add(ui::Image("Card" + number, { Samples[i].at.x, Samples[i].at.y }, R"(PANEL\Loot_Filter\Slot_Large_List)", 0, false));
	}
	layout.Add(Back.Json());
	layout.Add(Buttons.Json());
	layout.Add(Wear.Json());
	layout.Add(Arts.Json()); // the dropdowns last, so their lists are above the rest
	layout.Add(States.Json());
	layout.Add(Boxes.Json());
	layout.Add(Bands.Json());
	return layout.Json();
}

void Bind(const ui::Ui& gui, ui::WidgetHandle panel) {
	Panel = panel;
	Back.Bind(gui, panel);
	Buttons.Bind(gui, panel);
	Wear.Bind(gui, panel);
	Boxes.Bind(gui, panel);
	(void)Boxes.Select(gui, Box);
	Bands.Bind(gui, panel);
	(void)Bands.Select(gui, Title);
	(void)gui.Connect(panel, "Close");
	Arts.Bind(gui, panel);
	(void)Arts.Select(gui, static_cast<int>(Shown));
	States.Bind(gui, panel);
	(void)States.Select(gui, State);
	Apply(gui);
}

void Frame(const ui::Ui& gui) {
	Arts.Update(gui);
	States.Update(gui);
	Boxes.Update(gui);
	Bands.Update(gui);
}

void Closed(const ui::Ui& gui) {
	Arts.Closed(gui);
	States.Closed(gui);
	Boxes.Closed(gui);
	Bands.Closed(gui);
}

auto OnCommand(const ui::Ui& gui, std::string_view command) -> bool {
	if (command == "CardArtPick") {
		Shown = static_cast<size_t>(Arts.Selected(gui).value_or(0)) % std::size(card::arts::All);
	} else if (command == "CardState") {
		State = States.Selected(gui).value_or(0);
	} else if (command == "CardBox") {
		Box = std::clamp(Boxes.Selected(gui).value_or(0), 0, static_cast<int>(std::size(BoxWidths)) - 1);
	} else if (command == "CardTitle") {
		Title = std::clamp(Bands.Selected(gui).value_or(0), 0, static_cast<int>(std::size(Titles)) - 1);
	} else if (command == "CardWear") {
		++Seed;
	} else {
		return false;
	}
	Apply(gui);
	return true;
}

}
