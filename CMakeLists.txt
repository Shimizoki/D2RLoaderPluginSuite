# Builds every plugin in plugins/ with the shared code in common/.
#   cmake --preset msvc
#   cmake --build --preset release                      (add --target tz_tweaks for only one plugin)
#   ctest --preset release
cmake_minimum_required(VERSION 3.29)
project(ShimizokiPlugins LANGUAGES CXX RC)

set(D2RL_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../PluginSDK/SDK-0.6.0" CACHE PATH "D2RLoader Plugin SDK folder")
option(BUILD_TESTING "Build the tests" ON)
set(D2RLPLUGIN_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(D2RLPLUGIN_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(BUILD_TESTING)
	enable_testing()
endif()

add_subdirectory("${D2RL_SDK_DIR}" sdk)
add_subdirectory(common)

# Writes build/config/<id>.toml from tools/default_config.cpp of the plugin, for package.ps1.
function(shimizoki_default_config plugin id)
	add_executable(${plugin}_config tools/default_config.cpp)
	target_link_libraries(${plugin}_config PRIVATE shimizoki_build)
	target_include_directories(${plugin}_config PRIVATE "${ShimizokiPlugins_SOURCE_DIR}/common/config_writer" src)
	add_custom_target(${plugin}_config_file ALL COMMAND ${plugin}_config "${ShimizokiPlugins_BINARY_DIR}/config/${id}.toml" VERBATIM)
endfunction()

add_subdirectory(plugins)
