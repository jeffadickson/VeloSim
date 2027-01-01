// Exercise actual VPI lookup and writeback into generated logic.
// The test must not depend on the names of C++ storage members.
#include "Vt.h"
#include <cstdio>
#include <cstdint>

int main() {
    VerilatedContext context;
    Vt model(&context);
    model.eval();
    char source[]="t.internal_byte", sink[]="t.changed";
    const auto in=vpi_handle_by_name(source,nullptr);
    const auto out=vpi_handle_by_name(sink,nullptr);
    if (!in || !out || vpi_get(vpiSize,in)!=8 || vpi_get(vpiSize,out)!=8) return 2;
    for (unsigned i=0;i<256;++i) {
        s_vpi_value v{};
        v.format=vpiIntVal;
        v.value.integer=i;
        vpi_put_value(in,&v,nullptr,vpiNoDelay);
        if (vpi_chk_error(nullptr)) return 3;
        model.eval();
        vpi_get_value(out,&v);
        if (vpi_chk_error(nullptr) || unsigned(v.value.integer)!=((i+1)&255)) return 4;
    }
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
    auto counts = [&](int visible, int forced, int zeros, int ones) {
        model.eval();
        return get("t.bus") == visible && get("t.forced") == forced &&
               get("t.active") == zeros + ones && get("t.zeros") == zeros &&
               get("t.ones") == ones && get("t.unknowns") == 0 &&
               get("t.multiple") == (zeros + ones > 1);
    };
    if (!counts(1, 0, 0, 1)) return 5;
    if (!put("t.bus", 0, vpiForceFlag) || !counts(0, 1, 0, 1)) return 6;
    if (!put("t.enable", 1, vpiNoDelay) || !counts(0, 1, 0, 2)) return 7;
    if (!put("t.internal_byte", 0, vpiNoDelay) || !counts(0, 1, 1, 1)) return 8;
    if (!put("t.bus", 1, vpiForceFlag) || !counts(1, 1, 1, 1)) return 9;
    if (!put("t.enable", 0, vpiNoDelay) || !counts(1, 1, 1, 0)) return 10;
    if (!put("t.bus", 0, vpiReleaseFlag) || !counts(0, 0, 1, 0)) return 11;
#ifdef TEST_FLAT_FOUR_STATE
    for (int level : {vpiX, vpiZ}) {
        s_vpi_value v{};
        v.format = vpiScalarVal;
        v.value.scalar = level;
        vpi_put_value(signal("t.bus"), &v, nullptr, vpiForceFlag);
        if (vpi_chk_error(nullptr)) return 12;
        model.eval();
        vpi_get_value(signal("t.bus"), &v);
        if (vpi_chk_error(nullptr) || v.value.scalar != level || get("t.forced") != 1 ||
            get("t.active") != 1 || get("t.zeros") != 1 || get("t.unknowns") != 0) return 13;
    }
    if (!put("t.bus", 0, vpiReleaseFlag) || !counts(0, 0, 1, 0)) return 14;
#endif
    // Even forcing the already visible value changes the force flag.
    if (!put("t.bus", 0, vpiForceFlag) || !counts(0, 1, 1, 0)) return 15;
    if (!put("t.bus", 0, vpiReleaseFlag) || !counts(0, 0, 1, 0)) return 16;
    // The force mask must reach beyond the first machine word.
    if (!put("t.wide", 0, vpiForceFlag)) return 17;
    model.eval();
    if (get("t.wide_flag") != 1 || get("t.wide_ones") != 1 || get("t.wide") != 0) return 18;
    if (!put("t.wide", 0, vpiReleaseFlag)) return 19;
    model.eval();
    if (get("t.wide_flag") != 0 || get("t.wide_ones") != 1 || get("t.wide_count") != 1 ||
        get("t.wide") != -1) return 20;
    model.final();
    std::puts("FLAT_OK");
}
