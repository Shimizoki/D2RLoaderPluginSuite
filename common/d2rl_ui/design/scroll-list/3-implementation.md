# Scroll list: 3. Implementation

Builds [2-layout.md](2-layout.md) in d2rl_ui.

## Decision

A **windowed list** (strategy A in [1-references.md](1-references.md)): only the visible rows are widgets.

| | Windowed list | Native scroll view |
|---|---|---|
| Long lists (hundreds of rows) | yes, proven by Kill Counter | every row is a widget, content change rebuilds the panel |
| Game addresses | none | needed to keep the position over a rebuild |
| Wheel, sounds, clipping | we write the wheel; no clipping needed; wheel is silent | free |
| Risk | low | unknown until tried |

The native scroll view stays a candidate for one other job, high **forms**, see the last section.

## API

As built. [list.hpp](../../list.hpp), [scroll_input.hpp](../../scroll_input.hpp) and
[scroll_area.hpp](../../scroll_area.hpp) say how to use them; the SpriteTest view `scroll_view.cpp` is an example.

```cpp
namespace ui = d2rl_ui;

ui::List list { "Clutter", { x, y, width, 690 }, { .rowHeight = 76, .gap = 6 } };
list.SetFill([](int slot, int item) { rows[slot].name.Set(Gui, NameOf(item)); });

// Once for each slot, when the layout is built. Positions are relative to the row.
layout.Add(list.Json([](int slot, const ui::Box& row) -> std::vector<std::string> { ... }, "ListEmpty"));

list.SetCount(Gui, static_cast<int>(rules.size())); // fills the slots

// Once for each layout with a list, over the whole panel: the wheel then does not reach the game.
layout.Add(ui::WheelSurface(Frame));
```

The plugin keeps one set of controls per slot (`list.Slots()` of them), as it does now. The list owns which item each
slot shows, and calls `fill` itself after every move.

| Member | Does |
|---|---|
| `Slots()`, `RowWidth()` | visible rows, from height and pitch |
| `ItemOf(slot)` | the item in a slot, or nothing. Every click and drag of a row goes through this |
| `SetCount(ui, n)`, `Refresh(ui)` | clamps the position and fills the slots |
| `ScrollToTop(ui)`, `EnsureVisible(ui, item)` | after a filter or sort, after an add |
| `SetCovered(on)` | while a dropdown list is open: the rows stay, the list takes no mouse or controller; the wheel still moves it |

Panel events: `list.Json` in `layout`, `list.Bind` in `bind`, `list.Frame(ui, mouse)` in `frame` (true if it moved),
`list.OnCommand(ui, command)` for clicks, `list.Closed()` in `closed`. A header is the plugin's own text boxes;
`flex::Columns` gives the same places to the header and the rows.

For the scroll area: `area.Json({ form.Json() }, form.Height())` in `layout`, `area.Bind` in `bind`, and
`area.Contains(ui, mouse)` before a form gets a press.

## Sub-components

| Part | File | What it is | Depends on the game |
|---|---|---|---|
| List math | `list_model.hpp` | slot count, clamp, slot to entry, ensure visible, wheel steps, repeat timing | no, unit tested |
| Columns | `flex.hpp` | column boxes from widths, `flex`, `min`, `wrap` | no, unit tested |
| Scrollbar | `scroll_bar.*` | the groove of the Options menu, cut to height by two clip boxes; arrow repeat; hidden while the list fits | yes |
| List | `list.hpp`, `list.cpp` | rows in `Placeable`s and their fill; a header is the plugin's | yes |
| Scroll input | `scroll_input.*` | one wheel and controller listener for all lists of a plugin | yes |
| Card art | `card_art.*`, from `form` | the cut list art, moved where both can use it | yes |

## How the hard parts work

- **Wheel.** `ScrollInput::Listen(context, input)` once at load, as `Bumpers`. A list adds itself on `Bind` and leaves on
  `Closed`. On a wheel event, in this order: over the open dropdown list, `Native`; over a list, scroll it and consume;
  elsewhere on a panel with a `WheelSurface`, consume; else `Native`. Without the surface a wheel turn reaches the game
  behind the panel (seen in game). Panels without a list do not stop it yet.
