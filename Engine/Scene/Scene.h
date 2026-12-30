#pragma once
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <string>
#include <utility>
#include <unordered_map>
#include <vector>
#include <optional>
#include "Scene/Transform.h"

namespace lsg {
using ObjectId = uint64_t;
enum class Kind { Group, Sky, Beacon };
struct Object {
    Kind kind = Kind::Group;
    std::string name;
    double radius = 0;
};

// Single-owner tree. Zero is the permanent root. IDs are never recycled
// within a scene, even when an entire branch is unloaded.
class Scene {
public:
    struct Node {
        ObjectId parent = 0;
        std::vector<ObjectId> children;
        Object object;
        bool enabled = true;
        Transform local{};
    };

    const Node* find(ObjectId id) const {
        auto it = nodes_.find(id);
        return it == nodes_.end() ? nullptr : &it->second;
    }

    bool setLocal(ObjectId id, Transform transform) {
        if (!id || !find(id) || !transform.normalize()) return false;
        nodes_.at(id).local = transform;
        return true;
    }

    // Stop at the camera's reference frame before adding any galactic offset.
    // Frame zero requests world coordinates. No cached descendants to invalidate.
    std::optional<Transform> transform(ObjectId id, ObjectId frame = 0) const {
        if (!find(id)) return std::nullopt;
        Transform result;
        while (id != frame) {
            if (!id) return std::nullopt;
            const auto& node = nodes_.at(id);
            result = node.local.compose(result);
            id = node.parent;
        }
        if (!result.normalize()) return std::nullopt;
        return result;
    }

    bool setEnabled(ObjectId id, bool enabled) {
        if (!id || !find(id)) return false;
        nodes_.at(id).enabled = enabled;
        return true;
    }

    bool active(ObjectId id) const {
        if (!find(id)) return false;
        for (auto p = id; p; p = nodes_.at(p).parent)
            if (!nodes_.at(p).enabled) return false;
        return true;
    }

    ObjectId create(ObjectId parent = 0, Object object = {}) {
        if (!next_ || !find(parent) || !std::isfinite(object.radius) || object.radius < 0 ||
            (object.kind == Kind::Beacon && object.radius == 0)) return 0;
        const auto id = next_++;
        nodes_.emplace(id, Node{parent, {}, std::move(object)});
        try {
            nodes_.at(parent).children.push_back(id);
        } catch (...) {
            nodes_.erase(id);
            throw;
        }
        return id;
    }

    bool reparent(ObjectId id, ObjectId parent) {
        if (!id || !find(id) || !find(parent)) return false;
        for (auto p = parent; p; p = nodes_.at(p).parent)
            if (p == id) return false;
        auto& node = nodes_.at(id);
        if (parent != node.parent) {
            nodes_.at(parent).children.push_back(id);
            unlink(id, node.parent);
            node.parent = parent;
        }
        return true;
    }

    bool remove(ObjectId id) {
        if (!id || !find(id)) return false;
        unlink(id, nodes_.at(id).parent);
        // Pop the last child on descent. No recursion or temporary allocation.
        auto current = id;
        for (;;) {
            auto& node = nodes_.at(current);
            if (!node.children.empty()) {
                current = node.children.back();
                node.children.pop_back();
            } else {
                const auto parent = node.parent;
                nodes_.erase(current);
                if (current == id) return true;
                current = parent;
            }
        }
    }

private:
    void unlink(ObjectId id, ObjectId parent) {
        auto& siblings = nodes_.at(parent).children;
        siblings.erase(std::find(siblings.begin(), siblings.end(), id));
    }
    ObjectId next_ = 1;
    std::unordered_map<ObjectId, Node> nodes_{{0, Node{}}};
};
} // namespace lsg
