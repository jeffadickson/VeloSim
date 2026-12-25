// Application side of csharp_tiedroot.sv.
#include "Vt.h"
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); return 2; } } while (0)

static void tick(Vt& model, int d) {
    model.d = static_cast<uint8_t>(d);
    model.clk = 0;
    model.eval();
    model.clk = 1;
    model.eval();
}

int main() {
    VerilatedContext context;
    Vt model(&context);
    auto& on = model.rootp->t__DOT__u__DOT__on;
    auto& level = model.rootp->t__DOT__u__DOT__level;
    tick(model, 5);
    CHECK(on == 0 && level == 8 && model.q == 0);
    model.clk = 0;
    model.eval();
    on = 1;
    model.eval();
    CHECK(level == 10 && model.rootp->t__DOT__v__DOT__level == 8);
    tick(model, 7);
    CHECK(model.q == 7 && model.other == 0);
    model.final();
    std::puts("TIEDROOT_OK");
}
