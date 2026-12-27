add_library(d2rl_ui STATIC
	act_tabs.cpp
	button.cpp
	checkbox.cpp
	confirm.cpp
	dropdown.cpp
	dropdown_scrollbar.cpp
	frame.cpp
	icon_button.cpp
	label.cpp
	mouse.cpp
	panel_group.cpp
	placeable.cpp
	scroll_bar.cpp
	settings_menu.cpp
	slider.cpp
	sort_arrows.cpp
	tabs.cpp
	ui.cpp
	window.cpp
)
target_link_libraries(d2rl_ui PUBLIC D2RLPlugin::D2RLPlugin user32)
target_include_directories(d2rl_ui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_features(d2rl_ui PUBLIC cxx_std_20)
target_link_libraries(d2rl_ui PRIVATE shimizoki_build)
