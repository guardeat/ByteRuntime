# Samples: each is a game of its own; the window, the GPU and the loop around it are the helpers of ByteRender's samples,
# compiled from its source tree rather than copied.
bytee_runtime_add_byteplatform()
get_target_property(render_dir bytee_render SOURCE_DIR)
get_target_property(platform_dir bytee_platform SOURCE_DIR)
set(render_common "${render_dir}/../../samples/common")

add_library(bytee_runtime_sample_common STATIC
    "${render_common}/sample.cpp" "${render_common}/sample_device.cpp" "${render_common}/sample_window.cpp"
    "${render_common}/screenshot.cpp"
)
target_include_directories(bytee_runtime_sample_common
    PUBLIC "${render_common}"
    PRIVATE "${platform_dir}/samples/bytegpu" # a window as ByteGPU wants it
)
target_link_libraries(bytee_runtime_sample_common PUBLIC bytee::render bytee::platform_glfw)
bytee_runtime_configure_target(bytee_runtime_sample_common)

add_subdirectory(01_yard)
