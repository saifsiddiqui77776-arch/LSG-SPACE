#pragma once

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace lsg {

enum class Priority { Low, Normal, High };

struct JobCancelled : std::runtime_error {
    JobCancelled() : std::runtime_error("Job cancelled") {}
};

class CancellationToken {
    friend class JobSystem;
    using Flag = std::shared_ptr<std::atomic<bool>>;
    Flag cancelled_, stopping_;
    CancellationToken(Flag cancelled, Flag stopping)
        : cancelled_(cancelled), stopping_(stopping) {}
public:
    bool requested() const { return cancelled_->load() || stopping_->load(); }
    void checkpoint() const {
        if (requested()) throw JobCancelled();
    }
};

template<class T>
class Job {
    friend class JobSystem;
    std::shared_ptr<std::atomic<bool>> cancelled_;
    Job(std::shared_ptr<std::atomic<bool>> flag, std::future<T> future)
        : cancelled_(flag), result(std::move(future)) {}
public:
    std::future<T> result;
    void cancel() const { cancelled_->store(true); }
};

class JobSystem {
public:
    explicit JobSystem(std::size_t workers);
    ~JobSystem();

    // Higher priority runs first among queued jobs. Equal priority is FIFO.
    // Long jobs should call token.checkpoint() between chunks of work.
    template<class F>
    auto submit(F fn, Priority priority = Priority::Normal) {
        using T = std::invoke_result_t<F&, CancellationToken>;
        auto flag = std::make_shared<std::atomic<bool>>(false);
        CancellationToken token(flag, stopping_);
        auto task = std::make_shared<std::packaged_task<T()>>(
            [fn = std::move(fn), token]() mutable -> T {
                token.checkpoint();
                return std::invoke(fn, CancellationToken(token));
            });
        Job<T> job(flag, task->get_future());
        enqueue(priority, [task] { (*task)(); });
        return job;
    }

    // Call from outside the pool. Reject new jobs, request cancellation
    // for all outstanding work and join workers. Destruction does the same.
    void shutdown();

private:
    using Task = std::function<void()>;
    void enqueue(Priority priority, Task task);
    void run();

    std::shared_ptr<std::atomic<bool>> stopping_ = std::make_shared<std::atomic<bool>>(false);
    std::mutex mutex_;
    std::condition_variable ready_;
    std::queue<Task> high_, normal_, low_;
    std::vector<std::thread> workers_;
    std::once_flag joined_;
};

} // namespace lsg
