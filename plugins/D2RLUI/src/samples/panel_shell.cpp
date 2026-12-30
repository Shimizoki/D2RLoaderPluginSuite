// Whole panels as the game's own. Uses ui::PanelShell (frame, title, close and back, wheel, places for tabs, body and
// footer), ui::TabList with a page for each tab, ui::Footer, ui::SquareButton in an action slot, ui::Dropdown, and a
// ui::ScrollArea for a body that does not fit.
// Each sample is a page of its own, "Shell1" and on. Its close button goes back to the guide page (plugin.cpp).
// The guide page shows the lines between "//! name" and "//! end" of this file.
#include "../pages/pages.hpp"

#include <d2rl_ui/dropdown.hpp>
#include <d2rl_ui/footer.hpp>
#include <d2rl_ui/form.hpp>
#include <d2rl_ui/mouse.hpp>
#include <d2rl_ui/scroll_area.hpp>
#include <d2rl_ui/shell.hpp>
#include <d2rl_ui/tab_list.hpp>

#include <array>
#include <memory>
#include <optional>

namespace d2rlui {

namespace {

constexpr size_t Count = 4;

ui::TabSprites TabPictures;

struct Setup {
	ui::shell::Spec          spec;
	ui::ShellProps           props;
	const char*              about;
	std::vector<std::string> tabs; // empty without
	bool                     scrolls = false; // the body is a form that is higher than the panel
};

auto Setups() -> std::array<Setup, Count> {
	//! shell-setups
	using ui::shell::Border;
	using ui::shell::Dialog;
	using ui::shell::Side;
	return { {
		// The game's waypoint picture, which has a gold border.
		{ Side(), { .title = "Side, picture", .tabs = true }, "Side(): the waypoint picture", { "First", "Second", "Third" } },
		// The Stash: a frame built to this height, gold around the pages, five tabs, back and one action.
		{ Side(1420), { .title = "Stash", .tabs = true, .back = true, .actions = 1, .border = Border::Gold, .seed = 4 }, "Side(1420): a built frame",
		    { "Personal", "Shared", "Gems", "Materials", "Runes" } },
		// A box of any size, without tabs, with a footer.
		{ Dialog(1805, 747), { .title = "Dialog", .footer = ui::SmallButton.height, .seed = 2 }, "Dialog(1805, 747): with a footer", {} },
		// The title and the footer stay, and the body scrolls.
		{ Dialog(1100, 800), { .title = "Scrolling", .footer = ui::SmallButton.height, .seed = 3 }, "", {}, true },
	} };
	//! end
}

auto LongRows() -> std::vector<ui::form::Node> {
	static std::array<bool, 12>      on {};
	std::vector<ui::form::Node>      rows;
	for (size_t i = 0; i < on.size(); ++i) {
		rows.push_back(ui::form::Toggle("Row" + std::to_string(i), "Setting " + std::to_string(i + 1), { [i] { return on[i]; }, [i](bool value) { on[i] = value; } }));
	}
	return rows;
}

struct Sample {
	Sample(int index_, const Setup& setup)
	    : index(index_), id("Shell" + std::to_string(index_ + 1)), shell(std::string(PluginId) + "/" + id, setup.spec, setup.props), about(setup.about), tabTexts(setup.tabs),
	      pick("Pick", shell.Body().x, shell.Body().y + 140, { "A closed dropdown", "Another choice" }) {
		const ui::Box row = shell.TabRow();
		if (row.width > 0) {
			tabs.emplace("ShellTabs", tabTexts, row.x, row.y, row.width);
			tabs->AddSprites(TabPictures);
		}
		//! shell-pages
		const ui::Box body = shell.Body();
		if (tabs) tabs->SetPanel({ body.x, body.y + 260, body.width, 200 }); // where the pages of the tabs are
		//! end
		if (setup.scrolls) {
			//! shell-scroll-make
			const ui::Box room = shell.Body(); // between the title and the footer
			area.emplace("Scroll", room);
			// The form is at 0, 0 of the area, and as wide.
			page.emplace("Long", ui::Box { 0, 0, room.width, room.height }, std::vector<ui::form::Node> { ui::form::Section("A long form", LongRows()) });
			//! end
		}
		if (setup.props.actions > 0) action.emplace("Action", shell.ActionSlot(0), ui::BackIcon, "An action");
		if (shell.FooterBox().height > 0) {
			footer.emplace(shell.FooterBox(), ui::SmallButton, std::vector<ui::FooterButton> { { "Save", "Save" }, { "Cancel", "Cancel" } });
		}
	}

	int                             index;
	std::string                     id;
	//! shell-make
	ui::PanelShell                  shell;
	//! end
	const char*                     about;
	std::vector<std::string>        tabTexts;
	std::optional<ui::TabList>      tabs;
	ui::Dropdown                    pick;
	std::optional<ui::SquareButton> action;
	std::optional<ui::Footer>       footer;
	std::optional<ui::ScrollArea>   area; // of a body that scrolls
	std::optional<ui::form::Form>   page;
	ui::Mouse                       mouse;

