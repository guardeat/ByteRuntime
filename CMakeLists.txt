cmake_minimum_required(VERSION 3.25)

# std::format needs macOS 13.3+ (libc++ availability). Must be set before project().
if(NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "13.3" CACHE STRING "Minimum macOS version")
endif()

project(ByteRuntime
    VERSION 0.1.0
    DESCRIPTION "Scene, jobs, and connections to physics, animation and rendering (ByteEngine)"
    LANGUAGES CXX
)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(bytee_runtime_options)
if(APPLE AND BYTEE_RUNTIME_BUILD_SAMPLES)
    enable_language(OBJCXX) # BytePlatform's macOS part; languages are enabled at top level
endif()
include(bytee_runtime_compiler)
include(bytee_runtime_dependencies)

if(PROJECT_IS_TOP_LEVEL)
    if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
    endif()
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
    bytee_runtime_enable_sanitizers()
    bytee_runtime_add_format_targets()
endif()

bytee_runtime_add_bytemath()
bytee_runtime_add_byteecs()

add_subdirectory(modules/base)
add_subdirectory(modules/jobs)
add_subdirectory(modules/scene)

# The connections, each with its library.
if(BYTEE_RUNTIME_BUILD_PHYSICS)
    bytee_runtime_add_bytephysics()
    add_subdirectory(modules/physics)
endif()
if(BYTEE_RUNTIME_BUILD_ANIM)
    bytee_runtime_add_byteanimation()
    add_subdirectory(modules/anim)
endif()
if(BYTEE_RUNTIME_BUILD_RENDER)
    bytee_runtime_add_byterender()
    add_subdirectory(modules/render)
    if(BYTEE_RUNTIME_BUILD_ANIM)
        add_subdirectory(modules/skinning)
    endif()
endif()

if(BYTEE_RUNTIME_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()

if(BYTEE_RUNTIME_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(BYTEE_RUNTIME_BUILD_SAMPLES)
    add_subdirectory(samples)
endif()
