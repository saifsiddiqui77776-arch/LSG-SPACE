#include <array>
#include <cstdio>
#include "Universe/Stellar.h"

using namespace lsg;
using namespace lsg::universe;
static int failures=0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n",__LINE__,#x); ++failures; } } while (0)

int main() {
    std::array<int,9> stages{};
    for (uint32_t i=0;i<6;++i) {
        const auto g=galaxy(defaultSeed,i);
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
    CHECK(stages[0]>stages[1] && stages[1]>stages[2]);
    return failures ? 1 : 0;
}
