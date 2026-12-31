# The code that the plugins share. Include it as <d2rl_ui/...>, <d2rl_data/...>, <d2rl_plugin/...> and <d2rl_validate/...>.

# The compiler options for every target in this repository.
add_library(shimizoki_build INTERFACE)
target_compile_features(shimizoki_build INTERFACE cxx_std_20)
target_compile_options(shimizoki_build INTERFACE "$<$<COMPILE_LANGUAGE:CXX>:/W4;/permissive-;/EHsc;/utf-8>")

add_subdirectory(d2rl_data)
add_subdirectory(d2rl_plugin)
add_subdirectory(d2rl_ui)
add_subdirectory(d2rl_validate)

if(BUILD_TESTING)
	add_executable(ui_test tests/ui_test.cpp)
	target_link_libraries(ui_test PRIVATE shimizoki_build d2rl_ui)
	add_test(NAME common.ui COMMAND ui_test)

	add_executable(sprite_test tests/sprite_test.cpp)
	target_link_libraries(sprite_test PRIVATE shimizoki_build d2rl_ui)
	add_test(NAME common.sprite COMMAND sprite_test)

	add_executable(frame_test tests/frame_test.cpp)
	target_link_libraries(frame_test PRIVATE shimizoki_build d2rl_ui)
	add_test(NAME common.frame COMMAND frame_test)

	add_executable(tab_test tests/tab_test.cpp)
	target_link_libraries(tab_test PRIVATE shimizoki_build d2rl_ui)
	add_test(NAME common.tab COMMAND tab_test)

	add_executable(art_snapshot_test tests/art_snapshot_test.cpp)
	target_link_libraries(art_snapshot_test PRIVATE shimizoki_build d2rl_ui)
	add_test(NAME common.art-snapshot COMMAND art_snapshot_test)

	add_executable(validate_test tests/validate_test.cpp)
	target_link_libraries(validate_test PRIVATE shimizoki_build d2rl_data d2rl_validate)
	add_test(NAME common.validate COMMAND validate_test)

	add_executable(strings_test tests/strings_test.cpp)
	target_link_libraries(strings_test PRIVATE shimizoki_build d2rl_ui)
	target_compile_definitions(strings_test PRIVATE "PLUGINS_DIR=\"${PROJECT_SOURCE_DIR}/plugins\"")
	add_test(NAME common.strings COMMAND strings_test)
endif()
