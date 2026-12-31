#include <array>
#include <cstdio>
#include "Universe/World.h"
#include "Universe/Nebula.h"
#include "Universe/StarField.h"
#include "Universe/Catalog.h"
#include <set>

using namespace lsg;
using namespace lsg::universe;
static int failures=0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n",__LINE__,#x); ++failures; } } while (0)

int main() {
    static_assert(mix(1)==0x5692161d100b05e5ULL);
    static_assert(mix(0x9e3779b97f4a7c15ULL)==0xe220a8397b1dcdafULL);
    std::array<Star,50> a{},b{};
    const Location origin{0,3,17};
    CHECK(!resolve(Location{},0));
    CHECK(!resolve({0,3,origin.host().systems},0));
    CHECK(!resolve(origin,UINT32_MAX));
    std::set<Address> visited;
    for (const auto& entry:tour) {
        const Location l{defaultSeed,entry.galaxyIndex,entry.systemIndex};
        const auto b=resolve(l,entry.planetIndex).value();
        auto path=std::optional{b.id()};
        for (auto level:{Level::Moon,Level::Planet,Level::Star,Level::System,Level::Galaxy,Level::Universe}) {
            CHECK(path.value().level==level);
            if (level!=Level::Universe) CHECK(visited.insert(*path).second);
            path=path->parent();
        }
        CHECK(!path);
        CHECK(resolve(l,entry.planetIndex)->planet.seed==b.planet.seed);
        CHECK(resolve(l,(entry.planetIndex+1)%b.system.count)->id()!=b.id());
        CHECK(!resolve(l,b.system.count));
        Address gas{defaultSeed,Level::Nebula,entry.galaxyIndex,0,0,2};
        CHECK(gas.parent()->level==Level::Galaxy);
    }
    fillStarField(origin,a);
    fillStarField(Location{1ULL<<48,3,17},b);
    CHECK(a[0].x!=b[0].x);
    fillStarField(Location{0,3,18},b);
    CHECK(a[0].x!=b[0].x);
    fillStarField(origin,b);
    for (size_t i=0;i<a.size();++i) CHECK(a[i].x==b[i].x && a[i].b==b[i].b && a[i].size==b[i].size);
    std::array<int,9> stages{};
    std::array<int,9> types{};
    for (uint32_t i=0;i<6;++i) {
        const auto g=galaxy(defaultSeed,i);
        for (uint32_t n=0;n<50;++n) {
            const auto cloud=nebula(g,n);
            CHECK(cloud.type==Gas(n%5) && cloud.radiusPc>0 && cloud.density>0);
            CHECK(cloud.centerPc.length()<g.radiusPc*1.46);
            CHECK(nebula(g,n).seed==cloud.seed && nebula(g,n+1).seed!=cloud.seed);
        }
        CHECK(g.shape==Shape(i) && g.systems>6000 && g.radiusPc>0);
        CHECK(g.seed!=galaxy(0,i).seed && g.seed!=galaxy(defaultSeed,i+6).seed);
        std::array<int,6> counts{};
        for (uint32_t j=0;j<6000;++j) {
            const auto s=g.site(j);
            const auto star=stellar(g,j);
            ++stages[int(star.stage)];
            CHECK(star.massSolar>0 && star.radiusSolar>0 && star.ageGyr>0 && star.ageGyr<13.8);
            CHECK(std::abs(star.luminositySolar/(star.radiusSolar*star.radiusSolar*std::pow(star.kelvin/5772,4))-1)<1e-12);
            CHECK(star.seed==stellar(g,j).seed && star.seed!=stellar(g,j+1).seed);
            if (j<250) {
                const auto system=systemFor(star);
                double outer=star.primary().radiusKm;
                for (uint32_t k=0;k<system.count;++k) {
                    const auto p=system.planet(k), m=moon(p,star);
                    ++types[int(p.type)];
                    ++types[int(m.type)];
                    CHECK(p.temperatureK>0 && p.gravityMps2>0 && p.waterFraction>=0 && p.waterFraction<=1);
                    CHECK(m.periodSec>0 && m.periodSec<p.periodSec);
                    const auto& orbit=p.body.orbit;
                    CHECK(orbit.axisKm*(1-orbit.eccentricity)>outer+p.body.radiusKm);
                    outer=orbit.axisKm*(1+orbit.eccentricity)+p.body.radiusKm;
                    const std::array bodies{star.primary(),p.body,m.body};
                    CHECK(astro::validSystem(bodies));
                    CHECK(astro::evaluate(bodies,-1e10).has_value());
                }
            }
            CHECK(s.pc.length()<1.46*g.radiusPc);
            CHECK((s.pc-galaxy(defaultSeed,i).site(j).pc).length()==0);
            ++counts[int(s.region)];
            if (s.region==Region::Disk || s.region==Region::Arm) CHECK(std::abs(s.pc.y)<.07*g.radiusPc);
        }
        CHECK(counts[0]>100 && counts[4]>100 && counts[5]>100);
        CHECK((counts[2]>0)==(i<2));
        CHECK((counts[3]>0)==(i==1));
        CHECK((counts[1]>0)==(i<2 || i==3));
    }
    for (int count:stages) CHECK(count>0);
    for (int count:types) CHECK(count>0);
    CHECK(stages[0]>stages[1] && stages[1]>stages[2]);
    return failures ? 1 : 0;
}
