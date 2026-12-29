# Panel shell: 3. Implementation

Builds [2-layout.md](2-layout.md) in d2rl_ui. **Steps 1 to 7 are built, and the layout is accepted in game. Not tested with a
controller. Plugin versions are not raised.**

## API

```cpp
namespace ui = d2rl_ui;

ui::PanelShell Shell { Name, ui::shell::Side(), { .title = app::Text.Ref("Title"), .tabs = true } };
ui::PanelShell Settings { Name, ui::shell::Dialog(1805, 747), { .title = ..., .actions = 1, .defaultWidget = "TZ_Zone" } };
ui::SquareButton OpenList { "OpenList", Settings.ActionSlot(0), ... }; // the plugin owns the button

Shell.Load(context, resources, PluginId, Scrolling); // once: art, and the wheel

auto BuildLayout() -> std::string {
	ui::PanelLayout layout = Shell.Layout();             // everything behind the content
	layout.Add(Tabs.Json(TabPictures, Shell.Border()));  // with tabs
	layout.Add(Page.Json());                                                   // the plugin's content
	return layout.Json();
}

Shell.Bind(Gui, panel); // in bind
Shell.Closed();         // in closed
Shell.Body();           // ui::Box for content, from the center of the screen
Shell.TabRow();         // where to construct the tabs
```

| Prop | Meaning |
|---|---|
| `title` | text or string reference |
| `back` | show the back button |
| `tabs` | there is a row of tabs: the body goes below it |
| `actions` | slots for more buttons left of close, on a built frame |
| `defaultWidget` | focus of a controller, `Close` or `Back` if not set |
| `border` | around the body below tabs: none, `gold`, `box` |
| `padding` | only to replace the default of the kind |

The plugin still owns the tabs, the pages and every value: the shell is layout and chrome only (controlled components).
Close stays the command that `PanelGroup::OnCommand` handles.

## Parts

| Part | File | What it is | Depends on the game |
|---|---|---|---|
| Places | `shell_model.hpp` | kind and size to the boxes of every slot, `constexpr` | no, unit tested and usable in `static_assert` |
| Shell | `shell.hpp`, `shell.cpp` | composes `WindowImage`, `ArtPiece`, `TextBox`, `CloseButton`, `WheelSurface`, `WheelBlock` | yes |
| Wheel | `scroll_input.*` | no change: the shell calls `ScrollInput::Add` with its `WheelBlock` | |

No new game addresses. No new art: the pictures are read from the player's files as today.

A plugin has one `ScrollInput`. The shell and the lists of the plugin share it; lists are asked first. The shell has the `WheelBlock` of its panel,
so the plugins have none of their own.

## Order of work

Each step builds, passes the tests and is checked in game before the next. A panel moves with the default padding first,
and is then tuned on the screen with `padding`.

1. `shell_model.hpp` with tests that hold the numbers of [2-layout.md](2-layout.md).
2. `PanelShell`, `side` kind, and a SpriteTest view that shows each kind.
3. Drop Tweaks (the plainest `side` panel).
4. Reposition POI and Experience Tweaks, main panel.
5. `side` with a built frame: TZ zones, Experience Tweaks sub panels.
6. `dialog`: TZ settings. Its rows get about 200 wider with the default padding.
7. `dialog` with tabs: Kill Counter. Its `Chrome` struct wraps the shell and the tabs.
8. Raise the plugin versions if they are to be released.

## Check in game, for each panel

- The content sits well inside the frame and the border. Set `padding` where it does not.
- The wheel does nothing over the title, the tabs, a closed dropdown and the buttons, and still scrolls lists and an open
  dropdown list.
- Close, Back, Escape and the hotkey work; unsaved changes still ask.

## Decided

| Question | Decision |
|---|---|
| Padding | the game's by default, with a `padding` override for single panels, tuned page by page |
| A footer with a button row | later, in the [backlog](../../BACKLOG.md). Until then the plugin places its buttons |
| A `window` kind for Kill Counter | proposed to drop it: it is a `dialog` with tabs |
