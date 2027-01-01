# Gambling Tweaks

Change what gambling gives and costs. Open the panel with the console command `gamble`, or set a key in D2RLoader
Controls.

## Settings

| Tab | Setting | What it does | The game |
|---|---|---|---|
| Odds | Unique, Set, Rare | chance of a gambled item; the rest is magic | 0.05%, 0.1%, 10% |
| Odds | Only bought uniques count | a unique you only saw on the gamble screen can drop again later in the game | off |
| Odds | Uses Magic Find | your Magic Find raises the three chances, with the same reduction as for drops | off |
| Odds | Item level, lowest and highest | -99 to +99, counted from your own; the result stays between 1 and 99 | -5 to +4 |
| Price | Equipment; Rings, amulets, jewels, charms | percent of the game's price | 100% |
| Price | At level 1, At level 99 | a second percent that changes evenly with your level | 100% |
| Items | Exceptional, Elite | Never, 0.1x to 100x, Always: weight of that version against the other two | 1.0x |
| Items | Chance of sockets | a gambled item can get sockets, as many as the game allows for it | 0% |
| Pool | one switch per item type, and jewels and charms | adds those items to gambling | off |

A setting at the game's value leaves the game alone. Settings are in the plugin's config file. Under `[pool]`,
`codes = ["xxx"]` adds single items by their code.

Exceptional and Elite multiply odds, not chances: the share of that version is multiplied, and the three shares are
made 100% again. With 48% normal, 47% exceptional and 5% elite, 2x Elite gives about 45 / 45 / 10, and 2x
Exceptional about 33 / 64 / 3. A version that an item cannot have yet stays impossible, with Always too. With both on Always, an item is elite if
it can be, otherwise exceptional.

**Annihilus and Torch** (Pool tab, off by default): item level stops at 99, but these two need 110. With the switch
on, a gambled small or large charm that rolls level 99 and unique gets level 110. So your level and the highest offset
must reach 99. Charms must be in the pool, and the Unique chance sets how often (the game: 0.05%). The game's own rules for uniques still apply, such as carrying only one. The game counts a unique that only appeared on the gamble screen as dropped. The plugin takes that back for
these two when the screen is filled again and you did not buy the charm. One that already dropped stays dropped.
In multiplayer only the host's purchases are seen, so another player's charm could be made a second time.

**Only bought uniques count**: the game records a unique when it makes it, also on the gamble screen, and makes no
second one in that game. With the switch on, the record is taken back when the screen is filled again and you did not
buy the item. The Annihilus and Torch switch does this for its two charms on its own. If you buy one of two uniques
with the same base item from one screen, both stay recorded.

## When changes apply

- Price: at once.
- Odds and item level: to items that appear on the gamble screen from then on. Buying gives the item that is on the
  screen, so close and reopen the screen.
- Sockets: to items you buy from then on. They are added when the item is in your inventory, so the screen does not
  show them.
- Pool, exceptional and elite: the next time you open the gamble screen.

## Also

A grimoire can show `CHAT` where `(Warlock Only)` belongs, because of the game. The plugin corrects that line.

Each time the gamble screen fills, `gambling.log` says how many items of it are exceptional or elite, and it has a line for each item you buy.

## Limits

- An item with no set or unique version cannot be one, so those chances are lower than the setting.
- The item level settings do not change the exceptional and elite chances. The game rolls those with its own item
  level, from 5 below to 4 above yours.
- Jewels and charms are never exceptional or elite. A charm that would be rare is magic.
- Under `codes`, an item needs a normal, exceptional and elite version (jewels and charms excepted), because the
  game crashes without one.
- The player of this computer counts for levels and Magic Find. In multiplayer, the host's settings apply and the
  other players are not handled. Not tested in multiplayer. Turning off a pool switch while another player has
  the gamble screen open could crash the game when they buy.
- Adding items, exceptional and elite need D2R 3.4.0 build 95032. On another build they do nothing.
- The panel is in English only.

## Requirements

- D2RLoader 1.4.2 or newer.
- D2R 3.4.0 (build 95032).
