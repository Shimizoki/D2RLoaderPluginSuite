# How a plugin works with D2RLoader, outside of the UI. Only headers.
add_library(d2rl_plugin INTERFACE)
target_link_libraries(d2rl_plugin INTERFACE D2RLPlugin::D2RLPlugin)
target_include_directories(d2rl_plugin INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_features(d2rl_plugin INTERFACE cxx_std_20)
