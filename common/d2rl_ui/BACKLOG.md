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
| Box or card with a border | KillCounter (content box, list card), DropTweaks (row background) | raw rectangles | open |
| Labelled checkbox or setting row | DropTweaks, RepositionPOI, TZTweaks, KillCounter | control and text placed by hand | done: `form::Form` |
| Pager | DropTweaks, RepositionPOI | arrow buttons and text | done: `List` |
| Search box | KillCounter | raw text input, polled each frame | open |
| Multi-line text editor | KillCounter | label lines, SDK text session, `editor.hpp` | open |
| Mouse wheel scrolling | KillCounter | own input listener, `ScrollBar` has no wheel | done: `List`, `ScrollInput` |
| Sortable column header | KillCounter | text placed next to `SortArrows` over a `List` | open |
| Table with a header | TZTweaks (zones) | rows and header built by hand in a `List` | open |
| Window chrome (window, title, close, tabs) | KillCounter | own `Chrome` struct | open |
| Row remove button | DropTweaks | raw button, close to `CloseButton` with a tooltip and sound | open |
| Panel background from the waypoint art | DropTweaks, RepositionPOI | plain image | open |
| Section heading | DropTweaks | text box with a local style | open |
| Status icon that is shown and hidden | TZTweaks (active zone) | image and `setWidgetVisible` | open |
| Swappable image, movable container, changing text | SpriteTest | raw widget calls | open |

## Panel content box

A shared frame component: the panel, its padding and the box inside it, with default paddings for every plugin. Use it
in `Tabs` pages, but do not tie it to them.

- Today each plugin sets its content and list widths by hand, so paddings drift apart.
- It can add the `WheelSurface` itself. A panel without a list (ExperienceTweaks, TZTweaks settings, KillCounter
  settings) still lets the wheel through to the game: cover those too.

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
