#include "Core/JobSystem.h"

namespace lsg {

static thread_local JobSystem* currentPool = nullptr;

JobSystem::JobSystem(std::size_t workers) {
    if (!workers) throw std::invalid_argument("Need at least one worker");
    try {
        for (std::size_t i = 0; i < workers; ++i)
            workers_.emplace_back(&JobSystem::run, this);
    } catch (...) {
        shutdown();
        throw;
    }
}

JobSystem::~JobSystem() { shutdown(); }

void JobSystem::enqueue(Priority priority, Task task) {
    {
        std::lock_guard lock(mutex_);
        if (stopping_->load()) throw std::logic_error("Job system stopped");
        auto& queue = priority == Priority::High ? high_ :
                      priority == Priority::Low ? low_ : normal_;
        queue.push(std::move(task));
    }
    ready_.notify_one();
}

void JobSystem::run() {
    currentPool = this;
    for (;;) {
        Task task;
        {
            std::unique_lock lock(mutex_);
            ready_.wait(lock, [this] {
                return stopping_->load() || !high_.empty() || !normal_.empty() || !low_.empty();
            });
            auto& queue = !high_.empty() ? high_ : !normal_.empty() ? normal_ : low_;
            if (queue.empty()) return;
            task = std::move(queue.front());
            queue.pop();
        }
        // Even cancelled tasks must settle their futures via the checkpoint.
        task();
    }
}

void JobSystem::shutdown() {
    if (currentPool == this) throw std::logic_error("Worker cannot join its own pool");
    std::call_once(joined_, [this] {
        {
            std::lock_guard lock(mutex_);
            stopping_->store(true);
        }
        ready_.notify_all();
        for (auto& worker : workers_) worker.join();
    });
}

} // namespace lsg
