#include "velosim_gpu/ir.hpp"
#include "velosim_gpu/soa_batch.hpp"
#include "velosim_gpu/wgsl_emitter.hpp"
#include "velosim_gpu/wgpu_runner.hpp"

// The structural C++ runtime that velosim.rtl.v1 designs are compiled against: the reference here.
#include "runtime.h"

#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <random>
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
            "kind": "bitxor",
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
            "kind": "bitand",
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

// --- Conformance with the velosim.rtl.v1 runtime (native/rtl/runtime.h) ---

static vsrtl::w4::W4 rt(Word4 w) { return {w.a, w.b}; }

static std::string sig_json(const std::string& name, int width, const char* dir, bool two_state) {
    return "{\"name\":\"" + name + "\",\"width\":" + std::to_string(width) + ",\"direction\":\"" + dir +
           "\",\"two_state\":" + (two_state ? "true" : "false") + "}";
}
static std::string ref(const std::string& name) { return "{\"kind\":\"ref\",\"name\":\"" + name + "\"}"; }
static std::string bits(const std::string& b) { return "{\"kind\":\"const\",\"bits\":\"" + b + "\"}"; }
static std::string op(const std::string& kind, const std::vector<std::string>& args) {
    std::string out = "{\"kind\":\"" + kind + "\",\"args\":[";
    for (std::size_t i = 0; i < args.size(); ++i) out += (i ? "," : "") + args[i];
    return out + "]}";
}
static std::string assign(const std::string& target, const std::string& value) {
    return "{\"target\":" + ref(target) + ",\"value\":" + value + "}";
}
static std::string stmt(const char* kind, const std::string& target, const std::string& value) {
    return std::string("{\"kind\":\"") + kind + "\",\"target\":" + ref(target) + ",\"value\":" + value + "}";
}
static std::string design_json(const std::string& signals, const std::string& continuous,
                               const std::string& body = "", const std::string& init = "") {
    const std::string empty = "{\"kind\":\"block\",\"items\":[]}";
    return "{\"format\":\"velosim.rtl.v1\",\"signals\":[" + signals + "],\"memories\":[],\"continuous\":[" +
           continuous + "],\"clock\":" + (body.empty() ? "null" : "\"clk\"") + ",\"body\":" +
           (body.empty() ? empty : body) + ",\"initialization\":" + (init.empty() ? empty : init) + "}";
}
static Design load_ok(const std::string& json) {
    auto loaded = load_rtl_json(json);
    if (!loaded.ok) std::cerr << loaded.error << "\n" << json << "\n";
    check(loaded.ok, "test design must load");
    return std::move(loaded.design);
}

// Random four-state word, with the unknown bits often absent and values often small enough to shift by.
static Word4 random_word(std::mt19937_64& rng, int width, bool two_state) {
    const uint64_t m = width_mask64(width);
    Word4 w{rng() & m, 0ULL};
    if (rng() % 4 == 0) w.a &= 0x3FULL;
    if (!two_state && rng() % 2 == 0) w.b = rng() & rng() & m;
    return w;
}

// Runs a design through the scalar oracle, the SoA engine and, where there is one, a GPU.
static bool g_gpu_ran = false;
static bool g_gpu_missing = false;

static std::vector<std::vector<Word4>> run_all(const Design& d, std::mt19937_64& rng, uint32_t n, uint32_t cycles) {
    const SoaLayout layout = SoaLayout::build(d, n);
    std::vector<uint32_t> buf(layout.total_u32_elements(), 0u);
    const std::vector<Word4> initial = initial_state(d);
    std::vector<std::vector<Word4>> result;
    for (uint32_t tid = 0; tid < n; ++tid) {
        std::vector<Word4> state = initial;
        for (const auto& sig : d.signals) {
            if (sig.direction == "input" && !(d.has_clock && sig.id == d.clock_id)) {
                state[sig.id] = random_word(rng, sig.width, sig.two_state);
            }
            soa_write_word(layout, buf, sig.id, tid, state[sig.id]);
        }
        eval_scalar_cycles(d, state, cycles, false, 1ULL);
        result.push_back(std::move(state));
    }
    const std::vector<uint32_t> start = buf;
    const BatchConfig cfg{n, cycles, false, kCa90150DefaultSeed};
    eval_soa_batch_cpu(d, layout, buf, cfg);
    for (uint32_t tid = 0; tid < n; ++tid) {
        for (const auto& sig : d.signals) {
            check(soa_read_word(layout, buf, sig.id, tid) == result[tid][sig.id], "SoA vs scalar oracle mismatch");
        }
    }
    const auto wgsl = emit_wgsl_batch_shader(d, {});
    if (!wgsl.ok) std::cerr << wgsl.error << "\n";
    check(wgsl.ok, "WGSL emission failed");
    if (wgpu_backend_available() && !g_gpu_missing) {
        std::vector<uint32_t> gpu = start;
        const auto res = run_wgsl_batch_wgpu(wgsl.wgsl, layout, gpu, cfg);
        if (!res.ok) {
            // Only a machine without a usable adapter may skip the comparison.
            check(!g_gpu_ran && res.error.find("adapter") != std::string::npos, "GPU run failed");
            g_gpu_missing = true;
        } else {
            g_gpu_ran = true;
            check(gpu == buf, "GPU vs SoA mismatch");
        }
    }
    return result;
}

