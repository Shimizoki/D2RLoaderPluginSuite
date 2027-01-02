#include "settings.hpp"

#include <config_writer.hpp>

int main(int argc, char** argv) { return config_writer::Write(argc, argv, settings::Format(settings::Defaults())); }
