#include <atomic>
#include <cstdio>
#include <future>
#include <limits>
#include <thread>
#include "Universe/StarFieldCache.h"

using namespace lsg;
static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

template<class F>
static bool rejected(F fn) {
    try { fn(); }
    catch (const std::bad_alloc&) { return true; }
    return false;
}

static void allocationLimits() {
    struct alignas(64) Block { char bytes[64]; };
    MemoryBudget memory(2 * sizeof(Block));
    {
        std::pmr::vector<Block> blocks(2, &memory);
        CHECK(reinterpret_cast<std::uintptr_t>(blocks.data()) % alignof(Block) == 0);
        CHECK(memory.stats().used == memory.stats().limit);
        CHECK(rejected([&] { blocks.emplace_back(); }));
        CHECK(blocks.size() == 2);
        CHECK(memory.stats().used == 2 * sizeof(Block));
    }
    CHECK(memory.stats().used == 0);
    CHECK(memory.stats().peak == 2 * sizeof(Block));
    std::pmr::vector<Block> reused(1, &memory);
    CHECK(memory.stats().used == sizeof(Block));
    CHECK(memory.stats().peak == 2 * sizeof(Block));
}

static void sharedLimit() {
    MemoryBudget memory(128);
    std::promise<void> release;
    auto gate = release.get_future().share();
    std::atomic<int> admitted{0}, attempted{0};
    std::vector<std::thread> workers;
    for (int i = 0; i < 8; ++i) {
        workers.emplace_back([&] {
            try {
                std::pmr::vector<char> held(32, &memory);
                ++admitted;
                ++attempted;
                gate.wait();
            } catch (const std::bad_alloc&) {
                ++attempted;
            }
        });
    }
    while (attempted.load() != 8) std::this_thread::yield();
    CHECK(admitted.load() == 4);
    CHECK(memory.stats().used == 128);
    release.set_value();
    for (auto& worker : workers) worker.join();
    CHECK(memory.stats().used == 0);
    CHECK(memory.stats().peak == 128);
}

static void eviction() {
    BufferCache<int, int> cache(4 * sizeof(int));
    int fills = 0;
    auto fetch = [&](int key, std::size_t count) {
        return cache.getOrCreate(key, count, [&](std::span<int> out) {
            ++fills;
            std::fill(out.begin(), out.end(), key);
        });
    };
    CHECK(fetch(1, 0).empty());
    CHECK(fetch(1, 2)[1] == 1);
    fetch(2, 2);
    fetch(1, 2); // Touch 1, so 2 is the next eviction candidate.
    fetch(3, 2);
    CHECK(fills == 3);
    CHECK(rejected([&] { fetch(4, std::numeric_limits<std::size_t>::max()); }));
    fetch(1, 2);
    CHECK(fills == 3);
    fetch(2, 2);
    CHECK(fills == 4);
    CHECK(fetch(2, 3).size() == 3);
    CHECK(fills == 5);
    CHECK(cache.stats().used == 3 * sizeof(int));
    cache.clear();
    CHECK(cache.stats().used == 0);
    CHECK(rejected([&] {
        cache.getOrCreate(8, 2, [](std::span<int>) { throw std::bad_alloc(); });
    }));
    CHECK(cache.stats().used == 0);
    CHECK(fetch(8, 2)[0] == 8);
}

static void starCache() {
    constexpr uint32_t seed = 20261231u;
    StarFieldCache cache(256 * 1024);
    const auto sky = loadStarField(cache, seed);
    CHECK(sky.size() == 6000);
    if (sky.size() != 6000) return;
    const Star last = sky.back();
    const Star prefix = sky[1499];
    CHECK(loadStarField(cache, seed).data() == sky.data());
    CHECK(cache.stats().used == 6000 * sizeof(Star));
    cache.clear();
    CHECK(cache.stats().used == 0);
    const auto regenerated = loadStarField(cache, seed);
    CHECK(regenerated.size() == 6000);
    if (regenerated.size() != 6000) return;
    const Star restored = regenerated.back();
    CHECK(last.x == restored.x && last.y == restored.y && last.z == restored.z);
    CHECK(last.size == restored.size);

    StarFieldCache medium(3000 * sizeof(Star)), small(1500 * sizeof(Star)), none(0);
    CHECK(loadStarField(medium, seed).size() == 3000);
    const auto reduced = loadStarField(small, seed);
    CHECK(reduced.size() == 1500 && reduced.back().x == prefix.x);
    CHECK(loadStarField(none, seed).empty());
    CHECK(none.stats().used == 0);
}

int main() {
    allocationLimits();
    sharedLimit();
    eviction();
    starCache();
    std::printf("failures: %d\n", failures);
    return failures ? 1 : 0;
}
