# bytee::runtime_render — connects a scene to ByteRender.
add_library(bytee_runtime_render STATIC src/light.cpp src/scene_render.cpp)
add_library(bytee::runtime_render ALIAS bytee_runtime_render)
target_include_directories(bytee_runtime_render PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(bytee_runtime_render PUBLIC cxx_std_23)
target_link_libraries(bytee_runtime_render PUBLIC bytee::runtime_scene bytee::render)
bytee_runtime_configure_target(bytee_runtime_render)
