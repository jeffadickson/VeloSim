// VSIM-M10-QUAL-215. Enumerate all initial triples and enable masks.
// Check the generated class against the four legal triples, independently
// of the order in which the solver assigns variables.
#include "Vt.h"
#include <cstdio>

int main() {
    Vt model;
    Vt::_Owner owner(&model);
    Vt::cls_1_Chain obj;
    obj._rng.seed(316003);
    unsigned feasible=0;
    for (unsigned mask=0;mask<8;++mask) {
        obj._rand_enabled_f_first=(mask & 1)!=0;
        obj._rand_enabled_f_middle=(mask & 2)!=0;
        obj._rand_enabled_f_last=(mask & 4)!=0;
        for (unsigned seed=0;seed<64;++seed) {
            const unsigned a=seed/16,b=(seed/4)%4,c=seed%4;
            obj.f_first=a;
            obj.f_middle=b;
            obj.f_last=c;
            const auto allowed=[&](unsigned x,unsigned y,unsigned z) {
                return x<y && y<z && z<4 && ((mask & 1) || x==a) &&
                    ((mask & 2) || y==b) && ((mask & 4) || z==c);
            };
            const bool expected=allowed(0,1,2) || allowed(0,1,3) || allowed(0,2,3) || allowed(1,2,3);
            const bool success=obj._randomize()!=0;
            const bool valid=success ? allowed(obj.f_first,obj.f_middle,obj.f_last) :
                obj.f_first==a && obj.f_middle==b && obj.f_last==c;
            if (success!=expected || !valid) {
                std::fprintf(stderr,"order mismatch mask=%u input=%u,%u,%u\n",mask,a,b,c);
                return 1;
            }
            feasible+=success;
        }
    }
    std::printf("ORDER_ORACLE_OK feasible=%u infeasible=%u\n",feasible,512-feasible);
}
