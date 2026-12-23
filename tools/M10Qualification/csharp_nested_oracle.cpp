// VSIM-M10-QUAL-241. Independent check for Verilator v5.050
// t_constraint_global_nested. The driver prints values but tests only
// the return status. Build against that driver's generated C# Vt.h.
#include "Vt.h"
#include <array>
#include <cstdint>
#include <cstdio>
#include <set>

int main() {
    VerilatedContext context;
    Vt model(&context);
    // These zero-time models execute the original initial block in
    // their constructor. Distinguish startup errors from oracle failures.
    if (!context.gotFinish() || context.gotError() || model._aborted) return 2;
    Vt::_Owner owner(&model);
    Vt::cls_2_Top top;
    top.__sv_new();
    top._rng.seed(407003);
    using Tuple=std::array<uint32_t,3>;
    std::set<Tuple> feasible,seen;
    // Project the source ranges and both cross-object inequalities.
    for (uint32_t y=1;y<=5;++y)
        for (uint32_t x=5;x<=15;++x)
            for (uint32_t v=1;v<=10;++v)
                if (y<v && v<x) feasible.insert({y,x,v});
    for (unsigned draw=0;draw<16384;++draw) {
        if (!top._randomize() || context.gotError() || model._aborted ||
            !top.f_m_mid || !top.f_m_mid->f_m_inner) {
            std::fprintf(stderr,"failed draw %u\n",draw);
            return 1;
        }
        Tuple t{top.f_m_y,top.f_m_mid->f_m_x,top.f_m_mid->f_m_inner->f_m_val};
        if (!feasible.contains(t)) {
            std::fprintf(stderr,"draw %u illegal y=%u x=%u v=%u\n",draw,t[0],t[1],t[2]);
            return 1;
        }
        seen.insert(t);
    }
    std::printf("nested seed=407003 draws=16384 seen=%zu feasible=%zu\n",seen.size(),feasible.size());
    return seen==feasible ? 0 : 1;
}
