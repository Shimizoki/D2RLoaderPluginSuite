# List card: 3. Implementation (draft)

For [2-layout.md](2-layout.md). A draft until its open choices are settled.

## What is already known to work

| Thing | Evidence |
|---|---|
| Built sprites show in game | windows, tabs, dividers |
| A built 4-frame sheet on a `ButtonWidget` | `TabList`, in every tabbed panel |
| A new picture needs a new path | tested 2026-12-27 |

## What is not known

| # | Question | If it fails |
|---|---|---|
| 1 | Where are the ornaments of `FrontEnd_ButtonSmall`, so what may be cut? | decides the slice sizes |
| 2 | Do hover, pressed and disabled of a built button sheet look as in vanilla? The disabled frame is not known to have been shown by any panel | build the states as separate sprites |
| 3 | Does an `ImageWidget` show frame n of a built sheet? (`Button` uses it for gray and still) | register one sprite per frame |
| 4 | Does the vanilla art with another `rect` width look right? | expected not; then no change to the plan |
| 5 | Does the compact card keep its left ornament? | rectangles for compact rows |

## Parts

| File | Content | Game or SDK code |
|---|---|---|
| `sprite.hpp` | `SliceWidth(frame, caps, width)`: end caps copied, a centre ornament if set, the rest repeated from the plain part of the art (mirrored, as `tab_art` does). `SliceHeight` the same for rows. Sheets are cut frame by frame | none, unit tested |
| `button_art.hpp/.cpp` | the styles with their slice sizes, `ButtonWidth(words)` | none but the reading of the art |
| `button_sprites.hpp/.cpp` | builds and registers a sheet of a width, as `TabSprites`; name `btn<version>_<art>_<width>` | resources |
| `button.hpp/.cpp` | `ButtonStyle` gets a slice; `Button` takes a width. Without one, as now | |
| `card_art.hpp/.cpp` | `Show` accepts a place lower than the art | |
| `list.hpp` | `card` for any row height, not only 126 | |
| `icon_button.hpp/.cpp` | `RemoveButton(name, position, tooltip)` with `Json` and `Bind`, like `CloseButton` | |

Use:

```cpp
claim("Claim" + number, Text.Ref("Claim"), { right - width, 16 }, ui::SmallButton, width)
```

Width: the words come from the strings service (`Text.Get`), measured with `FontMetrics` and
`exocetblizzardot-medium.otf` at 32 points (`theme::UnitsPerPoint`), as `Table` does for titles. Without the font,
`flex::TextWidth`. The sprite is made when the layout is built, so before D2R reads it.

Width of a `Button` is fixed once made. A button whose words change at run time takes the longest of them.

## Plugin changes

| Plugin | Change |
|---|---|
| Kill Counter | rewards list `rowHeight` 126, `gap` 4, `card`; `Card()` removed; `Claim` full height; text moves to x 40 and ends before the button |
| Drop Tweaks | `RowBack` gives way to the card; `RemoveButton`; `RowName` from x 40, 24 narrower (check translations) |

Both are built from `common/`: raise the version of each at release.

## Order of work

1. **Look at the art.** The SpriteTest plugin decodes the candidate sheets and writes them as pictures to its
   `plugin-data` folder. Never into the repository. This answers question 1 and gives the slice sizes and `minWidth`.
2. `SliceWidth` and `SliceHeight` with tests.
3. **SpriteTest button view.** Questions 2 to 4, before any plugin changes. Stop here if 2 fails.
4. SpriteTest card view. Question 5.
5. Settle art and card look with the user on what the views show.
6. `Button`, `RemoveButton`, card; then Kill Counter and Drop Tweaks.

## SpriteTest views

Two views, reached like the others (`plugins/SpriteTest/src/buttons_view.cpp`, `cards_view.cpp`). Every setting with
every state on screen; dropdowns pick what does not fit side by side.

**Buttons**

| Setting | Values |
|---|---|
| art (dropdown) | ornate `ButtonSmall`, `ModalButton` |
| width | minimum, fitted, 366, 480 (repeated middle), vanilla art with `rect` width (question 4) |
| label (dropdown) | `Claim`, `Reclamar`, `受け取る`, `领取`, a long one |
| state | live (hover and press with the mouse), still, disabled, disabled by its own click |

The game's own button at 366 is beside them for comparison, and `Claim` as Kill Counter has it now (0.6). One button
toggles the hover check: a disabled frame set as `disabledFrame` on a live button, next to the gray picture.

