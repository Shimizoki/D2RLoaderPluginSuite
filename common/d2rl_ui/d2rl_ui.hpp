// Controls that look and work like the ones in the Options menu of D2R. Needs PluginSDK 0.6.0.
// The API reference is README.md, next to this file.
//
// To use this in a plugin of this repository, add this to its CMakeLists.txt:
//   target_link_libraries(my_plugin PRIVATE d2rl_ui)
// Then include <d2rl_ui/d2rl_ui.hpp>, or only the headers of the controls that you need.
//
// Every control works the same way:
//   1. Construct it with a name, a position, and its options. The name must be unique in the panel.
//   2. Put Json() in the layout of the panel (see PanelLayout).
//   3. Call Bind() after every open of the panel, because D2R can create new widgets each time.
//   4. A click is a UI message with the target Ui::target and the name of the control as the command.
// PanelGroup opens, closes, and runs the panels, passes the clicks to the open one, and asks about changes without Apply.
// Call everything on the UI thread.
#pragma once

#include "act_tabs.hpp"
#include "alarm.hpp"
#include "border_sprites.hpp"
#include "bumpers.hpp"
#include "button.hpp"
#include "button_art.hpp"
#include "card_art.hpp"
#include "checkbox.hpp"
#include "confirm.hpp"
#include "draft.hpp"
#include "dropdown.hpp"
#include "flex.hpp"
#include "footer.hpp"
#include "form.hpp"
#include "heading.hpp"
#include "icon_button.hpp"
#include "label.hpp"
#include "layout.hpp"
#include "list.hpp"
#include "mouse.hpp"
#include "panel_group.hpp"
#include "picture.hpp"
#include "placeable.hpp"
#include "scroll_area.hpp"
#include "scroll_bar.hpp"
#include "scroll_input.hpp"
#include "shell.hpp"
#include "slider.hpp"
#include "sort_arrows.hpp"
#include "tab_list.hpp"
#include "table.hpp"
#include "text_area.hpp"
#include "text_input.hpp"
#include "theme.hpp"
#include "ui.hpp"
