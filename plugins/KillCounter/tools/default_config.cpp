#include "default_config.hpp"

#include <config_writer.hpp>

int main(int argc, char** argv) { return config_writer::Write(argc, argv, kc::DefaultConfig); }
