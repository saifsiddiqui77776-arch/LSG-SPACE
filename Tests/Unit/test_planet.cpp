#include <cstdio>
#include <map>
#include "Planet/Terrain.h"

using namespace lsg;
using namespace lsg::planet;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main() {
    auto ix = indices();
    CHECK(ix.size()==maxTiles*indicesPerTile);
    for (size_t i=0; i<ix.size(); ++i) CHECK(ix[i]/Tile{}.size()==i/indicesPerTile);
    std::map<std::array<float,3>,int> boundary;
    for (int f=0; f<6; ++f) {
        auto tile = build({f},[](Vec3d){ return 0.f; });
        for (int i=0; i<cells*cells*6; i+=3) {
            auto a=tile[ix[i]].point(), b=tile[ix[i+1]].point(), c=tile[ix[i+2]].point();
            CHECK((b-a).cross(c-a).dot(a)>0);
        }
        for (int e=0; e<4; ++e) for (int i=0; i<side; ++i) {
            auto v = tile[edge(e,i)];
            CHECK(std::abs(v.point().length()-1)<1e-6);
            CHECK(tile[side*side+e*side+i].point().length()<0.99);
            if (i<cells) ++boundary[{v.x,v.y,v.z}];
        }
        for (int i=0; i<=cells/2; ++i)
            CHECK((direction({f},i,0)-direction(Key{f}.child(0),2*i,0)).length()==0);
    }
    CHECK(boundary.size()==12*(cells-1)+8);
    for (auto& [p,count] : boundary) CHECK(count==2 || count==3);
    Terrain terrain;
    int ocean=0,land=0,peaks=0;
    for (int f=0; f<6; ++f) {
        auto coarse = build({f},terrain);
        for (int q=0; q<4; ++q) {
            auto fine = build(Key{f}.child(q),terrain);
            for (int i=0; i<=cells; i+=2) for (int j=0; j<=cells; j+=2) {
                auto a = fine[j*side+i];
                auto b = coarse[(j+cells*(q/2))/2*side+(i+cells*(q%2))/2];
                CHECK(a.height==b.height && (a.point()-b.point()).length()==0);
                CHECK(std::abs(a.height)<=relief);
                CHECK(std::abs(a.point().length()-1-std::max(0.f,a.height))<1e-6);
                ocean += a.height<0;
                land += a.height>0;
                peaks += a.height>0.012;
            }
        }
    }
    CHECK(land>250 && ocean>400 && peaks>5);
    CHECK(terrain({0,1,0})!=Terrain{19}({0,1,0}));
    CHECK(std::abs(terrain({0,1,0})-terrain({1e-8,1,0}))<1e-6);
}
