# D2RLUI

A guide to the [`d2rl_ui`](../../common/d2rl_ui) API in the game: each page shows code, and under it what that code
makes. The written reference is [the d2rl_ui README](../../common/d2rl_ui/README.md). It changes nothing in the game and is never released.

Open it with **U** (D2RLoader Controls, **Shimizoki Suite**) or the console command `d2rlui`.

## Where to look

| Index group | File in `src/pages` | Pages |
|---|---|---|
| Start here | `start.cpp` | Getting started: `PanelGroup`, `PanelLayout`, clicks, hotkey, console, menu gear |
| Text and pictures | `text.cpp` | `TextStyle`, `Label` and `Strings`, `Picture`, `Placeable` |
| Buttons | `buttons.cpp`, `panels.cpp` | `Button`, the close, square and remove buttons, `Footer` |
| Inputs | `inputs.cpp` | `Checkbox`, `Slider`, `Dropdown`, `TextInput`, `TextArea` |
| Lists, rows and tables | `lists.cpp` | `ScrollArea`, `List`, `card_art`, `Table`, `form::Form` |
| Panels | `panels.cpp` | `TabList` and `ActTabs`, `WindowImage` and `Windows`, `PanelShell` |
| Saving changes | `apply.cpp` | `Draft`, `PanelChanges` |

`src/samples` has whole panels to try out: the small panel of Getting started, a window playground, and four
`PanelShell` panels (the waypoint picture, the Stash, a dialog, and a dialog whose body scrolls).

## The code on screen

A code block is the lines between `//! name` and `//! end` of the source that runs the example, read from a copy of the
file inside the DLL (`src/plugin.rc`). So the guide cannot show other code than what made the control. The test
`d2rlui.snippets` checks that every name a page asks for is there.

## How it is put together

- `src/plugin.cpp`: what a plugin with a panel does once: services, a `PanelGroup`, the click listener, the hotkey.
- `src/page.hpp`: what a panel of the plugin is. A button with the name `Go_<page id>` opens one.
- `src/guide.hpp`: a guide page: a `ScrollArea` with text, parameters and examples.
- `src/pages/index.cpp`: the first page.

To add a page: write it in a file of `src/pages`, declare it in `pages/pages.hpp`, add it to `LoadPages` in
`plugin.cpp` and to `index.cpp`. A new file also goes in `CMakeLists.txt` (the sources and `OBJECT_DEPENDS`),
`plugin.rc` and the file list of `tests/snippet_test.cpp`.

## Install

Close the game, then from the repository root:

```powershell
.\install.ps1 D2RLUI
```
