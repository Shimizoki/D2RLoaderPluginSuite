# Text box and footer: 1. References

One text box in two variants (single-line, multi-line), and the row of buttons at the bottom of a panel. Layouts are the
HD ones of D2R 3.4.0 build 95032, in `Data\global\ui\layouts\` of the game folder. All numbers are panel units.

Sizes and looks of the art were read from the game's sprites (decoded outside this repository). The layouts were not
looked at on the screen for this document: how the cursor, the focus and the hover look in game is **not known**.

## How the game draws a text input

Always the same way: a picture for the box, and a text input with a transparent background on top of it.

| # | In game | File | Box | Input inside | Text |
|---|---|---|---|---|---|
| 1 | Chronicle search | `chroniclebaselistpanelhd.json` | `GrowableImageWidget`, `Chronicle_InputBox_Center` with `_Left` and `_Right` caps, 450 x 102 | 40, 0, 370 x 102, `leftCursorPadding` 40 | 32, placeholder alpha 84 |
| 2 | Loot Filter, new or rename profile | `lootfilternewprofilemodalhd.json` | `PANEL\Loot_Filter\LootFilter_InputSlot`, 1083 x 102 | 32, 22, 1029 x 69 | 32 |
| 3 | Loot Filter, rule name | `lootfilterruledetailspanelhd.json` | `LootFilter_RuleNameInput`, 1190 x 102 | 32, 0, 1140 x 102 | 32 |
| 4 | Add friend | `addfriendmodalhd.json` | `PANEL\Modals\InputSlot` | 296, 233, 672 x 69, `leftCursorPadding` 60 | |
| 5 | Loot Filter, import or export code | `lootfilterimportprofilemodalhd.json` | `PANEL\Loot_Filter\LootFilter_CodeInput`, 1092 x 320 | `ScrollViewWidget` 18, 18, 1056 x 284 and a scrollbar | 26, many lines |
| 6 | Report a bug, description | `bugpanelhd.json` | `RectangleWidget` 776 x 400, black at 0.4, `borderColor` `$TooltipBorderColor` | `canInsertNewlines`, 756 x 381, `lineWrap`, `hint` | 26, light gold, hint light gray |
| 7 | Chat | `chatpanelhd.json` | `RectangleWidget`, black at 0.7, `borderColor` `$TooltipBorderColor` | `AutocompleteInputTextBoxWidget` | 26 |

`$TooltipBorderColor` is `[0.266, 0.266, 0.266, 1]`.

## The art

| Art | Sheet | Look |
|---|---|---|
| `Chronicle_InputBox_Left`, `_Center`, `_Right` | 45 x 113 each | dark bevel, thin gold line, a small gold ornament at each end |
| `LootFilter_InputSlot`, `_RuleNameInput`, `Modals\InputSlot` | 1093, 1200, 742 x 113 | the same look in one piece |
| `LootFilter_CodeInput` | 1092 x 320 | the same bevel and gold line, **no ornaments**, dark stone inside |

- The visible box is 102 high; the sheets are 113 with the shadow.
- Every one has **one frame**. The layouts that set `hoveredFrame` have nothing to show for it, so the game has **no
  hover or focus art** for a text box. `focusIndicatorFilename` is the marker of a controller only.
- Rows 1 to 5 are one family: it is what "looks like the game" means for a text box.

## Footer: how the game places bottom buttons

| In game | File | Buttons | Placement |
|---|---|---|---|
| Options | `settingspanelhd.json` | 3 x `FrontEnd_ButtonMed` (470 x 118) | a table of 3 columns of 500, centered: 28 to 30 between them. Order: Apply, Default, Discard |
| Confirmation popups | `dropgoldmodalhd.json`, `addfriendmodalhd.json`, `confirmationmodalhd.json` | 2 x `ModalButton` (531 x 102) | centered pair, about 15 apart. Confirm left, cancel right |
| Report a bug | `bugpanelhd.json` | 2 x `FrontEnd_ButtonSmall` (366 x 93) | centered pair, 44 apart, 76 above the bottom |
| Create / Join Game | `creategamepanelhd.json`, `joingamepanelhd.json` | 1 x `ButtonMed` | centered |
| Loot Filter popups | `lootfilternewprofilemodalhd.json`, `...import...` | 1 or 2 | one centered; two at the left and right ends |

So: one row, centered, the main action first, all buttons of one size. The Loot Filter import popup is the one place
that pushes two buttons to the ends.

## What our plugins have now

| Where | Box | Input | Footer |
|---|---|---|---|
| Kill Counter search (`panel.cpp`, `SearchBack`) | flat rectangle, 50 high, no border | `InputTextBoxWidget`, 22, read in every UI update | |
| Kill Counter excludes (`editor.hpp`, `EditorBack`) | flat rectangle, no border | label lines, SDK text session, `\|` typed into the line as a cursor, wrapped at 72 characters | Save, Back: `SmallButton`, 40 apart, status text to the left |
| TZ Tweaks settings (`settings_panel.cpp`) | | | Apply, Default, Discard: `OptionsButton` in columns of 500 |

## Why the multi-line box is not the game's

A native `InputTextBoxWidget` with `canInsertNewlines` once deleted but did not type. The bug report (row 6) shows that
the widget itself can do many lines. What differed is **not recorded**: one candidate is that the panel of the excludes
is not registered with `PanelFlags::TextEntry` (only the monster view is). Untested.

## What the SDK gives (0.6.0)

| Need | Call |
|---|---|
| read, set, focus a native input | `getInputText`, `setInputText`, `focusWidget` |
| is it focused | `getWidgetState().focused` |
| keys for our own text | `beginTextSession`: characters, edit keys, IME composition; `setTextSessionRect` |
| clipboard (not asked for) | `getClipboardText`, `setClipboardText` |
| events of a native input | `InputChanged`, `InputReturn`. Kill Counter reads the text in every update instead |
