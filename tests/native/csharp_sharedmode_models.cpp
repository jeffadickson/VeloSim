#include "Vt.h"
#include <cstdio>
// A deliberately white-box check for two simultaneously live models.
int main() {
    VerilatedContext first, second;
    Vt a(&first);
    if (first.gotError() || !first.gotFinish() || !a.s0_a || !a.s1_b) return 1;
    a.cs0_x=11;
    a._shared_rules_cls_0_Settings=0;
    a._rand_enabled_cs0_x=true;
    Vt b(&second);
    if (second.gotError() || !second.gotFinish() || !b.s0_a || !b.s1_b) return 2;
    if (b._shared_rules_cls_0_Settings!=1 || a._shared_rules_cls_0_Settings!=0) return 3;
    if (b._rand_enabled_cs0_x || !a._rand_enabled_cs0_x || a.cs0_x!=11) return 4;
    b.s0_a->cs0_x=9;
    if (b.s1_b->cs0_x!=9 || a.s1_b->cs0_x!=11) return 5;
    a.final(); b.final();
    std::puts("TWO_MODELS_OK");
}
