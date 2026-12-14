#include "velosim_gpu/ir.hpp"
#include "velosim_gpu/soa_batch.hpp"
#include "velosim_gpu/wgsl_emitter.hpp"
#include "velosim_gpu/wgpu_runner.hpp"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace velosim::gpu;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::cerr << "velosim_gpu_tests FAILURE: " << msg << "\n";
        std::abort();
    }
}

static void test_rejection_cases() {
    check(!load_rtl_json(R"({"format":"other"})").ok, "wrong format must fail");
    check(!load_rtl_json(R"({"format":"velosim.rtl.v1","format":"velosim.rtl.v1"})").ok,
          "duplicate JSON property must fail");
    check(!load_rtl_json(R"({
        "format":"velosim.rtl.v1",
        "signals":[{"name":"a","width":128,"direction":"output","two_state":true}]
    })").ok, "width > 64 must fail in GPU subset v0");
    check(!load_rtl_json(R"({
        "format":"velosim.rtl.v1",
        "signals":[{"name":"a","width":8,"direction":"output","two_state":true,"signed":true}]
    })").ok, "signed signal must fail in GPU subset v0");
    check(!load_rtl_json(R"({
        "format":"velosim.rtl.v1",
        "signals":[{"name":"a","width":8,"direction":"output","two_state":true}],
        "memories":[{"name":"m"}]
    })").ok, "non-empty memories must fail in GPU subset v0");
}

static void test_builtin_ca90_150_parity() {
    // Direct u64 vs u32x2 parity over 2048 steps
    uint64_t s64 = kCa90150DefaultSeed;
    uint32_t lo = static_cast<uint32_t>(s64);
    uint32_t hi = static_cast<uint32_t>(s64 >> 32);
    for (int i = 0; i < 2048; ++i) {
        s64 = ca90_150_step64(s64);
        uint32_t nlo = 0, nhi = 0;
        ca90_150_step_u32x2(lo, hi, nlo, nhi);
        lo = nlo;
        hi = nhi;
        uint64_t combined = (static_cast<uint64_t>(hi) << 32) | lo;
        check(combined == s64, "u32x2 CA 90/150 step mismatch against u64");
        check(s64 != 0ULL, "maximal-length CA 90/150 must never reach zero from nonzero seed");
    }

    // Full IR design parity: SoA batch vs independent scalar oracle
    Design d = make_builtin_ca90_150_design();
    const uint32_t N = 512;
    const uint32_t K = 128;
    SoaLayout layout = SoaLayout::build(d, N);
    check(layout.two_state, "builtin CA 90/150 should be 2-state");

    std::vector<uint32_t> buf(layout.total_u32_elements(), 0u);
    const std::size_t state_id = d.find_signal("state")->id;
    for (uint32_t tid = 0; tid < N; ++tid) {
        soa_write_word(layout, buf, state_id, tid, {instance_seed64(tid), 0ULL});
    }

    BatchConfig cfg{N, K, false, kCa90150DefaultSeed};
    eval_soa_batch_cpu(d, layout, buf, cfg);

    for (uint32_t tid = 0; tid < N; ++tid) {
        uint64_t expected = instance_seed64(tid);
        for (uint32_t c = 0; c < K; ++c) expected = ca90_150_step64(expected);
        Word4 got = soa_read_word(layout, buf, state_id, tid);
        check(got.a == expected && got.b == 0ULL, "SoA CA 90/150 mismatch against direct u64 oracle");

        std::vector<Word4> sc(d.signals.size());
        sc[state_id] = {instance_seed64(tid), 0ULL};
        eval_scalar_cycles(d, sc, K, false, 1ULL);
        check(sc[state_id] == got, "SoA CA 90/150 mismatch against IR scalar oracle");
    }

    auto wgsl = emit_wgsl_batch_shader(d, {});
    check(wgsl.ok, "WGSL emission for CA 90/150 failed");
    check(wgsl.wgsl.find("@compute @workgroup_size(64u)") != std::string::npos, "missing compute entry");
    check(wgsl.wgsl.find("u64_shl") != std::string::npos, "missing u64_shl helper");
}

static void test_structural_fixture_bit_register(const std::string& fixture_path) {
    auto loaded = load_rtl_file(fixture_path);
    check(loaded.ok, "failed to load velosim-bit-register.rtl.json fixture");
    const Design& d = loaded.design;

    const uint32_t N = 256;
    const uint32_t K = 64;
    SoaLayout layout = SoaLayout::build(d, N);
    std::vector<uint32_t> buf(layout.total_u32_elements(), 0u);

    BatchConfig cfg{N, K, true, kCa90150DefaultSeed};
    eval_soa_batch_cpu(d, layout, buf, cfg);

    for (uint32_t tid = 0; tid < N; ++tid) {
        std::vector<Word4> sc(d.signals.size());
        eval_scalar_cycles(d, sc, K, true, instance_seed64(tid, cfg.base_seed));
        for (const auto& sig : d.signals) {
            Word4 got = soa_read_word(layout, buf, sig.id, tid);
            check(got == sc[sig.id], "bit-register SoA vs scalar mismatch");
        }
    }

    WgslEmitOptions opts;
    opts.drive_inputs_with_ca90_150 = true;
    auto wgsl = emit_wgsl_batch_shader(d, opts);
    check(wgsl.ok, "WGSL emission for bit-register failed");
    check(wgsl.wgsl.find("ca90_150_step") != std::string::npos, "missing on-GPU CA 90/150 stimulus");
}

