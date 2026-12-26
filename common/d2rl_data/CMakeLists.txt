# Readers for the data files of the game. Only headers, and no need for the SDK.
add_library(d2rl_data INTERFACE)
target_include_directories(d2rl_data INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_features(d2rl_data INTERFACE cxx_std_20)
