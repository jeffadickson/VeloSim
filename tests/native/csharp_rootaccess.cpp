// Application side of csharp_rootaccess.sv.
#include "Vt.h"
#include <cstdio>
#include <string>

#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static std::string noted, noted_scope;
extern "C" void note(const char* text) {
    noted = text;
    noted_scope = svGetNameFromScope(svGetScope());
}

static void tick(Vt& m, int step) {
    m.step = static_cast<uint8_t>(step);
    m.clk = 0;
    m.eval();
    m.clk = 1;
    m.eval();
}

static int check(Vt& m) {
    auto* const root = m.rootp;
    auto& stage = root->t__DOT__u__DOT__stage;
    auto& held = root->t__DOT__u__DOT__held;
    auto& seen = root->t__DOT__u__DOT__seen;
    // A port named like the change accumulator in _host_sync must still be forced and released.
    m.c = 1;
    root->t__DOT__c__VforceEn = 7;
    root->t__DOT__c__VforceVal = 5;
    m.in = 0x20;
    m.wide.w[0] = 0x100;
    m.wide.w[1] = 0;
    tick(m, 0);
    CHECK(m.c == 5);
    root->t__DOT__c__VforceEn = 0;
    m.eval();
    CHECK(m.c == 1);
    CHECK(stage == 0x20 && held == 0x2f && seen == 0x2f && m.out == 0x21);

    // Subscripts count from the lowest index. A write is seen by the next evaluation.
    root->t__DOT__u__DOT__rows[1] = 1;
    m.eval();
    CHECK(seen == 0x30);
    stage = 0x40;
    m.eval();
    CHECK(held == 0x4f && seen == 0x50);

    // What the host writes over a continuous assignment stays until the assignment gives another value.
    auto& driven = root->t__DOT__u__DOT__driven;
    CHECK(driven == 0x42);
    driven = 9;
    m.eval();
    CHECK(driven == 9);
    stage = 0x41;
    m.eval();
    CHECK(driven == 0x43);
    stage = 0x40;

    // Verilator's scope classes describe the same storage.
    const VerilatedScope* const scope = m.contextp()->scopeFind("host.t.u");
    CHECK(scope && !scope->varFind("clk"));
    const VerilatedVar* const var = scope->varFind("rows");
    CHECK(var && var->vltype() == VLVT_UINT8 && var->udims() == 1 && var->range(0)->left() == 2 && var->range(1)->elements() == 8);
    CHECK(static_cast<uint8_t*>(var->datap())[1] == 1);
    CHECK(noted == "top.t 7" && noted_scope == "$unit");

    // Forced bits keep the forced value, and the design's own value comes back.
    root->t__DOT__u__DOT__held__VforceVal = 0xa0;
    root->t__DOT__u__DOT__held__VforceEn = 0xf0;
    m.eval();
    CHECK(held == 0xaf && seen == 0xb0);
    m.in = 0x31;
    tick(m, 0);
    CHECK(held == 0xae && seen == 0xaf);
    root->t__DOT__u__DOT__held__VforceEn = 0;
    m.eval();
    CHECK(held == 0x3e && seen == 0x3f);

    // The design forces its inputs. What the host drives meanwhile shows after the release.
    tick(m, 1);
    CHECK(m.out == 0x40 && m.wideout.w[0] == ~0x5ULL);
    m.in = 0x52;
    m.wide.w[0] = 0x200;
    m.eval();
    CHECK(m.out == 0x60 && m.wideout.w[0] == ~0x5ULL);
    tick(m, 2);
    CHECK(m.out == 0x53 && m.wideout.w[0] == ~0x5ULL);
    tick(m, 3);
    CHECK(m.wideout.w[0] == ~0x200ULL && m.wideout.w[1] == 0xffff);
    return 0;
}

int main() {
    VerilatedContext context;
    Vt model(&context, "host");
    if (check(model)) return 2;
    model.final();
    std::puts("ROOTACCESS_OK");
}
