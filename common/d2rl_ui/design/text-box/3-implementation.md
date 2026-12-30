# Text box and footer: 3. Implementation

The choices of [2-layout.md](2-layout.md) are settled. All of it is built and accepted in game. Where the sketches below differ from the code, the code is right.

## Files

| File | Holds |
|---|---|
| `text_model.hpp` | **built**, pure, with tests: wrap by character widths, cursor, selection, words, click to position |
| `text_input.hpp/.cpp` | **built**: `TextInput` |
| `text_area.hpp/.cpp` | **built**: `TextArea` |
| `input_art.hpp` | **built** (pure): the slot at a narrower or lower size, and the code field art for `card::Build` |
| `footer.hpp/.cpp` | **built**: `Footer` |
| `shell_model.hpp` | **built**: footer box in `Places`, and the pure place of each button |

The names are `TextInput` and `TextArea` because `d2rl_ui::TextBox` is already the plain text label (`layout.hpp`).

## API

```cpp
ui::TextInput Search { "Search", box, { .placeholder = Text.Ref("SearchHint"), .maxLength = 80 } };
layout.Add(Search.Json());
Search.Load(context, resources, PluginId);       // once
Search.Bind(ui, panel);                          // after every open
if (Search.Frame(ui, mouse)) Refresh(Search.Value());  // every UI update; true when the text changed
Search.SetValue(ui, text);  Search.SetEnabled(ui, false);

ui::TextArea Names { "Names", box, { .placeholder = ..., .maxLength = 4000, .onEscape = ... } };
layout.Add(Names.Json());
Names.Load(context, resources, PluginId, input, scrolling);
Names.Bind(ui, panel);  Names.Focus(ui);
Names.Frame(ui, mouse);  Names.OnCommand(ui, command);  Names.Closed();  // Closed ends the text session

ui::PanelShell Shell { Name, spec, { .title = ..., .footer = ui::SmallButton } };
ui::Footer     Bottom { Shell.FooterBox(), ui::SmallButton, { { "Apply", "@..." }, { "Default", "@..." } } };
Bottom.Load(art, text);  layout.Add(Bottom.Json());  Bottom.Bind(ui, panel);
Bottom.SetEnabled(ui, "Apply", changed, !covered);
```

The shell only reserves the room, as it does for tabs (`.tabs` and `TabRow()`): `.footer` shrinks `Body()` by the button
height and 24, and `FooterBox()` is the room below. A second row is not known to the shell, because labels are only
known when the layout is made: `Footer` grows upward and `Footer::Height()` tells a panel to shorten its content.

## `TextInput`

| Part | Widget |
|---|---|
| frame | `GrowableImageWidget` with `leftCap` and `rightCap`, as the Chronicle search. If it does not look right: one cut picture (`CutEnds` of `LootFilter_RuleNameInput`, up to 1200 wide) |
| input | `InputTextBoxWidget` inside, transparent, `hint` for the placeholder |
| disabled | `setWidgetEnabled(false)` and a shade on top |

The text is read in every update, as now (the game sends no event for each letter; `InputChanged` gets a second look in
the SpriteTest view). A click anywhere in the frame focuses the input. The panel view needs `textEntry = true`.

## `TextArea`

| Part | Widget |
|---|---|
| frame | image, a sprite built at the size with `card::Surface` from a `card::Art` entry for `LootFilter_CodeInput` |
| lines | a `List`: one `TextBoxWidget` per row, so scrolling, wheel and scrollbar exist |
| cursor, selection | a `RectangleWidget` each in every row, moved and shown for the lines that have them |
| keys | `beginTextSession`, one per box; the callback's `userData` is the box |

- Widths come from `FontMetrics` with the game's font, as `Table` does it: wrap, cursor x and click all use the same.
- The text style sets `$ReducedSpacing`: spike 1 showed it drawn at the measured width (1.013 at size 26), and without
  it 6 to 8 percent wider. The factor was measured at one resolution.
- The session gives no letters with Ctrl, so Ctrl+A, C, X and V are read with `GetAsyncKeyState`, only while the box
  has the session.
- Not yet: `setTextSessionRect` with the cursor (candidate window of an input method), composition text, undo.
- The session ends on close, on a click outside and on Escape, and when the panel is not on the screen: the game must
  never stay without its keys.

Kill Counter keeps its parsing of names and its Save button; `editor.hpp` and `EditorBack` go away. Its editor tests
move to `common/d2rl_ui/tests`.

## Risks, to check in game first

| Question | How | If not |
|---|---|---|
| Does the native multi-line input type in a `TextEntry` panel, as the bug report's? | a probe in the SpriteTest view | keep the text session (the design above) |
| Does `GrowableImageWidget` work in a plugin layout, and does its middle look right? | SpriteTest | cut picture |
| Does the measured cursor x match the drawn text? | long lines, accents, Chinese | tune `UnitsPerPoint` for this size |
| Does a disabled native input still take clicks or the wheel? | SpriteTest | hide it and show a label |

