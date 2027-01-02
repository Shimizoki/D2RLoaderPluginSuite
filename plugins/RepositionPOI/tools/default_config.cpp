#include "poi.hpp"

#include <config_writer.hpp>

int main(int argc, char** argv) { return config_writer::Write(argc, argv, poi::Format(poi::Defaults())); }
