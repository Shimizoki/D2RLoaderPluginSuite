project(ShimizokiKillCounter VERSION 0.2.0 LANGUAGES CXX RC)

add_library(kill_counter SHARED
	src/panel.cpp
	src/plugin.cpp
	src/plugin.rc
	src/rewards.cpp
	src/tracker.cpp
)
target_link_libraries(kill_counter PRIVATE shimizoki_build d2rl_data d2rl_plugin d2rl_ui d2rl_validate)
target_compile_definitions(kill_counter PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN "$<$<COMPILE_LANGUAGE:CXX>:KC_VERSION=\"${PROJECT_VERSION}\">")
set_target_properties(kill_counter PROPERTIES OUTPUT_NAME "d2rl-shimizoki-kill-counter")

if(BUILD_TESTING)
	add_executable(kill_counter_test tests/model_test.cpp)
	target_link_libraries(kill_counter_test PRIVATE shimizoki_build d2rl_data)
	add_test(NAME kill-counter.model COMMAND kill_counter_test)
endif()

shimizoki_default_config(kill_counter shimizoki-kill-counter)
