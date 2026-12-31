# bytee::runtime_skinning — the animated characters of a scene, drawn. The one place where the connections to
# ByteAnimation and ByteRender meet.
add_library(bytee_runtime_skinning STATIC src/scene_skinning.cpp)
add_library(bytee::runtime_skinning ALIAS bytee_runtime_skinning)
target_include_directories(bytee_runtime_skinning PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(bytee_runtime_skinning PUBLIC cxx_std_23)
target_link_libraries(bytee_runtime_skinning PUBLIC bytee::runtime_anim bytee::runtime_render)
bytee_runtime_configure_target(bytee_runtime_skinning)
