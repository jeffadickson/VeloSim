// Application side of csharp_wavecontrol.sv: every dump must show what VPI reads at that moment.
#include "Vt.h"
#include "vpi_user.h"
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using Values = std::map<std::string, std::string>;

static std::string trimmed(const std::string& bits) {
    const size_t one = bits.find('1');
    return one == std::string::npos ? "0" : bits.substr(one);
}
// The values after each dump, by time. A later dump at the same time replaces the earlier one.
static std::map<uint64_t, Values> parse(const char* path) {
    std::ifstream file(path);
    std::map<std::string, std::vector<std::string>> names;
    std::map<uint64_t, Values> steps;
    Values now;
    uint64_t time = 0;
    bool timed = false;
    for (std::string line; std::getline(file, line);) {
        std::istringstream words(line);
        std::string word, kind, width, id, name;
        if (line.starts_with("$var")) {
            words >> word >> kind >> width >> id >> name;
            names[id].push_back(name);
        } else if (line[0] == '#') {
            if (timed) steps[time] = now;
            time = std::stoull(line.substr(1));
            timed = true;
        } else if (line[0] == 'b') {
            words >> word >> id;
            for (const auto& n : names[id]) now[n] = trimmed(word.substr(1));
        } else if (line[0] == '0' || line[0] == '1') {
            for (const auto& n : names[line.substr(1)]) now[n] = line.substr(0, 1);
        }
    }
    if (timed) steps[time] = now;
    return steps;
}

int main() {
    VerilatedContext context;
    context.traceEverOn(true);
    Vt model(&context);
    VerilatedVcdC wave;
    model.trace(&wave, 99);
    const std::vector<std::string> names = {"count", "loose", "held", "wide", "kept", "net", "mixed", "rows[0]", "rows[1]", "rows[2]", "rows[3]"};
    std::map<std::string, vpiHandle> handles;
    model.clk = 0;
    model.eval();
    for (const auto& name : names) {
        std::string path = "t." + name;
        if (!(handles[name] = vpi_handle_by_name(path.data(), nullptr))) { std::printf("no %s\n", name.c_str()); return 3; }
    }
    const auto write = [&](const char* name, int x) {
        s_vpi_value v{};
        v.format = vpiIntVal;
        v.value.integer = x;
        vpi_put_value(handles[name], &v, nullptr, vpiNoDelay);
    };
    std::map<uint64_t, Values> expected;
    const auto dump = [&] {
        if (!wave.isOpen()) return;
        wave.dump(context.time());
        Values& at = expected[context.time()];
        for (const auto& name : names) {
            s_vpi_value v{};
            v.format = vpiBinStrVal;
            vpi_get_value(handles[name], &v);
            at[name] = trimmed(v.value.str);
        }
    };
    size_t dumps = 0;
    const auto check = [&](const char* path) {
        const auto found = parse(path);
        if (found.size() != expected.size()) { std::printf("%s: %zu steps, not %zu\n", path, found.size(), expected.size()); return false; }
        for (const auto& [time, values] : expected)
            for (const auto& [name, value] : values) {
                const auto step = found.find(time);
                const std::string shown = step == found.end() || !step->second.contains(name) ? "nothing" : step->second.at(name);
                if (shown != value) {
                    std::printf("%s at %llu: %s is %s, not %s\n", path, static_cast<unsigned long long>(time), name.c_str(), shown.c_str(), value.c_str());
                    return false;
                }
            }
        dumps += expected.size();
        expected.clear();
        return true;
    };
    for (int step = 1; step <= 600; ++step) {
        context.timeInc(5);
        if (step == 101) wave.open("wavecontrol1.vcd");                     // Starts late
        if (step == 250) { wave.close(); if (!check("wavecontrol1.vcd")) return 2; }
        if (step == 333) wave.open("wavecontrol2.vcd");                     // Everything changed in between
        if (step == 450) { wave.open("wavecontrol3.vcd"); if (!check("wavecontrol2.vcd")) return 2; } // Without a close
        const bool quiet = step > 500 && step < 520;                        // Stops for a while in the same file
        if (step % 7 == 0) write("loose", step);
        if (step % 11 == 0) write("held", step * 3);
        if (step % 13 == 0) write("rows[2]", step);
        if (step % 17 == 0) write("wide", step);
        if (step % 9 == 0 && !quiet) dump();                                // Before the model reacts
        model.clk = step & 1;
        model.eval();
        if (!quiet) dump();
        if (step % 19 == 0) { write("loose", step + 1); if (!quiet) dump(); } // Twice at one time
    }
    model.final();
    wave.close();
    if (!check("wavecontrol3.vcd")) return 2;
    std::printf("WAVECONTROL_OK %zu\n", dumps);
}
