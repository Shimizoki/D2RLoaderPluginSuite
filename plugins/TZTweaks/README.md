# Terror Zone Tweaks

Pick the terror zone you want, from an in-game panel.

Open the panel with **J** (rebindable in D2RLoader Controls) or the console command `tztweaks`.

## Features

- Choose the current terror zone. With **Force zone** on, it stays.
- **Level cap** for the chosen zone (1 to 99, or the game default).
- **Zone length** from 1 to 120 minutes, or the game's own rotation.
- **Allowed Zones** panel: turn zones off, and another zone replaces them. Shows expected monster
  levels per zone. Scroll the list with the mouse wheel, the arrows or the handle.
- Apply, Default and Discard buttons, with a question before unapplied changes are lost.
- Reads the zones from the game or mod files, so modded zones work.

## Settings

A change that another program makes to the settings file applies without a restart. With
[Character Profiles](../CharacterProfiles/README.md), each character can have its own settings.

The panel writes the plugin's config file:

```toml
force_zone = false
zone = "Act4-ChaosSanctuary"
max_level = 0          # 0 = game default
disabled_zones = ""    # zone ids with commas
zone_minutes = 0       # 0 = game rotation
```

## Requirements

D2RLoader 1.4.2 or newer. Tested behavior is for D2R 3.4.0 (build 95032).
