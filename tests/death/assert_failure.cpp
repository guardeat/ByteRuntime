// A failing BYTEE_RUNTIME_ASSERT reports the condition, a formatted message and the location, then aborts.
//
// Asserts are forced on in this file whatever the build uses, so the macro is tested in every preset. Safe because the
// file includes nothing but config.hpp, whose only function is the same either way. The expected report
// (tests/CMakeLists.txt) names the assert's line: keep it on line 18.
#undef BYTEE_RUNTIME_DISABLE_ASSERTS
#ifndef BYTEE_RUNTIME_ENABLE_ASSERTS
    #define BYTEE_RUNTIME_ENABLE_ASSERTS
#endif

#include "cases.hpp"

#include <bytee/runtime/config.hpp>

void bytee::tests::death::assert_failure() {
    const int slot = 7;
    const int count = 4;
    BYTEE_RUNTIME_ASSERT(slot < count, "slot {} out of range [0, {})", slot, count);
}
