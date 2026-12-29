# List card: 1. References

The parts of a list row: the card behind it, a text button on it, and a button that removes it. Layouts are the HD ones
of D2R 3.4.0 build 95032, in `Data\global\ui\layouts\` of the game folder. All numbers are panel units. Nothing here was
checked by looking at the screen: it is what the files say. The art itself has not been seen for this document.

## Vanilla rows

| # | In game | File | Row | Art | Use it for |
|---|---|---|---|---|---|
| 1 | Loot Filter > rules | `lootfilterprofilepanelhd.json` | 1671 x 130 | `PANEL\Loot_Filter\Slot_Large_List` | **Main reference**: a card with text and buttons |
| 2 | Chronicle > item entries | `chroniclebaselistpanelhd.json` | about 180 high | `PANEL\Chronicle\Slot_list_item`, `..._divider` | three lines of text on a card: title, source, time |
| 3 | Friends list > invite | `friendslistpanelhd.json` | not stated | `Lobby\FriendsList\FriendList_Slots` | **a remove button in a row** |
| 4 | Join Game | `joingamepanelhd.json` | 597 x 54, no gap | `Lobby\JoinGame\JoinGame_Slats` | a compact row |
| 5 | Waypoint rows | `waypointspaneloriginalhd.json` | about 115 (from a screenshot) | `PANEL\Waypoints\Waypoints_Button`, `..._Active`, `..._Disabled` | gold side bar with a centered gem, three states (user's pick to look at) |
| 6 | Character select | `characterselectpanelhd.json` | 612 x 184 | `FrontEnd\HD\Final\FrontEnd_CharacterTile` | a plain stone card (user's pick to look at) |

Rows 5 and 6 were also seen in screenshots from the user. The gold frame on the selected character is the list's
selector. The pixel sizes of both arts are not measured.

Row 1 in detail: a toggle at (30, 30), name at x 290, vertical dividers at x 250 and 1311, three art buttons at y 30.

Row 3 in detail: `RejectInvite` at (686, 30), art `FriendsList_RejectInvite_Button`, `hoveredFrame` 1, tooltip
`@Reject`, next to an accept button at (617, 30).

## Vanilla text buttons

| Art | Where | Size we know | Frames |
|---|---|---|---|
| `FrontEnd\HD\Final\FrontEnd_ButtonSmall` | Key bindings, Options > Gameplay, bug report | 366 x 93 (`ui::SmallButton`) | normal 0, pressed 1, disabled 2, hovered 3 |
| `FrontEnd\HD\Final\FrontEnd_ButtonMed` | most menus | 472 x 118 (`ui::OptionsButton`) | the same |
| `PANEL\Modals\ModalButton` | confirmation popups | not measured | |
| `FrontEnd\HD\Final\FrontEnd_ButtonLarge` | character create | not measured | |

The `Default` button of our panels, whose look the user likes, is `FrontEnd_ButtonSmall` at full size.

| Found | File | Note |
|---|---|---|
| `"rect": { "width": 408 }` on the 472 wide `FrontEnd_ButtonMed` | `characterdifficultymodalhd.json` | The game sets a button width that is not the art's. Whether that scales, crops or only moves the hit box is **not known** |
| `useAltStyleIfDoesntFit` with a smaller size | `keybindingmenuhd.json` | The game shrinks a long label. We do not (long text rule) |
| Text | `_profilehd.json` `StyleFEButtonText` | `$LightButtonTextColor`, `$MediumLargeFontSize` (32) |

No vanilla layout was found with one button art at several widths.

## What our plugins had before this feature

| Where | Row | Card | Button |
|---|---|---|---|
| Kill Counter rewards (`plugins/KillCounter/src/panel.cpp`) | 122 high, gap 8, pitch 130, 8 rows | `Card()`: rectangles, gold strip at the left | `Claim`: `SmallButton` at 0.6 (220 x 56), art and text scaled down |
| Drop Tweaks declutter (`plugins/DropTweaks/src/panel.cpp`) | 70 high, gap 6, 10 rows | `RowBack`: one rectangle | remove: `PANEL\closebtn_4x` at 0.55, raw `ButtonWidget` with tooltip and sound |
| `List` with `card`, `form` with `Card()` | 126 high | `Slot_Large_List`, ends cut to width (`card_art`) | |

The Kill Counter pitch of 130 is the pitch of the vanilla rule list.

## Code to build on

| Part | Gives |
|---|---|
| `button.hpp` (`Button`) | a live button, a still picture and a gray picture, one of which shows |
| `sprite.hpp` (`CutEnds`, `HalfSize`, `EncodeSprite`) | a picture at a smaller width, its half size, sheets of several frames |
| `card_art.hpp` | the list art at a smaller width, at its own height only |
| `tab_art.hpp`, `tab_sprites.hpp` | **generated 4-frame sheets on a `ButtonWidget`**, registered at startup, used by every tabbed panel |
| `game_art.hpp` | read game files, register built sprites once per name |
| `font_metrics.hpp` (`FontMetrics`) | the width of a label from the game's font, as `Table` does it |
| `icon_button.hpp` (`CloseButton`, `SquareButton`) | the red X and the small square button |
