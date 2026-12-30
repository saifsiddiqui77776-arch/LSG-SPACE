#pragma once
#include <list>
#include <span>
#include <utility>
#include <vector>
#include "Core/MemoryBudget.h"

namespace lsg {

// Small, single-owner LRU for generated buffers. Key and count identify the
// contents. Consume the returned view before another lookup or clear().
template<class Key, class T>
class BufferCache {
public:
    explicit BufferCache(std::size_t byteLimit) : budget_(byteLimit) {}

    template<class Fill>
    std::span<const T> getOrCreate(Key key, std::size_t count, Fill fill) {
        if (!count) return {};
        const auto stats = budget_.stats();
        if (count > stats.limit / sizeof(T)) throw std::bad_alloc();

        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->key == key && it->data.size() == count) {
                entries_.splice(entries_.begin(), entries_, it);
                return entries_.front().data;
            }
        }

        const auto availableForOld = stats.limit - count * sizeof(T);
        while (!entries_.empty() && budget_.stats().used > availableForOld)
            entries_.pop_back();

        // Publish only fully generated data. A failed fill returns its bytes.
        std::pmr::vector<T> data(count, &budget_);
        fill(std::span<T>(data));
        entries_.push_front({std::move(key), std::move(data)});
        return entries_.front().data;
    }

    void clear() { entries_.clear(); }
    MemoryBudget::Stats stats() const { return budget_.stats(); }

private:
    struct Entry {
        Key key;
        std::pmr::vector<T> data;
    };
    MemoryBudget budget_;
    std::list<Entry> entries_; // Most recently used first.
};

} // namespace lsg
