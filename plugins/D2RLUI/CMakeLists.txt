project(ShimizokiD2rlUi VERSION 0.2.0 LANGUAGES CXX RC)

add_library(d2rlui_plugin SHARED
	src/plugin.cpp
	src/plugin.rc
	src/guide.cpp
	src/pages/apply.cpp
	src/pages/buttons.cpp
	src/pages/index.cpp
	src/pages/inputs.cpp
	src/pages/lists.cpp
	src/pages/panels.cpp
	src/pages/start.cpp
	src/pages/text.cpp
	src/samples/hello_panel.cpp
	src/samples/panel_shell.cpp
	src/samples/windows.cpp
)
target_link_libraries(d2rlui_plugin PRIVATE shimizoki_build d2rl_data d2rl_ui)
set_target_properties(d2rlui_plugin PROPERTIES OUTPUT_NAME "d2rl-shimizoki-d2rlui")

# plugin.rc embeds the sources that the pages show, so it is built again when one of them changes.
set_source_files_properties(src/plugin.rc PROPERTIES OBJECT_DEPENDS
	"${CMAKE_CURRENT_SOURCE_DIR}/src/guide.cpp;${CMAKE_CURRENT_SOURCE_DIR}/src/pages/apply.cpp;${CMAKE_CURRENT_SOURCE_DIR}/src/pages/buttons.cpp;${CMAKE_CURRENT_SOURCE_DIR}/src/pages/inputs.cpp;${CMAKE_CURRENT_SOURCE_DIR}/src/pages/lists.cpp;${CMAKE_CURRENT_SOURCE_DIR}/src/pages/panels.cpp;${CMAKE_CURRENT_SOURCE_DIR}/src/pages/text.cpp;${CMAKE_CURRENT_SOURCE_DIR}/src/samples/panel_shell.cpp;${CMAKE_CURRENT_SOURCE_DIR}/src/samples/hello_panel.cpp;${CMAKE_CURRENT_SOURCE_DIR}/src/plugin.cpp")

if(BUILD_TESTING)
	add_executable(d2rlui_snippet_test tests/snippet_test.cpp)
	target_link_libraries(d2rlui_snippet_test PRIVATE shimizoki_build)
	target_compile_definitions(d2rlui_snippet_test PRIVATE "SOURCE_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/src\"")
	add_test(NAME d2rlui.snippets COMMAND d2rlui_snippet_test)
endif()
