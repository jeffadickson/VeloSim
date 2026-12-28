// velosim-gpu-model: runs many instances of a model on the GPU, each with random inputs of its own.
#include "device.hpp"
#include "to_wgsl.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>

using namespace velosim::gpu;

namespace {

constexpr uint32_t kResults = 8; // Words of gpu_result, see gpu_test.hpp

const char* const kUsage = R"(Usage: velosim-gpu-model MODEL.ll [options]
MODEL.ll is a test program that velosim_csharp_uhdm --gpu-test wrote, compiled with
  clang++ -std=c++26 -O2 -DVELOSIM_ON_GPU -fno-vectorize -fno-slp-vectorize -S -emit-llvm

  --instances N    how many run side by side (1024)
  --cycles N       clock cycles of each (1000)
  --seed N         the first instance gets this seed, the next one the next (1)
  --step N         cycles per call of the GPU; 0: about a third of a second each (0)
  --backend NAME   vulkan, dx12 or metal (the best one)
  --registers N    keep up to this many words of an instance's memory, the ones used most, in registers (0, at most 64)
  --heap N         bytes for what one instance allocates (8192)
  --copies N       how often a function can call itself (2)
  --size-limit N   largest shader in bytes, with every call in line as drivers do it (1000000)
  --results FILE   one line for each instance: seed, why it stopped, and the words of gpu_result
  --shader FILE    write the shader, and don't run it without --results
  --interpret      run on the processor instead, slowly, to check the shader
)";

uint32_t number(const std::string& option, const char* text) {
    char* end = nullptr;
    const unsigned long long v = std::strtoull(text, &end, 10);
    if (!*text || *end || v > 0xFFFFFFFFull) throw std::runtime_error("not a number: " + option + " " + text);
    return static_cast<uint32_t>(v);
}

std::string stop_text(uint32_t stop, uint32_t detail, const std::vector<std::string>& details) {
    const std::string more = detail < details.size() ? ": " + details[detail] : "";
    switch (static_cast<ir::Stop>(stop)) {
        case ir::Stop::Running: return "ran to the end";
        case ir::Stop::Thrown: return "ended by itself ($finish, $stop or an error)";
        case ir::Stop::Unsupported: return "needs something that the GPU doesn't have" + more;
        case ir::Stop::Unreachable: return "reached code that can't be reached" + more;
        case ir::Stop::NoMemory: return detail ? "out of stack" : "out of memory (--heap)";
        case ir::Stop::BadAddress: return "a wrong address";
        case ir::Stop::TooDeep: return "a function calls itself too often (--copies)" + more;
        case ir::Stop::Register: return "used a register's place in the memory (--registers)";
    }
    return "stopped for reason " + std::to_string(stop);
}

/// The words that short runs use most, if only instructions that name them do.
std::vector<uint32_t> busiest(const ir::Module& m, const ir::Memory& memory, uint32_t seed, uint32_t most) {
    ir::Profile p;
    // Several instances, because one alone rarely shows every address that a calculated one can lead to.
    for (uint32_t t = 0; t < 4; ++t) {
        ir::Memory one = memory;
        const uint32_t args[] = {t, 0, 250, seed};
        ir::interpret(m, one, "@gpu_run", args, nullptr, &p);
    }
    p.reached.resize(p.named.size());
    std::vector<uint32_t> words;
    for (uint32_t w = 0; w < p.named.size(); ++w) if (p.named[w] && !p.reached[w]) words.push_back(w);
    std::ranges::sort(words, [&](uint32_t a, uint32_t b) { return p.named[a] != p.named[b] ? p.named[a] > p.named[b] : a < b; });
    if (words.size() > most) words.resize(most);
    uint64_t all = 0, kept = 0;
    for (size_t w = 0; w < p.named.size(); ++w) all += uint64_t{p.named[w]} + p.reached[w];
    for (const uint32_t w : words) kept += p.named[w];
    std::cout << "registers " << words.size() << "\nmemory_uses_in_registers " << static_cast<double>(kept) / static_cast<double>(std::max<uint64_t>(all, 1)) << "\n";
    return words;
}

