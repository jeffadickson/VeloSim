// Force nets with no SV force and no driver query, then return to the
// unforced path. Check consumers as well as the handle being written.
#include "Vt.h"
#include <cstdio>
#include <cstdint>
#include <string>

struct Watch {
    vpiHandle bit;
    int format = vpiScalarVal;
    int count = 0;
    int level = -1;
    uint32_t aval = 0, bval = 0;
    uint64_t time = 0;
};

static PLI_INT32 changed(p_cb_data cb) {
    auto& watch = *reinterpret_cast<Watch*>(cb->user_data);
    ++watch.count;
    watch.level = -1;
    if (cb->obj != watch.bit) return 0;
    if (!cb->value && !watch.format) watch.level = vpiSuppressVal;
    if (cb->value && cb->value->format == watch.format) {
        if (watch.format == vpiScalarVal) watch.level = cb->value->value.scalar;
        if (watch.format == vpiVectorVal && cb->value->value.vector) {
            const auto data = cb->value->value.vector[0];
            watch.aval = data.aval; watch.bval = data.bval;
            watch.level = data.bval ? (data.aval ? vpiX : vpiZ) : (data.aval ? vpi1 : vpi0);
        }
    }
    if (cb->time) watch.time = (uint64_t(cb->time->high) << 32) | cb->time->low;
    return 0;
}

static vpiHandle subscribe(Watch& watch) {
    s_vpi_value value{};
    value.format = watch.format;
    s_vpi_time time{};
    time.type = vpiSimTime;
    s_cb_data cb{};
    cb.reason = cbValueChange;
    cb.cb_rtn = changed;
    cb.obj = watch.bit;
    cb.user_data = reinterpret_cast<PLI_BYTE8*>(&watch);
    cb.value = watch.format ? &value : nullptr;
    cb.time = &time;
    return vpi_register_cb(&cb);
}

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
    Watch high{signal("t.plain_wide[87]")}, ascending{signal("t.fixed_value[2]")};
    Watch vector{high.bit, vpiVectorVal}, notify{high.bit, 0};
    const auto first = subscribe(high);
    if (!first || vpi_chk_error(nullptr)) return 72;
    const auto second = subscribe(ascending);
    if (!second || vpi_chk_error(nullptr) || VerilatedVpi::callValueCbs()) return 73;
    const auto third = subscribe(vector);
    const auto fourth = subscribe(notify);
    if (!third || !fourth) return 82;
    context.time(0x100000007ULL);
    auto poll = [&](bool expected) {
        model.eval();
        if (VerilatedVpi::callValueCbs() != expected || VerilatedVpi::callValueCbs()) return false;
        return vector.count == high.count && vector.level == high.level &&
               notify.count == high.count && (!notify.count || notify.level == vpiSuppressVal);
    };
    // Bit 86 changes. Watching 87 must stay quiet.
    if (!put("t.internal_byte", 0x73, vpiNoDelay) || !poll(false)) return 74;
    if (!put("t.plain_wide[87]", 1, vpiForceFlag) || !poll(true) ||
        high.count != 1 || high.level != vpi1 || high.time != context.time() || ascending.count) return 75;
    if (!put("t.internal_byte", 0xb3, vpiNoDelay) || !poll(false) ||
        !put("t.plain_wide[87]", 0, vpiReleaseFlag) || !poll(false)) return 76;
    if (!put("t.internal_byte", 0x33, vpiNoDelay) || !poll(true) || high.count != 2 || high.level != vpi0) return 77;
#ifdef TEST_FLAT_FOUR_STATE
    for (int level : {vpiZ, vpiX, vpi1, vpiX, vpiZ}) {
        s_vpi_value v{};
        v.format = vpiScalarVal;
        v.value.scalar = level;
        vpi_put_value(high.bit, &v, nullptr, vpiForceFlag);
        if (vpi_chk_error(nullptr) || !poll(true) || high.level != level) return 78;
    }
    if (!put("t.plain_wide[87]", 0, vpiReleaseFlag) || !poll(true) || high.level != vpi0 || high.count != 8) return 79;