**Cards**

| Setting | Values |
|---|---|
| art (dropdown) | `Slot_Large_List`, `Waypoints_Button`, `FrontEnd_CharacterTile`, rectangles (as now) |
| height | 126, 70, 54 |
| width | 771 (Drop Tweaks), 1266 (Kill Counter) |
| content | text only, with `Claim` enabled, with `Claim` disabled, with remove, with slider and remove |
| remove art (dropdown) | red X, reject invite |
| overlay | a dropdown list open over the rows |

Both card widths are shown in a `List` of a few rows, so that the gap between cards is visible too.

## Tests

`SliceWidth` and `SliceHeight`: sizes, caps unchanged, a centre ornament centred, frames of a sheet not mixed, too small
a size gives an empty picture. `ButtonWidth`: minimum, padding, a wide script. Everything else is seen in game.

## Built: row art

`card_build.hpp` builds the row arts in layers (pure, tested by `tests/card_build_test.cpp`), `card_art::Sprite`
registers them, and the SpriteTest **Cards** view shows each art and frame at eight sizes.

Nothing is scaled, mirrored or repeated (user decision, 2026-12-29). What a part needs beyond its kept ends is made
new: the light of the art, plus its grain in random pieces.

| Layer | How it is made |
|---|---|
| stone | the light of each row of the art, stretched to the height; its grain in random pieces; dents and grime from a seed |
| edge | the cross-section of each side with its own grain; the corners as they are. The waypoint rows take the top and bottom from their left part, as the lit art has its gold bottom line only there |
| gold bar and gem | the two ends from the art, new bar between them, the gem in the middle |
| black box | square by default, any width, or none: rim and inner shadow by the distance from each side, new fill |
| divider | what differs between the two Chronicle files: its ends from the art, the line between them new |
| ledge | lifted off the stone of the character tile, at the same share of the height |
| waypoint icon | kept in the "with icon" entries, left out of rows lower than it |

`card::Surface` gives stone and edge alone, and each part has its own function, so a card can be put together from
other parts than those of its art.

Seen in game (2026-12-29): the versions that mirrored the art showed tiling, on the whole card at first and later on
the wide black box. In the second review the waypoint cards of frames 1 and 2 were reported blank after the real
waypoint menu had been opened. The loader log had no error, and all three frames build correctly outside the game, so
the cause is not known. The Cards view now logs each sprite it shows and the total size made (`Cards:` lines).
The present version has only been checked by drawing its output from the game's files outside the game.

Third review (2026-12-29):

- Gold bar: the new middle showed bands. Only rows of the art close to the median are used now, without their slow
  changes of light.
- Title band (the ledge of the character tile): it keeps its height at every card height (`card::Options::title`:
  0 as in the art, a value to move it, below 0 for none). A row too low for it has no ledge.

## Built: buttons and remove button

`button_build.hpp` (pure, tested) makes a button of another width: the ends of the art (64 columns), and between them
the light of each row stretched with fresh grain, not mirrored or repeated. `button_art.hpp` builds the four frames as
one sheet, gives a `ButtonStyle` for `Button`, and fits a width to a label (56 from each end).
`RemoveButton` (`icon_button.hpp`) has the red X and the friends list's reject button.

The SpriteTest **Buttons** view (from **Cards**) shows both button arts at set widths and fitted to five labels, live and
disabled, and both remove buttons. Open until seen in game: button art, fitted or fixed width, remove art.
Nothing is changed in Kill Counter or Drop Tweaks yet.

## Used in the panels (2026-12-29)

User choices: the ornate small button and the friends list's reject icon. Both button arts and both remove icons stay
in the library. The card is the Loot Filter art, built at the row's size (`ListStyle::art`).

- Kill Counter rewards: 126 high rows with a 4 gap, cards, `Claim` at full height fitted to its word.
- Drop Tweaks declutter: cards behind the 64 high rows, `RemoveButton` with the reject icon.

Review in game (2026-12-29): the reject icon at 55 x 53 was too big for a 64 high row and crowded the slider. The game
has no smaller remove icon. `button_art::SmallReject` cuts the red around its X away (46 x 46, nothing scaled). The
declutter row also moved its slider 10 to the left and widened the name by 14. The Buttons view shows the cut, the
full, a scaled and the red X side by side.
