project(ShimizokiExperienceTweaks VERSION 0.2.0 LANGUAGES CXX RC)

add_library(experience_tweaks SHARED
	src/kills.cpp
	src/panel.cpp
	src/plugin.cpp
	src/plugin.rc
)
target_link_libraries(experience_tweaks PRIVATE shimizoki_build d2rl_plugin d2rl_ui d2rl_validate)
target_compile_definitions(experience_tweaks PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:XP_VERSION=\"${PROJECT_VERSION}\">")
set_target_properties(experience_tweaks PROPERTIES OUTPUT_NAME "d2rl-shimizoki-experience-tweaks")

if(BUILD_TESTING)
	add_executable(xp_test tests/xp_test.cpp)
	target_link_libraries(xp_test PRIVATE shimizoki_build)
	add_test(NAME experience-tweaks.model COMMAND xp_test)
endif()

shimizoki_default_config(experience_tweaks shimizoki-experience-tweaks)
