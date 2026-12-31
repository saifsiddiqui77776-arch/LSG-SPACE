#pragma once
#include "Resources/BufferCache.h"
#include "Universe/StarField.h"

namespace lsg {

using StarFieldCache = BufferCache<universe::Seed, Star>;

// Lower counts use the same deterministic prefix, so existing stars stay put.
inline std::span<const Star> loadStarField(StarFieldCache& cache, universe::Seed seed) {
    const auto maxStars = cache.stats().limit / sizeof(Star);
    for (std::size_t count : {6000u, 3000u, 1500u}) {
        if (count > maxStars) continue;
        try {
            return cache.getOrCreate(seed, count, [seed](std::span<Star> out) {
                fillStarField(seed, out);
            });
        } catch (const std::bad_alloc&) {
            cache.clear();
        }
    }
    return {};
}

} // namespace lsg
