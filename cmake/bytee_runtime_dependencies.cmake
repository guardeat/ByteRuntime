# Dependencies, pinned by SHA-256: ByteECS and ByteMath for the libraries, BytePhysics, ByteAnimation and ByteRender for
# their connections, BytePlatform for the samples, doctest for the tests.

# Populate directly instead of through a sub-build, whose own cache records absolute paths: after the project directory
# is moved, `cmake --fresh` is then enough (CMake 3.30+; older versions need the build directory deleted).
if(POLICY CMP0168)
    cmake_policy(SET CMP0168 NEW)
endif()
include(FetchContent)

# doctest: header-only test framework; its own CMake is not used.
function(bytee_runtime_fetch_doctest)
    if(TARGET bytee_runtime_doctest)
        return()
    endif()
    FetchContent_Declare(doctest
        URL https://github.com/doctest/doctest/archive/refs/tags/v2.4.12.tar.gz
        URL_HASH SHA256=73381c7aa4dee704bd935609668cf41880ea7f19fa0504a200e13b74999c2d70
        SOURCE_SUBDIR do-not-build
    )
    FetchContent_MakeAvailable(doctest)
    add_library(bytee_runtime_doctest INTERFACE)
    target_include_directories(bytee_runtime_doctest SYSTEM INTERFACE "${doctest_SOURCE_DIR}")
    # doctest only declares std::ostream by default, which MSVC's standard library does not get along with.
    target_compile_definitions(bytee_runtime_doctest INTERFACE DOCTEST_CONFIG_USE_STD_HEADERS)
endfunction()

# A ByteEngine library, unless the parent project already provides `target`: from BYTEE_RUNTIME_<LIBRARY>_DIR (the
# sibling directory, when there is one), else the pinned commit from GitHub. Its own CMake is added by hand
# (SOURCE_SUBDIR do-not-build) because FetchContent_Declare knows EXCLUDE_FROM_ALL only since CMake 3.28.
function(bytee_runtime_add_library library target commit sha256)
    if(TARGET ${target})
        return()
    endif()
    string(TOUPPER "${library}" library_upper)
    string(TOLOWER "${library}" library_lower)
    set(source_dir "${BYTEE_RUNTIME_${library_upper}_DIR}")
    if(NOT source_dir)
        FetchContent_Declare(${library_lower}
            URL https://github.com/guardeat/${library}/archive/${commit}.tar.gz
            URL_HASH SHA256=${sha256}
            SOURCE_SUBDIR do-not-build
        )
        FetchContent_MakeAvailable(${library_lower})
        set(source_dir "${${library_lower}_SOURCE_DIR}")
    elseif(NOT EXISTS "${source_dir}/CMakeLists.txt")
        message(FATAL_ERROR "${library} not found in BYTEE_RUNTIME_${library_upper}_DIR='${source_dir}'")
    endif()
    add_subdirectory("${source_dir}" "${PROJECT_BINARY_DIR}/_deps/${library_lower}" EXCLUDE_FROM_ALL)
endfunction()

function(bytee_runtime_add_bytemath)
    bytee_runtime_add_library(ByteMath bytee::math de6e7adc2965602e0004c0394780cc24c3261f73
        4b4c453f8ee7a922d1e7fa0a2c0aea7454c31ad9b5ee08e987f0f2fdd854eeca)
endfunction()

function(bytee_runtime_add_byteecs)
    bytee_runtime_add_library(ByteECS bytee::ecs 0cf01434ee942ad0d88856538226ba3ccc78200b
        73905e53bb5a43713bfb61947eec2ed537d330a607998bfb2844c96e0afbc358)
endfunction()

# Only what ByteRuntime uses is built: no tests or benchmarks of BytePhysics.
function(bytee_runtime_add_bytephysics)
    if(TARGET bytee::physics)
        return()
    endif()
    set(BYTEE_PHYSICS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(BYTEE_PHYSICS_BUILD_BENCHMARKS OFF CACHE BOOL "" FORCE)
    set(BYTEE_PHYSICS_BUILD_JOLT ${BYTEE_RUNTIME_BUILD_PHYSICS_JOLT} CACHE BOOL "" FORCE)
    set(BYTEE_PHYSICS_LTO ${BYTEE_RUNTIME_LTO} CACHE BOOL "" FORCE)
    set(BYTEE_PHYSICS_ASSERTS ${BYTEE_RUNTIME_ASSERTS} CACHE STRING "" FORCE)
    bytee_runtime_add_library(BytePhysics bytee::physics 32bdb56900e401af7b75a51759f8d3ddec5fedec
        919d9ea5896d4c789664fffc85940c8a3a6e511dd2d631eacaea2db7a19f0eb4)
endfunction()

# ByteAnimation's core library alone.
function(bytee_runtime_add_byteanimation)
    if(TARGET bytee::anim)
        return()
    endif()
    foreach(part IN ITEMS IMPORTER PHYSICS PHYSICS_JOLT SAMPLES TESTS BENCHMARKS)
        set(BYTEE_ANIM_BUILD_${part} OFF CACHE BOOL "" FORCE)
    endforeach()
    set(BYTEE_ANIM_LTO ${BYTEE_RUNTIME_LTO} CACHE BOOL "" FORCE)
    set(BYTEE_ANIM_ASSERTS ${BYTEE_RUNTIME_ASSERTS} CACHE STRING "" FORCE)
    bytee_runtime_add_library(ByteAnimation bytee::anim db46828e8044893d68d7d6ab653c950ddf820a42
        bf172fa6281a40dee377da8ea9240019c0e479c8187a00e09c5ed5aad2c85049)
endfunction()

# Its library alone. It brings ByteGPU, whose shaders are compiled with glslangValidator.
function(bytee_runtime_add_byterender)
    if(TARGET bytee::render)
        return()
    endif()
    foreach(part IN ITEMS GLTF SAMPLES TESTS BENCHMARKS)
        set(BYTEE_RENDER_BUILD_${part} OFF CACHE BOOL "" FORCE)
    endforeach()
    set(BYTEE_RENDER_LTO ${BYTEE_RUNTIME_LTO} CACHE BOOL "" FORCE)
    set(BYTEE_LTO ${BYTEE_RUNTIME_LTO} CACHE BOOL "" FORCE)
    set(BYTEE_ASSERTS ${BYTEE_RUNTIME_ASSERTS} CACHE STRING "" FORCE)
    bytee_runtime_add_library(ByteRender bytee::render 4348216be9eed6e410408a87b59f87db66f1027a
        3571af01b9a90143be56d7a3f3e14b30d789123fc46b239113e82f3a94592f18)
endfunction()

# Windows and input, on GLFW, for the samples.
function(bytee_runtime_add_byteplatform)
    foreach(part IN ITEMS SAMPLES TESTS)
        set(BYTEE_PLATFORM_BUILD_${part} OFF CACHE BOOL "" FORCE)
    endforeach()
    set(BYTEE_PLATFORM_LTO ${BYTEE_RUNTIME_LTO} CACHE BOOL "" FORCE)
    set(BYTEE_PLATFORM_ASSERTS ${BYTEE_RUNTIME_ASSERTS} CACHE STRING "" FORCE)
    bytee_runtime_add_library(BytePlatform bytee::platform_glfw 43c3a6053c83573679786725712263750e001b89
        4a6527e5e81c6e2bf22fc638e2461040c3941f6c78d0ae2d43a9399f38e6dae8)
endfunction()