	auto Layout() -> std::string {
		const ui::Box       body = shell.Body();
		const ui::TextStyle left { "$FontColorLightGold", "$MediumFontSize", "left" };
		const ui::TextStyle right { "$FontColorLightGold", "$MediumFontSize", "right" };

		//! shell-layout
		ui::PanelLayout layout = shell.Layout(); // everything behind the content
		if (tabs) layout.Add(tabs->Json(TabPictures, shell.Border()));
		//! end
		if (area) {
			//! shell-scroll-layout
			layout.Add(area->Json(*page)); // narrows the form and adds a scrollbar only if it does not fit
			//! end
			layout.Add(footer->Json());
			return layout.Json();
		}
		//! shell-page-json
		for (size_t i = 0; tabs && i < tabTexts.size(); ++i) {
			layout.Add(tabs->PageJson(i, { ui::TextBox("Page" + std::to_string(i), { 0, 0, body.width, 200 }, "The page of " + tabTexts[i], ui::TitleStyle) }));
		}
		//! end
		layout.Add(ui::Rectangle("BodyMark", body, { 0.2F, 0.5F, 0.9F, 0.12F })); // to see where the body is
		layout.Add(ui::TextBox("Where", { body.x, body.y, body.width, 50 }, about, left));
		layout.Add(ui::TextBox("Right", { body.x, body.y + 60, body.width, 50 }, "Right edge of the body", right));
		if (footer) layout.Add(footer->Json());
		if (action) layout.Add(action->Json());
		layout.Add(pick.Json()); // last, so its list is over the rest
		return layout.Json();
	}

	void Bind(const ui::Ui& gui, ui::WidgetHandle panel) {
		//! shell-bind
		shell.Bind(gui, panel);
		//! end
		if (area) {
			//! shell-scroll-bind
			area->Bind(gui, panel);
			page->Bind(gui, panel);
			//! end
			mouse.Reset();
			footer->Bind(gui, panel);
			return;
		}
		if (tabs) {
			(void)TabPictures.Make(); // only if it did not happen at startup
			tabs->Bind(gui, panel);
		}
		pick.Bind(gui, panel);
		(void)pick.Select(gui, 0); // a dropdown shows nothing until it is selected
		if (action) action->Bind(gui, panel);
		if (footer) footer->Bind(gui, panel);
	}

	void Frame(const ui::Ui& gui, ui::ScrollInput& scrolling) {
		if (area) {
			//! shell-scroll-frame
			mouse.Update();
			(void)page->Frame(gui, area->Clip(gui, mouse)); // no press on a row that is scrolled out of the view
			//! end
			return;
		}
		pick.Update(gui);
		scrolling.Frame();
	}

	void Closed(const ui::Ui& gui) {
		//! shell-closed
		shell.Closed();
		//! end
		if (area) {
			//! shell-scroll-closed
			area->Closed();
			page->Closed(gui);
			//! end
			return;
		}
		pick.Closed(gui);
	}

	auto Command(const ui::Ui& gui, std::string_view command) -> bool {
		if (page && page->OnCommand(gui, command)) return true;
		if (tabs) {
			if (tabs->OnCommand(gui, command)) return true; // the tab is chosen already
		}
		if (command == "Pick") {
			(void)pick.Selected(gui); // a dropdown shows its new selection only after this
			return true;
		}
		if (command == "Action" || command == "Save" || command == "Cancel") {
			gui.context->LogInfo((std::string(command) + " was clicked.").c_str());
			return true;
		}
		return false;
	}
};

std::vector<std::unique_ptr<Sample>> Samples;

}

auto PanelShellSamples(const Services& services) -> std::vector<Page> {
	const auto setups = Setups();
	for (int i = 0; i < static_cast<int>(Count); ++i) Samples.push_back(std::make_unique<Sample>(i, setups[static_cast<size_t>(i)]));
	(void)TabPictures.Load(services.context, services.resources, PluginId); // after every AddSprites()

	std::vector<Page> pages;
	ui::ScrollInput*  scrolling = services.scrolling;
	for (auto& owned : Samples) {
		Sample* sample = owned.get();
		//! shell-load
		sample->shell.Load(services.context, services.resources, PluginId, *scrolling);
		//! end
		if (sample->area) {
			sample->page->Load(services.context, services.resources, PluginId);
			//! shell-scroll-load
			scrolling->Add(*sample->area); // so that the wheel over it reaches the game, which scrolls it
			//! end
		}
		pages.push_back({
		    .id        = sample->id,
		    .layout    = [sample](const std::string&) { return sample->Layout(); },
		    .bind      = [sample](const ui::Ui& gui, ui::WidgetHandle panel, bool) { sample->Bind(gui, panel); },
		    .frame     = [sample, scrolling](const ui::Ui& gui) { sample->Frame(gui, *scrolling); },
		    .closed    = [sample](const ui::Ui& gui) { sample->Closed(gui); },
		    .command   = [sample](const ui::Ui& gui, std::string_view command) { return sample->Command(gui, command); },
		    .step      = [sample](const ui::Ui& gui, int direction) { if (sample->tabs) (void)sample->tabs->Step(gui, direction); },
		});
	}
	return pages;
}

}
