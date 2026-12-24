// Independent finite oracle for object pins. Enumerate all tuples and
// maximize the preference bit vector, with later pins more significant.
#include "Vt.h"
#include <array>
#include <random>
#include <cstdio>

int main() {
    std::mt19937_64 inputs(322002), draws(322003);
    unsigned feasible=0;
    for (unsigned trial=0;trial<8192;++trial) {
        Vt::_PinDraw<5> graph;
        std::array<uint32_t,5> slots{0,1,1,2,0};
        const auto old=slots;
        const bool shared=inputs()%2;
        std::array<unsigned,5> id{0,1,shared?0u:2u,3,4};
        std::array<bool,5> active{};
        for (unsigned i=0;i<5;++i) {
            bool enabled=inputs()%4!=0;
            active[id[i]]|=enabled;
            graph.bind(i,slots[id[i]],enabled,i<3);
        }
        for (unsigned i=3;i<5;++i) {
            auto a=static_cast<uint32_t>(inputs()%4),b=static_cast<uint32_t>(inputs()%4);
            graph.hard.push_back({i,std::min(a,b),std::max(a,b),-1});
        }
        for (unsigned i=0;i<4;++i) {
            auto bit=static_cast<uint32_t>(inputs()%2);
            graph.hard.push_back({inputs()%3,bit,bit,static_cast<int>(inputs()%4)-1});
        }
        for (unsigned i=0;i<8;++i) {
            auto j=inputs()%5;
            auto value=static_cast<uint32_t>(inputs()%(j<3?2:4));
            graph.soft.push_back({j,value,value,-1});
        }
        auto score=[&](const std::array<uint32_t,5>& v) {
            for (unsigned i=0;i<5;++i)
                if (v[i]!=v[id[i]] || (!active[id[i]] && v[i]!=old[id[i]])) return -1;
            for (auto p:graph.hard)
                if ((p.guard<0 || v[p.guard]) && (v[p.target]<p.lo || v[p.target]>p.hi)) return -1;
            int rank=0;
            for (size_t i=0;i<graph.soft.size();++i) {
                auto p=graph.soft[i];
                if (v[p.target]==p.lo) rank|=1<<i;
            }
            return rank;
        };
        int best=-1;
        for (unsigned m=0;m<128;++m)
            best=std::max(best,score({m&1,(m>>1)&1,(m>>2)&1,(m>>3)&3,m>>5}));
        const auto ok=graph.solve(draws);
        if (ok!=(best>=0) || slots!=old ||
            (ok && score({graph.value(0),graph.value(1),graph.value(2),graph.value(3),graph.value(4)})!=best)) {
            std::fprintf(stderr,"pin oracle mismatch at trial %u, best %d\n",trial,best);
            return 1;
        }
        feasible+=ok;
    }
    std::printf("PIN_ORACLE_OK feasible=%u infeasible=%u\n",feasible,8192-feasible);
    return feasible==0 || feasible==8192;
}
