# The game itself knows no window and no GPU: that is how it is tested.
add_library(bytee_runtime_yard STATIC game.cpp robot.cpp)
target_link_libraries(bytee_runtime_yard
    PUBLIC bytee::runtime_jobs bytee::runtime_physics bytee::physics_jolt bytee::runtime_skinning
)
bytee_runtime_configure_target(bytee_runtime_yard)

add_executable(01_yard main.cpp)
target_link_libraries(01_yard PRIVATE bytee_runtime_yard bytee_runtime_sample_common)
bytee_runtime_configure_target(01_yard)

if(BYTEE_RUNTIME_BUILD_TESTS)
    add_executable(bytee_runtime_yard_tests test_game.cpp "${PROJECT_SOURCE_DIR}/tests/main.cpp")
    target_link_libraries(bytee_runtime_yard_tests PRIVATE bytee_runtime_yard bytee_runtime_doctest)
    bytee_runtime_configure_target(bytee_runtime_yard_tests)
    add_test(NAME bytee_runtime_yard_tests COMMAND bytee_runtime_yard_tests)
endif()
