// Force nets with no SV force and no driver query, then return to the
// unforced path. Check consumers as well as the handle being written.
#include "Vt.h"
#include <cstdio>
#include <cstdint>

int main() {
    VerilatedContext context;
    Vt model(&context);
    model.eval();
    auto signal = [](const char* path) { return vpi_handle_by_name(const_cast<char*>(path), nullptr); };
    auto get = [&](const char* path) {
        s_vpi_value v{};
        v.format = vpiIntVal;
        vpi_get_value(signal(path), &v);
        return vpi_chk_error(nullptr) ? INT32_MIN : v.value.integer;
    };
    auto put = [&](const char* path, int value, int flag) {
        s_vpi_value v{};
        v.format = vpiIntVal;
        v.value.integer = value;
        vpi_put_value(signal(path), &v, nullptr, flag);
        return !vpi_chk_error(nullptr);
    };
    const auto plain = signal("t.plain");
    if (!plain || !signal("t.plain[5]") || signal("t.plain[5]") != vpi_handle_by_index(plain, 5)) return 51;
    if (!put("t.plain[5]", 1, vpiForceFlag) || !put("t.plain_scalar", 1, vpiForceFlag) ||
        !put("t.fixed_value[2]", 0, vpiForceFlag) || !put("t.plain_wide[87]", 1, vpiForceFlag)) return 52;
    model.eval();
    if (get("t.plain") != 4 || get("t.inverted") != 251 || get("t.plain_scalar") != 1 ||
        get("t.fixed_value") != 9 || get("t.plain_wide[87]") != 1 || get("t.plain_wide[86]")) return 53;
    if (!put("t.internal_byte", 0x50, vpiNoDelay)) return 54;
    model.eval();
    if (get("t.plain") != 0x54 || get("t.inverted") != 0xab || get("t.plain_scalar") != 1 ||
        get("t.plain_wide[87]") != 1 || get("t.plain_wide[86]") != 1) return 55;
    if (!put("t.plain[5]", 0, vpiReleaseFlag) || !put("t.plain_scalar", 0, vpiReleaseFlag) ||
        !put("t.fixed_value[2]", 0, vpiReleaseFlag) || !put("t.plain_wide", 0, vpiReleaseFlag)) return 56;
    model.eval();
    if (get("t.plain") != 0x50 || get("t.inverted") != 0xaf || get("t.plain_scalar") ||
        get("t.fixed_value") != 13 || get("t.plain_wide[87]")) return 57;
    // Re-force, release only one bit, then release the whole vector.
    for (int round = 0; round < 3; ++round) {
        if (!put("t.plain[6]", 0, vpiForceFlag) || !put("t.plain[6]", 1, vpiForceFlag) ||
            !put("t.plain[3]", 1, vpiForceFlag) || !put("t.plain[6]", 0, vpiReleaseFlag)) return 58;
        model.eval();
        if (get("t.inverted") != 0xae) return 59;
        if (!put("t.plain", 0, vpiReleaseFlag) || !put("t.plain", 0, vpiReleaseFlag)) return 60;
        model.eval();
        if (get("t.inverted") != 0xaf) return 61;
    }
#ifdef TEST_FLAT_FOUR_STATE
    for (int level : {vpiX, vpiZ}) {
        s_vpi_value v{};
        v.format = vpiScalarVal;
        v.value.scalar = level;
        vpi_put_value(signal("t.plain[5]"), &v, nullptr, vpiForceFlag);
        if (vpi_chk_error(nullptr)) return 62;
        model.eval();
        vpi_get_value(signal("t.plain[5]"), &v);
        if (vpi_chk_error(nullptr) || v.value.scalar != level) return 63;
        vpi_get_value(signal("t.inverted[2]"), &v);
        if (vpi_chk_error(nullptr) || v.value.scalar != vpiX) return 64;
    }
    if (!put("t.plain[5]", 0, vpiReleaseFlag)) return 65;
#endif
    if (!put("t.internal_byte", 0xaa, vpiNoDelay)) return 66;
    model.eval();
    if (get("t.inverted") != 0x55) return 67;
    // Do not rely on an intervening eval to recover the last driven value.
    if (!put("t.plain[4]", 0, vpiForceFlag) || !put("t.plain[3]", 1, vpiForceFlag) ||
        get("t.plain") != 0xa9 || !put("t.plain[4]", 0, vpiReleaseFlag) || get("t.plain") != 0xab ||
        !put("t.plain[3]", 0, vpiReleaseFlag) || get("t.plain") != 0xaa) return 68;
    if (!put("t.plain", 0xff, vpiForceFlag) || !put("t.plain", 0, vpiForceFlag) ||
        !put("t.plain", 0, vpiReleaseFlag) || get("t.plain") != 0xaa) return 69;
    if (!put("t.internal_byte", 0x33, vpiNoDelay)) return 70;
    model.eval();
    if (!put("t.plain", 0, vpiReleaseFlag) || get("t.plain") != 0x33) return 71;
    model.final();
    std::puts("FLAT_OK");
}
