project(ShimizokiCharacterProfiles VERSION 0.1.0 LANGUAGES CXX RC)

add_library(character_profiles SHARED
	src/panel.cpp
	src/plugin.cpp
	src/plugin.rc
	src/profiles.cpp
)
target_link_libraries(character_profiles PRIVATE shimizoki_build d2rl_data d2rl_plugin d2rl_ui d2rl_validate)
target_compile_definitions(character_profiles PRIVATE NOMINMAX "$<$<COMPILE_LANGUAGE:CXX>:PROFILES_VERSION=\"${PROJECT_VERSION}\">")
set_target_properties(character_profiles PROPERTIES OUTPUT_NAME "d2rl-shimizoki-character-profiles")

if(BUILD_TESTING)
	add_executable(profiles_test tests/profiles_test.cpp)
	target_link_libraries(profiles_test PRIVATE shimizoki_build)
	add_test(NAME character-profiles.files COMMAND profiles_test)
endif()