- **Slot reuse.** After any move: cancel a row slider drag (`Mouse::Reset`), then refill. A click that arrives for a
  slot is mapped with `ItemOf`, never with a saved index.
- **Controls under an open dropdown.** As `Form::ListOpen`: the panel tells the list with `SetCovered`, ignores clicks
  and drags of row controls, and puts row buttons off the mouse. The rows stay on the screen (seen in game: hiding
  them looked broken). `Dropdown::IsOpen` is true for any dropdown, as D2R has one shared list. A long dropdown list
  over the rows keeps its wheel, also over the slider arrows (seen in game), so Drop Tweaks can show its rows too.
- **Draw order.** Slots are written from the bottom up, so a row control that opens downwards is above the next row.
- **Controller.** On D-pad up or down while the focus (`getUiFocus`) is in the first or last slot and there is more,
  scroll one row and consume. The focus stays on the slot, which now shows the next entry. The right stick scrolls the
  list under the focus.
- **Updates.** `Fill` runs only after a move, a count change or a panel refresh, not every frame.
- **Older loaders.** Without the input listener the scrollbar still works; log once, as Kill Counter does.

## Tests

- `common/tests/ui_test.cpp`, with the fake widget service: clamp, slot mapping, ensure visible, hidden slots, the wheel
  over a list, its panel and a covered list, arrow repeat, column boxes.
- SpriteTest view: a long list with a slider and a button, a card list, a header, a list whose length can change, a
  long dropdown over the list, and a form in a scroll area.

## Status (2026-12-29)

| Step | State |
|---|---|
| `list_model.hpp`, `flex::Columns`, with tests | done |
| `ScrollBar` arrow repeat, `List`, `ScrollInput`, `card_art` | done; seen in game |
| `ScrollArea` | built; parts seen in game (below). No plugin uses it |
| SpriteTest view (U, then Rows, then Scroll) | done |
| TZ Tweaks zones, Drop Tweaks declutter, Kill Counter lists, Reposition POI blocks | done; seen in game |

Seen in game (2026-12-29, mouse): the card and row lists scroll, a list that fits does not; **Pick** works after
scrolling; a long dropdown over the list scrolls everywhere and leaves the controls under it alone; the form in the
scroll area works and its dropdowns open in the right place.

The wheel scrolls a list only over the list itself, in every plugin, also a list beside an open dropdown (seen in
game). A changed plugin needs a new `VERSION` before a release.

The vanilla arrows are at the ends of the groove (measured in a screenshot); the 29 of the layout file is where the
handle starts. The groove is two clipped halves that overlap by 4. A Reposition POI block whose sliders stack is too high
for its row, so the build checks its width.

The wheel over a scroll area needs `ScrollInput::Add(area)`, else the wheel surface takes it (seen in game with Drop
Tweaks Types, 2026-12-29).

## Not verified

Check in the SpriteTest view:

- The list: held arrows, handle drag, the empty list, a reward claim from the Kill Counter list.
- The scroll area: clicks and tooltips outside the view, slider drag when scrolled.

- Controller focus order in slots, and whether D-pad input reaches a listener before the game moves the focus.
- Whether a hidden slot keeps the focus.
- Right stick direction and a good speed.
- Redraw cost of refilling 15 to 19 rows while dragging.
- Whether a plugin can play `cursor_scroll_hd`. No SDK call was found; without one the wheel is silent.

## Out of scope

- Rows of different heights, grids, horizontal scrolling.
- Search box and text editor (backlog items of their own). The list only takes their result.

## Scroll area for forms

A form that is too high (Drop Tweaks Rarity, Kill Counter settings) uses lower rows today. Its controls have fixed
places, so the native scroll view fits better than a window of slots. `ScrollArea` builds `ClipViewWidget` >
`ScrollViewWidget` > a one-row `TableWidget` > the content, and a `ScrollControllerWidget` when the content is higher.

Limits: the content height is fixed when the layout is built (give it the height with all rows shown), and there is no
call to read or set the position. These answer the five questions of
[setting-rows/3-implementation.md](../setting-rows/3-implementation.md#scroll-area-phase-2) only once seen in game.
