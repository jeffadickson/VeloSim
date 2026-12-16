// Independent finite oracle for the emitted signed three-cell solver.
// Uses integer enumeration, not the generator's propagation algorithm.
#include "Vt.h"
#include <array>
#include <cstdio>
#include <random>

int main() {
    std::mt19937_64 inputs(271001), draws(271002);
    unsigned feasible=0;
    for (unsigned trial=0; trial<4096; ++trial) {
        Vt::_GraphDraw<3> graph;
        std::array<uint32_t,3> fields{0,1,2};
        const auto before=fields;
        const bool shared=inputs()%4==0;
        std::array<int,3> ids{0,1,shared ? 0 : 2};
        std::array<bool,3> active{};
        std::array<int,3> low{},high{};
        for (int i=0;i<3;++i) {
            const bool enabled=inputs()%4!=0;
            active[ids[i]] |= enabled;
            graph.bind(i,fields[ids[i]],enabled);
            low[i]=int(inputs()%4)-3;
            high[i]=int(inputs()%4);
            graph.range(i,low[i],high[i]);
        }
        const unsigned mask=inputs()%32;
        const int upper=int(inputs()%13)-6;
        if (mask&1) graph.equal(0,1);
        if (mask&2) graph.order.push_back({0,1});
        if (mask&4) graph.order.push_back({1,2});
        if (mask&8) graph.order.push_back({2,0});
        if (mask&16) graph.sums.push_back({0,2,upper});
        auto legal=[&](int x,int y,int z) {
            int values[]{x,y,z};
            for (int i=0;i<3;++i)
                if (values[i]<low[i] || values[i]>high[i] ||
                    (!active[ids[i]] && values[i]!=int(before[ids[i]]))) return false;
            return (!shared || x==z) && (!(mask&1) || x==y) &&
                (!(mask&2) || x<y) && (!(mask&4) || y<z) &&
                (!(mask&8) || z<x) && (!(mask&16) || x+z<=upper);
        };
        bool expected=false;
        for (int x=-3;x<=3;++x) for (int y=-3;y<=3;++y)
            for (int z=-3;z<=3;++z) expected |= legal(x,y,z);
        const bool ok=graph.solve(draws);
        auto value=[&](int i){ return std::bit_cast<int32_t>(fields[ids[i]]); };
        if (ok!=expected || (ok && !legal(value(0),value(1),value(2))) ||
            (!ok && before!=fields) || (shared && fields[2]!=before[2])) {
            std::fprintf(stderr,"graph counterexample trial=%u mask=%u shared=%d upper=%d\n",
                         trial,mask,int(shared),upper);
            return 1;
        }
        feasible+=ok;
    }
    std::printf("GRAPH_ORACLE_OK feasible=%u infeasible=%u\n",feasible,4096-feasible);
}
