#include <bytee/runtime/job_pool.hpp>

#include <algorithm>
#include <system_error>

namespace bytee::runtime {

JobPool::JobPool(const JobPoolDesc& desc) {
    const std::uint32_t cores = std::max(std::thread::hardware_concurrency(), 1u); // 0: the system does not say
    const std::uint32_t threads = desc.threads.value_or(cores - 1);
    threads_.reserve(threads);
    try {
        while (threads_.size() < threads) {
            threads_.emplace_back([this] { work(); });
        }
    } catch (const std::system_error&) { // no more threads to be had: the pool works with those it has
    }
}

JobPool::~JobPool() {
    {
        const std::scoped_lock lock{mutex_};
        stopping_ = true;
    }
    loop_started_.notify_all();
}

void JobPool::run(Loop& loop) {
    // Alone when there is nobody to share with, or the threads are in another loop.
    if (threads_.empty() || loop.count <= loop.range_size || busy_.exchange(true, std::memory_order_acquire)) {
        take_ranges(loop);
        return;
    }
    {
        const std::scoped_lock lock{mutex_};
        loop_ = &loop;
        ++loop_number_;
    }
    loop_started_.notify_all();
    take_ranges(loop);
    {
        // Every range is taken; those who took one may still be at it. Nobody can join from here on.
        std::unique_lock lock{mutex_};
        loop_ = nullptr;
        loop_left_.wait(lock, [this] { return helping_ == 0; });
    }
    busy_.store(false, std::memory_order_release);
}

void JobPool::work() {
    std::uint64_t last_loop = 0;
    std::unique_lock lock{mutex_};
    while (true) {
        loop_started_.wait(lock, [&] { return stopping_ || (loop_ != nullptr && loop_number_ != last_loop); });
        if (stopping_) {
            return;
        }
        Loop& loop = *loop_;
        last_loop = loop_number_;
        ++helping_;
        lock.unlock();
        take_ranges(loop);
        lock.lock();
        if (--helping_ == 0) {
            loop_left_.notify_one();
        }
    }
}

void JobPool::take_ranges(Loop& loop) {
    const std::size_t ranges = loop.count / loop.range_size + (loop.count % loop.range_size != 0 ? 1 : 0);
    while (true) {
        const std::size_t range = loop.next_range.fetch_add(1, std::memory_order_relaxed);
        if (range >= ranges) {
            return;
        }
        const std::size_t begin = range * loop.range_size;
        loop.call(loop.function, begin, begin + std::min(loop.range_size, loop.count - begin));
    }
}

} // namespace bytee::runtime
