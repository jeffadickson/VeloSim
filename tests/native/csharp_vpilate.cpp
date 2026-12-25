// Application side of csharp_vpilate.sv.
#include "Vt.h"
#include "vpi_user.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>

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
#define CHECK(x) do { if (!(x)) { std::printf("cycle %d, line %d: %s\n", cycle, __LINE__, #x); std::exit(2); } } while (0)

static int cycle = 0, shown_calls = 0, count_calls = 0, last_shown = -1;
static vpiHandle knob;
// What the design should hold
static uint8_t m_knob = 0, m_count = 0, m_beat = 0, m_first = 0, m_second = 0, m_table[4] = {0, 3, 6, 9}, m_d = 0;
static uint8_t mixed() { return static_cast<uint8_t>((m_d ^ m_knob) + m_table[m_count & 3]); }
static uint8_t shown() { return static_cast<uint8_t>(m_second - m_knob); }

static PLI_INT32 on_shown(p_cb_data cb) {
    ++shown_calls;
    last_shown = cb->value->value.integer & 0xff;
    if (cycle % 50 == 20) { // A write from inside a callback
        m_knob = static_cast<uint8_t>(cycle);
        write(knob, m_knob);
    }
    return 0;
}
static PLI_INT32 on_count(p_cb_data) {
    ++count_calls;
    return 0;
}

int main() {
    VerilatedContext context;
    Vt model(&context);
    model.clk = 0;
    model.d = 0;
    model.eval();
    knob = find("t.knob");
    vpiHandle count = find("t.count"), out = find("t.shown"), copy = find("t.copy"), input = find("t.one.a"), entry = find("t.table_[2]"), beat = find("t.beat"), beaten = find("t.beaten");
    CHECK(knob && count && out && copy && input && entry && beat && beaten && !find("t.hidden"));
    int expected_shown = 0, expected_count = 0;
    uint8_t before = 0;
    s_vpi_value now{};
    now.format = vpiIntVal;
    for (cycle = 1; cycle <= 400; ++cycle) {
        m_d = static_cast<uint8_t>(cycle / 7 * 5); // Often unchanged, so that logic is skipped
        model.d = m_d;
        model.eval();
        if (cycle == 200) { // Nobody listened until now
            s_cb_data cb{};
            cb.reason = cbValueChange;
            cb.value = &now;
            cb.obj = out;
            cb.cb_rtn = on_shown;
            CHECK(vpi_register_cb(&cb));
            cb.obj = count;
            cb.cb_rtn = on_count;
            CHECK(vpi_register_cb(&cb));
            before = shown();
        }
        if (cycle % 37 == 0) { // Between two evaluations
            m_knob = static_cast<uint8_t>(cycle * 11);
            write(knob, m_knob);
        }
        if (cycle % 41 == 0) {
            m_table[2] = static_cast<uint8_t>(cycle);
            write(entry, m_table[2]);
        }
        if (cycle % 43 == 0) {
            m_count = static_cast<uint8_t>(m_count + 9);
            write(count, m_count);
        }
        if (cycle % 47 == 0) {
            m_beat = static_cast<uint8_t>(m_beat + 101);
            write(beat, m_beat);
        }
        model.eval();
        CHECK(read(input) == mixed() && read(out) == shown() && read(copy) == shown() && model.y == shown() && read(beat) == m_beat && read(beaten) == (m_beat ^ 0x55));
        const uint8_t next = static_cast<uint8_t>(mixed() + 1);
        model.clk = 1;
        model.eval();
        m_second = static_cast<uint8_t>(m_first + 1);
        m_first = next;
        ++m_count;
        m_beat = static_cast<uint8_t>(m_beat + 2);
        CHECK(read(count) == m_count && read(input) == mixed() && read(out) == shown() && read(copy) == shown() && model.y == shown() && read(beat) == m_beat && read(beaten) == (m_beat ^ 0x55));
        if (cycle >= 200) {
            expected_shown += shown() != before;
            ++expected_count;
            before = shown();
        }
        VerilatedVpi::callValueCbs();
        CHECK(shown_calls == expected_shown && count_calls == expected_count);
        CHECK(!shown_calls || last_shown == before);
        model.clk = 0;
        model.eval(); // What the callback wrote has settled
        CHECK(read(input) == mixed() && read(out) == shown() && model.y == shown() && read(beat) == m_beat && read(beaten) == (m_beat ^ 0x55));
        if (cycle >= 200 && shown() != before) {
            ++expected_shown;
            before = shown();
            VerilatedVpi::callValueCbs();
            CHECK(shown_calls == expected_shown && last_shown == before);
            model.eval();
        }
    }
    CHECK(shown_calls > 20 && count_calls > 200);
    model.final();
    std::puts("VPILATE_OK");
}
