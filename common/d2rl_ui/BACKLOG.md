# d2rl_ui backlog

The panels and UI elements that d2rl_ui should handle. **Done** = in d2rl_ui and in use, **check** = built but not yet
checked in game, **open** = not started.

## Framed, tabbed panels

The four game panels that `TabList` and the borders were designed from. A tabbed viewer is a row of equal tabs over a
panel, and each of the two frames can have a border.

| Panel | Outer border | Panel border | Tabs | Status |
|---|---|---|---|---|
| Waypoint | stone | gold | 5 | done in SpriteTest |
| Weapon swap | gold | recessed stone inlay | 2 | done in SpriteTest |
| Stash | none | gold | 5 | parts exist, no example |
| Loot Filter, edit rule | none | none | 2 | parts exist, no example |

## Plugin panels to move to `TabList`

| Panel | Now | Status |
|---|---|---|
| DropTweaks | 4 tabs with pages | done |
| ExperienceTweaks | XP and Logs with pages, Lower and Higher | done |
| KillCounter | 3 tabs, Rewards can be hidden | done |
| RepositionPOI | `ActTabs`, built on `TabList` | done |
| TZTweaks, allowed zones | `ActTabs`, built on `TabList` | done |

## Elements built by hand in the plugins

| Element | Used by | Now | Status |
|---|---|---|---|
| List card or row background | KillCounter (list card), DropTweaks (row background) | built card from a row art | done: `card::Build`, `ListStyle::art` |
| Labelled checkbox or setting row | DropTweaks, RepositionPOI, TZTweaks, KillCounter | control and text placed by hand | done: `form::Form` |
| Pager | DropTweaks, RepositionPOI | arrow buttons and text | done: `List` |
| Text box, single-line (search) | KillCounter | `TextInput` (`text_input.hpp`) | done: [text-box](design/text-box/3-implementation.md) |
| Text box, multi-line (editor) | KillCounter | `TextArea` (`text_area.hpp`) | done: [text-box](design/text-box/3-implementation.md) |
| Mouse wheel scrolling | KillCounter | own input listener, `ScrollBar` has no wheel | done: `List`, `ScrollInput` |
| Sortable column header | KillCounter | text placed next to `SortArrows` over a `List` | done: `Table` |
| Table with a header | TZTweaks (zones) | rows and header built by hand in a `List` | done: `Table` |
| Window chrome (window, title, close, tabs) | every panel | `PanelShell` | done |
| Row remove button | DropTweaks | trimmed reject button | done: `RemoveButton`, `button_art::SmallReject` |
| Button of any width | KillCounter (`Claim`) | full height, fitted to its label | done: `button_art::Sized` |
| Panel background from the waypoint art | DropTweaks, RepositionPOI | plain image | done: `PanelShell` |
| Section heading | DropTweaks | text box with a local style | done: `form::Section` |
| Status icon that is shown and hidden | TZTweaks (active zone) | image and `setWidgetVisible` | open |
| Swappable image, movable container, changing text | SpriteTest | raw widget calls | open |

## List cards and buttons

Built, in Kill Counter rewards and the Drop Tweaks declutter list, and accepted in game:
[design/list-card](design/list-card/3-implementation.md).

Left to do:

- Test with a controller: focus order of the row buttons.
- The row arts other than Loot Filter are only in the SpriteTest Cards view.
- Waypoint cards once did not show in SpriteTest after the waypoint menu had been opened. Cause unknown.
- Join the two ways of making fresh grain (`card_build.hpp`, `grain.hpp`).

## Panel shell

One component for the window around a panel: frame, title, close and back, wheel, tabs and the content box with default
paddings. Every plugin panel uses it, and the layout is accepted in game: [design/panel-shell](design/panel-shell/3-implementation.md). It takes in the panel
content box and the window chrome.

- Tune single panels on the screen with `padding`, where the default looks wrong.
- The game lets the wheel through only over a closed dropdown. The shell stops it for every panel.
- Test with a controller: focus order and the default widget of each panel.
- Escape on a sub-panel closes the whole window instead of going back one level (seen in game 2026-12-30 on the Kill
  Counter excludes, after Save). While the text box has the keyboard, Escape goes back, because the box gets the key;
  without it the game gets the key and closes the panel. Probably the same on every sub-panel; not checked.
- A footer in the shell (`.footer` and `Footer`, [design/text-box](design/text-box/3-implementation.md)): built, in Kill
  Counter excludes and TZ Tweaks settings, and accepted in game.

## Scroll list

`List`, `ScrollArea` and `ScrollInput` are built ([design/scroll-list](design/scroll-list/3-implementation.md)). `List`
is used by TZTweaks, DropTweaks, KillCounter and RepositionPOI, and works with the mouse in game. `ScrollArea` is only in
the SpriteTest Scroll view.

Left to do:

- Test with a controller: D-pad past the first or last row, right stick, focus order.
- Claim a reward from the Kill Counter list in game.
- Check in the SpriteTest view: held arrows, handle drag, the empty list, clicks and a slider drag in a scrolled
  `ScrollArea`.
- Use `ScrollArea` where a form is too high (Drop Tweaks Rarity, Kill Counter settings), or keep the lower rows.
- The wheel is silent: no SDK call was found to play `cursor_scroll_hd`.

## Tabs, left to do

- Style overrides (font, text color, text size). Scaled panels such as KillCounter get the same text and marker size as
  unscaled ones.
- Test bumper switching with a controller.
- Bumper switching for `ActTabs` (RepositionPOI, TZTweaks).
- Retire `TabStrip` once nothing needs it.
