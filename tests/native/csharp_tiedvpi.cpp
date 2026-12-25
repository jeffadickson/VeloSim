// Application side of csharp_tiedvpi.sv.
#include "Vt.h"
#include "vpi_user.h"
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); return 2; } } while (0)

static vpiHandle find(const char* name) { return vpi_handle_by_name(const_cast<char*>(name), nullptr); }
static int read(vpiHandle h) {
    s_vpi_value v{};
    v.format = vpiIntVal;
    vpi_get_value(h, &v);
    return v.value.integer;
}
static void write(vpiHandle h, int x) {
    s_vpi_value v{};
    v.format = vpiIntVal;
    v.value.integer = x;
    vpi_put_value(h, &v, nullptr, vpiNoDelay);
}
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
    tick(model, 5);
    vpiHandle on = find("t.u.on"), tied = find("t.u.tied"), level = find("t.u.level"), other = find("t.v.level");
    CHECK(on && tied && level && other && !find("t.u.hidden"));
    CHECK(read(on) == 0 && read(tied) == 0 && read(level) == 8 && model.q == 0);
    model.clk = 0;
    model.eval();
    write(on, 1);
    model.eval();
    CHECK(read(on) == 1 && read(level) == 10 && read(other) == 8);
    tick(model, 7);
    CHECK(model.q == 7 && model.other == 0);
    write(tied, 1);
    model.eval();
    CHECK(read(level) == 11);
    model.clk = 0;
    model.eval();
    write(on, 0);
    tick(model, 9);
    CHECK(model.q == 7 && read(on) == 0);
    model.final();
    std::puts("TIEDVPI_OK");
}
