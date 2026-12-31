# User-facing build options. See docs/architecture.md §9.

include(CMakeDependentOption)

set(BYTEE_RUNTIME_ASSERTS "AUTO" CACHE STRING "BYTEE_RUNTIME_ASSERT: AUTO (unless NDEBUG), ON, OFF")
set_property(CACHE BYTEE_RUNTIME_ASSERTS PROPERTY STRINGS AUTO ON OFF)
if(NOT BYTEE_RUNTIME_ASSERTS MATCHES "^(AUTO|ON|OFF)$")
    message(FATAL_ERROR "BYTEE_RUNTIME_ASSERTS='${BYTEE_RUNTIME_ASSERTS}' is invalid. Valid values: AUTO, ON, OFF")
endif()

option(BYTEE_RUNTIME_WARNINGS_AS_ERRORS "Treat warnings as errors in ByteRuntime targets" ON)
option(BYTEE_RUNTIME_LTO "Link-time optimization for Release builds" ${PROJECT_IS_TOP_LEVEL})
option(BYTEE_RUNTIME_BUILD_PHYSICS "Build the connection to BytePhysics (bytee::runtime_physics)" ON)
option(BYTEE_RUNTIME_BUILD_PHYSICS_JOLT
    "Build BytePhysics' Jolt implementation and the tests on it (fetches Jolt Physics)" ${PROJECT_IS_TOP_LEVEL})
option(BYTEE_RUNTIME_BUILD_ANIM "Build the connection to ByteAnimation (bytee::runtime_anim)" ON)
option(BYTEE_RUNTIME_BUILD_RENDER
    "Build the connection to ByteRender (bytee::runtime_render, bytee::runtime_skinning; needs glslangValidator)"
    ${PROJECT_IS_TOP_LEVEL})
option(BYTEE_RUNTIME_BUILD_TESTS "Build ByteRuntime tests" ${PROJECT_IS_TOP_LEVEL})
option(BYTEE_RUNTIME_BUILD_BENCHMARKS "Build ByteRuntime micro-benchmarks" ${PROJECT_IS_TOP_LEVEL})
cmake_dependent_option(BYTEE_RUNTIME_BUILD_SAMPLES "Build ByteRuntime samples (they use every part, and BytePlatform)"
    ${PROJECT_IS_TOP_LEVEL}
    "BYTEE_RUNTIME_BUILD_PHYSICS;BYTEE_RUNTIME_BUILD_PHYSICS_JOLT;BYTEE_RUNTIME_BUILD_ANIM;BYTEE_RUNTIME_BUILD_RENDER" OFF)

set(BYTEE_RUNTIME_SANITIZE "" CACHE STRING "Sanitizer for top-level builds: address (ASan+UBSan) or thread (TSan)")
set_property(CACHE BYTEE_RUNTIME_SANITIZE PROPERTY STRINGS "" address thread)
if(NOT BYTEE_RUNTIME_SANITIZE MATCHES "^(|address|thread)$")
    message(FATAL_ERROR "BYTEE_RUNTIME_SANITIZE='${BYTEE_RUNTIME_SANITIZE}' is invalid. Valid values: address, thread")
endif()

# Source directories of the ByteEngine libraries: the sibling directory when there is one; empty: the pinned version is
# fetched (bytee_runtime_add_library).
foreach(library IN ITEMS ByteECS ByteMath BytePhysics ByteAnimation ByteRender BytePlatform)
    string(TOUPPER "${library}" library_upper)
    set(sibling "${PROJECT_SOURCE_DIR}/../${library}")
    if(NOT EXISTS "${sibling}/CMakeLists.txt")
        set(sibling "")
    endif()
    set(BYTEE_RUNTIME_${library_upper}_DIR "${sibling}" CACHE PATH
        "${library} source directory (used unless its target already exists); empty: fetch the pinned version")
endforeach()
