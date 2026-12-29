# Panel shell: 2. Layout

Designed as a component with props, then mapped to widgets. References: [1-references.md](1-references.md).

```tsx
<PanelShell kind="side" title="Title" close back? defaultWidget="Close">
  <TabRow />      // optional
  <Body />        // the content of the plugin
</PanelShell>
```

## Kinds

Two, one for each look of the game that we use. No new art.

| Kind | Look | Used by | Vanilla source |
|---|---|---|---|
| `side` | waypoint panel: its picture, or a built frame with its pane at other heights | Drop Tweaks, Experience Tweaks and its two sub panels, Reposition POI, TZ zones | waypoint |
| `dialog` | titled modal of any size, with or without tabs | TZ settings, Kill Counter | `Modal_BG_XL` |

Kill Counter is a `dialog` with tabs and a bordered content box. Its box is plain rectangles instead of the gold border
art, which is a property of the border, not a kind of window.

## Props that change the look

| Prop | Values | Default |
|---|---|---|
| `tabs` | none, or a row of tabs | none |
| `border` | none, `gold`, `box` (the dark box of Kill Counter) | `gold` for `side` with tabs, `box` for `dialog` with tabs, else none |
| `padding` | left, top, right, bottom | the defaults below |
| `seam` | built `side` panel: where the lower strip of the pane starts | 170 above the bottom |

## Places

From the top left of the window.

| Slot | `side`, picture | `side`, built frame | `dialog` |
|---|---|---|---|
| Title | 91, 64, 972 x 71 | 91, 30, 972 x 71 | 150, 33, (w - 300) x 64 |
| Close | 1075, 9 | corner slot | corner slot |
| Back, extra button | none | corner slot | corner or top slot |
| Tab row | 148, 201, 865 | 148, 150, 865 | 75, 134, w - 150 |
| Border | 150, 266, 862 x 1112 | 150, 215, 862 x (h - 303), at most 1112 | 75, 224, (w - 150) x (h - 299) |

The pane of a built side panel reaches from 135 to 70 above the bottom. It is made of strips of the waypoint picture,
so that it keeps its stone edge and the painted gold line (88 above the bottom) at any height. Without tabs, the gold
line at its top is left out. The two strips meet at `seam`: a panel with a line across puts it there.

## Default padding

The body is the window less its padding, and it is where the content goes. The space that separates content from a
border or the frame is outside of the body, so a text at the edge of the body already has room.

| Window | Body | Source |
|---|---|---|
| With tabs: inside the border | 20 in from the border on all four sides | ours, seen in game |
| `side` with tabs | 170, 286, 822 x 1072 (built frame: 170, 235) | the line above |
| `dialog` with tabs | 95, 244, (w - 190) x (h - 339) | the line above |
| `side` without tabs, built frame | 170, 169, 822 x (h - 277) | 20 in from the stone edge; the bottom as with tabs |
| `dialog` without tabs | 86, 113, (w - 172) x (h - 166) | 20 in from the corner art, the bottom rail and the title band |

A dialog without tabs has only the border of its window. Its rail ends 33 from the bottom, well inside the 75 that the
frame reaches with its shadow, the title band ends at 93, and the corner ornaments end 66 from the sides. The body takes
20 from each, so a button in a bottom corner is as far from the ornament beside it as from the rail below it.
`confirmationmodalhd.json` does about the same, but not evenly on the left and right; ours is even.

The waypoint rows go right up to their border because their art has a margin of its own. Content of a plugin has none,
so the body does not.

A section title at the top of a form starts with its letters at the top of the body. Every section head has the same
height, so the space between a title and its divider is the same in every form.
A row of buttons at the bottom ends at the bottom of the body.

A panel sets `padding` only where the default looks wrong on the screen.

## Text

Title: `ui::TitleStyle` (gold yellow, large, centered), a string key. A title that is too long is cut with "...", never
made smaller.

## Behavior

| What | Behavior |
|---|---|
| Click | stops at the window (click catcher) |
| Wheel | does nothing anywhere on the window; lists and an open dropdown list get it first |
| Close | the command `Close`, as now; Escape as now |
| Back | the command `Back`, top left slot |
| Tabs | state stays with the plugin; the shell only gives the row and draws the border below |
| Controller | unchanged: bumpers and focus as each panel has them today |

## Order of widgets

Bottom to top: click catcher, wheel surface, frame, pane, title, close and back, border and tabs, body. A form
with a dropdown is added last by the plugin, so that its list is over everything.
