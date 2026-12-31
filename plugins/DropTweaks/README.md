# Drop Tweaks

More drops, better odds, less clutter. Change it from an in-game panel.

Open the panel with **L** (rebindable in D2RLoader Controls) or the console command `drops`.

## Features

- **Drop multiplier**, 0x to 10.0x in steps of 0.1. A fraction is a chance for one more roll
  (1.5x gives a 50% chance). Below 1x it is the chance to drop at all, and 0x drops nothing.
  It follows the source checkboxes, so quest drops stay unless you tick them.
- **Choose what it applies to:** monsters, chests and objects (including breakables such as urns,
  barrels and jars), Find Item, quest drops (off by default), and plugin rewards (off by default).
- **Plugin rewards** repeats the rolls that other plugins ask for, such as Kill Counter rewards. The extra rolls
  come one frame later, as normal rolls: the items stay on the ground, and a plugin's changes to its own roll (such as
  Kill Counter's removal of "no drop") do not apply to them. Below 1x these rolls are never blocked.
- **Rarity and quality:** multiply the odds of unique, set, rare, magic, superior and broken
  items, from Never to 100x, or Always, and set the chance of ethereal and socketed items. See below.
- **Types:** make helms, runes, charms and other kinds of item more or less likely. See below.
- **Declutter:** set the chance to keep each kind of item, such as potions, scrolls, gold or any
  item code. 100% is normal, 0% never drops. Other items keep their odds.
- The declutter list can have any length. Scroll it with the mouse wheel, the arrows or the handle.
- **Default** button on each page except Log, gray while the page has the default settings. **Common** adds
  the usual clutter to the list.
- **Diagnostics** (Log tab): an optional `drop-log.tsv`, **Save** next to *Snapshot of the settings and counters* for a file with
  the last 50,000 lines at any moment, and the console command `droplog`.

Armor stands and weapon racks are multiplied too. Bookshelves are not yet.

## Rarity, quality, ethereal and sockets

Each rarity and quality setting multiplies the **odds** of one of the game's rolls, so only the two
ends are certain: **Never** (0x) and **Always**. Where the game has no unique or set for an
item, it drops as rare or magic, even on Always. 2x turns "1 in 10" into "2 in 11".

- The game rolls unique, set, rare, magic, superior, then base, and stops at the first success. A
  boost takes from the ones after it, never from the ones before. Base and broken share what is left.
- **Broken** takes from base items. The game only drops broken items where the item level is close
  to the level of the base, so it does nothing elsewhere.
- Magic Find and boss bonuses still count. They apply first.
- **Ethereal** (5% in the game) and **sockets** (33%, base and superior items) are a chance from
  0% to 100%.
- **Never** also covers champions and other drops that are certain to have a rarity. Items that only
  exist as magic or better (rings, amulets, charms, jewels) still drop that way.
- Only the chance changes. The number of affixes and sockets, and the item level, stay as the game
  makes them.
- Rarity and quality affect treasure drops only. Ethereal and sockets skip vendors, gambling and
  the cube.

## Types

One slider for each kind of item, from **Never** through 1.0x to 100x. It changes the **mix** of treasure drops, not
their number: what one type gains, the others lose.

- A multiplier is a weight, not a chance. Where runes are 1 in 100 drops, 10x makes them about 1 in 11.
- Only what a monster or chest can already drop. A boost does not add new items to it.
- **Never** gives another item instead. To get nothing instead, use Declutter.
- Potions, scrolls, arrows and keys have no slider; use Declutter for those.
- Armor stands and weapon racks follow the armor and weapon sliders. A stand only gives armor and a rack only
  weapons, so the other sliders do nothing there. With every type it can give on **Never**, it gives nothing.
- The game itself nearly never lets a weapon rack give a bow, crossbow, staff, wand, orb, club or throwing
  potion, and the sliders keep it that way. It does when a rack has nothing else left.
- Vendors, gambling and the cube are not affected.

## Settings

A change that another program makes to the settings file applies without a restart. With
[Character Profiles](../CharacterProfiles/README.md), each character can have its own settings.

The panel saves them to the plugin's TOML config:

```toml
[multiplier]
extra_tenths = 0      # -10 = 0x, 0 = 1.0x, 5 = 1.5x, 90 = 10.0x
monsters = true
chests = true         # chests and objects
find_item = true
quests = false
plugin_rolls = false  # rolls that other plugins ask for

[rarity]              # extra tenths of odds: -10 = never, 10 = 2.0x, 1000 = always
unique = 0
set = 0
rare = 0
magic = 0
superior = 0
broken = 0
ethereal_percent = 5
sockets_percent = 33

[types]               # extra tenths of weight, as above without "always"
helms = 0
runes = 40            # 5x
gold = -5             # 0.5x

[declutter]
all_healing = 25      # keep 25%
all_scrolls = 0

[diagnostics]
log_rolls = false
```

## Requirements

D2RLoader 1.4.2 or newer. The native hooks are written for D2R 3.4.0 (build 95032). On another
build, a hook whose code does not match stays off and the loader log says which.
