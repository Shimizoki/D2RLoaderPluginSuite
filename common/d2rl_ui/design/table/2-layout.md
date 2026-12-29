# Table: 2. Responsive layout

Written as it would be in React. Sizes come from [1-references.md](1-references.md). The choices made by the user are listed at the
end of [3-implementation.md](3-implementation.md).

## Component tree

```tsx
<Table
  columns={[
    { key: "name",  title: "ColumnMonster", flex: 1, sortable: true },
    { key: "kills", title: "ColumnKills", width: 300, align: "right", sortable: true, first: "desc" },
  ]}
  sort={sort}                       // controlled: { key, descending } or null
  onSort={setSort}                  // the caller sorts its data
  items={rows}
  rowHeight={56} gap={0}
  headerHeight={58} headerGap={12} cellPadding={0}
  renderRow={(row, cells) => <>...</>}
/>
```

The table is a fixed header over a [`List`](../scroll-list/2-layout.md). It holds no data and sorts nothing.

```
<------------------------------- width -------------------------------->
<-------------------- row width --------------------> <-8-> <---36---->
+----------------------------------------------------+
| Monster ^v                               Kills  ^v |                   headerHeight
+----------------------------------------------------+
                                                                         headerGap
+----------------------------------------------------+      +----------+
| Andariel                                        12 |      |    /\    |  List
| Blood Raven                                      3 |      |    ||    |
| ...                                                |      |    \/    |
+----------------------------------------------------+      +----------+
```

The header spans the row width only, not the scrollbar.

## Theme tokens

| Token | Default | From | Kill Counter | TZ Tweaks |
|---|---|---|---|---|
| `table.headerHeight` | 58, the two arrows | ours; key bindings 50 | 58 | 66 |
| `table.headerGap` | 12 | Ladder | 12 | 14 |
| `table.cellPadding` | 10 left and right | Ladder | 0 | 0 |
| `table.columnGap` | 24 (`theme::ColumnGap`) | setting rows | 24 | 24 |
| `table.rowHeight`, `gap` | 54, 0 | Ladder, Join Game | 56, 0 | 72, 6 |
| `table.titleStyle` | gold, `Formal`, `$MediumLargeFontSize` | Key bindings | | |
| `table.arrowGap` | 12, between title and arrows | seen in game | | |
| `table.titlePoints` | 32; the arrows scale with it | | | |

The defaults are the game's. Each table can replace any of them; the two columns on the right keep the sizes our panels
had before. Their titles take the default style.

## Rules

**Columns**

- One column list gives the places of the header and of the cells, so they always line up (`flex::Columns`).
- A fixed column keeps its width. Flexible ones share the rest, but not less than `min`. No second line: a table whose
  minimums do not fit is a layout error, caught by a test.
- `align` is for the title and the cell.
- A title can spread over neighbors that have none (TZ Tweaks "Expected level" spreads over the icon column).
- A header cell can hold any content in place of a title (the TZ Tweaks "all of act" checkbox).

**Titles**

- One line. A title that does not fit is cut with "...", and shows in full on hover. Fonts never shrink.
- A title can change at run time.

**Sort arrows** (sortable columns only)

| Column | Arrows |
|---|---|
| left | right after the title, `arrowGap`. The title width comes from the letter widths of the game's font |
| right | at the right end of the column, the title before them, as Kill Counter has it now |

- The set direction is gold, all others gray, as now.

**Clicks**

| Click | Result |
|---|---|
| An arrow | that order. On the order that is set: no order (as now) |
| The title of another column | that column, in its `first` direction |
| The title of the sorted column | the other direction, then no order |

- Names start ascending, numbers descending.
- "No order" is the order the caller gives the rows in.
- A change of order scrolls to the top (scroll-list rule).

**States**

| State | Looks like |
|---|---|
| Unsorted | all arrows gray |
| Empty | header stays; `empty` text in the first row |
| Dropdown open over the table | header stays; it takes no click, as the rows |
| Hover on a title | no change; an arrow under the pointer lights as now |

**Controller:** D-pad up from the first row, when the list is at its top, reaches the titles; left and right move between
sortable columns; accept clicks the title. The arrows are not focus stops. To check in game.

## What this gives our panels

| Panel | Before | With `Table` |
|---|---|---|
| Kill Counter monsters | hand-placed title boxes and two `SortArrows` | two columns; a click on the title sorts too |
| TZ Tweaks zones | hand-placed checkbox, two texts, rows | four columns: check 61, name flex, icon 71, level 200; the name column is 24 narrower, the rest in place; not sortable |

## Not in this feature

Row selection and hover highlight, row stripes or art, a header divider (the game has none), resizing or reordering
columns, sorting by two columns, grids.
