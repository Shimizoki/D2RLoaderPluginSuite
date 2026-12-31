# Character Profiles

Own plugin settings for each character. For example double drops on your main character, and none on a challenge
character.

## Use

Open the window from I Hate TOMLs, or with the console command `profiles`. You can also set a key in D2RLoader
Controls.

1. Join a game with the character.
2. Turn on **Own settings for this character**.
3. Change settings in each plugin as usual. Only what you change is kept for this character.

Characters without their own settings use the normal ones. Changes that you make while you play them, or outside a
game, change the normal settings. **Reset** forgets the changes of a character. Turning its own settings off keeps
them for later.

## Which plugins

A plugin that says it loads a changed settings file is on by default. Drop Tweaks, Experience Tweaks, Kill Counter,
Reposition POI and Terror Zone Tweaks do, in versions that come with this one or are newer.

Other settings files are listed too, and are off until you turn them on. A plugin that only reads its settings at
startup keeps the normal ones, and a change that you make in it while you play a character with own settings can end
up in the normal settings. Files with `[[...]]` tables or multi-line strings are not supported.

## For plugin authors

To be on by default, a plugin loads its settings again when another program changes them, and then says so:

1. Keep the settings in `<plugin id>.toml` in the `config` folder.
2. Register a config changed listener, and apply changes whose cause is `External`.
3. After that works, publish the service `config-hot-reload`, version 1. Its table is two `uint32_t`: the size of the
   table (8), then the version (1). It has no functions.

[`common/d2rl_plugin/config_watch.hpp`](../../common/d2rl_plugin/config_watch.hpp) has this already written. It is one
header that needs only the Plugin SDK. Copy it into your plugin and call this once at load, with your own function that
reads the settings:

```cpp
d2rl_plugin::WatchConfig(context, [](const D2RL::PluginContext* context) { LoadSettings(context); });
```

It registers the listener and publishes the service. The project is under the [MIT license](../../LICENSE).

You do not need an ID from us: D2RLoader files the service under the ID of the plugin that publishes it.

## Limits

- A change reaches a plugin up to half a second after you join, so what the game decides in that moment uses the
  normal settings.
- Only the settings file of a plugin is per character, not other files that it keeps.
- The profile follows the character name.
- If the game closes or crashes while you play a character with own settings, those settings stay in the files until
  Character Profiles loads again. Before you remove or switch off the plugin, start the game once with it.
- After such a crash, do not edit the settings files by hand before the next start. The edit would go into the
  character's settings.

## Files

In `d2rloader\plugin-data\<mod>\shimizoki-character-profiles\`: `profiles\<character>\` holds the differences.
While you play such a character, its settings are in the `config` folder and the normal ones in `bases\`. They are
put back when you leave the game, or at the next start after a crash.
