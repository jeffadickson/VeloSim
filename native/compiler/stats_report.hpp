// Text and JSON descriptions of one generated model.
#pragma once
#include "cpp_codegen.hpp"
#include <iomanip>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace velosim::compiler {

// One "name count" line per figure. A figure that Verilator also reports has
// Verilator's name, and only when it counts the same thing in this model.
// Figures of passes that VeloSim does not have are left out, never written as
// zero: a reader must be able to tell "none" from "not measured".
inline std::string stats_report(const EmitResult& model) {
    const EmitStats& s = model.stats;
    std::ostringstream out;
    out << "VeloSim statistics for " << model.class_name << "\n\n";
    const auto line = [&](std::string_view name, size_t count) {
        out << "  " << std::left << std::setw(52) << name << ' ' << std::right << std::setw(10) << count << '\n';
    };
    if (s.analyzed) {
        line("Assertions, $past variables", s.past_variables);
        line("Optimizations, Cases proven assertions", s.proven_cases);
        line("Timing, known #0 delays", s.zero_delays);
        line("Timing, known #const delays", s.const_delays);
        line("Timing, unknown #variable delays", s.variable_delays);
    }
    line("VeloSim, module instances", s.modules);
    line("VeloSim, ports", s.ports);
    line("VeloSim, signals", s.signals);
    line("VeloSim, signals wider than 64 bits", s.wide_signals);
    line("VeloSim, arrays", s.arrays);
    line("VeloSim, functions and tasks", s.functions);
    line("VeloSim, partitions", s.partitions);
    line("VeloSim, worker threads", s.worker_threads);
    return out.str();
}

// What an external build system needs to compile the model.
struct BuildFiles {
    std::string header;
    std::vector<std::string> fragments; // Included by the header, not compiled alone.
};

inline std::string json_string(std::string_view text) {
    std::ostringstream out;
    out << '"';
    for (const char c : text) {
        const auto byte = static_cast<unsigned char>(c);
        if (c == '"' || c == '\\') out << '\\' << c;
        else if (byte < 0x20) out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<unsigned>(byte) << std::dec;
        else out << c;
    }
    out << '"';
    return out.str();
}

inline std::string build_json(const EmitResult& model, const EmitOptions& options, const BuildFiles& files) {
    const auto flag = [](bool value) { return value ? "true" : "false"; };
    const auto list = [](const std::vector<std::string>& items) {
        std::string text = "[";
        for (const auto& item : items) text += (text.size() > 1 ? ", " : "") + json_string(item);
        return text + "]";
    };
    std::ostringstream out;
    out << "{\n  \"version\": 1,\n  \"generator\": \"VeloSim\",\n"
        << "  \"model\": {\n    \"class\": " << json_string(model.class_name)
        << ",\n    \"header\": " << json_string(files.header)
        << ",\n    \"fragments\": " << list(files.fragments)
        << ",\n    \"runtime_headers\": " << list({"velosim_verilated.hpp", "velosim_vpi_decls.h", "svdpi.h"}) << "\n  },\n"
        << "  \"options\": {\n    \"language\": \"c++20\",\n    \"threads\": " << options.threads
        << ",\n    \"use_timing\": " << flag(options.allow_delays)
        << ",\n    \"four_state\": " << flag(options.four_state)
        << ",\n    \"trace_vcd\": " << flag(options.emit_trace) << "\n  }\n}\n";
    return out.str();
}

} // namespace velosim::compiler
