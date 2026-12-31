# Experience Tweaks

Change how fast you level. Open the panel with the console command `xp`, or set a key in D2RLoader Controls.

The panel has an XP tab and a Logs tab. The XP tab has the multiplier, and three **Edit** buttons: one for the
falloff by your level, and one each for lower and higher monsters. The last two open the same monster level panel
on that side. Both panels have the curve on top and a table of the resulting XP below. The monster
level panel has a Lower and a Higher tab, and one table for both.

The max level comes from the game's `Experience` table, so a mod can change it.

Changes apply from the next kill. No restart is needed.

## Settings

A change that another program makes to the settings file applies without a restart. With
[Character Profiles](../CharacterProfiles/README.md), each character can have its own settings.

- **Experience:** 0x to 10.0x of the XP of each kill.
- **Falloff by your level:** the share of XP a high level character keeps.

  | Curve | What it does | Settings |
  |---|---|---|
  | Vanilla | the game's own table | |
  | None | full XP at every level | |
  | Linear | the same drop at each level | start level, XP kept from 98 -> 99 |
  | Exponential | a bent curve | start level, XP kept from 98 -> 99, curve shape (early or late) |
  | Ease In/Out | gentle at both ends | start level, XP kept from 98 -> 99, sharpness of the middle |

- **Falloff by monster level:** a curve each, by the difference between your level and the monster's.
  Set the difference where the falloff starts, where it ends, and the XP kept there. Monsters further away keep
  that share. Each has the same curves as the level falloff. Vanilla is the game: full XP within 5 levels, then
  81%, 62%, 43%, 24%, and 5% from 10 levels away. From level 25, monsters above you keep your level divided by theirs.

A level-up such as `70 -> 71` is the XP that a level 70 character earns towards level 71. The falloff starts
at the first level-up with less than 100%, and ends with the last level-up (`98 -> 99` in the normal game).

## Limits

- In a party, XP is set for the level of the player who gets the kill. Members at other levels get somewhat
  different results than the settings say.
- The settings of the host apply.
- The vanilla level difference penalty comes from community documentation. If it is wrong, only settings
  other than Vanilla are affected.
