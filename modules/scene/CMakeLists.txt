# bytee::runtime_scene — the scene: a ByteECS world whose entities have places, parents and children.
add_library(bytee_runtime_scene STATIC src/hierarchy.cpp src/scene.cpp)
add_library(bytee::runtime_scene ALIAS bytee_runtime_scene)
target_include_directories(bytee_runtime_scene PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(bytee_runtime_scene PUBLIC cxx_std_23)
target_link_libraries(bytee_runtime_scene PUBLIC bytee::runtime_base bytee::ecs bytee::math)
bytee_runtime_configure_target(bytee_runtime_scene)
