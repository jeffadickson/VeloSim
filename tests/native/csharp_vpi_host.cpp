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
    auto pulse = [&](bool force) {
        if (!put("t.sv_force", force, vpiNoDelay)) return false;
        model.clk = 1;
        model.eval();
        model.clk = 0;
        model.eval();
        VerilatedVpi::doInertialPuts();
        return true;
    };
    // Release the live SV force from VPI, then change the old source.
    if (!put("t.source", 1, vpiNoDelay) || !pulse(true) || !counts(1, 1, 1, 0)) return 21;
    if (!put("t.bus", 0, vpiReleaseFlag) || !counts(0, 0, 1, 0)) return 22;
    // A replacement host force must stop following the live SV source.
    if (!pulse(true) || !put("t.bus", 0, vpiForceFlag) || !counts(0, 1, 1, 0)) return 23;
    if (!put("t.source", 0, vpiNoDelay) || !counts(0, 1, 1, 0)) return 24;
    if (!put("t.source", 1, vpiNoDelay) || !counts(0, 1, 1, 0)) return 25;
    // An SV replacement or release must survive VPI inertial processing.
    if (!pulse(true) || !counts(1, 1, 1, 0)) return 26;
    if (!put("t.source", 0, vpiNoDelay) || !counts(0, 1, 1, 0)) return 27;
    if (!put("t.bus", 1, vpiForceFlag) || !counts(1, 1, 1, 0)) return 28;
    if (!pulse(false) || !counts(0, 0, 1, 0)) return 29;
    const auto wide = signal("t.wide");
    const auto hi = vpi_handle_by_index(wide, 78);
    if (!hi || hi != signal("t.wide[78]") || vpi_get(vpiType, hi) != vpiNetBit ||
        vpi_get(vpiSize, hi) != 1 || vpi_handle(vpiParent, hi) != wide ||
        vpi_handle_by_index(wide, 80) || vpi_handle_by_index(wide, -1)) return 30;
    if (!put("t.wide[78]", 0, vpiForceFlag) || !put("t.wide[77]", 0, vpiForceFlag)) return 31;
    model.eval();
    if (get("t.wide[78]") != 0 || get("t.wide_flag") != 1 || get("t.wide[79]") != 1 ||
        get("t.wide[77]") != 0 || get("t.wide_ones") != 1) return 32;
    if (!put("t.wide[78]", 0, vpiReleaseFlag)) return 33;
    model.eval();
    if (get("t.wide[78]") != 1 || get("t.wide_flag") != 0 || get("t.wide[77]") != 0) return 34;
    if (!put("t.wide", 0, vpiReleaseFlag) || get("t.wide[77]") != 1) return 35;
    // A bit force replaces only its part of an SV live force. The other
    // bits must keep following live even after the selected bit is released.
    if (!put("t.live", 0, vpiNoDelay) || !pulse(true) || !put("t.ascending[3]", 1, vpiForceFlag)) return 36;
    model.eval();
    if (get("t.ascending") != 4 || get("t.bit_flag") != 1 || get("t.bit_count") != 1) return 37;
    if (!put("t.live", 9, vpiNoDelay)) return 38;
    model.eval();
    if (get("t.ascending") != 13 || !put("t.ascending[3]", 0, vpiReleaseFlag)) return 39;
    model.eval();
    if (get("t.ascending") != 9 || get("t.bit_flag") != 0 || !put("t.live", 15, vpiNoDelay)) return 40;
    model.eval();
    if (get("t.ascending") != 11 || !pulse(false) || get("t.ascending") != 10) return 41;
    // Inertial deposits on other bits must compose, and a deposit on a
    // forced bit must leave the force intact.
    if (!put("t.wide[78]", 0, vpiForceFlag) || !put("t.wide[78]", 1, vpiInertialDelay) ||
        !put("t.wide[77]", 0, vpiInertialDelay) || !put("t.wide[79]", 0, vpiInertialDelay)) return 42;
    VerilatedVpi::doInertialPuts();
    if (get("t.wide[78]") || get("t.wide[77]") || get("t.wide[79]")) return 43;
    s_vpi_value back{};
    back.format = vpiScalarVal;
    vpi_put_value(wide, &back, nullptr, vpiReleaseFlag);
    if (vpi_chk_error(nullptr) || back.value.scalar != vpi1) return 44;
#ifdef TEST_FLAT_FOUR_STATE
    for (int level : {vpiX, vpiZ}) {
        back.value.scalar = level;
        vpi_put_value(hi, &back, nullptr, vpiForceFlag);
        if (vpi_chk_error(nullptr)) return 45;
        model.eval();
        vpi_get_value(hi, &back);
        if (vpi_chk_error(nullptr) || back.value.scalar != level || get("t.wide_flag") != 1 ||
            get("t.wide_ones") != 1 || get("t.wide[79]") != 1) return 46;
    }
    vpi_put_value(hi, &back, nullptr, vpiReleaseFlag);
    if (vpi_chk_error(nullptr) || back.value.scalar != vpi1) return 47;
#endif
    // Selecting the only bit of a vector must disconnect its entire live force.
    if (!put("t.source", 1, vpiNoDelay) || !pulse(true) || get("t.single_bit[4]") != 1) return 48;
    if (!put("t.single_bit[4]", 0, vpiForceFlag)) return 49;
    model.eval();
    if (get("t.single_bit[4]") != 0 || !pulse(false)) return 50;
    model.final();
    std::puts("FLAT_OK");
}