If the native multi-line input does type, `TextArea` becomes the same component as `TextInput` in another frame, with
the game's cursor, selection and input method, and most of `text_model.hpp` is not needed. That is why the probe comes
before the build.

## Build order

1. SpriteTest view with the art candidates and the native probe. Look at it with the user.
2. `TextInput`, then Kill Counter search.
3. `text_model.hpp` with tests, `TextArea`, then the excludes.
4. `Footer` with tests of the places, shell `.footer`, then excludes and TZ settings.

## SpriteTest: views "Inputs" and "Footer"

`text_view` already is the long text trial, so these are `inputs_view` and `footer_view`. Both reached by buttons from
the first view.

**Inputs**

| Row | Single-line | Multi-line |
|---|---|---|
| empty with placeholder | 300, 600 and 1310 wide | 600 x 3 lines, 1310 x 8 lines |
| filled, short | yes | yes |
| text longer than the box | one line | more lines than fit (scrollbar) |
| one word longer than a line | | yes |
| accents and Chinese | yes | yes |
| disabled, empty and filled | yes | yes |
| focused | by click; a readout shows which box has the focus and its text | the same |
| beside a dropdown | to judge the heights | |
| art candidates | three pieces, cut picture, plain code-field frame | built frame, tooltip border |
| probe | | native `canInsertNewlines` input |

**Footer**: a grid of footers, each in an outline as wide as a body.

| Axis | Values |
|---|---|
| buttons | 1, 2, 3 |
| labels | short, long (German), too long for one row |
| body width | 822 (side panel), 1633 (TZ dialog) |
| button art | `ButtonSmall`, `ButtonMed` |
| states | all live, one disabled, all disabled |

And one real panel shell with a footer and tabs, to see that the body ends above it.

Installing SpriteTest replaces the views that are installed now: ask before.

## Spike 1 (seen in game)

| Question | Result |
|---|---|
| native single-line: cut, copy, paste, selection, Left and Right | work |
| native multi-line (`canInsertNewlines`) types in a `TextEntry` panel | yes, with Enter |
| its Up and Down | do nothing. The SDK cannot move a cursor |
| its text past the box | runs over the frame; no scrolling |
| the same without the `TextEntry` flag | types, but the game gets the keys too (potions, skills) |
| 80 and 64 high with text of 32 | the text does not fit |
| placeholder in a narrow box | runs past the frame |
| measured width | right with `$ReducedSpacing` |

So `TextInput` stays the native input, and `TextArea` is our own editor on a text session.

## Spike 2 (seen in game)

| Question | Result |
|---|---|
| `TextArea`: cursor, selection, Ctrl+A C X V, held keys, scrolling | work |
| its last line | the letters that hang touched the frame: now 30 below the lines, 18 above |
| 80 high with text 26, 64 with 22 | too tight. The game's rename box (102, text 32) has the room wanted |
| a click outside | `TextArea` gives the keyboard back, the native input kept it. The `TextArea` way is wanted |
| a click on an open dropdown list | also reached the box under it |

Also found: a `RectangleWidget` with `visible: false` in the layout seems to show all the same (every editor box was
shaded). `TextArea` hides its shade after each open.

## Spike 3

- Single-line: a grid of heights 102, 88, 80, 72, 64 and text 32, 26, 22, to choose from. All drawn as one cut picture,
  which works at any height; the three-piece widget goes.
- A click outside a focused native input calls `clearFocus`.
- A press on an open dropdown list, and the press that closes it, is ignored by the boxes.

Seen: the dropdown and focus fixes work. Fits: 102 with text 32, 88 with 26, 80 with 22. 72 and 64 never. Chosen height:
88, the text size 24 or 26 still open (the grid now shows 24).

## Built (accepted in game)

Text 24 at 88 high. `TextInput` and `TextArea` are in Kill Counter: the monster search and the two lists of the excludes.
`editor.hpp` and its tests are gone (`text_model_test.cpp` covers the editing). The monster list shows 14 rows instead of
15, and the excludes take the keyboard when they open; "Click the text to type" is gone. `TextInput` draws its own
placeholder, cut with an ellipsis.

Seen in game: both boxes and the 14 rows are accepted. Escape after leaving the box closes the window (see the backlog).

## Footer (accepted in game)

`ShellProps.footer` is the height of the buttons, and `FooterBox()` the room. `Footer` (`footer.hpp`) takes that box, a
style and the buttons; `Fit` makes them as wide as their words. The places are `shell::FooterPlaces`, tested in
`footer_test.cpp`. `button_art::Medium` was added, so the Options menu's button can be fitted too.

- Kill Counter excludes: Save and Back, 28 apart (40 before), with the status centered above them.
- TZ Tweaks settings: the same three buttons, one unit left of where they were. Its labels are the game's own strings,
  which are not measured, so they keep the width of the art.
- SpriteTest "Footer": 12 samples in outlines of 822 and 1633. No separate shell sample: the two panels above are the
  real ones.
