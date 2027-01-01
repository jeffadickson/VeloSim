// Replay the generator's twelve source changes without a timed SV process.
// Read the actual counts and resolved bit through VPI for comparison with
// the independent answer in the first line of the original design.
#include "Vt.h"
#include <cstdio>

int main() {
    VerilatedContext context;
    Vt model(&context);
    model.eval();
    auto signal = [](const char* path) { return vpi_handle_by_name(const_cast<char*>(path), nullptr); };
    auto get = [&](const char* path) {
        s_vpi_value v{};
        v.format = vpiIntVal;
        const auto handle = signal(path);
        if (!handle) return -1;
        vpi_get_value(handle, &v);
        return vpi_chk_error(nullptr) ? -1 : int(v.value.integer);
    };
    const auto bus = signal("t.bus"), step = signal("t.step");
    if (!bus || !step) return 1;
#ifdef DRIVER_FOUR
    std::printf("DRIVERS4");
#else
    std::printf("DRIVERS");
#endif
    for (int i = 0; i < 12; ++i) {
        s_vpi_value v{};
        v.format = vpiIntVal;
        v.value.integer = i;
        vpi_put_value(step, &v, nullptr, vpiNoDelay);
        if (vpi_chk_error(nullptr)) return 2;
        model.eval();
        const int action = get("t.host_op");
        if (action) {
            v.format = vpiScalarVal;
            switch (action) {
            case '0': v.value.scalar = vpi0; break;
            case '1': v.value.scalar = vpi1; break;
            case 'x': v.value.scalar = vpiX; break;
            case 'z': v.value.scalar = vpiZ; break;
            case 'r': break;
            default: return 3;
            }
            vpi_put_value(bus, &v, nullptr, action == 'r' ? vpiReleaseFlag : vpiForceFlag);
            if (vpi_chk_error(nullptr)) return 4;
            model.eval();
        }
        std::printf(" %d%d%d%d%d%d%d", get("t.multiple"), get("t.flag"), get("t.total"),
                    get("t.zeros"), get("t.ones"), get("t.unknowns"), get("t.busy"));
#ifdef DRIVER_FOUR
        v.format = vpiScalarVal;
        vpi_get_value(bus, &v);
        if (vpi_chk_error(nullptr)) return 5;
        switch (v.value.scalar) {
        case vpi0: std::putchar('0'); break;
        case vpi1: std::putchar('1'); break;
        case vpiX: std::putchar('x'); break;
        case vpiZ: std::putchar('z'); break;
        default: return 6;
        }
#endif
    }
    std::puts("");
    model.final();
    return context.gotError();
}
