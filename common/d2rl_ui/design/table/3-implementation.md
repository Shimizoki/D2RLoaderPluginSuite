# Table: 3. Implementation

Builds [2-layout.md](2-layout.md) in d2rl_ui. Built, with the SpriteTest views. Kill Counter's monsters and TZ Tweaks' zones
use it, and both panels are accepted in game.

## Decision

A `Table` **owns** a `List` and adds the header. `List` does not change. Rejected:

| Option | Why not |
|---|---|
| Header options on `List` | every list would carry columns and sorting it does not use |
| A header component placed over a `List` by the caller | the caller keeps the two sets of positions equal, which is what is wrong now |
| The game's `TableWidget` | a plugin cannot fill a recycling or list widget with rows (design/scroll-list) |

## API

```cpp
ui::Table table { "Monsters", { Left, ColumnY, Width, 58 + 12 + 15 * 56 }, {
    { .key = "name",  .title = "ColumnMonster", .least = 300, .sortable = true },
    { .key = "kills", .title = "ColumnKills", .width = 300, .align = ui::table::Align::Right,
      .sortable = true, .firstDescending = true },
}, { .cellPadding = 0, .rows = { .rowHeight = 56, .gap = 0, .wheelRows = 3 } } };

table.Load(context, resources);                        // once, for the letter widths of the game's font

table.Localize(Text);                                  // before Json; titles are keys of the strings, not Refs
layout.Add(table.Json([](int slot, const std::vector<ui::Box>& cells) { ... }, "ListEmpty"));

table.Bind(Gui, panel);
table.SetSort(Gui, sort);                              // std::optional<ui::table::Sort> { column, descending }
table.Rows().SetCount(Gui, count);                     // the List: fill, count, scroll, wheel, frame

if (table.OnSort(command, sort)) {                     // true if a click on the header changed it
    ...                                                // the plugin sorts, then SetSort and ScrollToTop
}
```

- Cells are positions relative to the row, in column order.
- `Rows()` gives the `List` as it is (`SetFill`, `SetCount`, `Frame`, `OnCommand`, `SetCovered`, `Closed`,
  `ScrollInput::Add`), so no call is repeated in `Table`. `table.OnSort` ignores clicks while `Rows().Covered()`.
- `Column::header` is optional JSON from the caller in place of a title (the TZ checkbox). The table only gives it the
  box of its cell; it knows nothing about checkboxes. A later dropdown, button or search box goes in the same way, with
  its binding and commands at the caller. The header is drawn after the list, so a control that opens downwards is over
  the rows.
- `table.SetTitle(ui, key, text)` for a title that changes ("All of Act II").
- The box is the whole table; the list gets what is under the header.

## Sub-components

| Part | File | What it is | Depends on the game |
|---|---|---|---|
| Header places | `table_model.hpp` | title, arrow and button boxes per column from `flex::Columns`; title spread; the next sort after a click | no, unit tested |
| Text width estimate | `flex.hpp` | one line, from the same character widths as `Lines`; used until the font is read | no, unit tested |
| Font metrics | `font_metrics.hpp` | letter widths from a TrueType or OpenType file | no, unit tested |
| Table | `table.hpp`, `table.cpp` | header widgets, the `List`, commands | yes |
| Arrows | `sort_arrows.*` | takes a scale; the default is the old size | yes |

Also: `TextStyle` in `layout.hpp` gets an optional font face (for `Formal`), tokens go to `theme.hpp`, and
`CMakeLists.txt` and `d2rl_ui.hpp` get the new files.

## How the hard parts work

- **Clickable title.** A `ButtonWidget` without art over the title, as the key binding rows do. It is added before the
  arrows, so they stay on top. Seen working in game (2026-12-29), so no fallback with a clear sprite is needed.
- **Commands.** `<id>Sort<n>` for a title; `<id>Sort<n>Up` and `Down` for its arrows.
- **Title width.** The layout is built with an estimate. At `Bind`, `Table` reads the game's own font (`Formal`:
  `formal436bt.ttf`, default face: `exocetblizzardot-medium.otf`, in `data/hd/ui/fonts/`), takes the letter widths
  (`font_metrics.hpp`) and moves the button and the arrows with `setWidgetRect`. It does that again when `SetTitle`
  changes a sortable title. An em is 1.28 panel units for each point of the size, measured from screenshots of both
  fonts. A wide letter that the font does not have counts as one em.
- **Arrow size.** It follows `TableStyle::titlePoints`: the scale of 1.2 is for 32.
- **Controller.** `ScrollInput` consumes D-pad up only while the list can still scroll, so at the top the game can move
  the focus to a title. Whether it finds the button by itself is not known; if not, set the navigation in the layout.

## Order of work

Done, except the controller check in step 1.

1. SpriteTest view "Table": art-less button, two sortable and one fixed column, long and non-Latin titles, empty list,
   controller focus. Check in game before the rest.
2. `table_model.hpp` with tests in `common/tests`.
3. `Table`.
4. Kill Counter monsters.
5. TZ Tweaks zones.
6. `BACKLOG.md` rows 38 and 39, and the READMEs where they describe the headers.

Releases are a separate step: a changed plugin needs a new `VERSION`.

## Tests

- `common/tests/ui_test.cpp`: column places for both panels; title spread; arrow boxes for left and right columns, and
  a title that is cut; the sort cycle for arrows and titles; font letter widths, from a made-up font.
- The same file, with the fake widget service: header commands, arrows follow `SetSort`, a header click while covered
  does nothing.
- In game: SpriteTest and both panels, with a mouse. Not done: the panels in an Asian language (the SpriteTest Styles
  view has Japanese and Chinese titles), and a controller.

## Risks

| Risk | Effect | Answer |
|---|---|---|
| Art-less button does not work | no click on titles | settled in step 1: it works |
| `Formal` 32 is larger than our 26 | TZ "Expected level" and translations take more room | ellipsis with hover; per-panel style |
| Saved Kill Counter order | none: `SortBy` and the prefs keys do not change | |

## Review in game

SpriteTest (U), then **Table**.

First round (2026-12-29, mouse): both views look good; title clicks, arrows, **Act** and **Empty** work. Title styles A
and D are good; B's arrows were too big for its text; C (light gray) reads as disabled, and has no use for now. Arrows
sat far from narrow letters. Changed after it: arrow placement from the font, arrow size from the title size, gap 8 to 12.

Second round (2026-12-29): the spacing and the arrow size are accepted. Kill Counter and TZ Tweaks then moved to
`Table`. Both panels are accepted in game (2026-12-29, mouse). Controller focus on the titles is not tested.

## Decided

By the user, 2026-12-29.

| # | Question | Decision |
|---|---|---|
| 1 | Default title style | gold `Formal`, `$MediumLargeFontSize`, as Key bindings |
| 2 | A click on a title | first direction, other, none. The arrows work as before |
| 3 | Arrows of a right-aligned column | at the column end, as before |
| 4 | TZ Tweaks zones | move to `Table`, not sortable |
