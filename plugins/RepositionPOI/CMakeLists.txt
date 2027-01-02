project(ShimizokiRepositionPOI VERSION 0.2.0 LANGUAGES CXX RC)

add_library(reposition_poi SHARED
	src/arrival.cpp
	src/mover.cpp
	src/plugin.cpp
	src/plugin.rc
	src/poi_panel.cpp
	src/relocate.cpp
)
target_link_libraries(reposition_poi PRIVATE shimizoki_build d2rl_data d2rl_plugin d2rl_ui d2rl_validate)
target_compile_definitions(reposition_poi PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:POI_VERSION=\"${PROJECT_VERSION}\">")
set_target_properties(reposition_poi PROPERTIES OUTPUT_NAME "d2rl-shimizoki-reposition-poi")

if(BUILD_TESTING)
	add_executable(poi_test tests/poi_test.cpp)
	target_link_libraries(poi_test PRIVATE shimizoki_build)
	add_test(NAME reposition-poi.settings COMMAND poi_test)
endif()

shimizoki_default_config(reposition_poi shimizoki-reposition-poi)
