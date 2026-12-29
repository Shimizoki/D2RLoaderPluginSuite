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
	form.cpp
	frame.cpp
	game_art.cpp
	icon_button.cpp
	label.cpp
	list.cpp
	mouse.cpp
	panel_group.cpp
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
	tabs.cpp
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
endif()
