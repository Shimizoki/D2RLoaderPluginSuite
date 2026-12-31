# Kill Counter

Counts monster kills and player deaths per difficulty, and gives rewards for them.

## Credits

This plugin is based on **Monster Kill Counter** by **yinyin333333**. The idea, the feature set, the save
format and the reward table format are from that mod. It is no longer updated, so this is a rewrite with
new source code, matching the features of version 1.3.5.

Open the panel with the console command `killcounter`, or set a key in D2RLoader Controls (none by
default). `killcounts` prints the totals.

## Install

```powershell
.\install.ps1 KillCounter
```

This also copies the default reward tables, if the mod has none yet.

## Coming from Monster Kill Counter

- **Kills and claims** carry over: this plugin reads and writes the same `<character>.abs` files.
- **Remove** `d2rl-monster-kill-counter.dll`. This plugin does not load next to it.
- **Reward tables:** to keep yours, copy `monsterkillcounter.txt` and `monsterkillcounterhc.txt` (in `d2rl-monster-kill-counter.mpq`, under `data\global\excel\d2rloader\monster-kill-counter`) over
  `rewards.txt` and `rewardshc.txt`.
- **Settings:** to keep yours, copy `monster-kill-counter.toml` to `shimizoki-kill-counter.toml` in the
  mod's `d2rloader\config` folder.

## Monsters view

- Kills and deaths for all difficulties and for the current one. The list shows the current one.
- Filters: type (Normal, Super Unique, Boss), act, zone.
- Search by name. Tags search for something else: `act:2`, `zone:cold plains`, `id:suckernest`. End a tag
  with `;` to type a name after it: `zone:tower cellar level 4; countess`.
- Sort by name or kills: click a column title for its first order, again for the other one, a third time for none.
  The up or down arrow sets that order, and a second click on it removes it.
- Monsters with the same English name are one row.

## Rewards

Two tables, tab separated, in the mod or in `d2rl-shimizoki-kill-counter.mpq` next to the DLL:
`data/global/excel/d2rloader/shimizoki-kill-counter/rewards.txt` and `rewardshc.txt` (hardcore).

| Column | Meaning |
|---|---|
| `Id` | MonStats id, super unique name, `total` or `deaths` |
| `killcount` | how many are needed |
| `output`, `output b`, `output c` | items, see below |
| `difficulty` | `normal`, `nightmare`, `hell` or `all` |
| `repeatable` | `1`: can be claimed again for each further `killcount` |
| `lvl`, `plvl` | item level: `lvl` plus `plvl` percent of the player level |
| `mod 1` to `mod 5`, with ` chance`, ` param`, ` min`, ` max` | properties, as in cube recipes |

Columns for the second and third output start with `b ` and `c `.

The default tables give one reward per boss and difficulty for the first kill: a roll on the boss's treasure class.
The bosses are the act bosses, Blood Raven, Griswold, Radament, the Summoner, Izual and Nihlathak.

An output is `code` with optional `low`, `nor`, `hiq`, `mag`, `set`, `rar`, `uni`, `crf`, `eth`,
`sock=N`, `qty=N` (copies), `amount=N` (stack or gold), or `tc=Treasure Class`.

A claim is tied to the content and the line of its row. If you edit or move a claimed row, it can be
claimed again.

## Settings tab

| Group | Setting | Values |
|---|---|---|
| Monsters | Open Style | `Default`: all types, acts and zones. `Keep State`: as closed. `Current Location`: your act and zone, all in a town |
| | Sort Order | unsorted, keep state, name or count, up or down |
| | Excluded Monsters | **Edit** opens the list |
| Rewards | Enable Rewards | off: no Rewards tab, and the settings below are hidden |
| | Sort Order | table order, or by name |
| | Claimables at top | ready rewards first |
| | Show other difficulties | also lists rewards of other difficulties that are ready, tagged with theirs |
| Dynamic Repeatable | Bosses, Super Uniques, Regular | see below |
| | No Repeatable Reward | **Edit** opens the list |

Enable Rewards and the two lists are in the config file. The rest is saved in `shimizoki-kill-counter.prefs` in
the save folder.

A list is names divided by commas. Click the text to type; the arrow keys, Home, End, Backspace, Delete and Enter
work. **Save** writes it, **Back** or Escape drops the changes. While you type, the game gets no keys. Select with
Shift, a drag or a double click. Ctrl+A, C, X and V select all, copy, cut and paste.

## Dynamic repeatable rewards

Three switches on the Settings tab (bosses, super uniques, regular), all off by default. Each monster gets a repeatable reward on every difficulty: a roll
on its treasure class (`monstats.txt` or `superuniques.txt`) for every 100 normal, 20 super unique or
10 boss kills. Monsters with the same name count together. Only monsters you have killed are listed.
Items get your character level.

Every `tc=` reward rolls without "no drop": the plugin sets it to zero in that treasure class and the classes it leads
to, rolls, and puts it back. This uses the game's in-memory layout (build 95032). If that does not match, the roll is a
normal one and the log says so. A roll that still gives nothing is made again, up to 16 times.

Monsters that cannot be killed again and again are in `dynamic_repeatable_exclude` of the config file.

## Config file

A change that another program makes to the settings file applies without a restart. With
[Character Profiles](../CharacterProfiles/README.md), each character can have its own settings.

The Settings tab has all three. The panel rewrites the file when it saves, so comments of your own are not kept.

```toml
rewards_enabled = true    # false: no Rewards tab
dynamic_repeatable_exclude = ["izual", "ancientbarb1", "ancientbarb2", "ancientbarb3"]
excluded_monsters = []    # ids, super unique names, shown names or row numbers
```

## Differences from the original

- The panel is built with `d2rl_ui`. The tabs are inside the panel, below the title. Both lists scroll
  with the mouse wheel, the arrows or the handle, a whole row at a time.
- The panel has English, Japanese, Spanish (Spain and Latin America) and Chinese
  (Simplified and Traditional) text (`src/strings.json`); other languages show English. Monster, area and item
  names are the game's. Counts and claims do not change when you switch language, and the excluded lists and reward
  tables take a name in any language.
- In TCP/IP games the host counts and creates the items. Both sides need this plugin, not the original.

## Requirements

D2RLoader 1.4.2 or newer.