static void test_operators_match_runtime() {
    using namespace vsrtl::w4;
    std::mt19937_64 rng(20261224);
    struct Case {
        const char* kind;
        std::function<W4(W4, W4, W4)> expected;
    };
    const uint64_t all = ~0ULL;
    for (const auto& [wa, wb, wy] : {std::tuple{8, 8, 8}, {8, 5, 12}, {33, 40, 41}, {64, 64, 64}, {1, 1, 1}, {40, 7, 20}}) {
        const uint64_t ma = width_mask64(wa), my = width_mask64(wy);
        const int w = std::max({wa, wb, wy}), wsh = std::max(wa, wy);
        const uint64_t m = width_mask64(w), msh = width_mask64(wsh);
        const std::vector<Case> cases = {
            {"add", [=](W4 a, W4 b, W4) { return arith(a, b, m, false); }},
            {"sub", [=](W4 a, W4 b, W4) { return arith(a, b, m, true); }},
            {"bitand", [=](W4 a, W4 b, W4) { return bbin(a, b, m, 0); }},
            {"bitor", [=](W4 a, W4 b, W4) { return bbin(a, b, m, 1); }},
            {"bitxor", [=](W4 a, W4 b, W4) { return bbin(a, b, m, 2); }},
            {"bitxnor", [=](W4 a, W4 b, W4) { return bnot(bbin(a, b, m, 2), m); }},
            {"shl", [=](W4 a, W4 b, W4) { return shift(a, b, msh, false); }},
            {"shr", [=](W4 a, W4 b, W4) { return shift(a, b, msh, true); }},
            {"and", [=](W4 a, W4 b, W4) { return land(a, b); }},
            {"or", [=](W4 a, W4 b, W4) { return lor(a, b); }},
            {"eq", [=](W4 a, W4 b, W4) { return eq(a, b); }},
            {"neq", [=](W4 a, W4 b, W4) { return lnot(eq(a, b)); }},
            {"lt", [=](W4 a, W4 b, W4) { return cmp(a, b, 0); }},
            {"le", [=](W4 a, W4 b, W4) { return cmp(a, b, 1); }},
            {"gt", [=](W4 a, W4 b, W4) { return cmp(a, b, 2); }},
            {"ge", [=](W4 a, W4 b, W4) { return cmp(a, b, 3); }},
            {"concat", [=](W4 a, W4 b, W4) { return concat(a, b, wb); }},
            {"cond", [=](W4 a, W4 b, W4 c) { return cond(c, a, b, m); }},
            {"bitselect", [=](W4 a, W4 b, W4) { return selbit(a, wa, b); }},
            {"partselect", [=](W4 a, W4, W4) { return selpart(a, wa, 6, 3); }},
            {"bitnot", [=](W4 a, W4, W4) { return bnot(a, msh); }},
            {"neg", [=](W4 a, W4, W4) { return arith(lit(0), a, msh, true); }},
            {"pos", [=](W4 a, W4, W4) { return a; }},
            {"not", [=](W4 a, W4, W4) { return lnot(a); }},
            {"redand", [=](W4 a, W4, W4) { return red(a, ma, 0); }},
            {"rednand", [=](W4 a, W4, W4) { return red(a, ma, 1); }},
            {"redor", [=](W4 a, W4, W4) { return red(a, ma, 2); }},
            {"rednor", [=](W4 a, W4, W4) { return red(a, ma, 3); }},
            {"redxor", [=](W4 a, W4, W4) { return red(a, ma, 4); }},
            {"redxnor", [=](W4 a, W4, W4) { return red(a, ma, 5); }},
        };
        // One design holds every operator, for four-state and two-state inputs and targets.
        for (const bool two_state_in : {false, true}) {
            std::string signals = sig_json("a", wa, "input", two_state_in) + "," + sig_json("b", wb, "input", two_state_in) +
                                  "," + sig_json("c", 2, "input", two_state_in);
            std::string continuous;
            std::vector<const Case*> used;
            for (const auto& c : cases) {
                const std::string kind = c.kind;
                if (kind == "concat" && wa + wb > 64) continue;
                std::string value;
                if (kind == "bitselect") {
                    value = "{\"kind\":\"bitselect\",\"value\":" + ref("a") + ",\"index\":" + ref("b") + "}";
                } else if (kind == "partselect") {
                    value = "{\"kind\":\"partselect\",\"value\":" + ref("a") + ",\"left\":6,\"right\":3}";
                } else if (kind == "cond") {
                    value = op(kind, {ref("c"), ref("a"), ref("b")});
                } else if (kind == "neg" || kind == "pos" || kind.rfind("red", 0) == 0 || kind == "not" || kind == "bitnot") {
                    value = op(kind, {ref("a")});
                } else {
                    value = op(kind, {ref("a"), ref("b")});
                }
                for (const char* prefix : {"y", "t"}) {
                    const std::string name = prefix + std::to_string(used.size());
                    signals += "," + sig_json(name, wy, "output", *prefix == 't');
                    continuous += (continuous.empty() ? "" : ",") + assign(name, value);
                }
                used.push_back(&c);
            }
            const Design d = load_ok(design_json(signals, continuous));
            for (const auto& state : run_all(d, rng, 512, 1)) {
                const W4 a = rt(state[0]), b = rt(state[1]), c = rt(state[2]);
                for (std::size_t i = 0; i < used.size(); ++i) {
                    const W4 want = resize(used[i]->expected(a, b, c), my);
                    const W4 stored = two_state(want, all);
                    const Word4 y = state[3 + 2 * i], t = state[4 + 2 * i];
                    if (!exact(rt(y), want) || !exact(rt(t), stored)) std::cerr << used[i]->kind << " width " << wa << "\n";
                    check(exact(rt(y), want), "operator differs from native/rtl/runtime.h");
                    check(exact(rt(t), stored), "two-state store differs from native/rtl/runtime.h");
                }
            }
        }
    }
}

