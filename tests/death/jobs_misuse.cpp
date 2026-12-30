// Programmer errors against the job pool.

#include "cases.hpp"

#include <bytee/runtime/job_pool.hpp>

#include <cstddef>

namespace bytee::tests::death {

void parallel_for_empty_ranges() {
    runtime::JobPool jobs{{.threads = 0}};
    jobs.parallel_for(10, 0, [](std::size_t, std::size_t) {});
}

} // namespace bytee::tests::death
