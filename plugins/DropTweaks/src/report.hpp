// The file with everything that the plugin saw, and the counters for the console. Any thread.
#pragma once

#include <D2RLPlugin/api.h>

#include <string>

namespace report {

// Starts a new file. Returns its path, or an empty text if that did not work.
auto Open(const D2RL::PluginContext* context) -> std::string;

// Turns file writing on or off. Counters always work.
void SetEnabled(bool enabled);

// One line, with tabs between the fields. The first field is the kind of the line.
void Line(const std::string& text);

void Count(const std::string& what);

// All counters, one per line.
auto Summary() -> std::string;

}
