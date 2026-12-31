#include "Planet/Stream.h"
#include <chrono>
#include <set>

namespace lsg::planet {
double View::error(Key k) const {
    const Vec3d n = direction(k,cells/2,cells/2);
    const double scale = 1.0/(1<<k.level);
    // Normalizing a cube face is 1-Lipschitz. Inflate the patch for peaks.
    const double radius = std::sqrt(2.0)*scale+relief;
    const Vec3d v = toCamera.rotate(n-eye);
    auto outside = [&](double a,double half) {
        const double slope = half/focal;
        return std::abs(a)+v.z*slope > radius*std::sqrt(1+slope*slope);
    };
    if (k.level==0 && toCamera.rotate(eye).z < -1-relief) return -1;
    if (v.z>radius || outside(v.x,halfWidth) || outside(v.y,halfHeight)) return -1;
    // A peak beyond the geometric horizon remains visible until the sum
    // of the observer and peak tangent angles is exceeded.
    const double distance = eye.length();
    if (distance>1) {
        const double peak = 1.0+relief;
        const double horizon = (1-std::sqrt((distance*distance-1)*(peak*peak-1)))/peak;
        if (eye.dot(n)+distance*radius<horizon) return -1;
    }
    const double spacing = 2*scale/cells;
    const double deviation = 0.25*spacing*spacing + 0.061*spacing;
    return focal*deviation/std::max({0.004,distance-1-relief,v.length()-radius});
}

void Stream::insert(Key key,Tile tile) {
    if (cache_.size()>=capacity) {
        auto victim=std::min_element(cache_.begin(),cache_.end(),[](auto& a,auto& b) {
            return a.second.used<b.second.used;
        });
        cache_.erase(victim);
    }
    cache_.emplace(key,Entry{std::move(tile),tick_});
}

std::shared_ptr<const Mesh> Stream::update(const View& view,Terrain terrain) {
    if (terrain!=terrain_) {
        trim();
        terrain_=terrain;
    }
    ++tick_;
    for (auto it=pending_.begin(); it!=pending_.end();) {
        auto& result = it->second.result;
        if (result.wait_for(std::chrono::seconds(0))!=std::future_status::ready) { ++it; continue; }
        insert(it->first,result.get());
        it = pending_.erase(it);
    }

    // Plan independently of completion order. The cap on internal nodes
    // keeps all ancestors and leaves within the LRU budget even after culling.
    std::priority_queue<std::pair<double,Key>> work;
    std::set<Key> split, wanted;
    auto visit = [&](Key k) {
        const double pixels = view.error(k);
        if (pixels<0) return;
        wanted.insert(k);
        if (pixels>0.9 && k.level<maxLevel) work.emplace(pixels,k);
        auto it=cache_.find(k);
        if (it!=cache_.end()) it->second.used=tick_;
        else if (!k.level) insert(k,build(k,terrain));
        else if (pending_.size()<queueLimit && !pending_.contains(k)) {
            pending_.emplace(k,jobs_.submit([k,terrain](CancellationToken) { return build(k,terrain); }));
        }
    };
    for (int face=0; face<6; ++face) visit({face});
    size_t budget=wanted.size();
    while (!work.empty() && budget+3<=maxTiles && split.size()<96) {
        const Key k=work.top().second;
        work.pop();
        split.insert(k);
        auto before=wanted.size();
        for (int i=0; i<4; ++i) visit(k.child(i));
        // Charge at least one leaf per branch for a pending parent.
        if (wanted.size()>before) budget+=wanted.size()-before-1;
    }
    std::vector<Key> leaves;
    auto emit = [&](auto&& self,Key k)->void {
        if (!wanted.contains(k)) return;
        bool ready=split.contains(k);
        for (int i=0; ready && i<4; ++i) {
            const Key child=k.child(i);
            ready=!wanted.contains(child) || cache_.contains(child);
        }
        if (ready) for (int i=0; i<4; ++i) self(self,k.child(i));
        else leaves.push_back(k);
    };
    for (int f=0; f<6; ++f) emit(emit,{f});
    if (!mesh_ || leaves!=visible_) {
        auto next=std::make_shared<Mesh>();
        next->reserve(leaves.size());
        for (auto k:leaves) next->push_back(cache_.at(k).tile);
        visible_=std::move(leaves);
        mesh_=std::move(next);
    }
    return mesh_;
}

void Stream::trim() {
    for (auto& [k,job]:pending_) job.cancel();
    pending_.clear();
    cache_.clear();
    visible_.clear();
    mesh_.reset();
}
} // namespace lsg::planet
