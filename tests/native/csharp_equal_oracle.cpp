// VSIM-M10-QUAL-226. Exhaustive oracle over all triples of nonempty
// intervals in [-2,2]. Enumerate legal tuples directly, independently
// of the sampler's rectangle decomposition.
#include "velosim_verilated.hpp"
#include <array>
#include <cstdio>
#include <set>
#include <vector>

int main() {
    using namespace vsim_rt;
    std::mt19937_64 rng(340002);
    std::vector<EqualRange> domains;
    for (int lo=-2;lo<=2;++lo) for (int hi=lo;hi<=2;++hi)
        domains.push_back({lo,hi});
    using Tuple=std::array<int64_t,3>;
    unsigned feasible=0, impossible=0;
    for (auto z:domains) for (auto x:domains) for (auto y:domains) {
        std::set<Tuple> legal;
        for (auto i=z.lo;i<=z.hi;++i) for (auto j=x.lo;j<=x.hi;++j)
            for (auto k=y.lo;k<=y.hi;++k) if (i==j || i==k) legal.insert({i,j,k});
        std::set<Tuple> observed;
        if (legal.empty()) ++impossible; else ++feasible;
        for (unsigned trial=0;trial<(legal.empty() ? 1u : 2048u);++trial) {
            int64_t a=7,b=8,c=9;
            const bool solved=draw_equal_choice(rng,z,x,y,a,b,c);
            if (solved!=!legal.empty()) return 1;
            if (!solved) {
                if (a!=7 || b!=8 || c!=9) return 2;
                continue;
            }
            if (!legal.contains({a,b,c})) return 3;
            observed.insert({a,b,c});
        }
        if (observed!=legal) return 4;
    }
    EqualRange all{-2147483648LL,2147483647LL};
    int64_t a=0,b=0,c=0;
    for (int n=0;n<4096;++n)
        if (!draw_equal_choice(rng,all,all,all,a,b,c) || (a!=b && a!=c)) return 5;
    for (auto bad:{EqualRange{2,1},EqualRange{-2147483649LL,0},EqualRange{0,2147483648LL}})
        if (draw_equal_choice(rng,bad,all,all,a,b,c) ||
            draw_equal_choice(rng,all,bad,all,a,b,c) ||
            draw_equal_choice(rng,all,all,bad,a,b,c)) return 6;
    std::printf("legal=%u empty=%u\n",feasible,impossible);
}
