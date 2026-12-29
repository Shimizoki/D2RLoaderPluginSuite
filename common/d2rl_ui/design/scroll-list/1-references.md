# Scroll list: 1. References

Where the game already scrolls a list, and what code and services exist for it. Layouts are the HD ones of D2R 3.4.0
build 95032, in `Data\global\ui\layouts\` of the game folder. All numbers are panel units. Nothing here was checked by
looking at the screen: it is what the files say.

## Vanilla locations

| # | In game | File | What scrolls | Use it for |
|---|---|---|---|---|
| 1 | Options (Gameplay, Video, Audio) | `gameplayoptionspanelhd.json` | `ScrollViewWidget` > `TableWidget` > rows, `ScrollControllerWidget` at the right | Forms that are too high |
| 2 | Loot Filter > rules of a profile | `lootfilterprofilepanelhd.json` | `RecyclingListWidget`, rows 1671 x 130 | **Main reference**: rows with a toggle, text and small buttons |
| 3 | Chronicle > base items | `chroniclebaselistpanelhd.json` | Two `ChronicleRecyclingListWidget`, rows 100 and 188 | Two lists in one panel, each with its own bar |
| 4 | Loot Filter > item choice | `lootfilteritempanelhd.json` | Recycling list of 3 columns, rows 106 | Grid lists (not in scope) |
| 5 | Friends list | `friendslistpanelhd.json` | Recycling list, rows 98 | Narrow panel (659 wide) |
| 6 | Key bindings | `keybindingmenuhd.json` | `ListWidget`, rows 50, fixed `HeaderTable` above | **Table with a header** |
| 7 | Dropdown list | `dropdownlistcontentshd.json` | `ListWidget`, rows 40 | Small lists |

## Vanilla values

| Part | Value | Source |
|---|---|---|
| Scrollbar width | 26 (30 friends, 34 loot filter items, 25 dropdown) | 1, 2, 4, 5, 7 |
| Scrollbar height | a little less than the list: 1010 for 1035, 1208 for Options | 2, 1 |
| Arrows | `FrontEnd\HD\Final\FrontEnd_ScrollUpBtn`, `...DownBtn` | all |
| Handle | `PauseMenu\VerticalIndicator` (Options, key bindings, Chronicle) or `FrontEnd\HD\Final\FrontEnd_ScrollIndicator` (Loot Filter, friends, dropdown) | |
| Wheel step | `wheelScrollAmount` 90 | 6 |
| Arrow step and repeat | `buttonScrollAmount` 60, `buttonScrollDelayMS` 100 while held | 6 |
| Sound | `cursor_scroll_hd` for wheel and arrows | 1, 3, 6 |
| Selection and hover | `isHoverList`, a `selectorName` widget that moves over the row | 2, 3 |
| Controller | focus moves from row to row (`ListWidgetFocusRedirector`, `FocusableListContainerWidget`); `navigationWrapsList` false | 2, 3 |
| Column header | a separate `TableWidget` that does not scroll | 6 |

## Widgets and whether a plugin can use them

| Widget | Plugin use | Notes |
|---|---|---|
| `ScrollViewWidget` + `TableWidget` + `ScrollControllerWidget` | not tried by us; **used by another plugin** | scrolls, clips and draws its own bar. All rows are widgets. No SDK call reads or sets the position |
| `ClipViewWidget` | not tried by us; used by the same plugin (`clipMouseInput`) | not seen in the vanilla HD layouts |
| `RecyclingListWidget` and its subclasses | **not usable** as far as we know | each use in the game is its own widget type that gets rows from game data. No SDK call gives it items |
| `ListWidget` | not tried | how rows are filled from a plugin is unknown |

## SDK 0.6.0 services (no addresses needed)

| Need | Service | Notes |
|---|---|---|
| Show, hide, move and fill rows | `WidgetService`: `setWidgetRect`, `setWidgetVisible`, `setText`, `setImageSprite`, `setWidgetEnabled` | what `Placeable`, `Label` and `ScrollBar` use now |
| Mouse wheel | input listener, stage `First`, `InputEventKind::Wheel`, `wheelSteps` | consume it over the list. Kill Counter does this |
| Controller buttons and right stick | input listener, stage `First`, `ControllerButton`, `Axis` with `ControllerAxis::RightStick` | `Bumpers` uses the buttons |
| Focused and hovered control | `getUiFocus`, focus listener | for controller scrolling and row hover |
| Add rows at run time | `addChildLayout`, `removeChildLayout` | not needed for a windowed list |
| Play a UI sound | none found | the arrow buttons have their own `sound`; a wheel step would be silent |

## Existing strategies

### A. Windowed list (ours: `plugins/KillCounter/src/panel.cpp`)

A fixed number of rows are widgets. Scrolling changes their content, not their position.

- `ui::ScrollBar` (arrows, track, handle drag), `Placeable` to hide unused rows.
- `OnWheel` listener: finds the panel, tests the pointer, consumes the event.
- Works in game today, for lists of hundreds of monsters. SDK only.
- Weak points: each plugin wires the rows, the wheel and the slot-to-entry mapping itself. No arrow repeat, no sound on
  the wheel, no controller scrolling.

Related: `plugins/DropTweaks/src/panel.cpp` was the same window with page arrows instead of a scrollbar
(before `List`; this section describes the plugins as they were then).
`plugins/TZTweaks/src/allowed_zones_panel.cpp` has 10 fixed rows and cannot show more.

### B. Native scroll view (`MadMike616_LootFilter`, MIT, audited by its author on build 95032)

`src/editor_layout.hpp` builds `ClipViewWidget` > `ScrollViewWidget` > `TableWidget` > `TableRowWidget` in a plugin
panel, plus a `ScrollControllerWidget` when the content is higher than the view. Its rows have buttons.

- Gives the vanilla wheel, sounds and clipping with no code per event.
- To change the content, it closes and unloads the panel (`PanelManager` / `UnloadPanel`), registers a new layout and
  opens it again. That loses the scroll position, so it reads and restores it with **game calls** (`src/editor_native.hpp`):

| RVA (build 95032) | What | Status for us |
|---|---|---|
| `0x855C90` | find a child widget by name | lead |
| `0x846170` | find a top-level panel by name | lead |
| `0x8952B0` | set the scroll position of a controller, `(controller, float 0..1, bool)` | lead |
| controller `+0x5CC` | scroll position, float 0..1 | lead |
| `0x1D78848` | vtable of `ScrollControllerWidget` | lead |

We have not confirmed any of these. Its byte checks are in `src/editor_native_contract.hpp`.

### C. Native hooks of our own

Not found: no plugin here or in the RuffDood research hooks the recycling list or gives it data. It would need new
reverse engineering for each widget type. Not worth it for what A already does.
