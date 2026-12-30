// A loop on the job pool allocates nothing on its caller.

#include "allocation/allocation_counter.hpp"

#include <bytee/runtime/job_pool.hpp>

#include <doctest/doctest.h>

#include <atomic>
#include <cstddef>

using bytee::tests::allocations_of;

TEST_CASE("parallel_for does not allocate") {
    bytee::runtime::JobPool jobs{{.threads = 2}};
    std::atomic<std::size_t> done = 0;
    CHECK(allocations_of([&] {
              for (int i = 0; i < 100; ++i) {
                  jobs.parallel_for(1000, 10, [&](std::size_t begin, std::size_t end) { done += end - begin; });
              }
          }) == 0);
    CHECK(done == 100'000);
}
