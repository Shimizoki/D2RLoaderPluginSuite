# Setting rows: 1. Vanilla references

Where the game already shows a list of labelled controls. Read from the HD layouts of D2R 3.4.0 build 95032, in
`Data\global\ui\layouts\` of the game folder. All numbers are panel units. Nothing here was checked by looking at the
screen: it is what the layout files say.

## Locations

| # | In game | File | How it lays rows out | Use it for |
|---|---|---|---|---|
| 1 | Options > Gameplay | `gameplayoptionspanelhd.json` | `ScrollViewWidget` > `TableWidget`, 49 rows of label + checkbox, carousel, slider or button | **Main reference** |
| 2 | Options > Video | `videooptionspanelhd.json` | Same, 35 rows, also `DropdownListWidget` and a read-only row (`VRAMUsage`) | Dropdown, button and info rows |
| 3 | Options > Audio | `soundoptionspanelhd.json` | Same, 23 rows, mostly `SettingsSliderWidget`; a second "Advanced Audio" section | Slider rows, sections |
| 4 | Options window | `settingspanelhd.json` | Frame, title, close, `TabBarWidget`, then `ActionButtonsTable` of 3 x 500 | Footer buttons (Apply, Default, Discard) |
| 5 | Lobby > Create Game | `creategamepanelhd.json` | Absolute rects in a narrow panel (1136 wide) | **Narrow panels**: label above a field, checkbox with text on its right |
| 6 | Loot Filter > profile | `lootfilterprofilepanelhd.json` | `StackWidget` header, `RecyclingListWidget` of 130-high rows, `ScrollControllerWidget` | Rows that are cards in a scrolling list |
| 7 | Loot Filter > edit rule | `lootfilterruledetailspanelhd.json` | `StackWidget` of title, checkbox, text, `Widget` spacer | A group of choices on one line |
| 8 | Chronicle > base items | `chroniclebaselistpanelhd.json` | `StackWidget` of three checkbox + text pairs, search box | Same as 7 |
| 9 | Key bindings | `keybindingmenuhd.json` | `TableWidget` with a three-column header row | Tables, later |

## What the references give us

### Options row (1 to 3)

| Part | Value | Source |
|---|---|---|
| Panel | 1730 x 1284 | `OptionsPanelRect` |
| Columns | label 1000 (fills), control 700 (centered) | `OptionsTableColumn1`, `2` |
| Row height | 100 | `OptionsTableRowHeight` |
| Section title | `$StyleSettingsTitle`: gold yellow, XLarge (40), left. `PauseMenu\Divider` at y 90 | `OptionsDividerRect` |
| Sub-title | `$StyleSettingsSubtitle`: dark gold, Large (38) | `_profilehd.json` |
| Label | `$StyleSettingsText`: light gold, Medium (26), left, centered vertically, `lineWrap` | `_profilehd.json` |
| Checkbox | 70 x 70, `CreateGame_AdvancedCheckbox` | `OptionsToggleRect` |
| Dropdown | 625 x 56 | `OptionsDropDownRect` |
| Carousel | 596 x 72 | `OptionsCarouselRect` |
| Slider | track 480 x 72, arrows at x -60 and 482, value at x -159 (70 wide, right, Exocet white) | `OptionsSliderRect`, `SettingsSlider*` |
| Tooltip | on the control, after a delay, newlines kept | `tooltipStyle` |
| Scrollbar | `PauseMenu\VerticalScroll`, 26 wide, 1208 high, wheel sound `cursor_scroll_hd` | `OptionsScrollBar*` |

### Create Game (5), the narrow form

| Pattern | Value |
|---|---|
| Label above its field | label 730 x 44, field at label y + 54, next label 138 lower |
| Checkbox with text on the right | checkbox at x, text at x + 100, rows 90 apart |
| Label style | gold yellow, Medium, drop shadow, centered vertically |

This is important: vanilla does **not** shrink the two-column row for a narrow panel. It changes to a different
arrangement. Our layout does the same.

## Spacing and flex in vanilla

- Layouts are authored in fixed units for a tall screen (side panel catchers are 2160 high). The game scales the whole
  UI to the resolution, so a panel does not need viewport breakpoints. It needs to fit its **content** to its **width**.
- Placement inside the screen uses `anchor` (0 to 1) plus a rect, and `fitToParent` / `fitToScreen`.
- `TableWidget` is the closest thing to a grid: fixed column widths, one row height, per-column alignment.
- `StackWidget` is the closest thing to flex: `direction` (`LeftRight` seen), `padding` between children, and empty
  `Widget` children as spacers. We found no grow, shrink or wrap.
- `_profilelv.json` (low vision) makes Medium text 32 instead of 26, so a label must have room to wrap.

## Native widgets and whether a plugin can use them

| Widget | Plugin use | Notes |
|---|---|---|
| `ToggleButtonWidget` | in d2rl_ui | get and set through the SDK |
| `DropdownListWidget` | in d2rl_ui | get and set through the SDK |
| `SettingsSliderWidget` | not usable for our own values | SDK reads its range and value; the game code sets the range (see `slider.hpp`). Keep `d2rl_ui::Slider` |
| `CarouselWidget` | not used | no carousel function in the SDK 0.6.0 widget service |
| `TableWidget`, `ScrollViewWidget`, `ScrollControllerWidget`, `StackWidget` | **not tried by us** | another plugin (`MadMike616_LootFilter/src/editor_layout.hpp`) builds them in a plugin panel |
