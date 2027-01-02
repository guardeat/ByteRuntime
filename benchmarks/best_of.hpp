#pragma once

#include <algorithm>
#include <chrono>
#include <limits>

namespace bytee::benchmarks {

// Best of several runs, in nanoseconds.
template <class Function_>
double best_of(int runs, Function_&& function) {
    double best = std::numeric_limits<double>::max();
    for (int run = 0; run < runs; ++run) {
        const auto start = std::chrono::steady_clock::now();
        function();
        const std::chrono::duration<double, std::nano> elapsed = std::chrono::steady_clock::now() - start;
        best = std::min(best, elapsed.count());
    }
    return best;
}

} // namespace bytee::benchmarks
