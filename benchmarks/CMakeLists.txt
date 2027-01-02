add_executable(bytee_runtime_benchmarks main.cpp)
target_link_libraries(bytee_runtime_benchmarks PRIVATE bytee::runtime_jobs bytee::runtime_scene)
bytee_runtime_configure_target(bytee_runtime_benchmarks)

if(TARGET bytee::runtime_physics AND TARGET bytee::physics_jolt)
    add_executable(bytee_runtime_physics_benchmarks physics.cpp)
    target_link_libraries(bytee_runtime_physics_benchmarks PRIVATE bytee::runtime_jobs bytee::runtime_physics
                                                                   bytee::physics_jolt)
    bytee_runtime_configure_target(bytee_runtime_physics_benchmarks)
endif()
