// The one shape that every page of D2RLUI has. Each file in pages/ makes one or more pages, and plugin.cpp puts them
// into a ui::PanelGroup. So a page file is a complete example: its layout, what it binds after an open, what it does in
// every UI update, and what it does with its clicks. Nothing of it is in another file.
#pragma once

#include <d2rl_ui/icon_button.hpp>
#include <d2rl_ui/layout.hpp>
#include <d2rl_ui/panel_group.hpp>
#include <d2rl_ui/scroll_input.hpp>
#include <d2rl_ui/strings.hpp>
#include <d2rl_ui/theme.hpp>
#include <d2rl_ui/button.hpp>

#include <D2RLPlugin/api.h>

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace ui = d2rl_ui;

namespace d2rlui {

inline constexpr char PluginId[] = "shimizoki-d2rlui";

// What a plugin asks D2RLoader for, and the two objects that it has one of. All of it lives as long as the plugin.
struct Services {
	const D2RL::PluginContext*   context   = nullptr;
	const D2RL::ResourceService* resources = nullptr;
	const D2RL::InputService*    input     = nullptr;
	const D2RL::WidgetService*   widgets   = nullptr;
	ui::ScrollInput*             scrolling = nullptr; // the mouse wheel of every list
	const ui::Strings*           text      = nullptr; // src/strings.json
};

struct Page {
	std::string id; // "Buttons": the panel is "shimizoki-d2rlui/Buttons"

	std::function<std::string(const std::string& panelName)>                    layout;
	std::function<void(const ui::Ui&, ui::WidgetHandle panel, bool keepChanges)> bind; // after every open
	std::function<void(const ui::Ui&)>                                           frame;   // in every UI update. Can be empty
	std::function<void(const ui::Ui&)>                                           closed;  // after every close. Can be empty
	std::function<bool(const ui::Ui&, std::string_view command)>                 command; // a click. Can be empty
	std::function<void(const ui::Ui&, int direction)>                            step;    // a shoulder button. Can be empty
	bool textEntry = false; // the page has a text box
};

// ---- moving between pages: a button with the name "Go_<page id>" opens that page

inline auto Go(const std::string& page) -> std::string { return "Go_" + page; }
inline constexpr char IndexId[] = "Index";

// ---- the frame of a full-screen page. The panel shell pages have their own, from ui::PanelShell.

inline constexpr ui::Box Screen { -1650, -1060, 3300, 2120 };
inline constexpr ui::Color Backdrop { 0.02F, 0.02F, 0.02F, 0.97F };

inline auto BackButton() -> ui::Button { return { Go(IndexId), "Back", { -1560, 940, ui::theme::ButtonScale }, ui::SmallButton }; }

// The layout with the background, the heading, Back and the close button. The page adds its content.
inline auto FullPage(const std::string& panelName, const char* heading) -> ui::PanelLayout {
	ui::PanelLayout layout { panelName, "Close", Screen };
	layout.Add(ui::WheelSurface(Screen));
	layout.Add(ui::Rectangle("Back", Screen, Backdrop));
	layout.Add(ui::TextBox("Heading", { -1560, -1050, 2900, 60 }, heading, ui::TitleStyle));
	layout.Add(BackButton().Json());
	layout.Add(ui::CloseButton("Close", { 1550, -1040 }).Json());
	return layout;
}

// Call after every open of a FullPage.
inline void BindFullPage(const ui::Ui& gui, ui::WidgetHandle panel) {
	BackButton().Bind(gui, panel);
	ui::CloseButton("Close", { 1550, -1040 }).Bind(gui, panel);
}

// A short explanation on a page.
inline constexpr ui::TextStyle Note { "$FontColorGoldYellow", "$SmallFontSize", "left" };
inline constexpr ui::TextStyle Plain { "$FontColorWhite", "$SmallFontSize", "left" };

}
