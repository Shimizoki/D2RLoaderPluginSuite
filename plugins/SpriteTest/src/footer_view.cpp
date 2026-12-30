#include "footer_view.hpp"

#include <vector>

namespace ui = d2rl_ui;

namespace footer_view {

namespace {

ui::card_art::Source Source;

constexpr ui::TextStyle Note { "$FontColorGoldYellow", "$SmallFontSize", "left" };

struct Sample {
	const char*                note;
	int                        x, width; // of the body; the buttons are at its bottom
	const ui::button_art::Art* art;
	std::vector<const char*>   labels;
	int                        off; // disabled buttons, from the last one
};

constexpr int Narrow = -1560, Wide = -360;
constexpr int Top = -960, Between = 30, NoteHeight = 36; // of the two columns
constexpr int Side = 822, Dialog = 1633; // the bodies of a side panel and of the TZ Tweaks dialog

auto Samples() -> const std::vector<Sample>& {
	using ui::button_art::Medium;
	using ui::button_art::Small;
	static const std::vector<Sample> samples {
		{ "1: one button", Narrow, Side, &Small, { "Back" }, 0 },
		{ "2: two, at the width of the art", Narrow, Side, &Small, { "Save", "Back" }, 0 },
		{ "3: three, made narrower", Narrow, Side, &Small, { "Apply", "Default", "Discard" }, 0 },
		{ "4: three, German", Narrow, Side, &Small, { "Übernehmen", "Standardwerte", "Verwerfen" }, 0 },
		{ "5: too long for one row", Narrow, Side, &Small, { "Alle Änderungen übernehmen", "Auf Standardwerte zurücksetzen", "Änderungen verwerfen" }, 0 },
		{ "6: one disabled", Narrow, Side, &Small, { "Save", "Back" }, 1 },
		{ "7: all disabled", Narrow, Side, &Small, { "Save", "Back" }, 2 },
		{ "8: one, the larger art", Wide, Dialog, &Medium, { "Apply" }, 0 },
		{ "9: two, the larger art", Wide, Dialog, &Medium, { "Apply", "Discard" }, 0 },
		{ "10: three, as TZ Tweaks", Wide, Dialog, &Medium, { "Apply", "Default", "Discard" }, 1 },
		{ "11: three, long labels", Wide, Dialog, &Medium, { "Änderungen übernehmen", "Standardwerte wiederherstellen", "Verwerfen" }, 0 },
		{ "12: three small, too long for one row", Wide, Dialog, &Small,
		    { "Alle Änderungen an diesem Charakter übernehmen", "Auf die Standardwerte zurücksetzen", "Änderungen verwerfen und dieses Fenster schließen" }, 0 },
	};
	return samples;
}

std::vector<ui::Footer> Footers;

auto Name(size_t sample, size_t button) -> std::string { return "F" + std::to_string(sample) + "_" + std::to_string(button); }

}

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) { Source = { context, resources, pluginId }; }

auto Layout(const char* panelName) -> std::string {
	ui::PanelLayout layout { panelName, "Close", { -1650, -1060, 3300, 2120 } };
	layout.Add(ui::Element("RectangleWidget", "Back", ui::Fields(ui::Box { -1650, -1060, 3300, 2120 }).Raw("color", "[0.09,0.08,0.07,0.98]")));
	layout.Add(ui::TextBox("Heading", { -1560, -1050, 2400, 60 }, "Footers: the outline is the body of a panel", ui::TitleStyle));

	Footers.clear();
	int below[2] { Top, Top }; // where the next sample of each column starts
	for (size_t i = 0; i < Samples().size(); ++i) {
		const Sample& sample = Samples()[i];
		const int     height = sample.art->style.height;
		const auto    make   = [&](int y) {
			std::vector<ui::FooterButton> buttons;
			for (size_t k = 0; k < sample.labels.size(); ++k) buttons.push_back({ Name(i, k), sample.labels[k], sample.labels[k] });
			ui::Footer footer { { sample.x, y, sample.width, height }, sample.art->style, std::move(buttons) };
			footer.Fit(Source, *sample.art);
			return footer;
		};
		// The rows go up from the box of the footer, so their height comes first.
		int&          top  = below[sample.x == Narrow ? 0 : 1];
		const int     rows = make(0).Height();
		const ui::Box outline { sample.x, top + NoteHeight, sample.width, rows };
		ui::Footer    footer = make(outline.y + rows - height);
		top                  = outline.y + rows + Between;

		const std::string id = "Box" + std::to_string(i);
		layout.Add(ui::Element("RectangleWidget", id, ui::Fields(outline).Raw("color", "[1,1,1,0.07]")));
		layout.Add(ui::TextBox(id + "Note", { sample.x, outline.y - NoteHeight, sample.width, 34 }, sample.note, Note));
		layout.Add(footer.Json());
		Footers.push_back(std::move(footer));
	}

	layout.Add(ui::Button("FooterBack", "Back", { -1560, 760, ui::theme::ButtonScale }, ui::SmallButton).Json());
	layout.Add(ui::CloseButton("Close", { 1550, -1040 }).Json());
	return layout.Json();
}

void Bind(const ui::Ui& gui, ui::WidgetHandle panel) {
	for (size_t i = 0; i < Footers.size(); ++i) {
		Footers[i].Bind(gui, panel);
		const size_t count = Samples()[i].labels.size();
		for (size_t k = 0; k < count; ++k) Footers[i].SetEnabled(gui, Name(i, k), k + static_cast<size_t>(Samples()[i].off) < count);
	}
	for (const char* name : { "FooterBack", "Close" }) (void)gui.Connect(panel, name);
}

auto OnCommand(std::string_view command) -> bool { return command.size() > 2 && command[0] == 'F' && command.find('_') != std::string_view::npos; }

}
