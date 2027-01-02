project(ShimizokiGamblingTweaks VERSION 0.1.0 LANGUAGES CXX RC)

add_library(gambling_tweaks SHARED
	src/gamble.cpp
	src/panel.cpp
	src/plugin.cpp
	src/plugin.rc
)
target_link_libraries(gambling_tweaks PRIVATE shimizoki_build d2rl_plugin d2rl_ui d2rl_validate)
target_compile_definitions(gambling_tweaks PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:GAMBLE_VERSION=\"${PROJECT_VERSION}\">")
set_target_properties(gambling_tweaks PROPERTIES OUTPUT_NAME "d2rl-shimizoki-gambling-tweaks")

if(BUILD_TESTING)
	add_executable(gambling_test tests/gambling_test.cpp)
	target_link_libraries(gambling_test PRIVATE shimizoki_build)
	add_test(NAME gambling-tweaks.model COMMAND gambling_test)
endif()

shimizoki_default_config(gambling_tweaks shimizoki-gambling-tweaks)