int run(int argc, char** argv) {
    std::string file, backend, results, shader_file;
    uint32_t instances = 1024, cycles = 1000, seed = 1, step = 0, heap = 8192, copies = 2, size_limit = 1'000'000, registers = 0;
    bool interpreted = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        const auto value = [&] { if (i + 1 >= argc) throw std::runtime_error(a + " needs a value"); return argv[++i]; };
        if (a == "--instances") instances = number(a, value());
        else if (a == "--cycles") cycles = number(a, value());
        else if (a == "--seed") seed = number(a, value());
        else if (a == "--step") step = number(a, value());
        else if (a == "--registers") registers = number(a, value());
        else if (a == "--heap") heap = number(a, value());
        else if (a == "--copies") copies = std::clamp(number(a, value()), 1u, 64u);
        else if (a == "--size-limit") size_limit = number(a, value());
        else if (a == "--backend") backend = value();
        else if (a == "--results") results = value();
        else if (a == "--shader") shader_file = value();
        else if (a == "--interpret") interpreted = true;
        else if (a == "--help" || a == "-h") { std::cout << kUsage; return 0; }
        else if (a.starts_with("-") || !file.empty()) throw std::runtime_error("unknown option " + a);
        else file = a;
    }
    if (registers > 64) throw std::runtime_error("--registers takes at most 64: Intel's driver gives wrong results without an error with 112 (native/gpu/README.md)");
    if (file.empty() || !instances) { std::cerr << kUsage; return 2; }

    std::ifstream in(file, std::ios::binary);
    if (!in) throw std::runtime_error("can't read " + file);
    std::stringstream text;
    text << in.rdbuf();
    const ir::Module m = ir::parse(text.str());
    const auto result = m.global_ids.find("@gpu_result");
    if (result == m.global_ids.end()) throw std::runtime_error(file + " has no gpu_result");
    const uint32_t result_word = m.globals[result->second].address / 4;

    ir::Memory first = ir::make_memory(m, heap, 4096);
    std::string why;
    for (const std::string& f : m.constructors)
        if (ir::interpret(m, first, f, {}, &why) != ir::Stop::Running) throw std::runtime_error("the start of " + f + " needs something that the GPU doesn't have: " + why);
    if (const ir::Stop s = ir::interpret(m, first, "@gpu_start", {}, &why); s != ir::Stop::Running) throw std::runtime_error("the model doesn't start: " + stop_text(static_cast<uint32_t>(s), ~0u, {}) + ": " + why);

    const auto clock = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
    std::vector<uint32_t> state(static_cast<size_t>(instances) * 2), words(static_cast<size_t>(instances) * kResults);
    std::vector<std::string> details;
    if (interpreted) {
        for (uint32_t t = 0; t < instances; ++t) {
            ir::Memory one = first;
            const uint32_t args[] = {t, 0, cycles, seed};
            const ir::Stop s = ir::interpret(m, one, "@gpu_run", args, &why);
            state[t] = static_cast<uint32_t>(s);
            state[instances + t] = 0;
            if (s != ir::Stop::Running && s != ir::Stop::Thrown) std::cerr << "seed " << seed + t << ": " << why << "\n";
            for (uint32_t w = 0; w < kResults; ++w) std::memcpy(&words[static_cast<size_t>(w) * instances + t], one.bytes.data() + 4 * (result_word + w), 4);
        }
    } else {
        std::vector<uint32_t> in_registers = registers ? busiest(m, first, seed, registers) : std::vector<uint32_t>{};
        for (;;) {
            const ir::Shader shader = ir::to_wgsl(m, "@gpu_run", first, static_cast<int>(copies), in_registers);
            details = shader.details;
            ir::Memory memory = first;
            ir::resize(memory, shader.stack, shader.allocates);
            if (!shader_file.empty()) {
                std::ofstream(shader_file) << shader.source;
                if (results.empty()) return 0;
            }
            std::cout << "shader_bytes " << shader.source.size() << "\nshader_bytes_inlined " << shader.inlined << std::endl;
            if (shader.inlined > size_limit) throw std::runtime_error("the shader is too large for a GPU: " + std::to_string(shader.inlined) + " bytes with its calls in line (--size-limit)");
            const double t0 = clock();
            Device device(backend);
            device.load(shader.source, shader.constants);
            device.start(instances, memory.bytes);
            const double t1 = clock();
            double longest = 0;
            // Windows resets a GPU that is busy for two seconds, so find out how many cycles take a third of one.
            uint32_t now = step ? step : 1;
            for (uint32_t at = 0; at < cycles;) {
                const uint32_t n = std::min(now, cycles - at);
                const double a = clock();
                device.run(at, n, seed);
                const double took = clock() - a;
                longest = std::max(longest, took);
                at += n;
                if (!step) now = static_cast<uint32_t>(std::clamp(n * 0.33 / std::max(took, 1e-5), 1.0, n * 2.0));
            }
            const double t2 = clock();
            state = device.read(0, 2);
            words = device.read(result_word, kResults);
            std::cout << "gpu " << device.adapter() << "\nmemory_per_instance " << memory.bytes.size() << "\nprepare_seconds " << t1 - t0 << "\nrun_seconds " << t2 - t1
                      << "\nlongest_call_seconds " << longest << "\ncycles_per_second " << static_cast<double>(instances) * cycles / (t2 - t1) << "\n";
            // The short run doesn't show every address. An instance that met a register is worth nothing, so all run again without them.
            if (in_registers.empty() || std::ranges::find(state.begin(), state.begin() + instances, static_cast<uint32_t>(ir::Stop::Register)) == state.begin() + instances) break;
            const auto met = std::ranges::find(state.begin(), state.begin() + instances, static_cast<uint32_t>(ir::Stop::Register)) - state.begin();
            std::cout << "again_without_registers 1\nregister_address " << state[instances + static_cast<size_t>(met)] << "\n";
            in_registers.clear();
        }
    }

    // A simulation can also end without an exception: the last word tells.
    for (uint32_t t = 0; t < instances; ++t) if (!state[t] && words[static_cast<size_t>(kResults - 1) * instances + t]) state[t] = static_cast<uint32_t>(ir::Stop::Thrown);
    std::map<std::string, uint32_t> ends;
    bool broken = false;
    for (uint32_t t = 0; t < instances; ++t) {
        ++ends[stop_text(state[t], state[instances + t], details)];
        broken |= state[t] > static_cast<uint32_t>(ir::Stop::Thrown);
    }
    for (const auto& [end, n] : ends) std::cout << "instances " << n << " " << end << "\n";
    if (!results.empty()) {
        std::ofstream out(results);
        for (uint32_t t = 0; t < instances; ++t) {
            out << seed + t << " " << state[t];
            for (uint32_t w = 0; w + 1 < kResults; ++w) out << " " << std::hex << words[static_cast<size_t>(w) * instances + t] << std::dec;
            out << "\n";
        }
        if (!out.flush()) throw std::runtime_error("can't write " + results);
    }
    return broken ? 1 : 0;
}

} // namespace

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& e) {
        std::cerr << "velosim-gpu-model: " << e.what() << "\n";
        return 2;
    }
}
