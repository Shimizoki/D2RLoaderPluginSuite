# Setting rows: 3. Implementation

Builds [2-layout.md](2-layout.md) in d2rl_ui. No native game hooks and no new addresses: only SDK services that the
library already uses.

## API

Controlled components, as in React: a row reads its value through `get` and writes it through `set`. `ui::Draft<T>`
works with this for panels with Apply and Discard.

```cpp
namespace form = d2rl_ui::form;

form::Form page { "Drops", { x, y, 815, 1070 }, {
	form::Section("Applies to", {
		form::Group(2, {
			form::Toggle("Monsters", "Monsters", { getMonsters, setMonsters }),
			form::Toggle("Chests", "Chests & Objects", { getChests, setChests }),
		}),
		form::Slider("Multiplier", "Multiplier", { -10, 40 }, FormatMultiplier, { getExtra, setExtra })
		    .Tooltip("How many times each treasure class rolls.")
		    .Visible(isShown).Enabled(isHooked),
	}),
}};
```

The panel then makes one call for each event, whatever the number of rows:

| Panel event (`PanelView`) | Call |
|---|---|
| `layout` | `page.Json()` |
| `bind` | `page.Bind(ui, panel)` |
| `refresh` | `page.Refresh(ui)` |
| `frame` | `page.Frame(ui, mouse)`, true if a drag changed a value |
| click message | `page.OnCommand(ui, command)`, true if it was one of its rows |
| `closed` | `page.Closed(ui)` |

The panel keeps the saving: after a drag it saves on release, as now.

**As built** (`form.hpp`): also `form::Value` (read only), `.Card()` (needs `page.Load(context, resources, pluginId)`),
`.LabelLines(n)` and `.Layout(variant)`. The box of a `Form` gives its place and width; `Height()` tells how high the
visible rows are.

## Sub-components

| Part | File | What it is | Depends on the game |
|---|---|---|---|
| Flex layout | `flex.hpp` | rows, columns, gap, grow, shrink, min, wrap to stacked. Input sizes, output `Box`es | no, unit tested |
| Theme tokens | `theme.hpp` | the table in the layout design | no |
| Field label | `form.hpp` | text box, normal and gray copy, `labelLines` | yes |
| Section header | `form.hpp` | title and `PauseMenu\Divider` | layout only |
| Control adapters | `form.hpp` | `Toggle`, `Slider`, `Select`, `Action` around the existing controls | yes |
| Setting row | `form.hpp` | label + adapter, variant, visible, enabled, tooltip | yes |
| Form | `form.hpp`, `form.cpp` | the tree, shared control column, reflow, events | yes |
| Scroll area | later | see below | yes |

### Changes to existing controls

| Control | Change |
|---|---|
| `Checkbox` | tooltip, `SetEnabled` (vanilla has `untoggledDisabledFrame`; there is no frame for a disabled checked box) |
| `Slider` | `SetEnabled`; value box width as a parameter, its font to `$StyleSettingsNumeric`; position can change at run time |
| `Dropdown` | tooltip, `SetEnabled` |
| `Button` | none |

## How the hard parts work

- **Reflow.** D2R builds a layout once. Each row is a `Placeable` container, so when `visible` changes, `Form` runs the
  flex layout again and moves the rows with `MoveTo` and `Show` (`setWidgetRect`). Children are relative to their row,
  so they move with it.
- **Draw order.** A later sibling is drawn above an earlier one, and a dropdown list opens downwards. `Form` writes
  the rows from the bottom up.
- **Open dropdown.** While a list is open, buttons under it must not take the mouse (`Button::SetEnabled` with
  `clickable` false) and sliders must not drag. TZ Tweaks does this by hand with `OverList`; `Form` does it once.
- **Names.** Each row id is unique in the panel. Its widgets are `<form>_<row>`, `<form>_<row>Text` and so on, and
  commands are matched on that.
- **Label color.** The SDK can change the text of a widget, not its font color. A disabled label is a second, gray
  text box that is shown instead.

## Seen in the trial view (2026-12-27)

- `PauseMenu\Divider` (1663 x 16) and `$StyleSettings*` resolve in a plugin panel.
- The box of an image widget does not narrow `PauseMenu\Divider`, so it ran past the panel. `Form` cuts it to its width,
  as it does the list art. That needs `Form::Load`.
- `setWidgetEnabled` grays a checkbox. A disabled checked box still shows its check mark.
- It does not visibly gray a dropdown or the handle of a slider, so `Form` puts a translucent black rectangle over
  those while they are disabled.
- D2R scales a picture by its width: the list-item art made 815 wide was only about 60 high, too low for a checkbox.
  So `card` cuts the left and right end of the art to the wanted width at run time (`game_art`), and does not scale.

## Scroll area (phase 2)

Built since as `ScrollArea`, see [scroll-list](../scroll-list/3-implementation.md#scroll-area-for-forms). No plugin uses
it yet. The plan as it was:

Vanilla scrolls with `ScrollViewWidget` + `ScrollControllerWidget` (and a `TableWidget` in Options). That gives the
native wheel, sounds and scrollbar, so it is the first choice over `d2rl_ui::ScrollBar`. Before designing on it, try
it in SpriteTest and answer:

1. Does it scroll a plugin panel, with our buttons, sliders and dropdowns inside?
2. Are clicks and tooltips outside of the view cut off?
3. Does the scroll height follow rows moved with `setWidgetRect`?
4. Does `Slider::Drag` still get the right screen rect when scrolled?
5. Where does the dropdown list open when the view is scrolled?

If 1 or 2 fails, fall back to a windowed list with `ScrollBar`, as Kill Counter does.

## Not verified

To check in game, early, because the design depends on them:

- A tooltip on a `ToggleButtonWidget` and a `DropdownListWidget` from a plugin layout.
- How the cut list-item art looks, and the estimate of label lines with the low vision profile (32 point).
- Controller focus order with rows written bottom-up, and with rows that are hidden by moving them off screen.
- The `ours` token values (column gap, section gap, minimum label width).

## Status

Build steps 1 to 3 are done (2026-12-27): the trial view, `flex.hpp`, `theme.hpp`, `form`, and the control changes,
with tests in `common/tests/ui_test.cpp`. The trial view is now built with `Form`.

**Panels moved (2026-12-27):** Experience Tweaks, TZ Tweaks (settings), Drop Tweaks (Drops, Rarity, Log) and Kill
Counter (Settings). Not seen in game yet. None needed the scroll area: a form can have lower rows (`form::Metrics`).

For them `form` also got `form::Text`, `.Title(fn)` and `.Limits(fn)` for labels and ranges that change,
`.ValueWidth(n)`, `SetItems`, `Reformat`, `ListOpen` and `MouseOnList`.

Left as they are: lists (allowed zones, declutter, monsters, rewards, excludes); they use `List` now. Reposition POI followed: three
blocks still fit a page, with rows of 70 and inline sliders.

## Build order

1. SpriteTest view with one row of each variant at 815 and 1280 wide, hard-coded. Compare it with the Options menu
   side by side. This settles the items above.
2. `flex.hpp` and `theme.hpp` with tests.
3. `form` with the four adapters and the control changes, with tests on the fake widget service.
4. Move Experience Tweaks to it, then TZ Tweaks (inline rows).
5. Scroll area spike, then component.
6. Move Drop Tweaks, Kill Counter and Reposition POI.

Each step ends with the game open: the goal is that it cannot be told from vanilla, and only a look shows that.
