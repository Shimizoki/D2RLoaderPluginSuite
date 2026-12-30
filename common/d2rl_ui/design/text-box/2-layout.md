# Text box and footer: 2. Responsive layout

Designed as React components, then mapped to widgets. References: [1-references.md](1-references.md).

## Settled

| Choice | Result |
|---|---|
| frame | the game's two looks: end ornaments on the single-line box, a plain frame on the multi-line one |
| single-line height | 88, with text of 24 or 26 (to confirm). Seen in game: 72 and 64 never fit |
| multi-line editing | our own: up and down, scrolling, selection and the clipboard (spike 1) |
| footer | centered group, main action first |
| focus | the cursor only |

## Component tree

```tsx
<TextInput value onChange placeholder maxLength width disabled />
<TextArea  value onChange placeholder maxLength width height disabled onEscape />

<PanelShell title footer>
  <Body />                  // ends above the footer
  <Footer>                  // one row, centered
    <Button disabled>Apply</Button>
    <Button>Default</Button>
    <Button>Discard</Button>
  </Footer>
</PanelShell>
```

`value` is owned by the plugin; a box holds only the cursor and the scroll position.

## Text box: shared style

| Token | Value | From |
|---|---|---|
| frame | dark bevel with a thin gold line | references 1 to 5 |
| text | `BlizzardGlobal`, white | chat, KillCounter today |
| placeholder | the same size, alpha 84 | Chronicle search |
| side padding | 32 | Loot Filter |
| focus | the cursor. The frame does not change | the game has no focus art |
| hover | nothing | the same |
| disabled | 0.55 black over it (`theme::DisabledShade`), takes no click | as our dropdowns |
| long text | never a smaller font: one line scrolls with the cursor, many lines wrap | long text rule |

## Single-line: `TextInput`

```
(<|                                                        |>)     88 high
(<|<32>Search monsters...                             <16> |>)     text 24 or 26
(<|                                                        |>)
```

| Token | Value |
|---|---|
| height | 88 |
| width | any, from 200; the ends stay as they are |
| art | `LootFilter_RuleNameInput`, cut to the size (`input_art::Slot`) |
| text size | 24 or 26, to confirm |
| placeholder that does not fit | cut with an ellipsis by measured width; the game does not clip it (spike 1) |

## Multi-line: `TextArea`

```
+-------------------------------------------------------------+
|<32> Andariel, Duriel, Mephisto,                       <8>|^||
|     Diablo, Baal|                                        | ||   lines of 38, text 26
|                                                          | ||
|                                                          |v||
+-------------------------------------------------------------+
```

| Token | Value |
|---|---|
| width | any, from 300 |
| height | any, from 2 lines: `48 + lines * 38` |
| art | `LootFilter_CodeInput`, made new at the size (as cards are: nothing scaled, mirrored or repeated) |
| padding | 18 above the lines, 30 below them (letters that hang), 32 at the sides |
| text size | 26 (`$MediumFontSize`), as the code field and the bug report |
| line | 38 (`theme::LineHeight`) |
| wrap | after the last space that fits **by measured width**; a longer word is cut where it ends |
| scrollbar | the one of `List`, inside the frame, only when the text is higher than the box |
| cursor | a thin bar **over** the text, one line high, blinking. It does not move the letters |

## States

| State | Single-line | Multi-line |
|---|---|---|
| empty | placeholder | placeholder |
| filled | text | wrapped lines |
| focused | cursor of the game | our cursor; keys go only to the box |
| long text | scrolls sideways | wraps, scrolls to the cursor |
| disabled | shade, no click | shade, no click, no cursor |

A click in a box focuses it and puts the cursor there (multi-line: by measured width). A click outside leaves it.
Escape leaves the box; a panel can say what else it does (Kill Counter excludes goes back).

The excludes' "Click to type" status goes away: the box takes the keyboard when the view opens, and the placeholder
says what to do.

## Footer

```
body
|                        content                                  |
|                                                        24       |
|          [<  Apply  >] <28> [<  Default  >] <28> [<  Discard  >]|   ends at the bottom of the body
+-----------------------------------------------------------------+
```

| Token | Value | From |
|---|---|---|
| place | at the bottom of the body; the body ends 24 above it | panel shell |
| alignment | the group is centered | Options, popups |
| order | as given, the main action first | Options, popups |
| gap | 28 | Options |
| button | `FrontEnd_ButtonSmall` 366 x 93; a panel may ask for `ButtonMed` 470 x 118 (TZ settings) | |
| width | all the same: the art's, or wider if one label needs it (`button_art::Sized`) | long text rule |
| too wide for the body | 1. every button as narrow as the widest label allows; 2. if still too wide, a second row below | |

At 822 (the side panel) two small buttons fit at full width (760) and three need fitted widths.

A status text is content: it goes above the footer (TZ settings does this now; the excludes' status moves from the left
of the buttons to above them).

## Changes this makes to the panels

| Panel | Change |
|---|---|
| Kill Counter monsters | the search box grows from 50 to 88: the list may show one row less |
| Kill Counter excludes | framed box, measured wrap, real cursor; status above a centered Save, Back |
| TZ Tweaks settings | the same three buttons from the shell footer; a few units of position differ |

Not in this feature: undo, controller support, the other hand-placed bottom buttons
(`Reset` in Drop Tweaks and Experience Tweaks sits at the bottom left on purpose).