#endif
    const int before = high.count;
    if (!vpi_remove_cb(third) || !vpi_remove_cb(fourth) || !vpi_remove_cb(first) || !put("t.internal_byte", 0xff, vpiNoDelay) || !poll(false) ||
        !put("t.fixed_value[2]", 0, vpiForceFlag) || !poll(true) || ascending.count != 1 ||
        ascending.level != vpi0 || high.count != before) return 80;
    if (!vpi_remove_cb(second) || !put("t.fixed_value[2]", 0, vpiReleaseFlag) || !poll(false)) return 81;
    // Right bounds select the least significant bit at each level.
    const auto matrix = signal("t.matrix");
    PLI_INT32 ij[] = {2, 5};
    const auto row = signal("t.matrix[2]");
    if (!row || row != vpi_handle_by_index(matrix, 2) || row != vpi_handle_by_multi_index(matrix, 1, ij) ||
        vpi_handle(vpiParent, row) != matrix || vpi_get(vpiSize, row) != 4 || vpi_get(vpiType, row) != vpiPartSelect ||
        std::string(vpi_get_str(vpiFullName, row)) != "t.matrix[2]") return 93;
    const auto cell = signal("t.matrix[2][5]");
    if (!cell || cell != vpi_handle_by_multi_index(matrix, 2, ij) ||
        vpi_handle(vpiParent, cell) != row || cell != vpi_handle_by_index(row, 5) || vpi_get(vpiType, cell) != vpiNetBit ||
        std::string(vpi_get_str(vpiName, cell)) != "matrix[2][5]") return 83;
    if (signal("t.matrix[3]") || signal("t.matrix[0][4]") || signal("t.matrix[2][7]") ||
        signal("t.matrix[2][5x]") || signal("t.matrix[2][5][0]") ||
        vpi_handle_by_multi_index(row, 2, ij) || vpi_handle_by_multi_index(matrix, 2, nullptr)) return 84;
    if (!put("t.matrix[2][5]", 0, vpiForceFlag) || !poll(false) || get("t.mirror") != 0xdf ||
        !put("t.matrix[2][5]", 0, vpiReleaseFlag) || !poll(false) || get("t.mirror") != 0xff) return 85;
    PLI_INT32 ijk[] = {-1, 3, 8}; // storage bit 87
    Watch cube{vpi_handle_by_multi_index(signal("t.cube"), 3, ijk)};
    if (!cube.bit || cube.bit != signal("t.cube[-1][3][8]") ||
        std::string(vpi_get_str(vpiFullName, cube.bit)) != "t.cube[-1][3][8]") return 86;
    s_vpi_value index{};
    index.format = vpiIntVal;
    vpi_get_value(vpi_handle(vpiIndex, cube.bit), &index);
    if (vpi_chk_error(nullptr) || index.value.integer != 8) return 90;
    const auto sub = subscribe(cube);
    if (!sub || !put("t.cube[-1][3][8]", 0, vpiForceFlag) || !poll(true) ||
        cube.count != 1 || cube.level != vpi0 || get("t.cube_tap") || get("t.cube[-1][3][9]") != 1) return 87;
#ifdef TEST_FLAT_FOUR_STATE
    for (int level : {vpiZ, vpiX}) {
        s_vpi_value v{};
        v.format = vpiScalarVal;
        v.value.scalar = level;
        vpi_put_value(cube.bit, &v, nullptr, vpiForceFlag);
        if (vpi_chk_error(nullptr) || !poll(true) || cube.level != level) return 88;
    }
#endif
    if (!put("t.cube[-1][3][8]", 0, vpiReleaseFlag) || !poll(true) ||
        cube.level != vpi1 || get("t.cube_tap") != 1 || !vpi_remove_cb(sub)) return 89;
    // Sweep every storage position with a one-hot driver to catch
    // swapped axes, reversed ranges and accidental handle aliasing.
    for (int bit = 0; bit < 8; ++bit) {
        if (!put("t.internal_byte", 1 << bit, vpiNoDelay) || !poll(false)) return 91;
        for (int k = 0; k < 8; ++k) {
            PLI_INT32 axes[] = {1 + k / 4, 6 - k % 4};
            const auto handle = vpi_handle_by_multi_index(matrix, 2, axes);
            s_vpi_value value{};
            value.format = vpiIntVal;
            vpi_get_value(handle, &value);
            if (vpi_chk_error(nullptr) || value.value.integer != (bit == k)) return 92;
        }
    }
    Watch rows{row, vpiVectorVal};
    const auto watch = subscribe(rows);
    if (!watch || !put("t.matrix[1]", 3, vpiForceFlag) || !poll(false) ||
        !put("t.matrix[2]", 5, vpiForceFlag) || !poll(true) || rows.aval != 5 || rows.bval ||
        get("t.mirror") != 0x53 || get("t.matrix[2]") != 5) return 94;
    if (!put("t.internal_byte", 0xca, vpiNoDelay) || !poll(false) ||
        !put("t.matrix[2][5]", 1, vpiForceFlag) || !poll(true) || get("t.mirror") != 0x73 ||
        !put("t.matrix[2]", 0, vpiReleaseFlag) || !poll(true) || get("t.mirror") != 0xc3 ||
        rows.count != 3 || rows.aval != 12 || rows.bval || !vpi_remove_cb(watch) ||
        !put("t.matrix[1]", 0, vpiReleaseFlag) || !poll(false) || get("t.mirror") != 0xca) return 95;
    if (!put("t.matrix[1]", 1, vpiInertialDelay) || !put("t.matrix[2]", 2, vpiInertialDelay)) return 96;
    VerilatedVpi::doInertialPuts();
    if (get("t.matrix") != 0x21) return 97;
    // The high 48-bit row starts in one storage word and ends in another.
    auto slab = signal("t.cube[-1]");
    if (!slab || vpi_get(vpiSize, slab) != 48 || vpi_handle_by_multi_index(slab, 2, ijk + 1) != cube.bit ||
        vpi_handle_by_index(slab, 3) != signal("t.cube[-1][3]")) return 98;
    s_vpi_vecval words[2]{};
    words[0].aval = 0x87654321u;
    words[1].aval = 0xfedc;
