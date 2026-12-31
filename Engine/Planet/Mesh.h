#pragma once
#include <array>
#include <compare>
#include <cstdint>
#include <vector>
#include "Mathematics/Vec3.h"

namespace lsg::planet {
inline constexpr int cells = 12, side = cells+1, maxLevel = 8, maxTiles = 144;
struct Key {
    int face, level = 0, x = 0, y = 0;
    auto operator<=>(const Key&) const = default;
    Key child(int i) const { return {face,level+1,2*x+i%2,2*y+i/2}; }
};

// Integer cube coordinates make shared samples identical even across faces
// with opposite edge directions. The two grid tangents cross outwards.
inline Vec3d direction(Key k, int i, int j) {
    const double size = cells*(1<<k.level);
    const double u = (2*(k.x*cells+i)-size)/size, v = (2*(k.y*cells+j)-size)/size;
    const Vec3d cube[]{{1,v,-u},{-1,v,u},{u,1,-v},{u,-1,v},{u,v,1},{-u,v,-1}};
    const auto p = cube[k.face];
    return p*(1/p.length());
}

struct Vertex {
    float x,y,z, height;
    Vec3d point() const { return {x,y,z}; }
};
using Tile = std::array<Vertex,side*side + 4*side>;
using Mesh = std::vector<Tile>;
inline constexpr int indicesPerTile = 6*cells*(cells+4);
static_assert(maxTiles*Tile{}.size() <= 65536);

inline int edge(int e, int i) {
    const int starts[]{0,cells,side*side-1,cells*side};
    const int steps[]{1,side,-1,-side};
    return starts[e]+steps[e]*i;
}

// Every patch shares the same topology. Reuse one 16-bit index buffer for
// any prefix of the tile budget, including the radial skirts at LOD edges.
inline std::vector<uint16_t> indices() {
    std::vector<uint16_t> out;
    out.reserve(maxTiles*indicesPerTile);
    for (int t=0; t<maxTiles; ++t) {
        auto quad = [&](int a,int b,int c,int d) {
            for (int i : {a,b,c,c,b,d}) out.push_back(uint16_t(t*Tile{}.size()+i));
        };
        for (int y=0; y<cells; ++y) for (int x=0; x<cells; ++x) {
            int a = y*side+x;
            quad(a,a+1,a+side,a+side+1);
        }
        for (int e=0; e<4; ++e) for (int i=0; i<cells; ++i) {
            int bottom = side*side+e*side+i;
            quad(bottom,bottom+1,edge(e,i),edge(e,i+1));
        }
    }
    return out;
}

template<class Height>
Tile build(Key k, Height sample) {
    Tile tile;
    for (int j=0; j<side; ++j) for (int i=0; i<side; ++i) {
        const auto n = direction(k,i,j);
        const float h = sample(n);
        const auto p = n*(1.0+std::max(0.f,h));
        tile[j*side+i] = {float(p.x),float(p.y),float(p.z),h};
    }
    for (int e=0; e<4; ++e) for (int i=0; i<side; ++i) {
        const auto& top = tile[edge(e,i)];
        const auto p = top.point()*(0.984/top.point().length());
        tile[side*side+e*side+i] = {float(p.x),float(p.y),float(p.z),top.height};
    }
    return tile;
}
} // namespace lsg::planet
