# List card: 3. Implementation

For [2-layout.md](2-layout.md). Built and accepted in game (2026-12-29).

## Parts

| File | Content |
|---|---|
| `card_build.hpp` | builds a row art at any size, in layers. No game or SDK code |
| `card_art.hpp` | `Sprite`: builds and registers one frame of an art at a size |
| `list.hpp` | `ListStyle::art`: a built card behind each row, of any row height |
| `button_build.hpp` | `SliceWidth`: a button frame at another width |
| `button_art.hpp` | `Sized` (a `ButtonStyle` of a width), `Width` (to fit a label), `SmallReject` |
| `icon_button.hpp` | `RemoveButton`, with the red X (`RedXArt`) or the reject button (`RejectArt`) |
| `sprite.hpp` | `CutAround`: an icon button with less room around its icon |

The pure parts are tested by `tests/card_build_test.cpp`.

## Cards

Nothing is scaled, mirrored or repeated (user decision). What a part needs beyond its kept ends is made new: the light
of the art, plus its grain in random pieces.

| Layer | How it is made |
|---|---|
| stone | the light of each row of the art, stretched to the height; its grain in random pieces; dents and grime from a seed |
| edge | the cross-section of each side with its own grain; the corners as they are. The waypoint rows take the top and bottom from their left part, as the lit art has its gold bottom line only there |
| gold bar and gem | the two ends from the art, new bar between them from its plain rows, the gem in the middle |
| black box | square by default, any width, or none: rim and inner shadow by the distance from each side, new fill |
| divider | what differs between the two Chronicle files: its ends from the art, the line between them new |
| ledge | the title band of the character tile: the same height at every card height (`Options::title` moves it or takes it away), left out of a row too low for it |
| waypoint icon | kept in the "with icon" entries, left out of rows lower than it |

`card::Surface` gives stone and edge alone, and each part has its own function, so a card can be put together from
other parts than those of its art.

## Buttons

The ends of the art (64 columns) are kept. Between them, the light of each row goes from end to end, with the highlight
of the art in one fade, weaker the shorter the button, and new grain. All four frames use one seed, so the stone does not
move under the mouse. The text stays at its size. A fitted button is the label plus 56 at each end, and 192 at least.

`SmallReject` is the friends list's reject button without some of the red around its X (46 x 46). The game has no
smaller remove icon.

## Used in the panels

| Panel | Card | Button |
|---|---|---|
| Kill Counter rewards | Loot Filter art, 126 high, gap 4 | ornate `ButtonSmall`, fitted to `Claim` |
| Drop Tweaks declutter | Loot Filter art, 64 high | `SmallReject` |

The popup button (`button_art::Modal`) and the red X stay in the library.

## SpriteTest views

**Cards** (from the first view): each art and frame at eight sizes, with the black box and title band settings.
**Buttons** (from Cards): both button arts at set widths and fitted to five labels, live and disabled, and the remove
buttons side by side.

The Cards view logs each sprite it shows and the total size made (`Cards:` lines).

## Open

- Once, the waypoint cards of frames 1 and 2 did not show after the real waypoint menu had been opened. The loader log
  had no error, all frames build correctly outside the game, and it has not happened again. Cause unknown.
- `card_build.hpp` and `grain.hpp` (window art) each make fresh grain in their own way.
- Controller support is left to the end of the UI work.