#ifdef TEST_FLAT_FOUR_STATE
    words[0].bval = 0x01010001;
    words[1].bval = 0x8080;
#endif
    s_vpi_value vec{};
    vec.format = vpiVectorVal;
    vec.value.vector = words;
    vpi_put_value(slab, &vec, nullptr, vpiForceFlag);
    if (vpi_chk_error(nullptr) || !poll(false)) return 99;
    vpi_get_value(slab, &vec);
    if (vpi_chk_error(nullptr) || !vec.value.vector) return 100;
    for (int k = 0; k < 2; ++k)
        if (vec.value.vector[k].aval != words[k].aval || vec.value.vector[k].bval != words[k].bval) return 101;
    if (get("t.cube[0][3]") != 0xcaca || !put("t.cube[-1]", 0, vpiReleaseFlag) ||
        !poll(false) || get("t.cube[-1][3]") != 0xcaca) return 102;
    // 73 is coprime to 64. These rows cover every source word alignment,
    // including a final row ending exactly at the end of storage.
    const auto wide = signal("t.wide_rows");
    if (!wide || !put("t.internal_byte", 0xad, vpiNoDelay) || !poll(false)) return 103;
    for (int r = 0; r < 64; ++r) {
        const auto slice = vpi_handle_by_index(wide, r);
        if (!slice || vpi_get(vpiSize, slice) != 73) return 104;
        vpi_get_value(slice, &vec);
        if (vpi_chk_error(nullptr) || !vec.value.vector) return 105;
        for (int k = 0; k < 96; ++k) {
            const auto data = vec.value.vector[k / 32];
            const int expected = k < 73 ? (0xad >> ((73 * r + k) % 8)) & 1 : 0;
            if (data.bval || ((uint32_t(data.aval) >> (k % 32)) & 1) != expected) return 106;
        }
    }
    // Write each alignment, alternating immediate and queued deposits.
    // Check the entire parent independently of the row extraction code.
    auto pattern = [](int r, int k) { return (r * 3 + k + k / 7) % 4; };
    for (int r = 0; r < 64; ++r) {
        s_vpi_vecval input[3]{};
        for (int k = 0; k < 73; ++k) {
            const int code = pattern(r, k);
            input[k / 32].aval |= uint32_t(code & 1) << (k % 32);
            input[k / 32].bval |= uint32_t(code >> 1) << (k % 32);
        }
        vec.value.vector = input;
        vpi_put_value(vpi_handle_by_index(wide, r), &vec, nullptr, r % 2 ? vpiNoDelay : vpiInertialDelay);
        if (vpi_chk_error(nullptr)) return 107;
    }
    VerilatedVpi::doInertialPuts();
    vpi_get_value(wide, &vec);
    if (vpi_chk_error(nullptr) || !vec.value.vector) return 108;
    for (int i = 0; i < 64 * 73; ++i) {
        const auto data = vec.value.vector[i / 32];
        int expected = pattern(i / 73, i % 73);
#ifndef TEST_FLAT_FOUR_STATE
        if (expected > 1) expected = 0;
#endif
        const int actual = ((uint32_t(data.aval) >> (i % 32)) & 1) |
                           (((uint32_t(data.bval) >> (i % 32)) & 1) << 1);
        if (actual != expected) return 109;
    }
    // Row 7 starts at bit 511. Queue a row, then a bit overriding it.
    // Forces installed after enqueue must win at commit, even in the last
    // word. Keep an independent force in a distant row.
    if (!put("t.wide_rows[7]", 0, vpiInertialDelay) ||
        !put("t.wide_rows[7][1]", 1, vpiInertialDelay) ||
        !put("t.wide_rows[7][0]", 1, vpiForceFlag) ||
        !put("t.wide_rows[7][72]", 1, vpiForceFlag) ||
        !put("t.wide_rows[63][72]", 1, vpiForceFlag)) return 110;
    VerilatedVpi::doInertialPuts();
    if (get("t.wide_rows[7]") != 3 || get("t.wide_rows[7][72]") != 1 ||
        get("t.wide_rows[63][72]") != 1) return 111;
    if (!put("t.wide_rows[7]", 0, vpiNoDelay) || get("t.wide_rows[7]") != 1 ||
        get("t.wide_rows[7][72]") != 1 || get("t.wide_rows[63][72]") != 1) return 112;
    if (!put("t.wide_rows", 0, vpiInertialDelay)) return 113;
    VerilatedVpi::doInertialPuts();
    if (get("t.wide_rows[7]") != 1 || get("t.wide_rows[7][72]") != 1 ||
        get("t.wide_rows[63][72]") != 1 || !put("t.wide_rows", 0, vpiReleaseFlag)) return 114;
