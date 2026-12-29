# List card: 2. Responsive layout

Written as it would be in React. Sizes come from [1-references.md](1-references.md). This is the design from before the
build. Where the user settled or changed it, "Settled" below counts, and [3-implementation.md](3-implementation.md)
describes what was built.

## Settled

| Choice | Result |
|---|---|
| button art | ornate `FrontEnd_ButtonSmall`; the popup button stays in the library |
| button width | fitted to the label |
| card art | Loot Filter in both panels |
| remove art | the friends list reject button, trimmed to 46 x 46; the red X stays in the library |
| card build | made new at any size, nothing mirrored, repeated or scaled |

## Component tree

```tsx
<List rowHeight={126} gap={4}>
  <Card>                               // variant follows the row height
    <RewardText />
    <Button art="ornate" fit="label" disabled={!ready}>Claim</Button>
  </Card>
</List>

<List rowHeight={70} gap={6}>
  <Card>
    <Name flex /> <Slider />
    <RemoveButton tooltip="RemoveTooltip" />
  </Card>
</List>
```

Three separate parts. A card holds no data and takes no click. A button does not know it is in a card.

```
Kill Counter reward row (width 1266, height 126)
+--------------------------------------------------------------------------+
|<40> Name                                      12 / 50     [<  Claim  >]  |<16>
|     Items                                                                 |
+--------------------------------------------------------------------------+
                                                             93 high, centered

Drop Tweaks declutter row (height 70)
+--------------------------------------------------------+
|<40> Name (flex)        [----o------] 100%        (X)  |
+--------------------------------------------------------+
```

## Button

| Token | Value | From |
|---|---|---|
| height | the art's: 93 (`FrontEnd_ButtonSmall`). Never scaled | user request |
| text size | 32, never smaller | `StyleFEButtonText`, long text rule |
| width | `max(minWidth, label + 2 * padding)` | **open** |
| `padding` | 40, to be tuned on screen | ours |
| `minWidth` | the two end caps plus a little; about 220 is the first guess | measured from the art in step 1 |
| `maxWidth` | none: the middle is repeated past 366 | ours |

Rules:

- One width for a button in all rows of a list: it comes from the longest label it can show.
- A translation makes the button wider. The font never shrinks.
- The right edge stays in place; a wider button grows to the left, into the text column.
- States: normal, hovered, pressed, disabled are the four frames of the art, cut the same way.
- Ornaments keep their shape: the end caps are copied as they are, and a middle ornament, if the art has one, too.

**Choice: art.** Ornate `FrontEnd_ButtonSmall` (recommended: the look the user likes, 93 high) or a plainer art with
narrower caps, which allows narrower buttons. `ModalButton` is the candidate to compare. The SpriteTest view shows both.

**Choice: width.** Fitted to the label with a minimum (recommended), or a fixed width per button that is wide enough for
every language (simpler, no font reading, but wide in English).

## Card

| Variant | Height | Art | Used by |
|---|---|---|---|
| list | 126 | `Slot_Large_List`, ends cut to width (as `List` `card` today) | Kill Counter rewards |
| compact | the row's, from 54 up | the same art with its top and bottom kept and the middle rows removed | Drop Tweaks declutter |

- Content starts 40 from the left (`theme::CardPadding`: the left end of the art has an ornament) and ends 16 from
  the right.
- The card is as wide as the row. It never scales.

**Choice: card look.** (a) Loot Filter art in both, compact cut for Drop Tweaks (recommended); (b) Loot Filter art for
Kill Counter, plain rectangles as a shared `Card` for Drop Tweaks; (c) rectangles in both, as now. The compact cut is
the one part that may not look right: the ornament of the left end may not survive it.

Two more arts to compare in the SpriteTest view before this is settled:

| Art | Cut to another size |
|---|---|
| `Waypoints_Button` (gold bar, gem) | wider: repeat the middle. Another height: take the gem off, stretch or cut the bar and stone, put the gem back centered |
| `FrontEnd_CharacterTile` (plain stone) | smaller: keep the outer halves, drop the middle, both ways. Larger: repeat the middle |

All cards are a built picture on an image widget behind the row's content. The layout of the row does not depend on the
art.

## Rows

No row has to get much taller for a full-height button.

| Panel | Row now | With the card | Visible rows |
|---|---|---|---|
| Kill Counter rewards | 122 + 8 | 126 + 4: the same pitch | 8, list 4 higher |
| Drop Tweaks declutter | 70 + 6 | unchanged | 10 |

A 93 high button fits in 126 with 16 above and below. Drop Tweaks has no text button in its rows.

## Remove button

| Prop | Value |
|---|---|
| place | 58 from the right of the row, centered |
| size | the current one (`closebtn_4x` at 0.55) |
| tooltip | required (`RemoveTooltip`) |
| sound | `cursor_menu_select_hd` |

**Choice: art.** The red X, as now (recommended: known, matches the close button), or the friends list
`FriendsList_RejectInvite_Button`, which the game uses for exactly this inside a row. The SpriteTest view shows both.

## States

| State | Card | Button | Remove |
|---|---|---|---|
| Ready | shown | live | live |
| Not ready | shown | gray | live |
| Dropdown list open over the rows | shown | normal look, no mouse | no mouse |
| Empty slot | hidden with the row | hidden | hidden |

## Not in this feature

Row hover and selection, dividers inside a card, controller support (left to the end of the UI work), the buttons of the
panels that are not in list rows.
