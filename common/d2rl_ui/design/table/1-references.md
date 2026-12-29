# Table: 1. References

Where the game shows rows under column titles, and what our panels and the SDK have for it. Layouts are the HD ones of
D2R 3.4.0 build 95032, in `Data\global\ui\layouts\` of the game folder. All numbers are panel units. Nothing here was
checked by looking at the screen: it is what the files say.

## Vanilla locations

| # | In game | File | Header | Use it for |
|---|---|---|---|---|
| 1 | Options > Key bindings | `keybindingmenuhd.json` | a separate `TableWidget` `HeaderTable` that does not scroll, over a `ListWidget` | **Main reference** for a fixed header |
| 2 | Ladder | `ladderpanelhd.json` | five `TextBoxWidget`s placed by hand over a `ListWidget` | column titles, left and centered |
| 3 | Join Game | `joingamepanelhd.json` | two `TextBoxWidget`s over a `ListWidget` | small header, narrow list |

**No sortable header was found in the game.** A search of the HD layouts for sort and column widgets gave none; the
Chronicle lists narrow their rows with a dropdown (`FilterRules`) instead. Sorting by a header is our addition, so it
has to be built from vanilla parts (below).

## Vanilla values

| Part | 1. Key bindings | 2. Ladder | 3. Join Game |
|---|---|---|---|
| Title color | `$FontColorGold` (199, 179, 119) | `$FontColorLightGray` (148 gray) | `$FontColorLightGray` |
| Title face and size | `Formal`, `$MediumLargeFontSize` (32) | default, `$MediumFontSize` (26) | default, `$SmallFontSize` (22), drop shadow |
| Title height | 50 (`rowHeight`) | 40 | 44 |
| Header to first row | 20 (header 20 to 70, list at 90) | 12 (212 to 252, list at 264) | 1 (243 to 287, list at 288) |
| Cell padding | 40 left and right | about 10 | about 8 |
| Row height | 50 | 54 | 54 |
| Row gap | 0 | 0 | 0 |
| Title alignment | none set (left) | Rank and Name left; Class, Level, Experience centered | left |
| Row look | selector over the row | lines baked in the list art | `JoinGame_Slats` art behind each row |

A title in vanilla is plain text: no button, hover, divider of its own or sort mark.

## Vanilla parts for sorting

| Part | Where the game uses it | Use |
|---|---|---|
| `FrontEnd\HD\Final\FrontEnd_ScrollUpBtn`, `...DownBtn`, frames gray and gold | every scrollbar | our `SortArrows`, already in Kill Counter |
| `ButtonWidget` with a `rect`, no `filename`, and a text child | `BindingNameWrapper` in the key binding rows | a clickable title |
| `cursor_menu_select_hd` | menu buttons | sound of a sort click |

## What our plugins had before this feature

| Where | Header | Rows | Sorting |
|---|---|---|---|
| Kill Counter monsters (`plugins/KillCounter/src/panel.cpp`) | "Monster" (left, 180 wide) with `SortArrows` after it; "Kills" (right) with arrows at the end of the row. 58 high, 12 over the list, gold, `$MediumFontSize` | 56, no gap; name left, count right | yes, by arrows only. A click on the arrow that is set removes the order |
| TZ Tweaks zones (`plugins/TZTweaks/src/allowed_zones_panel.cpp`) | "all of act" checkbox and its text, "Expected level" right. 66 high, 14 over the list | 72, gap 6; checkbox, name, active zone icon, level | no |

No other plugin list has column titles (Drop Tweaks declutter, Kill Counter rewards and excludes, Reposition POI).

Notes:

- In Kill Counter the word "Kills" ends 39 before the numbers below it, because the arrows are after it.
- The positions of header and rows are separate numbers in both panels, kept equal by hand.

## Code to build on

| Part | Gives |
|---|---|
| `list.hpp` (`List`) | the rows, scrollbar, wheel, controller. A header is the caller's (design/scroll-list) |
| `flex.hpp` (`flex::Columns`) | column boxes from fixed and flexible widths, `gap` 24; `flex::Lines` estimates text width |
| `sort_arrows.hpp` | the two arrows and their gray and gold frames |
| `form.hpp` (`form::Words`, `Localize`) | the translated text of a string key, to estimate its width |

Neither header used `flex::Columns`.

## SDK 0.6.0

| Need | Service |
|---|---|
| Change a title | `WidgetService::setText` |
| Gray or gold arrow | `setButtonFrame` |
| Click | `setWidgetEventMessage` |
| Change the color of a text at run time | none found. A second text box, shown in its place, would be needed |

## Not verified

- Whether an art-less `ButtonWidget` in a plugin panel takes controller focus. It takes clicks and shows tooltips (seen
  in game, 2026-12-29).