static void test_four_state_and_control_flow() {
    const std::string json = R"({
      "format": "velosim.rtl.v1",
      "signals": [
        {"name": "clk", "width": 1, "direction": "input", "two_state": true},
        {"name": "en",  "width": 1, "direction": "input", "two_state": false},
        {"name": "din", "width": 40, "direction": "input", "two_state": false},
        {"name": "acc", "width": 40, "direction": "output", "two_state": false}
      ],
      "memories": [],
      "continuous": [],
      "combinational": [],
      "clock": "clk",
      "body": {
        "kind": "if",
        "condition": {"kind": "ref", "name": "en"},
        "then": {
          "kind": "nba",
          "target": {"kind": "ref", "name": "acc"},
          "value": {
            "kind": "xor",
            "args": [
              {"kind": "add", "args": [{"kind": "ref", "name": "acc"}, {"kind": "ref", "name": "din"}]},
              {"kind": "shr", "args": [{"kind": "ref", "name": "din"}, {"kind": "const", "bits": "0011"}]}
            ]
          }
        },
        "else": {
          "kind": "nba",
          "target": {"kind": "ref", "name": "acc"},
          "value": {
            "kind": "and",
            "args": [
              {"kind": "ref", "name": "acc"},
              {"kind": "const", "bits": "1111111111111111111111111111111100001111"}
            ]
          }
        }
      }
    })";

    auto loaded = load_rtl_json(json);
    check(loaded.ok, "failed to load 4-state test design");
    const Design& d = loaded.design;
    check(!d.all_two_state, "design must be 4-state");

    const uint32_t N = 64;
    const uint32_t K = 16;
    SoaLayout layout = SoaLayout::build(d, N);
    check(!layout.two_state && layout.u32_per_signal == 4u, "layout must be 4-state");

    std::vector<uint32_t> init_buf(layout.total_u32_elements(), 0u);
    const std::size_t en_id = d.find_signal("en")->id;
    const std::size_t din_id = d.find_signal("din")->id;
    const std::size_t acc_id = d.find_signal("acc")->id;

    for (uint32_t tid = 0; tid < N; ++tid) {
        // Mix known 0/1, X (a=1,b=1), and Z (a=0,b=1) patterns across instances.
        Word4 en_w = (tid % 3 == 0) ? Word4{1ULL, 0ULL}
                   : (tid % 3 == 1) ? Word4{0ULL, 0ULL}
                                    : Word4{1ULL, 1ULL};
        uint64_t seed = instance_seed64(tid);
        uint64_t bmask = (tid % 4 == 0) ? 0x000000F000ULL : 0ULL;
        soa_write_word(layout, init_buf, en_id, tid, en_w);
        soa_write_word(layout, init_buf, din_id, tid, {seed & width_mask64(40), bmask});
        soa_write_word(layout, init_buf, acc_id, tid, {(seed >> 8) & width_mask64(40), (tid % 5 == 0) ? 0x3ULL : 0ULL});
    }

    std::vector<uint32_t> soa_buf = init_buf;
    BatchConfig cfg{N, K, false, kCa90150DefaultSeed};
    eval_soa_batch_cpu(d, layout, soa_buf, cfg);

    for (uint32_t tid = 0; tid < N; ++tid) {
        std::vector<Word4> sc(d.signals.size());
        for (const auto& sig : d.signals) sc[sig.id] = soa_read_word(layout, init_buf, sig.id, tid);
        eval_scalar_cycles(d, sc, K, false, 1ULL);
        for (const auto& sig : d.signals) {
            Word4 got = soa_read_word(layout, soa_buf, sig.id, tid);
            check(got == sc[sig.id], "4-state SoA vs scalar oracle mismatch");
        }
    }

    auto wgsl = emit_wgsl_batch_shader(d, {});
    check(wgsl.ok, "4-state WGSL emission failed");
    check(wgsl.wgsl.find("struct W4") != std::string::npos, "missing W4 struct in 4-state WGSL");
    check(wgsl.wgsl.find("w4_and") != std::string::npos, "missing w4_and in 4-state WGSL");
}

int main(int argc, char** argv) {
    test_rejection_cases();
    test_builtin_ca90_150_parity();
    test_four_state_and_control_flow();
    if (argc > 1) {
        test_structural_fixture_bit_register(argv[1]);
    }
    std::cout << "velosim_gpu_tests: ALL PASSED (wgpu_backend_available="
              << (wgpu_backend_available() ? "true" : "false") << ")\n";
    return 0;
}
