add_library(d2rl_ui STATIC
	act_tabs.cpp
	border_art.cpp
	border_sprites.cpp
	button.cpp
	button_art.cpp
	card_art.cpp
	checkbox.cpp
	confirm.cpp
	dropdown.cpp
	dropdown_scrollbar.cpp
	footer.cpp
	form.cpp
	frame.cpp
	game_art.cpp
	heading.cpp
	icon_button.cpp
	label.cpp
	list.cpp
	mouse.cpp
	panel_group.cpp
	picture.cpp
	placeable.cpp
	scroll_area.cpp
	scroll_bar.cpp
	scroll_input.cpp
	shell.cpp
	settings_menu.cpp
	slider.cpp
	sort_arrows.cpp
	tab_art.cpp
	tab_list.cpp
	bumpers.cpp
	tab_sprites.cpp
	table.cpp
	text_area.cpp
	text_input.cpp
	ui.cpp
	window.cpp
)
target_link_libraries(d2rl_ui PUBLIC D2RLPlugin::D2RLPlugin user32)
target_include_directories(d2rl_ui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_features(d2rl_ui PUBLIC cxx_std_20)
target_link_libraries(d2rl_ui PRIVATE shimizoki_build)

if(BUILD_TESTING)
	add_executable(card_build_test tests/card_build_test.cpp)
	target_link_libraries(card_build_test PRIVATE shimizoki_build)
	target_include_directories(card_build_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
	add_test(NAME d2rl-ui.card-build COMMAND card_build_test)

	add_executable(input_art_test tests/input_art_test.cpp)
	target_link_libraries(input_art_test PRIVATE shimizoki_build)
	target_include_directories(input_art_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
	add_test(NAME d2rl-ui.input-art COMMAND input_art_test)

	add_executable(text_model_test tests/text_model_test.cpp)
	target_link_libraries(text_model_test PRIVATE shimizoki_build)
	target_include_directories(text_model_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
	add_test(NAME d2rl-ui.text-model COMMAND text_model_test)

	add_executable(footer_test tests/footer_test.cpp)
	target_link_libraries(footer_test PRIVATE shimizoki_build)
	target_include_directories(footer_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
	add_test(NAME d2rl-ui.footer COMMAND footer_test)
endif()
