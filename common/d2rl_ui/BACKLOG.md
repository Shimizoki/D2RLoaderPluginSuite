# d2rl_ui backlog

The panels and UI elements that d2rl_ui should still handle. An item leaves this file when the code shows that it is
done. **Check** = built but not yet checked in game, **open** = not started.

Last checked against the code: 2026-12-30, with the D2RLUI guide.

## Plugin code that still builds UI itself

From a search of every released plugin (not D2RLUI). No plugin calls the SDK widget functions to build a panel;
these are the places that go around a control, or that d2rl_ui has no control for.

| Item | Where | Now | Status |
|---|---|---|---|
| Status icon that is shown and hidden | TZTweaks `allowed_zones_panel.cpp` (active zone) | `ui::Image`, `Ui::Find` and a direct `widgets->setWidgetVisible` | open |

## Panels without an example

Waypoint, weapon swap and Stash have one in D2RLUI (Tabs, and the Panel shell samples). The Loot Filter edit rule has none.

- **Check:** the Stash sample against the game's panel.

## D2RLUI

The living reference of the d2rl_ui API (`plugins/D2RLUI`).

- **Check:** the Getting started page and its small panel: that it opens, that Greet changes the text, and that the
  close button and Escape go back to the guide.
- No page shows the scrollbar of a list that a plugin draws itself (`ScrollBar`), the sort arrows on their own, the
  shoulder buttons (`Bumpers`) or the confirm popup on its own.
- Waypoint cards once did not show after the waypoint menu had been opened. Cause unknown.

## Lists and cards

- The row arts other than Loot Filter are used by no plugin.
- Join the two ways of making fresh grain (`card_build.hpp`, `grain.hpp`).
- **Check:** claim a reward from the Kill Counter list in game.
- **Check:** a form body that scrolls, in game (D2RLUI > Panel shell > Scrolling, and Drop Tweaks Types): slider drag
  when scrolled, clicks and tooltips outside of the view, a dropdown in a scrolled row. The panels that fit should look
  as before.
- A form in a `ScrollArea` still overlaps if a label wraps to more lines than estimated (also the fixed blocks of
  Reposition POI). Text cannot be measured while a layout is built.
- The wheel is silent over a `List`: no SDK call was found to play `cursor_scroll_hd`.

## Panel shell

- Tune single panels on the screen with `padding`, where the default looks wrong.
- Escape on a sub-panel closes the whole window instead of going back one level (seen in game 2026-12-30 on the Kill
  Counter excludes, after Save). While the text box has the keyboard, Escape goes back, because the box gets the key;
  without it the game gets the key and closes the panel. Probably the same on every sub-panel; not checked.

## Tabs

- Style overrides for font and text color. The text size can be set (`TabList::SetTextSize`).
- Bumper switching for `ActTabs` (RepositionPOI, TZTweaks).

## Controller

Left until the UI elements are built.

- Panel shell: focus order and the default widget of each panel.
- Scroll list: D-pad past the first or last row, right stick, focus order.
- List rows: focus order of the row buttons.
- Tabs: bumper switching.
