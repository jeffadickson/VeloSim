#include "velosim_gpu/ir.hpp"
#include "velosim_gpu/soa_batch.hpp"
#include "velosim_gpu/wgsl_emitter.hpp"
#include "velosim_gpu/wgpu_runner.hpp"

#include <charconv>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <new>
#include <string>
#include <system_error>

using namespace velosim::gpu;

static void print_usage() {
    std::cout
        << "Usage: velosim-gpu-emit [options]\n"
        << "  --rtl <design.rtl.json>   Load velosim.rtl.v1 structural IR\n"
        << "  --builtin ca90_150        Use built-in 64-bit maximal-length Rule 90/150 CA\n"
        << "  --out-wgsl <file.wgsl>    Write emitted WebGPU/WGSL compute shader\n"
        << "  --instances <N>           Batch instance count (default: 1024)\n"
        << "  --cycles <K>              Fused cycles per dispatch (default: 64)\n"
        << "  --ca-stimulus             Drive non-clock inputs with on-GPU CA 90/150 PRNG\n"
        << "  --verify-cpu              Verify SoA CPU batch against independent scalar oracle\n"
        << "  --run-gpu                 Run emitted WGSL on GPU via wgpu-native (if built with wgpu)\n";
}

// Accepts 1..UINT32_MAX in decimal and nothing else.
static bool parse_count(const char* text, uint32_t& out) {
    const char* end = text + std::strlen(text);
    auto [ptr, ec] = std::from_chars(text, end, out);
    return ec == std::errc{} && ptr == end && out != 0;
}

