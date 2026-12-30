// BYTEE_RUNTIME_ASSERT when enabled (this translation unit follows the build's setting).

#include <bytee/runtime/config.hpp>

#include <doctest/doctest.h>

TEST_CASE("Passing asserts evaluate their condition once and do nothing else") {
    int evaluations = 0;
    BYTEE_RUNTIME_ASSERT(++evaluations == 1, "unused {}", 42);
#if defined(BYTEE_RUNTIME_ENABLE_ASSERTS)
    CHECK(evaluations == 1);
#else
    CHECK(evaluations == 0);
#endif
}