// A purely two-state design takes the separate two-state shader path.
static void test_two_state_operators() {
    std::mt19937_64 rng(7);
    std::string signals = sig_json("clk", 1, "input", true) + "," + sig_json("a", 40, "input", true) + "," +
                          sig_json("b", 64, "input", true) + "," + sig_json("i", 5, "input", true);
    const std::string select = "{\"kind\":\"bitselect\",\"value\":" + ref("a") + ",\"index\":" + ref("i") + "}";
    const std::string part = "{\"kind\":\"partselect\",\"value\":" + ref("a") + ",\"left\":36,\"right\":30}";
    std::vector<std::string> values = {select, part, op("concat", {part, ref("a")}), op("cond", {select, ref("a"), ref("b")})};
    for (const char* k : {"add", "sub", "bitand", "bitor", "bitxor", "bitxnor", "and", "or", "eq", "neq", "lt", "le",
                          "gt", "ge", "shl", "shr"}) {
        values.push_back(op(k, {ref("a"), ref("b")}));
        values.push_back(op(k, {ref("b"), ref("i")}));
    }
    for (const char* k : {"not", "bitnot", "neg", "pos", "redand", "rednand", "redor", "rednor", "redxor", "redxnor"}) {
        values.push_back(op(k, {ref("a")}));
    }
    std::string continuous, items;
    for (std::size_t i = 0; i < values.size(); ++i) {
        const std::string y = "y" + std::to_string(i), q = "q" + std::to_string(i);
        signals += "," + sig_json(y, 50, "output", true) + "," + sig_json(q, 50, "output", true);
        continuous += (i ? "," : "") + assign(y, values[i]);
        items += (i ? "," : "") + stmt("nba", q, op("bitxor", {ref(q), ref(y)}));
    }
    const Design d = load_ok(design_json(signals, continuous, "{\"kind\":\"block\",\"items\":[" + items + "]}"));
    check(d.all_two_state, "design must stay two-state");
    (void)run_all(d, rng, 256, 5);
}

