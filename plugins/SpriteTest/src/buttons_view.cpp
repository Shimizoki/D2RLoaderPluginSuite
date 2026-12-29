#include "buttons_view.hpp"

#include <d2rl_ui/button_art.hpp>

#include <vector>

namespace ui  = d2rl_ui;
namespace art = d2rl_ui::button_art;

namespace buttons_view {

namespace {

ui::card_art::Source Source;

constexpr ui::TextStyle Note { "$FontColorWhite", "$SmallFontSize", "left" };

constexpr const char* Labels[] { "Claim", "Reclamar", "\xE5\x8F\x97\xE3\x81\x91\xE5\x8F\x96\xE3\x82\x8B", "\xE9\xA2\x86\xE5\x8F\x96", "Claim all rewards" };

struct Entry {
	ui::Button button;
	bool       enabled; // at the start
	bool       live;    // disables itself on a click
	std::string name;
};
std::vector<Entry> Entries;

ui::Button Reset { "ButtonsReset", "Reset", { 520, 540, ui::theme::ButtonScale }, ui::SmallButton };
ui::Button Back { "ButtonsBack", "Back", { 830, 540, ui::theme::ButtonScale }, ui::SmallButton };
// The remove buttons, side by side. The first is built, so it is made with the layout.
constexpr const char* RemoveNames[] { "RemoveCut", "RemoveReject", "RemoveScaled", "RemoveX" };
constexpr const char* RemoveNotes[] { "trimmed 46", "full 55", "scaled 46", "red X" };

}

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) {
	Source = { context, resources, pluginId };
}

auto Layout(const char* panelName) -> std::string {
	ui::PanelLayout layout { panelName, "Close", { -1120, -620, 2240, 1240 } };
	layout.Add(ui::Element("RectangleWidget", "Back", ui::Fields(ui::Box { -1120, -620, 2240, 1240 }).Raw("color", "[0.02,0.02,0.02,0.97]")));
	layout.Add(ui::CloseButton("Close", { 1025, -610 }).Json());

	Entries.clear();
	const auto note = [&](int x, int y, int width, const std::string& text) {
		layout.Add(ui::TextBox("ButtonNote" + std::to_string(x) + "_" + std::to_string(y), { x, y, width, 32 }, text.c_str(), Note));
	};
	const auto add = [&](const char* label, int x, int y, const ui::ButtonStyle& style, bool enabled, bool live, float scale = 1.0F) {
		const std::string name = "Btn" + std::to_string(Entries.size());
		Entries.push_back({ ui::Button(name, label, { x, y, scale }, style), enabled, live, name });
	};

	const std::pair<const art::Art*, const char*> arts[] { { &art::Small, "Small button (ornate)" }, { &art::Modal, "Modal button" } };
	for (int column = 0; column < 2; ++column) {
		const art::Art& kind = *arts[column].first;
		const int       x    = column == 0 ? -1090 : 20;
		note(x, -605, 500, arts[column].second);
		constexpr int Top = -530, Pitch = 126;

		// Set widths: the narrowest and the game's own, then a wide one.
		const ui::ButtonStyle shortest = art::Sized(Source, kind, art::Width(Source, kind, "OK"));
		note(x, Top - 32, 1050, "narrowest " + std::to_string(shortest.width) + ", and the game's own " + std::to_string(kind.style.width));
		add("OK", x, Top, shortest, true, true);
		add("Claim", x + shortest.width + 20, Top, kind.style, true, true);
		add("Claim", x, Top + Pitch, art::Sized(Source, kind, 700), true, true);
		note(x + 710, Top + Pitch + 30, 300, "700");

		// Fitted to the label: live and disabled.
		for (int i = 0; i < static_cast<int>(std::size(Labels)); ++i) {
			const int             y     = Top + Pitch * (i + 2) + 20;
			const int             width = art::Width(Source, kind, Labels[i]);
			const ui::ButtonStyle style = art::Sized(Source, kind, width);
			note(x, y - 26, 500, "fitted: " + std::to_string(style.width));
			add(Labels[i], x, y, style, true, true);
			add(Labels[i], x + 540, y, style, false, false);
		}
	}

	note(-1090, 505, 500, "Kill Counter today (0.6), and remove:");
	add("Claim", -1090, 540, ui::SmallButton, true, true, 0.6F);
	const ui::RemoveArt removes[] { art::SmallReject(Source), ui::RejectArt, { ui::RejectArt.filename, 0.84F, 1, 2 }, ui::RedXArt };
	for (int i = 0; i < 4; ++i) {
		const int x = -500 + i * 230;
		note(x, 525, 220, RemoveNotes[i]);
		layout.Add(ui::RemoveButton(RemoveNames[i], { x, 560 }, "Remove", removes[i]).Json());
	}

	for (const Entry& entry : Entries) layout.Add(entry.button.Json());
	layout.Add(Reset.Json());
	layout.Add(Back.Json());
	return layout.Json();
}

void Bind(const ui::Ui& gui, ui::WidgetHandle panel) {
	for (Entry& entry : Entries) {
		entry.button.Bind(gui, panel);
		entry.button.SetEnabled(gui, entry.enabled);
	}
	for (const char* name : RemoveNames) (void)gui.Connect(panel, name);
	Reset.Bind(gui, panel);
	Back.Bind(gui, panel);
	Reset.SetEnabled(gui, true);
	Back.SetEnabled(gui, true);
	(void)gui.Connect(panel, "Close");
}

auto OnCommand(const ui::Ui& gui, std::string_view command) -> bool {
	if (command == "ButtonsReset") {
		for (Entry& entry : Entries) entry.button.SetEnabled(gui, entry.enabled);
		return true;
	}
	for (Entry& entry : Entries) {
		if (command != entry.name) continue;
		if (entry.live) entry.button.SetEnabled(gui, false);
		return true;
	}
	return command.starts_with("Remove");
}

}
