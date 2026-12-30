# bytee::runtime_jobs — the program's worker threads, for loops split over them.
find_package(Threads REQUIRED)

add_library(bytee_runtime_jobs STATIC src/job_pool.cpp)
add_library(bytee::runtime_jobs ALIAS bytee_runtime_jobs)
target_include_directories(bytee_runtime_jobs PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(bytee_runtime_jobs PUBLIC cxx_std_23)
target_link_libraries(bytee_runtime_jobs PUBLIC bytee::runtime_base Threads::Threads)
bytee_runtime_configure_target(bytee_runtime_jobs)
