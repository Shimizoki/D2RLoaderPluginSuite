// Changes that need Apply, as in the Options menu. A code block in the guide is the lines between "//! name" and
// "//! end" here.
#include "pages.hpp"

#include <d2rl_ui/checkbox.hpp>
#include <d2rl_ui/draft.hpp>
#include <d2rl_ui/footer.hpp>
#include <d2rl_ui/label.hpp>
#include <d2rl_ui/slider.hpp>

namespace d2rlui {

namespace {

//! draft
struct Choice {
	bool enabled    = false;
	int  multiplier = 100;
	auto operator==(const Choice&) const -> bool = default;
};

ui::Draft<Choice> Draft; // saved: what is in use. edit: what is on the screen
//! end

//! controls
ui::Checkbox Enabled { "Enabled", 0, 0, "Changes need Apply." };
ui::Slider   Multiplier { "Multiplier", { 320, 110, ui::theme::SliderScale }, { 0, 300 }, [](int v) { return std::to_string(v) + "%"; } };
ui::Footer   Buttons { { 0, 220, 1200, ui::SmallButton.height }, ui::SmallButton, { { "Apply", "Apply" }, { "Discard", "Discard" } } };
ui::Label    State { "State" };
//! end

ui::Ui Shown;           // of the open page
bool   Open = false;
bool   Asking = false;  // the game's popup did not open, so the page asks

//! refresh
// Puts the draft on the screen.
void Refresh(const ui::Ui& gui) {
	Enabled.Set(gui, Draft.edit.enabled);
	Multiplier.Set(gui, Draft.edit.multiplier);
	Buttons.SetEnabled(gui, "Apply", Draft.Changed());
	Buttons.SetEnabled(gui, "Discard", Draft.Changed());
	State.Set(gui, Asking && Draft.Changed() ? "Apply or discard your changes before you close the panel."
	    : Draft.Changed()                    ? "Changed, not applied"
	                                         : "No changes. Saved: " + std::string(Draft.saved.enabled ? "on" : "off") + ", " + std::to_string(Draft.saved.multiplier) + "%");
}

//! end

//! apply
void Apply() {
	Draft.Apply(); // a plugin would also write its file here
	Asking = false;
	if (Open) Refresh(Shown);
}

void Discard() {
	Draft.Discard();
	Asking = false;
	if (Open) Refresh(Shown);
}
//! end

auto OnCommand(const ui::Ui& gui, std::string_view command) -> bool {
	//! command
	if (command == "Apply") {
		Apply();
	} else if (command == "Discard") {
		Discard();
	} else if (command == "Enabled") {
		Draft.edit.enabled = Enabled.Checked(gui, Draft.edit.enabled);
	} else if (!Multiplier.OnCommand(command, Draft.edit.multiplier)) {
		return false;
	}
	Refresh(gui);
	return true;
	//! end
}

}

auto ApplyPage(const Services& services) -> ApplyPageParts {
	Draft.Load({});
	Demo demo;
	demo.height = 410;
	demo.json   = [] { return std::vector<std::string> { Enabled.Json(), ui::TextBox("EnabledAbout", { 100, 17, 600, 36 }, "A setting"), Multiplier.Json(), Buttons.Json(), ui::TextBox("State", { 0, 340, 1600, 50 }, "") }; };
	demo.bind   = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		Shown = gui;
		Open  = true;
		//! bind
		Enabled.Bind(gui, panel);
		(void)gui.Connect(panel, "Enabled"); // its click comes as a command
		Multiplier.Bind(gui, panel);
		Buttons.Bind(gui, panel);
		State.Bind(gui, panel);
		Refresh(gui);
		//! end
	};
	demo.frame = [](const ui::Ui& gui, const ui::Mouse& mouse) {
		if (Multiplier.Drag(gui, mouse, Draft.edit.multiplier)) Refresh(gui);
	};
	demo.closed  = [](const ui::Ui&) { Open = false; };
	demo.command = OnCommand;

	Guide guide { services, "Apply", "ui::Draft and ui::PanelChanges", L"SOURCE_APPLY" };
	guide.Text("Changes that need Apply. Draft keeps the saved value and the one on the screen. PanelChanges is what the\nPanelGroup asks before it closes with changes, with the game's \"Settings have changed\" popup.\nChange something below, then press Escape or the close button. Headers: <d2rl_ui/draft.hpp>, <d2rl_ui/panel_group.hpp>.");
	guide.Code("draft").Code("controls").Code("bind").Code("refresh").Code("command").Code("apply");
	guide.Code("keep").Text("And what the group gets:").Code("changes").Run(std::move(demo));

	Page page = guide.Page();
	// What was not applied stays on the way to another page and back.
	const auto bind = page.bind;
	page.bind       = [bind](const ui::Ui& gui, ui::WidgetHandle panel, bool keepChanges) {
		//! keep
		if (!keepChanges) Draft.Discard();
		//! end
		bind(gui, panel, keepChanges);
	};
	return {
		.page = std::move(page),
		//! changes
		// plugin.cpp sets `view` to the place of this page in the group.
		.changes = {
		    .has     = [](bool) { return Draft.Changed(); },
		    .apply   = Apply,
		    .discard = [](bool) { Discard(); },
		    .ask =
		        [](bool on) {
			        Asking = on;
			        if (Open) Refresh(Shown);
		        },
		},
		//! end
	};
}

}
