# d2rl_ui

Controls that look and work like the ones in D2R, for D2RLoader plugins (Plugin SDK 0.6.0). Namespace `d2rl_ui`,
usually aliased as `ui`.

This page is the reference. The headers hold the full comments, [D2RLUI](../../plugins/D2RLUI/README.md) shows the
controls in the game next to the code that makes it.

- [Set up](#set-up)
- [How every control works](#how-every-control-works)
- [A panel from start to end](#a-panel-from-start-to-end)
- [Panels and groups](#panels-and-groups)
- [Layout](#layout)
- [Text](#text)
- [Panel shell, footer and heading](#panel-shell-footer-and-heading)
- [Buttons](#buttons)
- [Inputs](#inputs)
- [Setting rows: form](#setting-rows-form)
- [Lists, tables and scrolling](#lists-tables-and-scrolling)
- [Tabs](#tabs)
- [Pictures, windows and art](#pictures-windows-and-art)
- [Input devices](#input-devices)
- [Theme](#theme)
- [Game-free parts and tests](#game-free-parts-and-tests)

## Set up

```cmake
target_link_libraries(my_plugin PRIVATE d2rl_ui)   # add d2rl_data if you use strings.hpp
```

```cpp
#include <d2rl_ui/d2rl_ui.hpp>   // everything, or only the headers you need
namespace ui = d2rl_ui;
```

`d2rl_ui.hpp` does not include `strings.hpp` or `settings_menu.hpp`: include them yourself.

`ui::Ui` connects the controls to one plugin. Every control takes it.

```cpp
ui::Ui Gui { context, widgets, PluginId };   // PluginId is the target of the click messages
if (!Gui.Usable()) return false;             // D2RLoader is too old for the controls
```

| Member | Use |
|---|---|
| `Usable()` | true if D2RLoader has the basic widget functions of the controls (some need newer ones, see below) |
| `Find(panel, name)` | the widget, or `ui::NoItem` with a warning in the log |
| `Connect(panel, name, event)` | finds it and sends its event (a click by default) to the plugin, with the name as the command |

## How every control works

1. **Construct** it once, with a name, a place and its options. The name is unique in its panel.
2. **Load** it once at plugin load, if it has `Load` (it needs game art or a font).
3. **Json()** goes into the layout of the panel.
4. **Bind(Gui, panel)** after every open: D2R can create new widgets each time.
5. **Clicks** arrive as a command with the name of the control.
6. Some need **Frame** in every UI update (mouse drags), and **Closed** when the panel closes. The tables below say which.

Call everything on the UI thread. Positions are in panel units, from the center of the screen unless a type says that
they are relative to a parent.

Game art is read from the player's own files at run time, and a plugin ships none. The game opens its archives after
the plugins load, so art is made later: at the title screen or on first use.

## A panel from start to end

A whole working panel is [samples/hello_panel.cpp](../../plugins/D2RLUI/src/samples/hello_panel.cpp). The short form:

```cpp
ui::PanelShell Shell { "my-plugin/Hello", ui::shell::Dialog(900, 560), { .title = "Hello", .footer = ui::SmallButton.height } };
ui::Footer     Bottom { Shell.FooterBox(), ui::SmallButton, { { "Greet", "Greet" } } };
ui::Label      Greeting { "Greeting" };
ui::ScrollInput Scrolling;                   // one for the plugin
std::atomic_bool Changed = false;
std::optional<ui::PanelGroup> Group;

auto Layout() -> std::string {
	ui::PanelLayout layout = Shell.Layout();
	const ui::Box   body   = Shell.Body();
	layout.Add(ui::TextBox("Greeting", { body.x, body.y, body.width, 60 }, "", ui::text_style::Status));
	layout.Add(Bottom.Json());
	return layout.Json();
}

// At load
Shell.Load(context, resources, PluginId, Scrolling);      // before the group builds the layout
std::vector<ui::PanelView> views { {
	.id      = "Hello",
	.name    = "my-plugin/Hello",
	.path    = "data/global/ui/layouts/my-plugin/Hellohd.json",
	.layout  = Layout,
	.bind    = [](ui::WidgetHandle panel, bool) { Shell.Bind(Gui, panel); Bottom.Bind(Gui, panel); Greeting.Bind(Gui, panel); },
	.closed  = [] { Shell.Closed(); },
	.command = [](std::string_view command) { if (command == "Greet") Greeting.Set(Gui, "Hello"); },
} };
const ui::PanelChanges none { .has = [](bool) { return false; }, .apply = [] {}, .discard = [](bool) {}, .ask = [](bool) {} };
Group.emplace(std::move(views), none, Changed);
Group->Register(Gui, { .panels = panels, .threads = threads, .resources = resources,
                       .inGame = []() noexcept { return false; }, .events = events });

// For a hotkey or a console command
Group->Toggle();
```

## Panels and groups

`PanelGroup` (`panel_group.hpp`) holds the panels of one plugin that replace each other. One is open at a time, and
`Toggle` opens the first. It runs nothing while all are closed.

### PanelView

| Field | Meaning |
|---|---|
| `id`, `name`, `path` | `"MyPanel"`, `"my-plugin/MyPanel"`, `"data/global/ui/layouts/my-plugin/MyPanelhd.json"` |
| `layout()` | builds the layout JSON (see `PanelLayout`) |
| `bind(panel, keepChanges)` | after every open. `keepChanges` is true when coming from another view of the group |
| `refresh()` | once a second, and after every change. Optional |
| `frame()` | in every UI update, for the mouse. Optional |
| `closed()` | after every close. Optional |
| `command(name)` | a click or a selection while this view is open. Optional |
| `textEntry` | the panel has a text box: no hotkeys while it has the focus |

### PanelChanges: Apply and Discard

| Field | Meaning |
|---|---|
| `has(open)` | true if there are changes without Apply |
| `apply()` | save them |
| `discard(open)` | drop them |
| `ask(on)` | the panel must ask itself, because the native popup did not open; `ask(false)` hides that again |
| `view` | the index of the view that the changes belong to, default 0 |

Before a panel closes with changes, the group asks, as the Options menu does. A plugin without changes passes a `has` that
returns false, and empty lambdas for `apply`, `discard` and `ask`: the group calls `ask(false)` on every close. `ui::Draft<T>` (`draft.hpp`) keeps `saved` and `edit` values, with `Changed()`, `Load()`, `Apply()` and
`Discard()`.

### PanelServices

`panels`, `threads`, `resources` and `inGame` are needed. `strings` can be null. With `events`, the group registers the
click listener itself, takes the messages to `Ui::target`, and gives them first to `OnCommand` and then to the open
view's `command`. Without it, the plugin registers its own listener and calls `OnCommand`. Use one or the other.

### Functions

| Function | Use |
|---|---|
| `Register(Gui, services)` | once at load |
| `Toggle()` | opens the first view, or closes the open one (asking first) |
| `Reveal()` | opens, and leaves an open panel as it is |
| `Show(view)` | goes to another view and keeps the changes |
| `Update()` | runs `refresh` in the next UI update |
| `UpdateLayouts()` | builds the layouts again; the next open uses them |
| `IsOpen(view)` | |
| `OnCommand(name)` | handles `"Close"` and the popup answers; false for other commands |

The `changed` flag given to the constructor can be set from any thread. It takes effect at the next frame of an open
panel.

`settings_menu::Start(context, open)` adds the panel to I Hate TOMLs (the gear opens the panel); call
`settings_menu::Stop()` at unload. Without I Hate TOMLs it does nothing.

`ConfirmPopup` (`confirm.hpp`) is the native "Settings have changed" popup that the group uses. It calls the game by
address, so it only works on D2RLoader versions listed in `IsVerified`; otherwise `ask` is used.

## Layout

`layout.hpp` builds layout JSON. It has no game or SDK dependencies.

| Name | What it is |
|---|---|
| `Box { x, y, width, height }` | a rectangle |
| `Position { x, y, scale }` | a place for artwork at its own size times `scale` |
| `Color { r, g, b, a }` | 0 to 1 |
| `Fields` | the `"fields"` object of a widget: `Raw`, `Text`, `Int`, `Bool`, `Tooltip` |
| `Element(type, name, fields, children)` | any widget |
| `Container(name, box, children)` | a plain widget; children are relative to it |
| `Image(name, at, filename, frame, visible)` | a picture that never changes |
| `Rectangle(name, box, color)` | a plain rectangle |
| `Shade(name, box)` | black over a disabled control; hide it in `Bind` |
| `TextBox(name, box, text, style)` | a text |
| `PanelLayout(name, defaultWidget, box)` | a centered panel that stops clicks inside `box`; `Add`, `Json` |
| `Quote`, `Number`, `Join`, `Scaled` | JSON and size helpers |

`Placeable` (`placeable.hpp`) shows, hides and moves a group of widgets: `Json(children, shown)`, `Bind`, `Show`,
`MoveTo` (takes effect at the next `Show` or `Json`). It moves the group off the screen, because a hidden button would
still take the mouse. Children are relative to its box.

## Text

### Styles

Take a style from `ui::text_style` by what the text **is**. Change a copy where one place needs it.

| Style | Look | For |
|---|---|---|
| `Title` | gold-yellow, Large, center | the title of a panel |
| `Heading` | gold-yellow, XLarge, left, wraps | the title of a section |
| `Label` | the game's `$StyleSettingsText` (light gold, Medium, left, wraps) | the name of a setting, more than one line allowed |
| `LineLabel` | the same look, one line, ends in "..." | a name in a row or a list cell |
| `Value` | white, Medium, right | a number or a state |
| `Hint` | white, Small, left | small text that explains |
| `Status` | white, Small, center | what happened, or why a list is empty |
| `CardTitle` | gold-yellow, Medium, left, "..." | the name on a card or block |
| `ColumnHeader` | gold-yellow, MediumLarge, Formal, "..." | a column of a `Table` |
| `SmallColumnHeader` | light gold, Small, center | a column of a grid of samples |

`TitleStyle` is the same as `text_style::Title`.

`TextStyle` fields, in order: `color`, `size`, `align`, `ellipsis`, `face`, `points` (a size as a number, in place of
`size`), `wrap`, `spacing` (null for the game's), `named` (a style of the game, in place of all but `ellipsis`).

**Long text:** do not make the font smaller. Wrap it (`wrap`), or cut it with `ellipsis`; D2R then shows all of it on
hover.

### Text that changes

`Label` (`label.hpp`): put a `TextBox` with the same name in the layout, then `Bind` and `Set(Gui, text)`. It skips a
text that did not change.

### Translations

`strings.hpp`, class `Strings`. The plugin has `src/strings.json` (`[{ "Key": "...", "enUS": "...", "deDE": "..." }]`)
and embeds it in `plugin.rc` with `SHIMIZOKI_STRINGS RCDATA "strings.json"`. `enUS` is required and fills missing
languages. `{0}`, `{1}` stand for values.

```cpp
ui::Strings Text { PluginId };
Text.Load(context, resources, localization);   // at load, before any layout
Text.Ref("Title");                             // "@my-plugin:Title", for a layout
Text.Get("Count", { "12" });                   // for text that code sets on a widget
```

Also `Has(key)`, `Shown(item)` (the text behind a reference) and `Game(key, fallback)` (a text of the game).

## Panel shell, footer and heading

### PanelShell (`shell.hpp`)

The window around a panel: frame, title, close and back buttons, wheel block, and the places for tabs and content.

```cpp
ui::PanelShell Shell { "my-plugin/MyPanel", ui::shell::Side(), { .title = Text.Ref("Title"), .tabs = true } };
```

`shell::Side(height, centerY)` is the waypoint panel. `shell::Dialog(width, height, centerY)` is the titled modal. A
side panel of a height other than `shell::PictureHeight` is built from game art.

| `ShellProps` | Meaning |
|---|---|
| `title` | a text or a string reference |
| `tabs` | leaves room for a tab row and draws the border below it |
| `back` | a button in the top left slot, sends `"Back"` (built frames only) |
| `actions` | slots for more buttons left of the close button (built frames only) |
| `footer` | the height of the buttons of a `Footer`; the body ends above them |
| `border` | `shell::Border::Default`, `None`, `Gold` or `Box` |
| `padding` | replaces the game's padding around the body |
| `seam` | built side panel: where the lower strip of the pane starts, from the top of the window; hide it behind a line |
| `defaultWidget` | first focus of a controller, `"Close"` by default |
| `seed` | of the damage of a built frame |

| Function | Use |
|---|---|
| `Load(context, resources, pluginId, scrolling)` | once; the shell must live as long as the plugin |
| `Layout()` | a `PanelLayout` with everything behind the content |
| `Border()` | pass to `TabList::Json` |
| `Bind(Gui, panel)`, `Closed()` | after every open and close |
| `Frame()`, `TabRow()`, `Body()`, `FooterBox()` | boxes from the center of the screen |
| `ActionSlot(i)` | where the `SquareButton` of an action goes, from the right |

The close button sends `"Close"`, which `PanelGroup` handles.

The shell does not scroll. Put content in `Body()` in a [`ScrollArea`](#scrollarea-scroll_areahpp), unless it is a list,
table or text box, which scroll themselves.

### Footer (`footer.hpp`)

The row of buttons at the bottom: centered, all one width, main action first. Put all bottom buttons here.

```cpp
ui::Footer Bottom { Shell.FooterBox(), ui::SmallButton,
	{ { "Apply", Text.Ref("Apply"), Text.Get("Apply") }, { "Back", Text.Ref("Back"), Text.Get("Back") } } };
Bottom.Fit(source, ui::button_art::Small);   // optional, before Json(): widens for long words
```

`Json`, `Bind`, `SetEnabled(Gui, name, enabled, clickable)`, `SetWords(name, words)` before `Fit`, and `Height()` (more
than the room's when the buttons need more rows, which then go up). A click sends the button's name.

### Heading (`heading.hpp`)

A section title with the divider under it, as `form::Section` draws it. Use it for a section outside a form.

```cpp
ui::Heading Levels { "Levels", { x, y, 815, ui::theme::SectionHead }, Text.Ref("ByLevel") };
```

`Load(context, resources, pluginId)` or `Load(card_art::Source)`, then `Json()` (or `Parts()` to place it in your own
widget) and `Bind`. The divider is as wide as the box.

## Buttons

### Button (`button.hpp`)

```cpp
ui::Button Save { "Save", Text.Ref("Save"), { x, y }, ui::OptionsButton };
```

Styles: `ui::OptionsButton` (472 x 118, the default), `ui::SmallButton` (366 x 93). `ButtonStyle` is
`{ filename, width, height, sound, textColor }`. A long label ends in "..." and shows on hover.

`SetEnabled(Gui, enabled, clickable)`: disabled is gray and takes no clicks. With `clickable` false, an enabled button
looks normal but does not take the mouse, for example below an open dropdown list.

### Small buttons (`icon_button.hpp`)

| Type | What it is | Made with |
|---|---|---|
| `CloseButton` | the red X; with `escape`, Escape clicks it | `{ name, position, escape = true }` |
| `RemoveButton` | takes an entry out of a list, always with a tooltip | `{ name, position, tooltip, art = RedXArt }`; also `RejectArt` |
| `SquareButton` | a small button with a picture | `{ name, position, icon, tooltip }`; `BackIcon` |

Each has `Json` and `Bind`. Keep one `RemoveButton` per row and use it for both.

### Buttons of any width (`button_art.hpp`)

`button_art::Sized(source, art, width)` gives a `ButtonStyle` of that width at its own height; `Small`, `Medium` and
`Modal` are the arts. It returns the game's own button if it cannot build one, so compare the width.
`Width(source, art, label)` and `TextWidth(source, label)` measure; `SmallReject(source)` is a small remove art for low
rows. `source` is a `card_art::Source { context, resources, pluginId }`.

## Inputs

| Control | Construct | Value | Clicks and updates |
|---|---|---|---|
| `Checkbox` | `{ name, x, y, tooltip }`, 70 units | `Checked(Gui, fallback)`, `Set(Gui, value)` | command is the name; call `Set` after every click, as D2R flips the box itself |
| `Slider` | `{ name, position, Range, format, tooltip, valueWidth }` | `Set(Gui, value)`, `SetRange` | `OnCommand(command, value)` for the arrows, `Drag(Gui, mouse, value)` in every update |
| `Dropdown` | `{ name, x, y, items, width }` | `Selected(Gui)`, `Select(Gui, index)`, `SetItems` | a selection sends the name; `Update(Gui)` in every update, `Closed(Gui)` |
| `TextInput` | `{ id, box, placeholder, maxLength }`, `Height` 88 | `Value()`, `SetValue` | `Frame(Gui, mouse)`, true if the text changed |
| `TextArea` | `{ id, box, placeholder, maxCharacters }` | `Text()`, `SetText`, `TakeChanged()` | `Frame`, `OnCommand`, `Closed` |

All have `SetEnabled` and `Bind`.

- **Slider:** `Range { min, max, last }`; `last` is one more stop after `max`, for example 0 for "unlimited". The handle
  is drawn by the library, because the SDK cannot set the range of the native slider.
- **Dropdown:** the open list is 600 units high and covers what is below. While it is open (`IsOpen`), keep buttons
  under it off the mouse (`MouseOnList`, `Button::SetEnabled(..., false)`) and ignore their clicks.
  `Dropdown::OpenList` finds the open list of any dropdown.
- **TextInput:** one line, the game's own input. `Load(context, resources, pluginId)` once. The panel view needs
  `textEntry = true`.
- **TextArea:** several lines, drawn by the library. `Load(context, resources, input, pluginId)` once, and add
  `Lines()` to the `ScrollInput`; the panel needs a wheel surface. `Closed` gives the keyboard back, so always call it.
  Also `Focus()`, `OnEscape(fn)`, `Typing()`. The object cannot be copied.

## Setting rows: form

`form.hpp` makes labelled controls in sections that look like the Options menu and lay themselves out to the width. The
rows are controlled: each reads its value with `get` and writes it with `set`.

```cpp
namespace form = d2rl_ui::form;
form::Form page { "Drops", { x, y, 815, 1070 }, {
	form::Section("Applies to", {
		form::Toggle("Monsters", "Monsters", { getMonsters, setMonsters }),
		form::Slider("Extra", "Multiplier", { 10, 40 }, Format, { getExtra, setExtra }).Visible(isShown),
	}),
} };
```

| Node | Makes |
|---|---|
| `Section(title, rows)` | a heading with a divider |
| `Group(columns, rows)` | equal columns |
| `Toggle(id, label, Bool)` | a checkbox |
| `Slider(id, label, range, format, Int)` | a slider |
| `Select(id, label, items, Int)` | a dropdown |
| `Action(id, label, button, fn)` | a button |
| `Value(id, label, fn)` | read only text |
| `Text(id, text)` | a hint across the form |

Modifiers: `Tooltip`, `Visible` (a hidden row takes no room), `Enabled`, `Layout` (`flex::Variant`), `Card`,
`LabelLines`, `Title` (a label that changes), `ValueWidth`, `Limits` (a slider range that changes), `Alternative` (shows
only while the row before it does not, so a `ScrollArea` keeps no room for it).

| Function | When |
|---|---|
| `Load(context, resources, pluginId)` | once; needed for dividers and cards |
| `Localize(strings)` | in the layout function, before `Json` |
| `SetItems(row, items)` | before `Json` |
| `SetWidth(width, scrolls)` | before `Json`; `ScrollArea::Json(form)` does it |
| `Json()`, `Bind(Gui, panel)` | layout, after every open |
| `Frame(Gui, mouse)` | every update; true if a drag changed a value |
| `OnCommand(Gui, command)` | every click; false if not from this form |
| `Refresh(Gui)` | when values change from outside (`Reformat` to rewrite slider texts) |
| `Closed(Gui)` | after a close |
| `ListOpen()`, `MouseOnList`, `Height()` | to fit other controls around it |

Row ids are unique in a form, form ids in a panel. `Metrics { row, gap }` makes rows denser.

## Lists, tables and scrolling

### List (`list.hpp`)

A list of any length in a fixed place. Only the rows that fit are widgets, called **slots**; the entries are **items**.

```cpp
ui::List list { "Rules", { x, y, 815, 690 }, { .rowHeight = 76, .gap = 6 } };
list.SetFill([](int slot, int item) { names[slot].Set(Gui, NameOf(item)); });
layout.Add(list.Json([](int slot, const ui::Box& row) -> std::vector<std::string> { ... }, "No rules"));
```

- After every open: `Bind`, then `SetCount(Gui, n)`.
- Every update: `mouse.Update()`, then `Frame(Gui, mouse)`. Clicks: `OnCommand`. After a close: `Closed()`.
- A click on a control in a row must go through `ItemOf(slot)`.
- When `Frame`, `OnCommand` or `Scroll` returns true, call `mouse.Reset()` so a press does not carry to the next item.
- `SetCovered(true)` while a dropdown list is open over it.
- Also `Slots`, `RowWidth`, `First`, `Count`, `Refresh`, `ScrollToTop`, `EnsureVisible`.

`ListStyle`: `rowHeight`, `gap`, `wheelRows`, `card` (the list art; needs `rowHeight = theme::CardHeight` and `Load`),
`art` (a `card::Art` of any height; needs `Load`).

### Table (`table.hpp`)

A fixed header of column titles over a `List`. It holds no data: the plugin keeps and sorts it.

```cpp
ui::Table table { "Monsters", box, {
	{ .key = "name",  .title = "Monster", .least = 300, .sortable = true },
	{ .key = "kills", .title = "Kills", .width = 300, .align = ui::table::Align::Right, .sortable = true, .firstDescending = true },
} };
table.Rows().SetFill([](int slot, int item) { ... });
layout.Add(table.Json([](int slot, const std::vector<ui::Box>& cells) -> std::vector<std::string> { ... }));
```

- Once: `Load(context, resources)` (places the sort arrows by the font's letter widths), `Localize`.
- After every open: `Bind`, `SetSort`, `Rows().SetCount`.
- On a click: `OnSort(command, sort)` returns true if the order changed; then sort and scroll to the top.
- `SetTitle(Gui, key, text)`; `Cells()`; everything about rows is `Rows()`.
- `Column`: `key`, `title`, `width` (0 for flexible), `least`, `align`, `sortable`, `firstDescending`, `header`
  (your own widgets in place of the title).
- `TableStyle`: header height and gap, cell padding, column and arrow gap, `title` style with `titlePoints`, `rows`.

### ScrollArea (`scroll_area.hpp`)

The body of a panel, which scrolls if its content is higher, with the Options menu's scroll view. Put one around every
panel body that does not scroll by itself: a glitch or a longer language then leaves the rows reachable. Title, tabs and
footer stay outside of it. Content that fits has no scroll widgets and is placed as without the area. All content is
widgets, so use `List` for long lists, and do not put a `List` or `Table` in an area.

```cpp
ui::ScrollArea area { "Body", Shell.Body() };
form::Form     page { "Page", { 0, 0, Shell.Body().width, Shell.Body().height }, { ... } }; // at 0, 0 of the area

Scrolling.Add(area);                           // once, for the wheel
page.Localize(Text);                           // in layout(), first
layout.Add(area.Json(page));
area.Bind(Gui, panel);                         // after every open, with page.Bind
(void)page.Frame(Gui, area.Clip(Gui, mouse));  // in every update
area.Closed();                                 // after every close
```

`Json(page)` keeps the form as wide as the area, and narrows it by the scrollbar only if it is too high. For other
content use `Json(content, contentHeight)`, with positions relative to the area and `ContentWidth()` wide if it is
higher than the box. `Clip` takes the press from the mouse if the content there is scrolled out of the view: the
library's sliders do not know the view. `Contains` and `Scrolls` ask the same things.

The content height is fixed when the layout is built and counts hidden rows too, so mark a row that only replaces the
one before it with `Alternative()`. It cannot help with a label that wraps to more lines than the form estimated.

### Wheel, controller and own scrollbars

`ScrollInput` (`scroll_input.hpp`), one per plugin: `Add(list)`, `Add(block)`, `Add(area)`,
`Listen(context, input, widgets)` once, and `Frame()` in every update (right stick). Everything added must live as long
as it.

A panel with a list needs `WheelSurface(box)` in its layout, or the wheel goes on to the game. A panel without a list
also needs `WheelSurface(box)`, plus a `WheelBlock` that is added to the `ScrollInput`, bound after every open and
`Closed()` after a close (`PanelShell` does this itself).

For a list that a plugin draws itself: `ScrollBar { name, x, y, height }` with `Json`, `Bind`,
`SetContent(Gui, total, visible)`, `Drag`, `OnCommand`, `Scroll`, `First`, `Reset`. `ScrollGroove(name, box)` is the
groove alone. `SortArrows` (`sort_arrows.hpp`) are the two arrows of a column: `Set(Gui, state)`, `Clicked(command)`.

## Tabs

### TabList (`tab_list.hpp`)

Tabs that share a width in equal parts, with optional pages.

```cpp
tabs.AddSprites(sprites);                       // at load, before sprites.Load()
sprites.Load(context, resources, PluginId);
layout.Add(tabs.Json(sprites, Shell.Border()));
tabs.Bind(Gui, panel);
tabs.OnCommand(Gui, command);                   // returns the clicked tab
```

`TabList { name, texts, x, y, width, height }`. `SetPanel(box)` and `PageJson(tab, children)` give each tab a page, and
only the chosen one is shown. `Chosen`, `Choose`, `Step(Gui, -1 or +1)`, `SetShown`, `SetEnabled`, `SetText`,
`SetTextSize` (before `Json`). It keeps its state while closed.

`TabSprites` (`tab_sprites.hpp`): `Add(width, height)`, `Load`, `Make`.

### ActTabs (`act_tabs.hpp`)

The I to V tabs of the waypoint panel: `ActTabs { position }`, `Load`, `Json`, `Bind`, `Set(Gui, act)` (from 1),
`OnCommand(Gui, command, act)`.

## Pictures, windows and art

| Type | Header | Use |
|---|---|---|
| `Picture` | `picture.hpp` | a picture that changes: `{ name, box, art, frame }`; `Json(shown)`, `Bind`, `Show`, `Set(Gui, sprite, box)` |
| `Windows` | `window.hpp` | builds window sprites of any size: `{ frames::... }`, `Load`, `Sprite(width, height, seed, slots)` |
| `WindowImage` | `window.hpp` | the window behind a panel as a control: `Load`, `Json`, `Bind` |
| `ArtPiece` | `window.hpp` | a rectangle cut from a game picture: `Load`, `Json`, `Bind` |
| `SlotButton` | `window.hpp` | function: the position of a button in a top or corner slot of a window |
| `BorderSprites` | `border_sprites.hpp` | `Gold`, `Stone` and `Inlay` borders: `Add`, `Load`, `Image(style, name, box)`; `Inside` gives the room within |
| `card_art` | `card_art.hpp` | `Sprite(source, art, frame, width, height)`, `Frames`, `Show`; row arts are in `card::arts` |

`Picture::Set` and the built windows need `WidgetServiceSetImageSpriteFieldEnd`. `WindowImage` and `ArtPiece` must not
move after `Load`. Sprites are kept by D2R under their path, so their names tell their content.

Lower level, used by the above: `sprite.hpp` (`Bitmap`, encode and decode `.sprite`), `game_art.hpp` (read game files,
register sprites, `AtStartup`), `frame.hpp` and `frame_style.hpp`, `border_art.hpp`, `tab_art.hpp`, `card_build.hpp`,
`input_art.hpp`, `grain.hpp`.

## Input devices

- `Mouse` (`mouse.hpp`): `Update()` once in every UI update, before the controls that take it. `Reset()` on open,
  `Swallow()` to drop a press, `Down`, `Pressed`, `Position(Gui)`.
- `Bumpers` (`bumpers.hpp`): `Listen(context, input, handler)`; the handler gets -1 or +1 and returns true to keep the
  press from the game, so return false while the panel is closed. Not tested with a controller.
- The controller part of `ScrollInput` is not tested with a controller either.

## Theme

`theme.hpp`, namespace `d2rl_ui::theme`, holds the spacing and size numbers in panel units: `Row`, `RowDense`,
`SectionHead`, `SectionGap`, `ColumnGap`, `CardHeight`, `TableRow`, `TableHeader`, the estimated character widths
(`CharWidth`, `WideCharWidth`) and more. Use them instead of your own numbers.

## Game-free parts and tests

These headers have no game or SDK dependencies, so tests can use them: `layout.hpp`, `flex.hpp` (row and column
layout, estimated text lines), `shell_model.hpp`, `table_model.hpp`, `list_model.hpp`, `text_model.hpp`,
`font_metrics.hpp` (real text widths from a game font), `alarm.hpp`, `sprite.hpp` and the art builders.

Tests are in `tests/` and in `common/tests/`. Run them with `ctest --preset release`.

Text cannot be measured while a layout is built, except with `FontMetrics`. Widths are otherwise estimates, so check
long and non-Latin texts in the game.