#ifdef TEST_FLAT_FOUR_STATE
    // Force both unknown encodings, then deposit their opposite A bits.
    // Restoring just one plane would turn X into Z or a known value.
    auto held_bit = signal("t.wide_rows[7][1]");
    for (int state : {vpiX, vpiZ}) {
        s_vpi_value held{};
        held.format = vpiScalarVal;
        held.value.scalar = state;
        vpi_put_value(held_bit, &held, nullptr, vpiForceFlag);
        if (vpi_chk_error(nullptr) || !put("t.wide_rows[7]", state == vpiX ? 0 : 2, vpiInertialDelay)) return 115;
        VerilatedVpi::doInertialPuts();
        vpi_get_value(held_bit, &held);
        if (vpi_chk_error(nullptr) || held.value.scalar != state) return 116;
    }
    if (!put("t.wide_rows[7][1]", 0, vpiReleaseFlag)) return 117;
#endif
    // Grow both queue buffers, reusing and then overwriting the host
    // vector each time. A bad deposit between valid writes must not commit.
    for (int round = 0; round < 2; ++round) {
        s_vpi_vecval input[3]{};
        vec.value.vector = input;
        for (int r = 0; r < 64; ++r) {
            input[0].aval = 100 * round + r + 1;
            input[2].aval = 63 - r;
            vpi_put_value(vpi_handle_by_index(wide, r), &vec, nullptr, vpiInertialDelay);
            if (vpi_chk_error(nullptr)) return 118;
        }
        input[0].aval = input[2].aval = -1;
        char invalid[] = "x?1";
        s_vpi_value bad{};
        bad.format = vpiBinStrVal;
        bad.value.str = invalid;
        vpi_put_value(signal("t.wide_rows[3]"), &bad, nullptr, vpiInertialDelay);
        if (!vpi_chk_error(nullptr) || !put("t.wide_rows[63][72]", 1, vpiInertialDelay)) return 119;
        VerilatedVpi::doInertialPuts();
        for (int r = 0; r < 64; ++r) {
            vpi_get_value(vpi_handle_by_index(wide, r), &vec);
            if (vpi_chk_error(nullptr) || !vec.value.vector) return 120;
            auto* result = vec.value.vector;
            if (result[0].aval != 100 * round + r + 1 || result[1].aval ||
                result[2].aval != (r == 63 ? 256 : 63 - r) ||
                result[0].bval || result[1].bval || result[2].bval) return 121;
        }
    }
    // Synthetic flat registrations let a commit hook queue a new write.
    // The second flush must own that write even after the first returns.
    auto& rt = vsim_rt::Runtime::instance();
    uint8_t trigger = 0;
    double real_value = 0;
    std::string text;
    rt.add_sig(0, "trigger", &trigger, 8, 0, false);
    rt.add_sig(0, "real_value", &real_value, 64, 0, false);
    rt.sigs.back().kind = 1;
    rt.add_sig(0, "message", nullptr, 8, 0, false);
    rt.sigs.back().kind = 2;
    rt.sigs.back().str_ptr = &text;
    rt.net_forces[&trigger].apply = [&](int, int64_t, uint32_t) {
        s_vpi_value next{};
        next.format = vpiRealVal;
        next.value.real = 3.25;
        vpi_put_value(signal("t.real_value"), &next, nullptr, vpiInertialDelay);
        char message[] = "queued from a commit hook";
        next.format = vpiStringVal;
        next.value.str = message;
        vpi_put_value(signal("t.message"), &next, nullptr, vpiInertialDelay);
        message[0] = 'X';
    };
    if (!put("t.trigger", 42, vpiInertialDelay) || !put("t.matrix", 37, vpiInertialDelay)) return 122;
    VerilatedVpi::doInertialPuts();
    if (trigger != 42 || get("t.matrix") != 37 || real_value != 0 || !text.empty()) return 123;
    VerilatedVpi::doInertialPuts();
    if (real_value != 3.25 || text != "queued from a commit hook") return 124;
    // Empty flushes restore variable forces after model stores. Aliases
    // share storage, so restore them in registration order even when the
    // host forces them in reverse order or replaces an existing force.
    uint8_t shared = 0, other = 0;
    rt.add_sig(0, "first", &shared, 8, 0, false);
    rt.add_sig(0, "other", &other, 8, 0, false);
    rt.add_sig(0, "last", &shared, 8, 0, false);
    if (!put("t.last", 73, vpiForceFlag) || !put("t.other", 14, vpiForceFlag) ||
        !put("t.first", 11, vpiForceFlag) || !put("t.first", 31, vpiForceFlag)) return 125;
    shared = other = 0;
    VerilatedVpi::doInertialPuts();
    if (shared != 73 || other != 14) return 126;
    // Decide forced status at commit. Release the middle entry before
    // flushing and leave the first entry forced through its queued write.
    if (!put("t.first", 42, vpiInertialDelay) || !put("t.other", 51, vpiInertialDelay) ||
        !put("t.other", 0, vpiReleaseFlag) || !put("t.last", 0, vpiReleaseFlag)) return 127;
    VerilatedVpi::doInertialPuts();
    if (shared != 31 || other != 51 || !put("t.first", 0, vpiReleaseFlag)) return 128;
    shared = 99;
    VerilatedVpi::doInertialPuts();
    if (shared != 99 || other != 51) return 129;
    // Reject a malformed replacement without losing the previous force.
    if (!put("t.first", 85, vpiForceFlag)) return 130;
    char malformed[] = "1?0";
    s_vpi_value rejected{};
    rejected.format = vpiBinStrVal;
    rejected.value.str = malformed;
    vpi_put_value(signal("t.first"), &rejected, nullptr, vpiForceFlag);
    if (!vpi_chk_error(nullptr) || shared != 85) return 131;
    shared = 0;
    VerilatedVpi::doInertialPuts();
    if (shared != 85) return 132;
    vpi_put_value(signal("t.first"), nullptr, nullptr, vpiReleaseFlag);
    if (vpi_chk_error(nullptr) || !put("t.first", 68, vpiNoDelay)) return 133;
    VerilatedVpi::doInertialPuts();
    if (shared != 68) return 134;
    // Real variables follow the same force and release rules as integers.
    auto put_real = [&](double number, int flag) {
        s_vpi_value data{};
        data.format = vpiRealVal;
        data.value.real = number;
        vpi_put_value(signal("t.real_value"), &data, nullptr, flag);
        return !vpi_chk_error(nullptr);
    };
    if (!put_real(-9.5, vpiForceFlag) || real_value != -9.5 ||
        !put_real(8.25, vpiNoDelay) || real_value != -9.5) return 135;
    // A later commit hook must not see a transient deposit through a force.
    double during_flush = 0;
    rt.net_forces[&trigger].apply = [&](int, int64_t, uint32_t) { during_flush = real_value; };
    if (!put_real(7.125, vpiInertialDelay) || !put("t.trigger", 43, vpiInertialDelay)) return 136;
    VerilatedVpi::doInertialPuts();
    if (real_value != -9.5 || during_flush != -9.5) return 137;
    real_value = 0;
    VerilatedVpi::doInertialPuts();
    if (real_value != -9.5) return 138;
    vpi_put_value(signal("t.real_value"), nullptr, nullptr, vpiReleaseFlag);
    if (vpi_chk_error(nullptr) || !put_real(1.75, vpiInertialDelay)) return 139;
    VerilatedVpi::doInertialPuts();
    if (real_value != 1.75) return 140;
    model.final();
    std::puts("FLAT_OK");
}
