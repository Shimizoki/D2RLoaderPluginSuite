project(ShimizokiSpriteTest VERSION 0.1.0 LANGUAGES CXX RC)

add_library(sprite_test_plugin SHARED
	src/plugin.cpp
	src/plugin.rc
	src/buttons_view.cpp
	src/cards_view.cpp
	src/inputs_view.cpp
	src/footer_view.cpp
	src/frames_view.cpp src/rows_view.cpp src/scroll_view.cpp src/shell_view.cpp src/table_view.cpp src/tabs_view.cpp src/text_view.cpp
)
target_link_libraries(sprite_test_plugin PRIVATE shimizoki_build d2rl_ui)
set_target_properties(sprite_test_plugin PROPERTIES OUTPUT_NAME "d2rl-shimizoki-sprite-test")
