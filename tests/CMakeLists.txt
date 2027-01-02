bytee_runtime_fetch_doctest()

# One test executable per library, each linking only what it tests; one ctest entry per test file (doctest's
# source file filter), so ctest reports and runs them separately.
function(bytee_runtime_add_test_executable name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES")
    add_executable(${name} main.cpp ${arg_SOURCES})
    target_include_directories(${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(${name} PRIVATE bytee_runtime_doctest ${arg_LIBRARIES})
    bytee_runtime_configure_target(${name})
    foreach(source IN LISTS arg_SOURCES)
        # scene/test_scene.cpp -> <name>.scene.test_scene
        string(REGEX REPLACE "\\.cpp$" "" stem "${source}")
        string(REPLACE "/" "." stem "${stem}")
        get_filename_component(file "${source}" NAME) # alone: compilers write the directories with / or \\
        add_test(NAME ${name}.${stem} COMMAND ${name} "--source-file=*${file}")
        # A filter that selects nothing would pass silently.
        set_tests_properties(${name}.${stem} PROPERTIES FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
    endforeach()
endfunction()

bytee_runtime_add_test_executable(bytee_runtime_base_tests
    SOURCES test_config.cpp test_config_disabled.cpp test_dependencies.cpp test_error.cpp
    LIBRARIES bytee::runtime_base bytee::ecs bytee::math
)

bytee_runtime_add_test_executable(bytee_runtime_jobs_tests
    SOURCES jobs/test_job_pool.cpp
    LIBRARIES bytee::runtime_jobs bytee::ecs
)

bytee_runtime_add_test_executable(bytee_runtime_scene_tests
    SOURCES scene/test_copy.cpp scene/test_hierarchy.cpp scene/test_scene.cpp scene/test_update.cpp
    LIBRARIES bytee::runtime_scene
)

# The physics connection: exact answers from the scripted implementation, real movement from Jolt.
if(TARGET bytee::runtime_physics)
    bytee_runtime_add_test_executable(bytee_runtime_physics_tests
        SOURCES physics/test_scene_physics.cpp
        LIBRARIES bytee::runtime_physics bytee::physics_scripted
    )
    if(TARGET bytee::physics_jolt)
        bytee_runtime_add_test_executable(bytee_runtime_physics_jolt_tests
            SOURCES physics/test_scene_physics_jolt.cpp
            LIBRARIES bytee::runtime_jobs bytee::runtime_physics bytee::physics_jolt
        )
    endif()
endif()

if(TARGET bytee::runtime_anim)
    bytee_runtime_add_test_executable(bytee_runtime_anim_tests
        SOURCES anim/test_scene_animation.cpp
        LIBRARIES bytee::runtime_jobs bytee::runtime_anim
    )
endif()

# What the frame holds: no GPU.
if(TARGET bytee::runtime_render)
    bytee_runtime_add_test_executable(bytee_runtime_render_tests
        SOURCES render/test_light.cpp render/test_scene_render.cpp
        LIBRARIES bytee::runtime_render
    )
endif()
if(TARGET bytee::runtime_skinning)
    bytee_runtime_add_test_executable(bytee_runtime_skinning_tests
        SOURCES skinning/test_scene_skinning.cpp
        LIBRARIES bytee::runtime_skinning
    )
endif()

# Allocation tests replace the global operator new (allocation/counting_allocator.cpp), so they are a program of their
# own; the replacement is added outside the per-file ctest entries.
bytee_runtime_add_test_executable(bytee_runtime_allocation_tests
    SOURCES allocation/test_job_allocations.cpp allocation/test_scene_allocations.cpp
    LIBRARIES bytee::runtime_jobs bytee::runtime_scene
)
target_sources(bytee_runtime_allocation_tests PRIVATE allocation/counting_allocator.cpp)
if(TARGET bytee::runtime_physics AND TARGET bytee::runtime_anim)
    bytee_runtime_add_test_executable(bytee_runtime_connection_allocation_tests
        SOURCES allocation/test_connection_allocations.cpp
        LIBRARIES bytee::runtime_physics bytee::physics_scripted bytee::runtime_anim
    )
    target_sources(bytee_runtime_connection_allocation_tests PRIVATE allocation/counting_allocator.cpp)
endif()
if(TARGET bytee::runtime_skinning)
    bytee_runtime_add_test_executable(bytee_runtime_render_allocation_tests
        SOURCES allocation/test_render_allocations.cpp
        LIBRARIES bytee::runtime_skinning
    )
    target_sources(bytee_runtime_render_allocation_tests PRIVATE allocation/counting_allocator.cpp)
endif()

# Death tests: one program runs the case named by its argument, which must abort with the expected report. One ctest
# entry per case.
set(death_sources death/main.cpp death/assert_failure.cpp death/jobs_misuse.cpp death/scene_misuse.cpp)
set(death_libraries bytee::runtime_jobs)
set(death_definitions)
if(TARGET bytee::runtime_physics)
    list(APPEND death_sources death/physics_misuse.cpp)
    list(APPEND death_libraries bytee::runtime_physics bytee::physics_scripted)
    list(APPEND death_definitions BYTEE_RUNTIME_TEST_PHYSICS)
endif()
if(TARGET bytee::runtime_anim)
    list(APPEND death_sources death/animation_misuse.cpp)
    list(APPEND death_libraries bytee::runtime_anim)
    list(APPEND death_definitions BYTEE_RUNTIME_TEST_ANIM)
endif()
if(TARGET bytee::runtime_render)
    list(APPEND death_sources death/render_misuse.cpp)
    list(APPEND death_libraries bytee::runtime_render)
    list(APPEND death_definitions BYTEE_RUNTIME_TEST_RENDER)
endif()
if(TARGET bytee::runtime_skinning)
    list(APPEND death_sources death/skinning_misuse.cpp)
    # It brings these; named twice, the linker warns.
    list(REMOVE_ITEM death_libraries bytee::runtime_anim bytee::runtime_render)
    list(APPEND death_libraries bytee::runtime_skinning)
    list(APPEND death_definitions BYTEE_RUNTIME_TEST_SKINNING)
else()
    list(APPEND death_libraries bytee::runtime_scene)
endif()
add_executable(bytee_runtime_death_tests ${death_sources})
target_link_libraries(bytee_runtime_death_tests PRIVATE ${death_libraries})
target_compile_definitions(bytee_runtime_death_tests PRIVATE ${death_definitions})
bytee_runtime_configure_target(bytee_runtime_death_tests)

function(bytee_runtime_add_death_case name expected)
    add_test(NAME bytee_runtime_death_tests.${name}
        COMMAND "${CMAKE_COMMAND}" "-DEXECUTABLE=$<TARGET_FILE:bytee_runtime_death_tests>" "-DCASE=${name}"
                "-DEXPECTED=${expected}" -P "${CMAKE_CURRENT_SOURCE_DIR}/death/expect_abort.cmake"
    )
endfunction()

# The assert macro itself (asserts forced on in its source file, so it runs in every preset).
bytee_runtime_add_death_case(assert_failure
    "tests[/\\\\]death[/\\\\]assert_failure.cpp:18: in '[^']*assert_failure[^']*'.*condition: slot < count.*message:   slot 7 out of range [[]0, 4[)]")

# The libraries' asserts (on in Debug presets, or with BYTEE_RUNTIME_ASSERTS=ON).
if(BYTEE_RUNTIME_ASSERTS STREQUAL "ON" OR (BYTEE_RUNTIME_ASSERTS STREQUAL "AUTO" AND CMAKE_BUILD_TYPE MATCHES "^(Debug|)$"))
    bytee_runtime_add_death_case(parallel_for_empty_ranges "message:   parallel_for: ranges of 0 cover nothing")
    bytee_runtime_add_death_case(destroy_twice "message:   destroy: entity [(]0, 1[)] is not alive")
    bytee_runtime_add_death_case(parent_without_transform
        "message:   set_parent: entities 0 and 1 must be alive and have transforms")
    bytee_runtime_add_death_case(parent_with_zero_scale
        "message:   set_parent: a parent with a zero scale cannot keep its child's place")
    if(TARGET bytee::runtime_physics)
        bytee_runtime_add_death_case(dynamic_body_with_parent
            "message:   physics: entity 1 has a dynamic body and a parent")
        bytee_runtime_add_death_case(body_without_transform
            "message:   physics: entity 0 has a RigidBody but no transforms")
    endif()
    if(TARGET bytee::runtime_anim)
        bytee_runtime_add_death_case(attached_to_no_character
            "message:   attachment: the parent of entity 1 has no Animator")
    endif()
    if(TARGET bytee::runtime_render)
        bytee_runtime_add_death_case(light_without_transform
            "message:   add_lights: an entity has a light but no transforms")
        bytee_runtime_add_death_case(mesh_without_transform
            "message:   add_meshes: an entity has a MeshInstance but no transforms")
    endif()
    if(TARGET bytee::runtime_skinning)
        bytee_runtime_add_death_case(skinned_mesh_without_character
            "message:   skinned mesh: neither entity 1 nor its parent has an Animator")
        bytee_runtime_add_death_case(skinned_mesh_without_skin "message:   skinned mesh: entity 0 has no skin")
        bytee_runtime_add_death_case(skin_of_another_skeleton
            "message:   skinned mesh: its skin has joint 1, the skeleton only 1")
    endif()
    bytee_runtime_add_death_case(parent_below_child
        "message:   set_parent: entity 0 cannot be below itself [(]new parent: 2[)]")
    bytee_runtime_add_death_case(parent_of_itself
        "message:   set_parent: entity 0 cannot be below itself [(]new parent: 0[)]")
endif()

# The benchmarks start and finish (their numbers mean something in release builds only).
if(TARGET bytee_runtime_benchmarks)
    add_test(NAME bytee_runtime_benchmarks.quick COMMAND bytee_runtime_benchmarks --quick)
endif()
if(TARGET bytee_runtime_physics_benchmarks)
    add_test(NAME bytee_runtime_physics_benchmarks.quick COMMAND bytee_runtime_physics_benchmarks --quick)
endif()
