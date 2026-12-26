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
add_subdirectory(plugins)
