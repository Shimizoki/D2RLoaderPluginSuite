project(ShimizokiTZTweaks VERSION 0.15.0 LANGUAGES CXX RC)

add_library(tz_tweaks SHARED
	src/allowed_zones_panel.cpp
	src/game_data.cpp
	src/panels.cpp
	src/plugin.cpp
	src/plugin.rc
	src/rotation.cpp
	src/settings_panel.cpp
)
target_link_libraries(tz_tweaks PRIVATE shimizoki_build d2rl_data d2rl_plugin d2rl_ui d2rl_validate)
target_compile_definitions(tz_tweaks PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:TZ_VERSION=\"${PROJECT_VERSION}\">")
set_target_properties(tz_tweaks PROPERTIES OUTPUT_NAME "d2rl-shimizoki-tz-tweaks")

if(BUILD_TESTING)
	add_executable(zones_test tests/zones_test.cpp)
	target_link_libraries(zones_test PRIVATE shimizoki_build d2rl_data)
	add_test(NAME tz-tweaks.zones COMMAND zones_test)
endif()

shimizoki_default_config(tz_tweaks shimizoki-tz-tweaks)
