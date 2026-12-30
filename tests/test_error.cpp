#include <bytee/runtime/error.hpp>

#include <doctest/doctest.h>

namespace runtime = bytee::runtime;

TEST_CASE("make_error formats its message and converts to any Result") {
    const runtime::Result<int> result = runtime::make_error(runtime::ErrorCode::NotSupported, "component {}", "Sound");
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().code == runtime::ErrorCode::NotSupported);
    CHECK(result.error().message == "component Sound");
}

TEST_CASE("Every error code has a name") {
    CHECK(runtime::to_string(runtime::ErrorCode::InvalidArgument) == "invalid argument");
    CHECK(runtime::to_string(runtime::ErrorCode::NotSupported) == "not supported");
    CHECK(runtime::to_string(runtime::ErrorCode::CapacityExceeded) == "capacity exceeded");
}
