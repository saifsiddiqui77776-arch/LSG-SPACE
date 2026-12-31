#pragma once
#include <map>
#include "Core/JobSystem.h"
#include "Mathematics/Quat.h"
#include "Planet/Terrain.h"

namespace lsg::planet {
struct View {
    Vec3d eye; // planet-local, in sea-level radii
    Quat toCamera;
    double focal, halfWidth, halfHeight;
    double error(Key k) const;
};

class Stream {
public:
    static constexpr size_t capacity = 448, queueLimit = 24;
    // App thread only. Returns an immutable snapshot, reused until the visible
    // set changes. A parent remains visible until its visible children exist.
    std::shared_ptr<const Mesh> update(const View& view,Terrain terrain={});
    size_t cached() const { return cache_.size(); }
    size_t pending() const { return pending_.size(); }
    const std::vector<Key>& visible() const { return visible_; }
    void trim();
private:
    struct Entry { Tile tile; uint64_t used; };
    void insert(Key key,Tile tile);
    uint64_t tick_ = 0;
    Terrain terrain_{};
    std::map<Key,Entry> cache_;
    std::map<Key,Job<Tile>> pending_;
    std::vector<Key> visible_;
    std::shared_ptr<const Mesh> mesh_;
    JobSystem jobs_{1};
};
} // namespace lsg::planet
