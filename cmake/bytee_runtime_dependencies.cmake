# Dependencies, pinned by SHA-256: ByteECS and ByteMath for the libraries, doctest for the tests.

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
    bytee_runtime_add_library(ByteECS bytee::ecs 3c943d6c25e666d6ef62e3208adb5c06a5c299ea
        63d4076f69d23fd5f3315adc3c2a71843a4006e3025d0297ac0ffdee459dbcc4)
endfunction()
