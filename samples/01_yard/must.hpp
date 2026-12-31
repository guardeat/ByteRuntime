#pragma once

#include <cstdio>
#include <cstdlib>
#include <utility>

namespace yard {

// The value of a Result. For what can only fail if this sample itself is wrong (its own meshes, clips and bodies): then
// it says what, and ends.
template <class Result_>
auto must(Result_ result) {
    if (!result) {
        std::fprintf(stderr, "yard: %s\n", result.error().message.c_str());
        std::abort();
    }
    if constexpr (!requires { *result; }) {
        return;
    } else {
        return *std::move(result);
    }
}

} // namespace yard
