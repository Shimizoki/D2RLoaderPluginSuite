project(ShimizokiLocaleTest VERSION 0.1.0 LANGUAGES CXX RC)

add_library(locale_test_plugin SHARED
	src/plugin.cpp
	src/plugin.rc
)
target_link_libraries(locale_test_plugin PRIVATE shimizoki_build d2rl_ui)
set_target_properties(locale_test_plugin PROPERTIES OUTPUT_NAME "d2rl-shimizoki-locale-test")
