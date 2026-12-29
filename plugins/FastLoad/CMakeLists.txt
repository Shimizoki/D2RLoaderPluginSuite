project(ShimizokiFastLoad VERSION 0.1.0 LANGUAGES CXX RC)

add_library(fast_load SHARED src/plugin.cpp src/plugin.rc src/present.cpp)
target_link_libraries(fast_load PRIVATE shimizoki_build D2RLPlugin::D2RLPlugin d3d12 dxgi)
target_compile_definitions(fast_load PRIVATE NOMINMAX)
set_target_properties(fast_load PROPERTIES OUTPUT_NAME "d2rl-shimizoki-fast-load")

if(BUILD_TESTING)
	add_executable(fastload_test tests/fastload_test.cpp src/present.cpp)
	target_link_libraries(fastload_test PRIVATE shimizoki_build d3d12 dxgi)
	target_compile_definitions(fastload_test PRIVATE NOMINMAX)
	add_test(NAME fast-load.present COMMAND fastload_test)
endif()
