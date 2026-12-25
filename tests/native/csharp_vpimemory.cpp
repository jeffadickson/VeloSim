// Application side of csharp_vpimemory.sv.
#include "Vt.h"
#include "vpi_user.h"
#include <cstdint>
#include <cstdio>
#include <string>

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

int main() {
    VerilatedContext context;
    Vt model(&context);
    model.clk = 0;
    model.we = 0;
    model.at = 0;
    model.d = 0;
    model.eval();
    vpiHandle file[8], held = vpi_handle_by_name(const_cast<char*>("t.held"), nullptr);
    for (int i = 0; i < 8; ++i) {
        std::string name = "t.file[" + std::to_string(i) + "]";
        file[i] = vpi_handle_by_name(name.data(), nullptr);
        if (!file[i] || !held) return 3;
    }
    uint8_t m_file[8] = {}, m_hidden[8] = {}, m_held = 0;
    uint32_t random = 1;
    for (int cycle = 0; cycle < 1000; ++cycle) {
        random = random * 1664525u + 1013904223u;
        model.we = (random >> 8) & 1;
        model.at = (random >> 9) & 7;
        model.d = static_cast<uint8_t>(random >> 16);
        const int pick = (random >> 12) & 7;
        if (cycle > 300 && !(random >> 28)) write(file[pick], m_file[pick] = static_cast<uint8_t>(cycle));
        if (cycle > 300 && (random >> 28) == 1) write(held, m_held = static_cast<uint8_t>(cycle));
        for (int edge = 0; edge < 2; ++edge) {
            model.clk = edge;
            model.eval();
            if (edge && model.we) {
                m_file[model.at] = m_hidden[model.at] = model.d;
                if (!model.at) m_held = model.d;
            }
            uint8_t sum = m_held;
            bool same = read(held) == m_held;
            for (int i = 0; i < 8; ++i) {
                sum = static_cast<uint8_t>(sum + m_file[i] + m_hidden[i]);
                same = same && read(file[i]) == m_file[i];
            }
            if (!same || model.sum != sum || model.q != m_file[model.at]) {
                std::printf("cycle %d, clock %d\n", cycle, edge);
                return 2;
            }
        }
    }
    model.final();
    std::puts("VPIMEMORY_OK");
}