static int run(int argc, char** argv) {
    std::string rtl_path;
    std::string builtin;
    std::string out_wgsl;
    uint32_t instances = 1024;
    uint32_t cycles = 64;
    bool ca_stim = false;
    bool verify_cpu = false;
    bool run_gpu = false;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--help" || a == "-h") { print_usage(); return 0; }
        else if (a == "--rtl" && i + 1 < argc) rtl_path = argv[++i];
        else if (a == "--builtin" && i + 1 < argc) builtin = argv[++i];
        else if (a == "--out-wgsl" && i + 1 < argc) out_wgsl = argv[++i];
        else if (a == "--instances" && i + 1 < argc) {
            if (!parse_count(argv[++i], instances)) {
                std::cerr << "Invalid value for --instances: " << argv[i] << "\n";
                return 2;
            }
        }
        else if (a == "--cycles" && i + 1 < argc) {
            if (!parse_count(argv[++i], cycles)) {
                std::cerr << "Invalid value for --cycles: " << argv[i] << "\n";
                return 2;
            }
        }
        else if (a == "--ca-stimulus") ca_stim = true;
        else if (a == "--verify-cpu") verify_cpu = true;
        else if (a == "--run-gpu") run_gpu = true;
        else {
            std::cerr << "Unknown or incomplete argument: " << a << "\n";
            print_usage();
            return 2;
        }
    }

    Design design;
    if (!rtl_path.empty()) {
        auto loaded = load_rtl_file(rtl_path);
        if (!loaded.ok) {
            std::cerr << "Error loading RTL JSON: " << loaded.error << "\n";
            return 1;
        }
        design = std::move(loaded.design);
    } else if (builtin == "ca90_150") {
        design = make_builtin_ca90_150_design();
    } else {
        std::cerr << "Specify either --rtl <file.rtl.json> or --builtin ca90_150\n";
        return 2;
    }

    WgslEmitOptions emit_opts;
    emit_opts.drive_inputs_with_ca90_150 = ca_stim;
    auto emitted = emit_wgsl_batch_shader(design, emit_opts);
    if (!emitted.ok) {
        std::cerr << "WGSL emission failed: " << emitted.error << "\n";
        return 1;
    }

    if (!out_wgsl.empty()) {
        std::ofstream ofs(out_wgsl, std::ios::binary);
        if (!ofs) {
            std::cerr << "Failed to write " << out_wgsl << "\n";
            return 1;
        }
        ofs << emitted.wgsl;
        std::cout << "Wrote WGSL shader (" << emitted.wgsl.size() << " bytes) to " << out_wgsl << "\n";
    } else if (!verify_cpu && !run_gpu) {
        std::cout << emitted.wgsl;
    }

    if (verify_cpu || run_gpu) {
        SoaLayout layout = SoaLayout::build(design, instances);
        BatchConfig cfg{instances, cycles, ca_stim, kCa90150DefaultSeed};
        std::vector<uint32_t> init_buf(layout.total_u32_elements(), 0u);

        // Start from the design's own time-zero state, then seed the inputs deterministically.
        const std::vector<Word4> initial = initial_state(design);
        for (uint32_t tid = 0; tid < instances; ++tid) {
            uint64_t seed = instance_seed64(tid, cfg.base_seed);
            for (const auto& sig : design.signals) {
                soa_write_word(layout, init_buf, sig.id, tid, initial[sig.id]);
                if (rtl_path.empty() && sig.name == "state") {
                    soa_write_word(layout, init_buf, sig.id, tid, {seed, 0ULL});
                } else if (sig.direction == "input" && (!design.has_clock || sig.id != design.clock_id)) {
                    soa_write_word(layout, init_buf, sig.id, tid, {seed & width_mask64(sig.width), 0ULL});
                }
            }
        }

        std::vector<uint32_t> cpu_buf = init_buf;
        auto t0 = std::chrono::steady_clock::now();
        eval_soa_batch_cpu(design, layout, cpu_buf, cfg);
        auto t1 = std::chrono::steady_clock::now();
        double cpu_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        std::cout << "CPU SoA batch: " << instances << " instances x " << cycles
                  << " cycles in " << cpu_ms << " ms ("
                  << (static_cast<double>(instances) * cycles / (cpu_ms * 1000.0)) << " M inst-cycles/s)\n";

        if (verify_cpu) {
            uint32_t check_n = std::min<uint32_t>(instances, 256u);
            for (uint32_t tid = 0; tid < check_n; ++tid) {
                std::vector<Word4> scalar_state(design.signals.size());
                for (const auto& sig : design.signals) {
                    scalar_state[sig.id] = soa_read_word(layout, init_buf, sig.id, tid);
                }
                eval_scalar_cycles(design, scalar_state, cycles, ca_stim, instance_seed64(tid, cfg.base_seed));
                for (const auto& sig : design.signals) {
                    Word4 got = soa_read_word(layout, cpu_buf, sig.id, tid);
                    if (got != scalar_state[sig.id]) {
                        std::cerr << "PARITY MISMATCH at tid=" << tid << " signal=" << sig.name << "\n";
                        return 1;
                    }
                }
            }
            std::cout << "CPU SoA vs independent scalar oracle: PASS (" << check_n << " instances checked)\n";
        }

        if (run_gpu) {
            std::vector<uint32_t> gpu_buf = init_buf;
            auto gres = run_wgsl_batch_wgpu(emitted.wgsl, layout, gpu_buf, cfg, emit_opts.workgroup_size);
            if (!gres.ok) {
                std::cerr << "GPU run error: " << gres.error << "\n";
                return 1;
            }
            if (gpu_buf != cpu_buf) {
                std::cerr << "GPU vs CPU SoA PARITY MISMATCH!\n";
                return 1;
            }
            std::cout << "GPU (" << (gres.adapter_name.empty() ? "wgpu" : gres.adapter_name)
                      << "): " << instances << " instances x " << cycles
                      << " cycles in " << gres.elapsed_ms << " ms — BIT-EXACT PARITY PASS\n";
        }
    }

    return 0;
}

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::bad_alloc&) {
        std::cerr << "Not enough memory for this many instances.\n";
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
    }
    return 1;
}
