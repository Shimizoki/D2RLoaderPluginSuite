# Panel shell: 1. References

The window around a panel: frame, title, close and back buttons, tabs, and the area for the content. Layouts are the HD
ones of D2R 3.4.0 build 95032, in `Data\global\ui\layouts\` of the game folder. All numbers are panel units, from the
top left of the window. Vanilla values are what the files say; they were not checked on the screen.

## Vanilla locations

| # | Kind of window | Files | Size |
|---|---|---|---|
| 1 | Side panel: waypoint, quest log, stash, cube | `waypointspaneloriginalhd.json`, `questlogpaneloriginalhd.json`, `bankoriginallayouthd.json`, `horadriccubelayouthd.json` | `LeftPanelRect` 1162 x 1507 (`_profilehd.json`) |
| 2 | Titled modal | `addfriendmodalhd.json`, `lootfilterbasemodalhd.json` and `lootfilternewprofilemodalhd.json` | about 1245 wide |
| 3 | Modal without a title | `confirmationmodalhd.json`, `dismissablemodalhd.json` | about 1248 x 453 |
| 4 | Options window | `gameplayoptionspanelhd.json`, `lootfilterprofilepanelhd.json` | `OptionsPanelRect` |

## Vanilla values

| Part | Side panel | Titled modal |
|---|---|---|
| Click catcher | the whole window | the whole window |
| Art | one fixed picture per panel | `PANEL\Modals\Modal_BG_XL`, or a picture of its own |
| Title | `InGamePanelTitleRect` { 91, 64, 972, 71 }, `$StyleTitleBlock` | { 70..72, 34..35, 1096, 60 }, `$LargeFontSize` |
| Close | `PANEL\closebtn_4x` at { 1075, 9 } | { 1157, 8 } (loot filter) |
| Tabs | `TabBarWidget` at { 148, 201 } (waypoint), { 75, 148 } (quest log) | none |
| Content left edge | differs per panel | 72 (loot filter), about 79 (buttons) |
| Buttons at the bottom | differs per panel | `ModalButton` at x 79 and 625..628 |

`$StyleTitleBlock` is `$PanelTitleColor` (gold yellow), `$LargeFontSize`, centered, with `$DefaultDropShadow`.

The side panels of the game sit at a screen edge and have a hinge (`LeftHinge`). Ours float in the middle and have none.

## Vanilla padding

From the window edge to the content.

| Window | Left | Right | Top | Source |
|---|---|---|---|---|
| Modal (1245 wide) | 72..79 | about 90 | 127..133 with a title | loot filter modals, `confirmationmodalhd.json`, `addfriendmodalhd.json` |
| Side panel with tabs | 152 | as the left | 264, right below the tabs | waypoint rows |
| Side panel without tabs | 126..130 | 124 | 163 | `characterstatspanelhd.json` |

The waypoint rows are art with their own margin, so their text is further in than 152.

Our built frames reach 75 in from the sides and the bottom, and 134 from the top with a title (`sideDepth`,
`bottomDepth`, `topDepth` of `ModalXl`). That is the vanilla modal padding, within a few units.

## Our panels today

| Panel | Frame | Size | Title | Tabs | Content { x, y, width } |
|---|---|---|---|---|---|
| Drop Tweaks | waypoint art | 1162 x 1507 | 91, 64 | `TabList` at 148, 201 | 175, 290, 815 |
| Experience Tweaks | waypoint art | 1162 x 1507 | 91, 64 | `TabList` at 148, 201 | 175, 290, 815 |
| Reposition POI | waypoint art | 1162 x 1507 | 91, 64 | `ActTabs` at 148, 201 | 175, 282, 815 |
| TZ Tweaks, zones | built modal + waypoint pane | 1162 x 1420 | 91, 30 | `ActTabs` at 148, 150 | 175, 231, 815 |
| Experience Tweaks, sub panels | built modal + waypoint pane | 1162 x 1130 / 1300 | 91, 30 | side tabs (one) | 175, per panel, 815 |
| TZ Tweaks, settings | built titled modal | 1805 x 747 | 150, 33, width - 300 | none | 178, 113, 1450 |
| Kill Counter | built titled modal | 1500 x 1500 | 150, 33, width - 300 | `TabList` on a dark box | 110, 244, 1280 |

Each row is written out by hand in its plugin. The frame art (`WindowImage`, `ArtPiece`), the buttons, tabs and lists are
already components; what is missing is the thing that puts them together.

## Mouse wheel

Seen in game: the game keeps the wheel on a panel, except over a closed dropdown. `List` panels and the three panels with
a dropdown and no list take the wheel themselves (`WheelSurface`, with `List` or `WheelBlock`). The shell does that for
every panel.
