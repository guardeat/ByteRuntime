# bytee::runtime_anim — connects a scene to ByteAnimation.
add_library(bytee_runtime_anim STATIC src/scene_animation.cpp)
add_library(bytee::runtime_anim ALIAS bytee_runtime_anim)
target_include_directories(bytee_runtime_anim PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(bytee_runtime_anim PUBLIC cxx_std_23)
target_link_libraries(bytee_runtime_anim PUBLIC bytee::runtime_scene bytee::anim)
bytee_runtime_configure_target(bytee_runtime_anim)
