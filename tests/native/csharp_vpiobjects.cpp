// Application side of csharp_vpiobjects.sv.
#include "Vt.h"
#include "vpi_user.h"
#include "sv_vpi_user.h"
#include <cstdio>
#include <cstring>
#include <string>

static int changes = 0;
static int last_index = -1, last_value = -1;
static PLI_INT32 on_change(p_cb_data cb) {
    ++changes;
    last_index = cb->index;
    last_value = cb->value->value.integer;
    return 0;
}
static vpiHandle find(const char* name, vpiHandle in = nullptr) { return vpi_handle_by_name(const_cast<char*>(name), in); }
static int read(vpiHandle h) {
    s_vpi_value v{};
    v.format = vpiIntVal;
    vpi_get_value(h, &v);
    return v.value.integer;
}
static void write(vpiHandle h, int x, int flags = vpiNoDelay) {
    s_vpi_value v{};
    v.format = vpiIntVal;
    v.value.integer = x;
    vpi_put_value(h, &v, nullptr, flags);
}
#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static int check(Vt& model) {
    Verilated::fatalOnVpiError(false);
    model.clk = 0;
    // Registration locals and the instance-name argument must never hide port storage.
    model.d = 42;
    CHECK(find("t.d") && read(find("t.d")) == 42);
    write(find("t.d"), 17, vpiInertialDelay);
    write(find("t.name"), 18);
    write(find("t.t0"), 19);
    write(find("t.s0"), 20);
    VerilatedVpi::doInertialPuts();
    CHECK(model.d == 17 && model.name == 18 && model.t0 == 19 && model.s0 == 20);
    model.eval();
    // Only marked declarations can be found.
    CHECK(!find("t.hidden") && find("t.narrow") && find("t.fixed"));
    vpiHandle narrow = find("t.narrow"), wide = find("t.wide"), pair = find("t.pair"), pairs = find("t.pairs");
    CHECK(vpi_get(vpiType, narrow) == vpiReg && vpi_get(vpiSize, narrow) == 8 && read(narrow) == 0x12);
    // The names of two handles stay valid side by side.
    const char* a = vpi_get_str(vpiFullName, narrow);
    const char* b = vpi_get_str(vpiFullName, wide);
    CHECK(!std::strcmp(a, "t.narrow") && !std::strcmp(b, "t.wide"));
    // A read-only signal refuses a write and keeps its value.
    write(find("t.fixed"), 1);
    CHECK(vpi_chk_error(nullptr) && read(find("t.fixed")) == 0x34);

    s_vpi_value v{};
    v.format = vpiHexStrVal;
    char digits[] = "589abcdef01234567";
    v.value.str = digits;
    vpi_put_value(wide, &v, nullptr, vpiNoDelay);
    vpi_get_value(wide, &v);
    CHECK(!std::strcmp(v.value.str, "00000000589abcdef01234567"));
    write(vpi_handle_by_index(narrow, 3), 1);
    CHECK(read(narrow) == 0x1a);

    CHECK(vpi_get(vpiType, pair) == vpiStructVar && vpi_get(vpiType, pairs) == vpiRegArray);
    write(find("low", pair), 0x55);
    write(find("t.pair.high"), 0x1234);
    write(find("t.pairs[1].high"), 0xabcd);
    CHECK(read(find("t.pair.low")) == 0x55 && read(find("t.pairs[1].high")) == 0xabcd && read(find("t.pairs[0].high")) == 0);

    // One callback for a whole array, with the element that changed.
    s_cb_data cb{};
    s_vpi_value now{};
    now.format = vpiIntVal;
    cb.reason = cbValueChange;
    cb.cb_rtn = on_change;
    cb.obj = find("t.up");
    cb.value = &now;
    vpiHandle watch = vpi_register_cb(&cb);
    VerilatedVpi::callValueCbs();
    CHECK(changes == 0);
    write(find("t.up[2]"), 0x77);
    VerilatedVpi::callValueCbs();
    CHECK(changes == 1 && last_index == 2 && last_value == 0x77);
    vpi_remove_cb(watch);

    // IEEE 1800-2023 38.35: the index names the first element, for either direction.
    s_vpi_arrayvalue array{};
    array.format = vpiIntVal;
    PLI_INT32 first = 3;
    vpi_get_value_array(find("t.down"), &array, &first, 2);
    CHECK(!vpi_chk_error(nullptr) && array.value.integers[0] == 4 && array.value.integers[1] == 3);
    first = 0;
    vpi_get_value_array(find("t.up"), &array, &first, 2);
    CHECK(array.value.integers[0] == 1 && array.value.integers[1] == 2);

    vpiHandle net = find("t.net");
    CHECK(read(find("t.net_forced")) == 0);
    write(net, 0xf0, vpiForceFlag);
    CHECK(!vpi_chk_error(nullptr));
    write(narrow, 1, vpiForceFlag);
    CHECK(vpi_chk_error(nullptr));
    model.eval();
    CHECK(read(net) == 0xf0);
    CHECK(read(find("t.net_forced")) == 1 && read(find("t.sources")) == 1 && read(find("t.drive_one")) == 1);
    write(find("t.driver"), 0);
    model.eval();
    CHECK(read(net) == 0xf0 && read(find("t.net_forced")) == 1 && read(find("t.drive_zero")) == 1);
    write(find("t.driver"), 0x0f);
    model.eval();
    model.clk = 1;
    model.eval();
    CHECK(read(find("t.seen")) == 1 && read(find("t.assigned")) == 0x0f);
    s_vpi_value back{};
    back.format = vpiIntVal;
    vpi_put_value(net, &back, nullptr, vpiReleaseFlag);
    CHECK(read(net) == 0x0f && back.value.integer == 0x0f);

    model.eval();
    CHECK(read(find("t.net_forced")) == 0 && read(find("t.drive_one")) == 1);
    CHECK(read(find("limits::DEPTH")) == 5);
    v.format = vpiStringVal;
    vpi_get_value(find("t.NAME"), &v);
    CHECK(!vpi_chk_error(nullptr) && !std::strcmp(v.value.str, "vpi"));
    CHECK(vpi_release_handle(narrow) == 1 && vpi_release_handle(narrow) == 0);
    return 0;
}

int main() {
    VerilatedContext context;
    Vt model(&context);
    if (check(model)) return 2;
    model.final();
    std::puts("VPIOBJECTS_OK");
}
