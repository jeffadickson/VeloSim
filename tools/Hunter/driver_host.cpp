// Replay the generator's twelve source changes without a timed SV process.
// Read the actual counts and resolved bit through VPI for comparison with
// the independent answer in the first line of the original design.
#include "Vt.h"
#include <cstdio>

struct BitChanges {
    int count = 0;
    int level = -1;
};

static PLI_INT32 bit_changed(p_cb_data data) {
    auto& changes = *reinterpret_cast<BitChanges*>(data->user_data);
    ++changes.count;
    changes.level = data->value && data->value->format == vpiScalarVal ? data->value->value.scalar : -1;
    return 0;
}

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
    // Older saved examples contain just the scalar replay.
    const auto clk = signal("t.clk");
    const auto bit = clk ? vpi_handle_by_index(signal("t.pair"), 1) : nullptr;
    if (clk && !bit) return 7;
    // Saved scalar and mixed-force designs predate the ordinary wire.
    const auto consumer = signal("t.observed_bit");
    const auto observed = signal("t.observed");
    const auto selected = observed ? vpi_handle_by_index(observed, 2) : nullptr;
    const int width = observed ? vpi_get(vpiSize, observed) : 0;
    if ((consumer || observed) && (!consumer || !selected || width < 3 || width > 7)) return 13;
    // The low row is the complement, so swapping rows is observable.
    const auto table = signal("t.table_bits"), tap = signal("t.table_bit");
    PLI_INT32 indices[] = {2, 2};
    const auto cell = table ? vpi_handle_by_multi_index(table, 2, indices) : nullptr;
    if ((table || tap) && (!selected || !tap || !cell || signal("t.table_bits[2][2]") != cell)) return 20;
    const auto low = table ? vpi_handle_by_index(table, 1) : nullptr;
    const auto high = table ? vpi_handle_by_index(table, 2) : nullptr;
    if (table && (!low || !high || low != signal("t.table_bits[1]") || vpi_get(vpiSize, low) != width ||
                  vpi_handle_by_index(high, 2) != cell || vpi_handle(vpiParent, cell) != high)) return 24;
    const auto row_tap = signal("t.row_tap"); // Absent on older replays.
    if (row_tap && !low) return 24;
    int held_row = -1;
    BitChanges changes;
    int previous = vpi0; // The first stimulus disables every source.
    vpiHandle subscription = nullptr;
    if (selected) {
        s_vpi_value value{};
        value.format = vpiScalarVal;
        s_cb_data cb{};
        cb.reason = cbValueChange;
        cb.obj = selected;
        cb.cb_rtn = bit_changed;
        cb.value = &value;
        cb.user_data = reinterpret_cast<PLI_BYTE8*>(&changes);
        subscription = vpi_register_cb(&cb);
        if (!subscription || vpi_chk_error(nullptr)) return 17;
    }
    int forced = -1;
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
        // Drive a different pattern on each force and hold it across
        // source changes, independently of the upper row's bit force.
        if (row_tap && i % 3 != 1) {
            held_row = i % 3 == 0 ? ((i * 7 + 1) & ((1 << width) - 1)) : -1;
            v.value.integer = held_row;
            vpi_put_value(low, &v, nullptr, held_row < 0 ? vpiReleaseFlag : vpiForceFlag);
            if (vpi_chk_error(nullptr)) return 25;
            model.eval();
        }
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
            forced = action == 'r' ? -1 : v.value.scalar;
            if (selected) {
                vpi_put_value(selected, &v, nullptr, action == 'r' ? vpiReleaseFlag : vpiForceFlag);
                if (vpi_chk_error(nullptr)) return 14;
            }
            if (cell) {
                vpi_put_value(cell, &v, nullptr, action == 'r' ? vpiReleaseFlag : vpiForceFlag);
                if (vpi_chk_error(nullptr)) return 21;
            }
            if (bit) {
                if (i == 3 || i == 8) {
                    // SV starts the force and later takes it back from VPI.
                    for (int level : {vpi1, vpi0}) {
                        v.value.scalar = level;
                        vpi_put_value(clk, &v, nullptr, vpiNoDelay);
                        if (vpi_chk_error(nullptr)) return 8;
                        model.eval();
                    }
                } else {
                    vpi_put_value(bit, &v, nullptr, action == 'r' ? vpiReleaseFlag : vpiForceFlag);
                    if (vpi_chk_error(nullptr)) return 9;
                }
            }
            model.eval();
            VerilatedVpi::doInertialPuts();
        }
        if (bit) {
            if (get("t.pair[0]") != 1 || get("t.pair_flag") != (forced >= 0) ||
                get("t.pair_multiple") != get("t.multiple") || get("t.pair_total") != get("t.total") ||
                get("t.pair_zeros") != get("t.zeros") || get("t.pair_ones") != get("t.ones") ||
                get("t.pair_unknowns") != get("t.unknowns")) return 10;
            v.format = vpiScalarVal;
            vpi_get_value(bit, &v);
            if (vpi_chk_error(nullptr) || (forced >= 0 && v.value.scalar != forced)) return 11;
            const auto visible = v.value.scalar;
            vpi_get_value(bus, &v);
            if (vpi_chk_error(nullptr) || v.value.scalar != visible) return 12;
        }
        if (selected) {
            const int enabled = get("t.enabled");
            if (enabled < 0 || get("t.observed[1]") != (enabled >> (width - 1))) return 15;
            const int expected = forced >= 0 ? forced : (enabled & (1 << (width - 2))) ? vpi1 : vpi0;
            v.format = vpiScalarVal;
            vpi_get_value(consumer, &v);
            if (vpi_chk_error(nullptr) || v.value.scalar != expected) return 16;
            if (cell) {
                vpi_get_value(tap, &v);
                if (vpi_chk_error(nullptr) || v.value.scalar != expected) return 22;
                const int expected_row = held_row >= 0 ? held_row : (~enabled & ((1 << width) - 1));
                if (get("t.table_bits[1][2]") != ((expected_row >> (width - 2)) & 1)) return 23;
                if (get("t.table_bits[1]") != expected_row || (row_tap && get("t.row_tap") != expected_row)) return 26;
                // Every other upper bit must follow its source, even when
                // the selected bit is forced to X or Z.
                for (int k = 1; k <= width; ++k) {
                    if (k == 2) continue;
                    vpi_get_value(vpi_handle_by_index(high, k), &v);
                    if (vpi_chk_error(nullptr) || v.value.scalar != ((enabled >> (width - k)) & 1)) return 27;
                }
            }
            // Poll only at the report boundary. Intermediate driver changes
            // beneath a force must not become visible bit notifications.
            const bool changed = expected != previous;
            if (VerilatedVpi::callValueCbs() != changed || VerilatedVpi::callValueCbs() ||
                changes.count != int(changed) || (changed && changes.level != expected)) return 18;
            previous = expected;
            changes = {};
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
    if (subscription && !vpi_remove_cb(subscription)) return 19;
    model.final();
    return context.gotError();
}
