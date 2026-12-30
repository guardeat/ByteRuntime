// JobPool: every index once, whatever the split, the threads, and who asks.

#include <bytee/ecs/ecs.hpp>
#include <bytee/runtime/job_pool.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <limits>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

namespace ecs = bytee::ecs;
using bytee::runtime::JobPool;

namespace {

struct Range {
    std::size_t begin = 0;
    std::size_t end = 0;
    auto operator<=>(const Range&) const = default;
};

} // namespace

static_assert(ecs::ParallelLoops<JobPool>);

TEST_CASE("Every index runs exactly once, in the same ranges with any number of threads") {
    for (const std::uint32_t threads : {0u, 1u, 3u, 8u}) {
        JobPool jobs{{.threads = threads}};
        REQUIRE(jobs.thread_count() == threads);
        for (const std::size_t count : {0uz, 1uz, 7uz, 64uz, 1000uz}) {
            for (const std::size_t range_size : {1uz, 3uz, 64uz, 5000uz}) {
                std::vector<int> visits(count, 0); // not atomic: TSan sees two threads at one index
                std::mutex mutex;
                std::vector<Range> ranges;
                jobs.parallel_for(count, range_size, [&](std::size_t begin, std::size_t end) {
                    for (std::size_t i = begin; i < end; ++i) {
                        ++visits[i];
                    }
                    const std::scoped_lock lock{mutex};
                    ranges.push_back({begin, end});
                });
                REQUIRE(std::ranges::all_of(visits, [](int n) { return n == 1; }));
                std::ranges::sort(ranges);
                std::size_t begin = 0;
                for (const Range& range : ranges) {
                    REQUIRE(range == Range{begin, std::min(begin + range_size, count)});
                    begin = range.end;
                }
                REQUIRE(begin == count);
            }
        }
    }
}

TEST_CASE("Several threads share every loop, the caller among them") {
    JobPool jobs{{.threads = 3}};
    for (int round = 0; round < 3; ++round) {
        std::mutex mutex;
        std::set<std::thread::id> workers;
        std::atomic<int> arrived = 0;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{20};
        jobs.parallel_for(4, 1, [&](std::size_t, std::size_t) { // four threads take one range each, or it takes long
            ++arrived;
            while (arrived < 4 && std::chrono::steady_clock::now() < deadline) {
                std::this_thread::yield();
            }
            const std::scoped_lock lock{mutex};
            workers.insert(std::this_thread::get_id());
        });
        REQUIRE(workers.size() == 4);
        CHECK(workers.contains(std::this_thread::get_id()));
    }
}

TEST_CASE("A loop inside a range runs on that thread alone") {
    JobPool jobs{{.threads = 3}};
    std::vector<int> visits(16 * 16, 0);
    jobs.parallel_for(16, 1, [&](std::size_t outer, std::size_t) {
        const std::thread::id thread = std::this_thread::get_id();
        jobs.parallel_for(16, 1, [&](std::size_t inner, std::size_t) {
            CHECK(std::this_thread::get_id() == thread);
            ++visits[outer * 16 + inner];
        });
    });
    CHECK(std::ranges::all_of(visits, [](int n) { return n == 1; }));
}

TEST_CASE("Loops from several threads at once are all done when they return") {
    JobPool jobs{{.threads = 2}};
    std::vector<std::jthread> callers;
    std::atomic<int> wrong = 0;
    for (int caller = 0; caller < 4; ++caller) {
        callers.emplace_back([&] {
            for (int round = 0; round < 300; ++round) {
                std::vector<int> visits(40, 0);
                jobs.parallel_for(visits.size(), 4, [&](std::size_t begin, std::size_t end) {
                    for (std::size_t i = begin; i < end; ++i) {
                        ++visits[i];
                    }
                });
                wrong += std::ranges::all_of(visits, [](int n) { return n == 1; }) ? 0 : 1;
            }
        });
    }
    callers.clear();
    CHECK(wrong == 0);
}

TEST_CASE("The largest counts do not overflow") {
    JobPool jobs{{.threads = 2}};
    constexpr std::size_t k_most = std::numeric_limits<std::size_t>::max();
    std::atomic<std::size_t> covered = 0;
    jobs.parallel_for(k_most, k_most / 2, [&](std::size_t begin, std::size_t end) { covered += end - begin; });
    CHECK(covered == k_most);
}

TEST_CASE("Pools start and stop without having worked") {
    for (int i = 0; i < 50; ++i) {
        const JobPool jobs{{.threads = 4}};
    }
    const JobPool one_per_core;
    CHECK(one_per_core.thread_count() + 1 == std::max(std::thread::hardware_concurrency(), 1u));
}

TEST_CASE("ByteECS iterates on the pool") {
    struct Value {
        int input = 0;
        int output = 0;
    };
    ecs::World world;
    for (int i = 0; i < 5000; ++i) {
        world.get<Value>(world.create<Value>()).input = i;
    }
    JobPool jobs{{.threads = 3}};
    world.parallel_each<Value>(jobs, 100, [](Value& value) { value.output += 2 * value.input; });
    world.each<const Value>([](const Value& value) { REQUIRE(value.output == 2 * value.input); });
}
