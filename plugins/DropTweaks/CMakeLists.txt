project(ShimizokiDropTweaks VERSION 0.5.0 LANGUAGES CXX RC)

add_library(drop_tweaks SHARED
	src/catalog.cpp
	src/hooks.cpp
	src/multiplier.cpp
	src/panel.cpp
	src/plugin.cpp
	src/plugin.rc
	src/report.cpp
	src/trace.cpp
)
target_link_libraries(drop_tweaks PRIVATE shimizoki_build d2rl_plugin d2rl_ui d2rl_validate)
target_compile_definitions(drop_tweaks PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:DROP_VERSION=\"${PROJECT_VERSION}\">")
set_target_properties(drop_tweaks PROPERTIES OUTPUT_NAME "d2rl-shimizoki-drop-tweaks")

if(BUILD_TESTING)
	add_executable(drop_test tests/drop_test.cpp)
	target_link_libraries(drop_test PRIVATE shimizoki_build)
	add_test(NAME drop-tweaks.model COMMAND drop_test)
endif()

shimizoki_default_config(drop_tweaks shimizoki-drop-tweaks)
