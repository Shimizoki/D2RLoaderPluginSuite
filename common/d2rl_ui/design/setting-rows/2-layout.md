# Setting rows: 2. Responsive layout

Written as it would be in React. Sizes come from [1-references.md](1-references.md).

## Component tree

```tsx
<Form width={815}>
  <Section title="Applies to">
    <SettingRow label="Monsters"><Toggle value={monsters} onChange={setMonsters} /></SettingRow>
    <SettingRow label="Multiplier" tooltip="How many times each treasure class rolls.">
      <Slider value={extra} onChange={setExtra} range={[-10, 40]} format={multiplier} />
    </SettingRow>
    <SettingRow label="Open style">
      <Select value={open} onChange={setOpen} options={["Default", "Keep State", "Current Location"]} />
    </SettingRow>
    <SettingRow label="Excluded monsters"><Button onClick={edit}>Edit</Button></SettingRow>
  </Section>
  {rewardsOn && <Section title="Rewards">...</Section>}
</Form>
<Footer><Button>Apply</Button><Button>Default</Button><Button>Discard</Button></Footer>
```

## Theme tokens

| Token | Value | From |
|---|---|---|
| `space.columnGap` | 24 | ours |
| `space.indent` | 16 | what the plugins use today |
| `space.sectionGap` | 24 | ours |
| `size.row` | 100 | Options |
| `size.rowDense` | 90 | Create Game |
| `size.sectionHead` | 100, divider at y 78 | Options has it at 90; moved up so the room is below the line |
| `size.labelMin` | 300 | ours, see the rules |
| `size.fieldOffset` | 54 | Create Game, label above field |
| `size.leadingGap` | 30 (70 box, text at 100) | Create Game |
| `space.cardPadding` | 40, left of a card row | ours, the list art has an ornament there (trial view) |
| `size.sliderValue` | 150, the value left of a slider | ours |
| `size.value` | 200, a read only value | ours |
| `text.section` | `$StyleSettingsTitle` | Options |
| `text.label` | `$StyleSettingsText` | Options |
| `text.value` | `$StyleSettingsNumeric` | Options |
| `text.hint` | white, `$SmallFontSize` | what the plugins use today |

Use the game's `$` names in the layout, not copied numbers, so mods and the low vision profile still apply.

"ours" values have no vanilla source. Check them in game.

## Row variants

| Variant | Looks like | Vanilla source |
|---|---|---|
| `inline` | label left, control right | Options |
| `stacked` | label on top, control below, indented | Create Game text fields |
| `leading` | checkbox left, text right | Create Game checkboxes |

```
inline    | Label .......................... [ control ] |   h = 100
stacked   | Label                                        |   h = 54 + control + 12
          |   [ control                        ]         |
leading   | [x] Label                                    |   h = 90
```

## Flex rules

A row is `display: flex; align-items: center; gap: 24`. The label is `flex: 1 1 0; min-width: 300`. The control is
`flex: 0 1 preferred; min-width: min`.

| Control | preferred | min | height |
|---|---|---|---|
| Toggle | 70 | 70 | 70 |
| Select | 625 | 360 | 56 |
| Button (small) | 366 x its scale | same | 93 x its scale |
| Slider | art + value box | art at scale 0.6 + value box | 61 x its scale |

Resolving a row, in order:

1. `W - gap - preferred >= labelMin`: inline, control at its preferred width.
2. `W - gap - min >= labelMin`: inline, control shrinks to `W - gap - labelMin`.
3. Otherwise: stacked (the `flex-wrap` case).

A caller can force a variant with `layout="stacked"` or `"leading"`. Toggles in a multi-column group are `leading`.

In inline rows of one `Form`, all controls share one column, as wide as the widest of them, and each is centered in
it. That is how the Options table looks, and rows do not each pick their own control position.

A label is not held to the label column: it reaches up to `gap` before its own control, so a row with a narrow control
such as a toggle gets a wider label. (Seen in the trial view: at 815 wide a 300 label took five lines.)

## What this gives for our panel widths

| Panel width | Toggle | Select | Slider (scale 0.7, 200 value) |
|---|---|---|---|
| 1700 (Options size) | inline | inline | inline |
| 1280 (Kill Counter) | inline | inline | inline |
| 815 (waypoint art panels) | inline | inline, shrunk to 491 | stacked (0.6 does not fit inline either) |

Experience Tweaks already stacks its sliders at 815, so this matches what was chosen by hand.

## Other layout behavior

| Behavior | Rule |
|---|---|
| Section | title, divider, rows. `gap` between sections |
| Grid | `<Group columns={2}>` gives equal columns, for the toggle pairs of Drop Tweaks |
| Conditional row | `visible={...}`: a hidden row takes no room, and the rows below move up |
| Disabled row | `enabled={...}`: control shows its disabled art, label turns gray, no clicks |
| Long label | wraps, and the row grows: `max(100, lines x 38 + 24)`. Lines are estimated at 19 units a character (26 point), because text cannot be measured when the layout is built. `labelLines` overrides it. A row must never be lower than its text, which would run over its neighbors |
| Card | `variant="card"` draws the list-item background of the Loot Filter rule list (`PANEL\Loot_Filter\Slot_Large_List`, 1675 x 126) behind a row, which is then 126 high. Replaces the raw rectangles in Kill Counter. It must not be stretched, see the implementation design |
| Overflow | content higher than the panel scrolls, as Options does. Later component, see the implementation design |
