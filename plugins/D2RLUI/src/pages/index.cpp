// The first page: every other one, grouped, with its API and a few lines. A new page is declared in pages.hpp, made in
// plugin.cpp and listed here.
#include "pages.hpp"

namespace d2rlui {

auto IndexPage(const Services& services) -> Page {
	Guide guide { services, IndexId, "d2rl_ui by example", L"SOURCE_GUIDE" };
	guide.Text("Each page shows the code of a part of the library, and under it what the code makes.\nThe pages are in plugins/D2RLUI/src/pages.");

	guide.Section("Start here");
	guide.Entry("GettingStarted", "Start", "ui::PanelGroup, ui::PanelLayout", "A panel from nothing: register it, open it, handle its clicks, add a hotkey.");

	guide.Section("Text and pictures");
	guide.Entry("TextStyle", "Text", "ui::TextBox, ui::TextStyle", "Color, size, alignment, face and ellipsis of a text.");
	guide.Entry("Label", "Labels", "ui::Label, ui::Strings", "Text that changes, and text in the language of the game.");
	guide.Entry("Picture", "Picture", "ui::Picture", "A picture that code can show, hide or change.");
	guide.Entry("Placeable", "Placeable", "ui::Placeable", "Show, hide or move a group of widgets.");

	guide.Section("Buttons");
	guide.Entry("Button", "Button", "ui::Button, ui::button_art", "A button of the game at any width and scale, enabled or not.");
	guide.Entry("SmallButtons", "Small", "ui::CloseButton, ui::SquareButton, ui::RemoveButton", "The buttons of a corner, and the one that takes an entry out of a list.");
	guide.Entry("Footer", "Footer", "ui::Footer", "The row of bottom buttons. It makes them narrower, or wraps them, when the words are long.");

	guide.Section("Inputs");
	guide.Entry("Checkbox", "Checkbox", "ui::Checkbox", "The checkbox of the game.");
	guide.Entry("Slider", "Slider", "ui::Slider, ui::Range", "The slider of the Options menu, with a range, a format and a value text.");
	guide.Entry("Dropdown", "Dropdown", "ui::Dropdown", "The dropdown of the Options menu, at any width.");
	guide.Entry("TextInput", "Text input", "ui::TextInput", "One line of text, with the game's own input.");
	guide.Entry("TextArea", "Text area", "ui::TextArea", "Several lines, with cursor, selection, clipboard and scrolling.");

	guide.Section("Lists, rows and tables");
	guide.Entry("ScrollArea", "Scroll area", "ui::ScrollArea", "The game's scroll view, for content that is higher than its panel.");
	guide.Entry("List", "List", "ui::List, ui::WheelSurface, ui::ScrollInput", "A list of any length: only the rows on the screen are widgets.");
	guide.Entry("Cards", "Cards", "ui::card_art", "The game's row art at any size.");
	guide.Entry("Table", "Table", "ui::Table", "A header with sortable columns over a list.");
	guide.Entry("SettingRows", "Setting rows", "ui::form", "Labelled controls that lay themselves out to a width, as in the Options menu.");

	guide.Section("Panels");
	guide.Entry("Tabs", "Tabs", "ui::TabList, ui::ActTabs, ui::BorderSprites", "Rows of tabs with pages and borders, and the act tabs of the waypoint panel.");
	guide.Entry("Windows", "Windows", "ui::WindowImage, ui::Windows", "A window of any size in one of the game's frames,\nwith button slots along its top edge.");
	guide.Entry("PanelShell", "Panel shell", "ui::PanelShell", "A whole panel as the game's own: frame, title, close and back, tabs, body and footer.\nIncludes waypoint picture, Stash and dialog samples.");

	guide.Section("Saving changes");
	guide.Entry("Apply", "Apply", "ui::Draft, ui::PanelChanges", "Changes that need Apply, with the game's popup when the panel closes.");
	return guide.Page(true);
}

}
