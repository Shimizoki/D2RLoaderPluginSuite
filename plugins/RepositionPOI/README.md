# Reposition POI

Put town NPCs, portals and your spawn point where you want them.

Open the panel with **K** (rebindable in D2RLoader Controls) or the console command `poi`.

## Features

- Move the NPCs of all five towns. Scroll a town's list with the mouse wheel, the arrows or the handle.
- Move where town portals arrive, where you enter each town, and Anya's red portal.
- Set X and Y with sliders, or press **Here** to use your character's position.
- Turn wandering off for NPCs that walk.
- Each thing can be on your position or on the game's own.
- Settings are saved, and positions are measured from the stash so they work with every town layout.

Changes show in games that you host.

## Settings

A change that another program makes to the settings file applies without a restart. With
[Character Profiles](../CharacterProfiles/README.md), each character can have its own settings.

The panel writes the plugin's config file. One section per thing:

```toml
[akara]
custom_position = true
x = -3     # higher is down and to the right on screen
y = 1      # higher is down and to the left
wander = false
```

## Requirements

D2RLoader 1.4.2 or newer. Written for D2R 3.4.0 (build 95032). On a build whose code does not
match, the affected moves stay off.
