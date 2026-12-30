#include "Core/JobSystem.h"
#include <cstdio>

using namespace lsg;
static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

template<class Error, class F>
static bool throws(F fn) {
    try { fn(); }
    catch (const Error&) { return true; }
    catch (...) {}
    return false;
}

static void scheduling() {
    std::promise<void> started, release;
    std::vector<int> order;
    JobSystem pool(1);
    auto blocker = pool.submit([&](CancellationToken) {
        started.set_value();
        release.get_future().wait();
    });
    started.get_future().wait();
    auto record = [&](int id, Priority p) {
        return pool.submit([&, id](CancellationToken) { order.push_back(id); }, p);
    };
    auto low = record(4, Priority::Low);
    auto normal = record(3, Priority::Normal);
    auto first = record(1, Priority::High);
    auto skip = record(0, Priority::High);
    auto second = record(2, Priority::High);
    skip.cancel();
    release.set_value();
    blocker.result.get();
    first.result.get();
    CHECK(throws<JobCancelled>([&] { skip.result.get(); }));
    second.result.get();
    normal.result.get();
    low.result.get();
    CHECK(order == std::vector<int>({1, 2, 3, 4}));
}

static void parallelWork() {
    std::promise<void> started;
    JobSystem pool(2);
    auto running = pool.submit([&](CancellationToken token) {
        started.set_value();
        while (!token.requested()) std::this_thread::yield();
        token.checkpoint();
    });
    started.get_future().wait();
    auto other = pool.submit([](CancellationToken) { return std::this_thread::get_id(); });
    CHECK(other.result.get() != std::this_thread::get_id());
    running.cancel();
    CHECK(throws<JobCancelled>([&] { running.result.get(); }));
}

static void shutdownTest() {
    std::promise<void> started;
    JobSystem pool(1);
    auto selfJoin = pool.submit([&](CancellationToken) { pool.shutdown(); });
    CHECK(throws<std::logic_error>([&] { selfJoin.result.get(); }));
    auto running = pool.submit([&](CancellationToken token) {
        started.set_value();
        while (!token.requested()) std::this_thread::yield();
        return 42;
    });
    started.get_future().wait();
    auto queued = pool.submit([](CancellationToken) { return 0; });
    std::thread concurrent([&] { pool.shutdown(); });
    pool.shutdown();
    concurrent.join();
    CHECK(running.result.get() == 42);
    CHECK(throws<JobCancelled>([&] { queued.result.get(); }));
    CHECK(throws<std::logic_error>([&] { pool.submit([](CancellationToken) {}); }));
}

int main() {
    CHECK(throws<std::invalid_argument>([] { JobSystem pool(0); }));
    scheduling();
    parallelWork();
    shutdownTest();
    std::printf("failures: %d\n", failures);
    return failures ? 1 : 0;
}
