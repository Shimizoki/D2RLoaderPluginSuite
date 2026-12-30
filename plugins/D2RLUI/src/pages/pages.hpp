// The pages of the guide. To add one: write it in a file here, declare it, add it to the list in plugin.cpp and to the
// index (index.cpp). A new file also needs a line in plugin.rc, which embeds it so that the page can show its code.
#pragma once

#include "../guide.hpp"

namespace d2rlui {

auto IndexPage(const Services& services) -> Page;
auto StartPage(const Services& services) -> Page; // "GettingStarted"

auto PanelPages(const Services& services) -> std::vector<Page>;  // Windows, PanelShell, Tabs, Footer
auto ButtonPages(const Services& services) -> std::vector<Page>; // Button, SmallButtons
auto ListPages(const Services& services) -> std::vector<Page>;   // List, ScrollArea, SettingRows, Table, Cards
auto InputPages(const Services& services) -> std::vector<Page>;  // TextInput, TextArea, Dropdown, Checkbox, Slider
auto TextPages(const Services& services) -> std::vector<Page>;   // TextStyle, Label, Picture, Placeable

// The page with changes that need Apply also gives the PanelGroup what it asks about.
struct ApplyPageParts {
	Page             page;
	ui::PanelChanges changes;
};
auto ApplyPage(const Services& services) -> ApplyPageParts;

// The small panel of the Getting started page (samples/hello_panel.cpp). `closed` is called after it closes.
auto LoadHello(const Services& services, std::function<void()> closed) -> bool;
void OpenHello();

// Whole panels to try out, opened from the Windows and PanelShell pages (samples/).
auto WindowsSample(const Services& services) -> Page;                 // "WindowsSample"
auto PanelShellSamples(const Services& services) -> std::vector<Page>; // "Shell1" and on

}
