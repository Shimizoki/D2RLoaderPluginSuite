// The terror zones and the area levels from the files of the running game, with the changes of the active mod.
#pragma once

namespace game_data {

// Adds the files to app::Check. Call this once at load.
void AddFiles();

// Makes the zones of the last check available in tz::Data(), or no zones if there is a problem.
void Use();

}
