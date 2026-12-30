// The window around a panel: frame, title, close and back buttons, the wheel, and the places for tabs and content
// (design/panel-shell). It holds no state of the plugin.
//
//   ui::PanelShell Shell { Name, ui::shell::Side(), { .title = Text.Ref("Title"), .tabs = true } };
//   ui::TabList    Tabs { "Tabs", { ... }, Shell.TabRow().x, Shell.TabRow().y, Shell.TabRow().width };
//
//   Shell.Load(context, resources, PluginId, Scrolling);  // once. Scrolling is the ScrollInput of the plugin
//
//   ui::PanelLayout layout = Shell.Layout();              // everything behind the content
//   layout.Add(Tabs.Json(TabPictures, Shell.Border()));   // with tabs
//   layout.Add(...);                                      // the content, inside Shell.Body()
//
//   Shell.Bind(ui, panel);  // after every open
//   Shell.Closed();         // after every close
//
// Close sends the command "Close", which PanelGroup handles. Back sends "Back".
#pragma once

#include "border_sprites.hpp"
#include "icon_button.hpp"
#include "layout.hpp"
#include "list.hpp"
#include "scroll_input.hpp"
#include "shell_model.hpp"
#include "window.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace d2rl_ui {

struct ShellProps {
	std::string   title; // a text or a string reference
	bool          tabs    = false;
	bool          back    = false; // a button in the top left slot
	int           actions = 0;     // slots for more buttons, left of the close button. Built frames only
	int           footer  = 0;     // the height of the buttons of a Footer: the body ends above them
	shell::Border border  = shell::Border::Default;
	std::optional<shell::Padding> padding;                  // only to replace the one of the game
	std::optional<int>            seam; // built side panel: where the lower strip of the pane starts, from the top of
	                                    // the window. A panel with a line across puts it there, which hides the join.
	std::string                   defaultWidget = "Close"; // the first focus of a controller
	uint32_t                      seed          = 1;       // of the damage of a built frame
};

class PanelShell {
public:
	// `name` is the one of the panel: "my-plugin/MyPanel".
	PanelShell(std::string name, const shell::Spec& spec, ShellProps props);
	PanelShell(const PanelShell&)                    = delete;
	auto operator=(const PanelShell&) -> PanelShell& = delete;

	// Call once when the plugin loads. The shell must live as long as the plugin.
	void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId, ScrollInput& scrolling);

	auto Layout() const -> PanelLayout;
	auto Border() const -> std::vector<std::string>; // for TabList::Json
	void Bind(const Ui& ui, WidgetHandle panel);
	void Closed() { wheel_.Closed(); }

	auto Frame() const -> Box { return places_.frame; }
	auto TabRow() const -> Box { return places_.tabRow; }
	auto Body() const -> Box { return places_.body; }
	auto FooterBox() const -> Box { return places_.footer; }
	auto ActionSlot(int index) const -> Position; // where the SquareButton of an action goes, from the right

private:
	auto Style() const -> const FrameStyle& { return props_.back ? frames::ModalXlTwoSlots : frames::ModalXlOneSlot; }
	auto SlotMiddle(int index) const -> int { return spec_.width - Style().mount.x - (index + 1) * Style().mount.beside; }

	std::string                 name_;
	shell::Spec                 spec_;
	ShellProps                  props_;
	shell::Places               places_;
	shell::Border               border_;
	std::optional<WindowImage>  window_; // of a built frame
	std::array<std::optional<ArtPiece>, 3> pane_; // of a built side panel
	std::optional<CloseButton>  close_;
	std::optional<SquareButton> back_;
	BorderSprites               borders_;
	WheelBlock                  wheel_;
};

}
