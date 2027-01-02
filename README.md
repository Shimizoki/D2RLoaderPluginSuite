# Shimizoki plugins

Plugins for Diablo II: Resurrected, built on the D2RLoader Plugin SDK.

| Plugin | What it does | Panel key | Console |
|---|---|---|---|
| [Drop Tweaks](plugins/DropTweaks/README.md) | drop multiplier, rarity odds and a declutter list | L | `drops` |
| [Experience Tweaks](plugins/ExperienceTweaks/README.md) | XP multiplier, and XP falloff curves by your level and by monster level | none | `xp` |
| [Gambling Tweaks](plugins/GamblingTweaks/README.md) | gambling rarity, price, item level, sockets and more items | none | `gamble` |
| [Kill Counter](plugins/KillCounter/README.md) | counts kills and deaths and gives rewards; a rewrite of Monster Kill Counter | none | `killcounter` |
| [Reposition POI](plugins/RepositionPOI/README.md) | moves town NPCs, portals and the spawn point | K | `poi` |
| [Terror Zone Tweaks](plugins/TZTweaks/README.md) | picks the terror zone, its level cap, length and rotation | J | `tztweaks` |
| [Fast Load](plugins/FastLoad/README.md) | no VSync wait or frame rate cap while a loading screen shows | none | none |
| [Character Profiles](plugins/CharacterProfiles/README.md) | own plugin settings for each character | none | `profiles` |
| [D2RLUI](plugins/D2RLUI/README.md) | developer reference of `d2rl_ui`, not released | U | `d2rlui` |

Keys can be changed in D2RLoader Controls. All are under **Shimizoki Suite**.

With **I Hate TOMLs** installed, the gear of a plugin in its menu opens the plugin's own panel.

## Requirements

- D2RLoader 1.4.2 or newer.
- D2R 3.4.0 (build 95032). Parts that use game addresses are tied to this build.
- To build: Windows, Visual Studio 2022, CMake 3.29 or newer, and the D2RLoader Plugin SDK 0.6.0 in
  `../PluginSDK/SDK-0.6.0/` (or set `D2RL_SDK_DIR`).

## Build and test

```powershell
cmake --preset msvc
```

```powershell
cmake --build --preset release
```

```powershell
ctest --preset release
```

## Install

Close the game, then install a built plugin into a mod:

```powershell
.\install.ps1 DropTweaks
```

Each plugin also has its own `install.ps1`, which the one above runs:

```powershell
.\plugins\DropTweaks\install.ps1
```

| Parameter | Default | Meaning |
|---|---|---|
| `-Mod` | `Test` | the mod to install into, under `mods\` |
| `-GameDir` | `C:\Program Files (x86)\Diablo II Resurrected` | the game folder |

The mod must already have a `d2rloader\plugins` folder. Saved settings are not touched.

## Releases

`package.ps1` builds, tests and zips each released plugin into `dist/<Plugin>-v<version>.zip`. A zip is extracted into the
`d2rloader` folder of a mod. The version is the one in the plugin's `CMakeLists.txt`.

A plugin with settings has its default `config/<id>.toml` in the zip, written by the build from the plugin's code
(`tools/default_config.cpp`). Extracting a newer zip over an older install offers to replace that file: keep yours to
keep your settings.

```powershell
.\package.ps1
```

With the GitHub CLI logged in, `-Publish` also makes a GitHub release with the tag `<Plugin>-v<version>` for each
plugin. D2RLUI is not released.

```powershell
.\package.ps1 -Publish
```

## Layout

| Folder | Contents |
|---|---|
| `plugins/` | one folder for each plugin |
| `common/d2rl_ui` | panels and controls that look like the game's own |
| `common/d2rl_data` | reading of game data tables |
| `common/d2rl_plugin` | reloading a changed settings file; [`config_watch.hpp`](common/d2rl_plugin/config_watch.hpp) is also for other authors, see [Character Profiles](plugins/CharacterProfiles/README.md#for-plugin-authors) |
| `common/d2rl_validate` | checks for what a plugin needs from the loader and the game |
| `common/tests` | tests of the shared code |

## License

MIT, see [LICENSE](LICENSE). Code from other projects is listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