static void test_language_rules() {
    std::mt19937_64 rng(1);
    const std::string clk = sig_json("clk", 1, "input", true) + ",";
    {
        // "and" is logical, and the carry of an 8-bit add reaches a 9-bit target.
        const Design d = load_ok(design_json(
            sig_json("l", 8, "output", true) + "," + sig_json("s", 9, "output", true),
            assign("l", op("and", {bits("00000010"), bits("00000100")})) + "," +
            assign("s", op("add", {bits("11111111"), bits("00000001")}))));
        const auto state = run_all(d, rng, 1, 1)[0];
        check(state[0].a == 1ULL, "\"and\" must be logical");
        check(state[1].a == 256ULL, "add must keep its carry in a wider target");
    }
    {
        // Assigns settle whatever order they are listed in.
        const Design d = load_ok(design_json(
            sig_json("a", 4, "input", true) + "," + sig_json("p", 4, "internal", true) + "," +
            sig_json("q", 4, "internal", true) + "," + sig_json("y", 4, "output", true),
            assign("y", ref("q")) + "," + assign("q", ref("p")) + "," + assign("p", ref("a"))));
        for (const auto& state : run_all(d, rng, 16, 1)) check(state[3] == state[0], "assigns must settle");
    }
    {
        // Initialization runs, and a four-state signal without one starts as X.
        const Design d = load_ok(design_json(
            clk + sig_json("n", 8, "output", false) + "," + sig_json("u", 8, "output", false), "",
            "{\"kind\":\"block\",\"items\":[" + stmt("nba", "n", op("add", {ref("n"), bits("00000001")})) + "," +
            stmt("nba", "u", op("add", {ref("u"), bits("00000001")})) + "]}",
            stmt("blocking", "n", bits("00000101"))));
        const auto state = run_all(d, rng, 1, 3)[0];
        check(state[1] == Word4{8ULL, 0ULL}, "initialization must run");
        check(state[2] == Word4{0xFFULL, 0xFFULL}, "uninitialized four-state register must be X");
    }
    {
        // A select past the end reads X, so an otherwise two-state design needs the four-state layout.
        const Design d = load_ok(design_json(
            sig_json("a", 5, "input", true) + "," + sig_json("i", 3, "input", true) + "," + sig_json("y", 1, "output", true),
            assign("y", op("redor", {op("bitnot", {"{\"kind\":\"bitselect\",\"value\":" + ref("a") + ",\"index\":" + ref("i") + "}"})}))));
        check(!d.all_two_state, "out-of-range select needs four-state evaluation");
        (void)run_all(d, rng, 64, 1);
    }
    auto rejected = [](const std::string& json, const char* why) { check(!load_rtl_json(json).ok, why); };
    const std::string two = sig_json("p", 4, "output", true) + "," + sig_json("q", 4, "output", true);
    rejected(design_json(two, assign("p", ref("q")) + "," + assign("q", ref("p"))), "combinational cycle must fail");
    rejected(design_json(two, assign("p", bits("0001")) + "," + assign("p", bits("0010"))), "two writers must fail");
    rejected(design_json(clk + two, assign("p", ref("clk")), "{\"kind\":\"block\",\"items\":[]}"),
             "reading the clock as data must fail");
    rejected(design_json(two, assign("p", op("xor", {ref("q"), ref("q")}))), "unknown operator must fail");
    rejected(design_json(two, assign("p", "{\"kind\":\"const\",\"bits\":\"1\",\"signed\":true}")), "signed constant must fail");
    rejected(design_json(sig_json("p\\n}", 4, "output", true), ""), "signal name must be an identifier");
    rejected(R"({"format":"velosim.rtl.v1","signals":[{"name":"p","width":4294967304,"direction":"output"}]})",
             "width outside int must fail");
    rejected(R"({"format":"velosim.rtl.v1","signals":[{"name":"p","width":4,"direction":"output"}],"timed":[]})",
             "timed designs must fail");
}

int main(int argc, char** argv) {
    test_rejection_cases();
    test_builtin_ca90_150_parity();
    test_four_state_and_control_flow();
    test_operators_match_runtime();
    test_two_state_operators();
    test_language_rules();
    if (argc > 1) {
        test_structural_fixture_bit_register(argv[1]);
    }
    std::cout << "velosim_gpu_tests: ALL PASSED (GPU comparison: "
              << (g_gpu_ran ? "ran" : wgpu_backend_available() ? "skipped, no adapter" : "not built") << ")\n";
    return 0;
}
