// VSIM-M10-QUAL-242. Enumerate all directed three-object graphs with
// two ordered slots per object. Each slot is null or names one object.
// Compute reachability by transitive closure, independent of the model's
// work list. A frozen x is deliberately outside its receiver's interval.
#include "Vt.h"
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <memory>

int main() {
    VerilatedContext context;
    Vt model(&context);
    if (!context.gotFinish() || context.gotError() || model._aborted) return 2;
    Vt::_Owner owner(&model);
    using Object=Vt::cls_0_Sample;
    std::array<std::shared_ptr<Object>,3> nodes;
    for (auto& node:nodes) {
        node=std::make_shared<Object>();
        node->__sv_new();
    }
    unsigned success=0,attempts=0;
    for (unsigned shape=0;shape<4096;++shape) {
        std::array<unsigned,3> reach{1,2,4};
        for (unsigned i=0;i<3;++i) {
            for (unsigned slot=0;slot<2;++slot) {
                const auto dest=(shape>>(4*i+2*slot))&3;
                auto& link=slot ? nodes[i]->f_second : nodes[i]->f_first;
                link=dest ? nodes[dest-1] : nullptr;
                if (dest) reach[i]|=1u<<(dest-1);
            }
        }
        for (unsigned k=0;k<3;++k)
            for (auto& mask:reach)
                if (mask&(1u<<k)) mask|=reach[k];

        for (unsigned frozen=0;frozen<8;++frozen) {
            for (unsigned i=0;i<3;++i) {
                auto& n=*nodes[i];
                n._rand_enabled_f_x=!(frozen&(1u<<i));
                n.f_low=10*i+1;
                n.f_high=10*i+8;
                n.f_x=101+i;
            }
            const unsigned seed=408002+attempts++;
            nodes[0]->_rng.seed(seed);
            const bool ok=nodes[0]->_randomize();
            const bool expected=(reach[0]&frozen)==0;
            bool valid=ok==expected && !context.gotError() && !model._aborted;
            for (unsigned i=0;i<3;++i) {
                const auto& n=*nodes[i];
                valid &= n.f_low==10*i+1 && n.f_high==10*i+8;
                valid &= ok && (reach[0]&(1u<<i)) ?
                    n.f_x>=10*i+1 && n.f_x<=10*i+8 : n.f_x==101+i;
            }
            if (ok) {
                // Aliases and cycles must consume the same random stream
                // as one independent draw per distinct reachable object.
                Object isolated;
                isolated.__sv_new();
                isolated.f_low=1;
                isolated.f_high=8;
                isolated._rng.seed(seed);
                for (int n=std::popcount(reach[0]);n>0;--n)
                    valid &= isolated._randomize()!=0;
                valid &= isolated._rng==nodes[0]->_rng;
            }
            if (!valid) {
                std::fprintf(stderr,"counterexample seed=%u shape=%u frozen=%u reachable=%u expected=%d ok=%d\n",
                    seed,shape,frozen,reach[0],int(expected),int(ok));
                return 1;
            }
            success+=ok;
        }
    }
    // These fixtures deliberately contain shared_ptr cycles.
    for (auto& n:nodes) {
        n->f_first.reset();
        n->f_second.reset();
    }
    std::printf("LIVE_ORACLE_OK feasible=%u infeasible=%u\n",success,attempts-success);
}
