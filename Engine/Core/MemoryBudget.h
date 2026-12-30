#pragma once
#include <algorithm>
#include <cstddef>
#include <memory_resource>
#include <mutex>
#include <new>

namespace lsg {

// A shared allocation limit for PMR containers. The resource must outlive
// its containers. Counts requested payload bytes, excluding allocator overhead.
class MemoryBudget final : public std::pmr::memory_resource {
public:
    struct Stats {
        std::size_t limit, used, peak;
    };

    explicit MemoryBudget(std::size_t limit) : stats_{limit, 0, 0} {}

    Stats stats() const {
        std::lock_guard lock(mutex_);
        return stats_;
    }

private:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        std::lock_guard lock(mutex_);
        if (bytes > stats_.limit - stats_.used) throw std::bad_alloc();
        void* ptr = std::pmr::new_delete_resource()->allocate(bytes, alignment);
        stats_.used += bytes;
        stats_.peak = std::max(stats_.peak, stats_.used);
        return ptr;
    }

    void do_deallocate(void* ptr, std::size_t bytes, std::size_t alignment) override {
        std::lock_guard lock(mutex_);
        std::pmr::new_delete_resource()->deallocate(ptr, bytes, alignment);
        stats_.used -= bytes;
    }

    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }

    mutable std::mutex mutex_;
    Stats stats_;
};

} // namespace lsg
