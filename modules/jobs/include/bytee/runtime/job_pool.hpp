#pragma once

// JobPool: worker threads that share the work of a loop (docs/architecture.md §7).
//
//   runtime::JobPool jobs; // one per program: a thread per core, the calling one included
//   jobs.parallel_for(bullets.size(), 256, [&](std::size_t begin, std::size_t end) {
//       for (std::size_t i = begin; i < end; ++i) { bullets[i].fly(seconds); }
//   }); // returns when all of it is done
//
//   level.world().parallel_each<Position, const Velocity>(jobs, 1024, [](Position& p, const Velocity& v) { ... });
//
// The ranges are the same with any number of threads, so a loop whose ranges write only their own data gives the same
// result with any number too. With zero threads everything runs on the caller: how to debug.

#include <bytee/runtime/config.hpp>

#include <atomic>
#include <concepts>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <type_traits>
#include <vector>

namespace bytee::runtime {

struct JobPoolDesc {
    // Besides the calling thread. None: one per core, less one for the caller. When the system refuses that many, the
    // pool has fewer (thread_count()).
    std::optional<std::uint32_t> threads;
};

class JobPool {
private:
    // A running parallel_for(); lives on its caller's stack.
    struct Loop {
        std::size_t count = 0;
        std::size_t range_size = 0;
        void* function = nullptr;
        void (*call)(void* function, std::size_t begin, std::size_t end) = nullptr;
        std::atomic<std::size_t> next_range = 0; // the first range nobody has taken
    };

    std::atomic<bool> busy_ = false; // whether a loop has the threads
    std::mutex mutex_;               // guards everything below
    std::condition_variable loop_started_;
    std::condition_variable loop_left_;
    Loop* loop_ = nullptr;          // what to help with; null: nothing
    std::uint64_t loop_number_ = 0; // tells a thread whether it has already helped with `loop_`
    std::uint32_t helping_ = 0;     // threads inside `loop_`
    bool stopping_ = false;
    std::vector<std::jthread> threads_; // last: they use everything above

public:
    explicit JobPool(const JobPoolDesc& desc = {});
    ~JobPool();
    JobPool(const JobPool&) = delete;
    JobPool& operator=(const JobPool&) = delete;

    [[nodiscard]] std::uint32_t thread_count() const noexcept { return static_cast<std::uint32_t>(threads_.size()); }

    // Calls `function(begin, end)` for [0, range_size), [range_size, 2 * range_size)... up to `count`, on the caller
    // and the pool's threads, in any order; returns when all are done. `range_size` is at least 1 (asserted): enough
    // work to be worth waking a thread, some 10 microseconds. An exception leaving `function` ends the program.
    //
    // While a loop runs, another one (inside a range, or from another thread) runs on its caller alone.
    template <class Function_>
        requires std::invocable<Function_&, std::size_t, std::size_t>
    void parallel_for(std::size_t count, std::size_t range_size, Function_&& function) {
        using Function = std::remove_reference_t<Function_>;
        BYTEE_RUNTIME_ASSERT(range_size > 0, "parallel_for: ranges of 0 cover nothing");
        Loop loop{.count = count, .range_size = range_size};
        loop.function = const_cast<std::remove_const_t<Function>*>(std::addressof(function));
        loop.call = [](void* target, std::size_t begin, std::size_t end) noexcept {
            (*static_cast<Function*>(target))(begin, end);
        };
        run(loop);
    }

private:
    void run(Loop& loop);
    void work();
    static void take_ranges(Loop& loop);
};

} // namespace bytee::runtime
