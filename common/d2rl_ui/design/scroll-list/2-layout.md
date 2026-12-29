# Scroll list: 2. Responsive layout

Written as it would be in React. Sizes come from [1-references.md](1-references.md).

## Component tree

```tsx
<List
  items={rules}                        // any length
  rowHeight={76} gap={6}               // fixed height for all rows of a list
  height={690} width="100%"
  columns={[
    { key: "name",   flex: 1, min: 240 },
    { key: "keep",   width: 420 },
    { key: "remove", width: 40 },
  ]}
  header={<SortHeader />}              // optional, does not scroll
  empty={<Text>ListEmpty</Text>}
  card={false}
  renderRow={(rule) => (
    <>
      <Text>{rule.name}</Text>
      <Slider value={rule.percent} onChange={p => setPercent(rule.id, p)} />
      <RemoveButton onClick={() => remove(rule.id)} />
    </>
  )}
/>
```

```
+---------------------------------------------------------+----+
| Monster  ^v                                   Kills  ^v |    |  header (fixed)
+---------------------------------------------------------+----+
| row                                                     | /\ |
| row                                                     | || |
| row                                                     |    |  rows = floor((height + gap) / (rowHeight + gap))
| row                                                     |    |
| row                                                     | \/ |
+---------------------------------------------------------+----+
 <------------------ width - 36 - 8 ---------------------> 8   36
```

## Theme tokens

| Token | Value | From |
|---|---|---|
| `scroll.width` | 36, the stone groove `PauseMenu\VerticalScroll` | Options menu |
| `scroll.arrow`, `scroll.thumb` | 24, 33 (`VerticalIndicator`), 26 wide, 5 in from the groove | Options menu |
| `scroll.inset` | arrows at the ends of the groove; the handle moves from 29 below the top to 35 above the bottom | Options menu |
| `scroll.gutter` | 8, between rows and bar | user, after seeing 28 in game |
| `scroll.wheel` | 90 units a notch | key bindings |
| `scroll.repeatMs` | 100 | key bindings |
| `row.compact` | 56 | key bindings is 50; Kill Counter monsters |
| `row.standard` | 76 | Drop Tweaks |
| `row.check` | 78 | TZ Tweaks zones |
| `row.card` | 126 art, pitch 130 | `Slot_Large_List`, Loot Filter rules |

## Rules

**Size**

- The list fills the width it gets. A bar is shown only while the list does not fit, but it and its gutter are always
  reserved, so content does not jump when a list
  grows past one screen.
- Height is given. The row count follows from it. A remainder stays empty at the bottom; rows are never stretched or
  cut in half.
- All rows of one list have the same height. A list with rows of different heights is out of scope.

**Columns** (`display: flex; align-items: center; gap: 24`)

- Fixed columns keep their width. Flex columns share the rest, but not less than `min`.
- A header uses the same columns as its rows, so the titles line up.
- If the minimums do not fit, the columns marked `wrap` go to a second line, and the caller gives a higher row. The
  width is known when the layout is built, so this is decided once.
- Text that does not fit is cut with "..." on one line, with the full text in a tooltip. Fonts never shrink.

**Scrolling**

| Input | Moves |
|---|---|
| Wheel over the list | `max(1, round(90 / pitch))` rows a notch, or the list's `wheelRows` |
| Wheel elsewhere on the panel | nothing, and the game does not get it |
| Arrow click | 1 row; held, one more every 100 ms |
| Drag on the track or handle | to the mouse |
| Controller: focus past the first or last row | 1 row |
| Controller: right stick | rows, faster the farther it is pushed |

Positions are whole rows. The list does not wrap from the end to the start.

**States**

| State | Looks like |
|---|---|
| Fits | no scrollbar; its place stays empty |
| Empty | `empty` text in the first row |
| Conditional content | the count changes; the position is clamped, not reset |
| Filter, search or sort changed | back to the top |
| Item added | scrolls just far enough to show it |
| Dropdown of the panel open over the list | rows stay visible and take no mouse; the wheel scrolls what is under the pointer, the dropdown or the list |
| Card | list-item art behind each row, cut to width, not scaled (as `form` does) |

**Where it is kept:** the position stays while the player switches tabs, and resets when the panel is opened again.

## What this gives our panels

| List | Rows now | Row | With `List` |
|---|---|---|---|
| Kill Counter monsters | 15 | 56 | same look; 2 columns and a sortable header |
| Kill Counter rewards | 8 | 130 card | real list art instead of rectangles |
| Kill Counter excludes | 19 | 46 text | text rows, no columns |
| Drop Tweaks declutter | 9, page arrows | 76 | scrollbar and wheel; the pager goes away |
| TZ Tweaks zones | 10, no scrolling | 78 | any number of zones |

Reposition POI moved too: its town blocks are the rows. Not moved: forms that are too high (that is the native scroll
view, see the implementation design).
