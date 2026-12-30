# bytee::runtime_physics — connects a scene to a BytePhysics world. The program links the implementation
# (bytee::physics_jolt).
add_library(bytee_runtime_physics STATIC src/scene_physics.cpp)
add_library(bytee::runtime_physics ALIAS bytee_runtime_physics)
target_include_directories(bytee_runtime_physics PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(bytee_runtime_physics PUBLIC cxx_std_23)
target_link_libraries(bytee_runtime_physics PUBLIC bytee::runtime_scene bytee::physics)
bytee_runtime_configure_target(bytee_runtime_physics)
