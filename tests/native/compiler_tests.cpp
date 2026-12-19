// Unit tests for the direct C++26 RTL compiler (emission-level checks; behavior is covered by end-to-end differential runs).
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "cpp_codegen.hpp"
#include "vfe/syntax/syntax_tree.hpp"
#include "vfe/text/source_manager.hpp"
#include "vfe/uhdm/elaborator.hpp"

using namespace vfe::syntax;
using namespace vfe::text;
using namespace vfe::uhdm;

namespace {

int failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::cerr << "FAIL: " << (msg) << " [" #cond "]\n";                \
            ++failures;                                                        \
        }                                                                      \
    } while (0)

velosim::compiler::EmitResult emit_text(const std::string& text, const std::string& top, velosim::compiler::EmitOptions opts = {}) {
    auto sm = std::make_shared<SourceManager>();
    auto buf = sm->assign_text_with_name("test.sv", text);
    SyntaxTree tree = SyntaxTree::from_buffer(buf, sm, ParseOptions::with_language_version(vfe::parsing::LanguageVersion::V1800_2017));
    ElaborationOptions eo;
    eo.top_module = top;
    eo.checked_multidim_indices = true;
    auto elab = UhdmElaborator::elaborate(tree, eo);
    velosim::compiler::EmitResult r;
    if (!elab.ok()) {
        r.errors = elab.errors;
        return r;
    }
    return velosim::compiler::emit_cpp26_model(elab.database, opts);
}

bool contains(const std::string& s, const char* sub) { return s.find(sub) != std::string::npos; }

void counter() {
    auto r = emit_text("module cnt(input logic clk, rst_n, output logic [7:0] q);\n"
                       "  always_ff @(posedge clk) if (!rst_n) q <= 0; else q <= q + 1;\nendmodule\n", "cnt");
    CHECK(r.ok(), "counter emits");
    CHECK(r.class_name == "Vcnt", "class name");
    CHECK(r.stats.seq_procs == 1 && r.stats.ports == 3, "counter stats");
    CHECK(contains(r.header_source, "uint8_t q = 0;"), "q is a public uint8_t port");
    CHECK(contains(r.header_source, "void eval()"), "eval emitted");
}

void signed_fir() {
    auto r = emit_text("module f(input logic clk, input logic signed [15:0] s, output logic signed [31:0] y);\n"
                       "  logic signed [15:0] d1; logic signed [31:0] sum;\n"
                       "  always_comb sum = -3 * $signed(s) + 7 * $signed(d1);\n"
                       "  always @(posedge clk) begin d1 <= s; y <= sum >>> 2; end\nendmodule\n", "f");
    CHECK(r.ok(), "signed fir emits");
    CHECK(contains(r.header_source, "vsim_sar"), "arithmetic right shift uses vsim_sar");
    CHECK(!r.stats.comb_cyclic, "fir comb graph is acyclic");
}

void functions_arrays() {
    auto r = emit_text("module m(input logic clk, input logic [3:0] a, output logic [7:0] y);\n"
                       "  logic [7:0] mem [0:15]; integer i;\n"
                       "  function [7:0] f(input [3:0] v); begin\n"
                       "    f = 0; for (i = 0; i < 4; i = i + 1) if (v[i]) f = f + 8'd3;\n"
                       "    case (v) 4'd1: f = f + 1; default: f = f; endcase end endfunction\n"
                       "  always @(posedge clk) begin mem[a] <= f(a); y <= mem[a]; i = 0; end\nendmodule\n", "m");
    CHECK(r.ok(), "function/array design emits");
    CHECK(r.stats.functions == 1 && r.stats.arrays == 1, "function and array counted");
    CHECK(contains(r.header_source, "q_a"), "array NBA queue emitted");
}

void hierarchy() {
    auto r = emit_text("module leaf(input logic [7:0] a, output logic [7:0] y); assign y = a + 8'd1; endmodule\n"
                       "module top(input logic [7:0] a, output logic [7:0] y);\n"
                       "  logic [7:0] t [0:1];\n"
                       "  genvar g; generate for (g = 0; g < 2; g = g + 1) begin : l\n"
                       "    leaf u(.a(a), .y(t[g])); end endgenerate\n"
                       "  assign y = t[0] ^ t[1];\nendmodule\n", "top");
    CHECK(r.ok(), "hierarchy emits");
    CHECK(r.stats.bindings >= 4, "port bindings created");
}

void wide_signals_and_structs() {
    auto r = emit_text("package p;\n"
                       "  typedef struct packed { logic [31:0] data; logic [38:0] rep; logic c; logic u; } r_t;\n"
                       "  function automatic r_t mk(input logic [31:0] d);\n"
                       "    r_t r; r = '0; r.data = d; r.rep = {7'd0, d}; r.c = ^d; mk = r;\n"
                       "  endfunction\nendpackage\n"
                       "module w(input logic clk, input logic [127:0] a, output logic [127:0] y, output logic [31:0] z);\n"
                       "  p::r_t t; logic [511:0] big;\n"
                       "  always_comb begin t = p::mk(a[31:0]); z = t.data; end\n"
                       "  always_ff @(posedge clk) begin big <= {4{a}}; y <= big[255:128] ^ a; end\nendmodule\n", "w");
    for (const auto& e : r.errors) std::cerr << "  wide: " << e << "\n";
    CHECK(r.ok(), "wide signals, packed structs and package functions emit");
    CHECK(r.stats.wide_signals >= 3, "wide signals counted");
    CHECK(contains(r.header_source, "vsim_rt::Wide<"), "Wide runtime used");
    CHECK(contains(r.header_source, "__AVX2__"), "AVX2 fast path present");
}

void partitioned_multithreading() {
    velosim::compiler::EmitOptions o;
    o.threads = 4;
    auto r = emit_text("module tile(input logic clk, input logic [7:0] d, output logic [7:0] q);\n"
                       "  always_ff @(posedge clk) q <= q + d;\nendmodule\n"
                       "module top(input logic clk, input logic [7:0] d, output logic [7:0] y);\n"
                       "  logic [7:0] q0, q1, q2, q3;\n"
                       "  tile t0(.clk(clk), .d(d), .q(q0)); tile t1(.clk(clk), .d(d ^ 8'd1), .q(q1));\n"
                       "  tile t2(.clk(clk), .d(d ^ 8'd2), .q(q2)); tile t3(.clk(clk), .d(d ^ 8'd3), .q(q3));\n"
                       "  assign y = q0 ^ q1 ^ q2 ^ q3;\nendmodule\n", "top", o);
    CHECK(r.ok(), "4-tile design emits");
    CHECK(r.stats.partitions == 4, "four independent partitions found");
    CHECK(r.stats.worker_threads == 4, "four worker threads");
    CHECK(contains(r.header_source, "std::thread"), "worker pool emitted");
    auto r1 = emit_text("module tile(input logic clk, output logic q); always_ff @(posedge clk) q <= ~q; endmodule\n"
                        "module top(input logic clk, output logic y); tile a(.clk(clk), .q(y)); endmodule\n", "top", o);
    CHECK(r1.ok() && r1.stats.worker_threads == 1 && !contains(r1.header_source, "std::thread"), "single partition emits no threading code");
}

void riscue_soc_if_present() {
    const char* roots[] = {"J:/dev/", "/mnt/j/dev/"};
    for (const char* root : roots) {
        const std::string base = root;
        const char* rel[] = {"RISCue/rtl/ft_pkg.sv", "RISCue/rtl/riscue_pipeline_pkg.sv", "RISCue/rtl/riscue_rvc.sv", "RISCue/rtl/riscue_muldiv.sv",
                             "RISCue/rtl/riscue_jump_target.sv", "RISCue/rtl/riscue_execute.sv", "RISCue/rtl/rv32_execute.sv",
                             "RISCue/rtl/rv32im_ft_core.sv", "RISCue/rtl/riscue_pipeline_core.sv", "RISCue/rtl/riscue_axi_master_bridge.sv",
                             "RISCue/rtl/riscue_axi_core.sv", "RISCue/rtl/ft_ecc_ram.sv", "RISCue/rtl/riscue_axi_ecc_ram.sv",
                             "SharpTestBench/examples/DspFir/dsp_fir.sv", "PNG/png_axi.v",
                             "veloformal/velosim-frontend/benchmarks/riscue_fir_png_soc/riscue_fir_png_soc.sv"};
        std::string all;
        bool ok = true;
        for (const char* r : rel) {
            std::ifstream f(base + r);
            if (!f) { ok = false; break; }
            std::stringstream ss;
            ss << f.rdbuf();
            all += ss.str() + "\n";
        }
        if (!ok) continue;
        auto res = emit_text(all, "riscue_fir_png_soc");
        for (const auto& e : res.errors) std::cerr << "  soc: " << e << "\n";
        CHECK(res.ok(), "riscue_fir_png_soc emits with zero errors");
        CHECK(res.stats.wide_signals > 20, "riscue wide state");
        CHECK(!res.stats.comb_cyclic, "riscue comb graph is acyclic after statement splitting");
        return;
    }
    std::cout << "skip: RISCue sources not present\n";
}

void png_axi_if_present() {
    const char* path = "J:/dev/PNG/png_axi.v";
    std::ifstream f(path);
    if (!f) {
        path = "/mnt/j/dev/PNG/png_axi.v";
        f.clear();
        f.open(path);
    }
    if (!f) {
        std::cout << "skip: " << path << " not present\n";
        return;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    auto r = emit_text(ss.str(), "png_axi");
    for (const auto& e : r.errors) std::cerr << "  png_axi: " << e << "\n";
    CHECK(r.ok(), "png_axi emits with zero errors");
    CHECK(r.stats.functions >= 10, "png_axi functions");
    CHECK(r.stats.arrays >= 15, "png_axi arrays");
}

} // namespace

namespace {
void verilator_compat_and_vpi() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    o.emit_vpi = true;
    o.emit_trace = true;
    auto r = emit_text("module leaf(input logic clk, input logic [7:0] d, output logic [7:0] q); always_ff @(posedge clk) q <= d; endmodule\n"
                       "module top(input logic clk, input logic [199:0] w, output logic [199:0] y, output logic [7:0] q);\n"
                       "  logic [15:0] mem [0:3];\n"
                       "  always_ff @(posedge clk) begin y <= w; mem[0] <= 16'd1; end\n"
                       "  leaf u(.clk(clk), .d(8'd3), .q(q));\nendmodule\n", "top", o);
    CHECK(r.ok(), "compat/vpi design emits");
    CHECK(contains(r.header_source, "#include \"velosim_verilated.hpp\""), "runtime header included");
    CHECK(contains(r.header_source, "VerilatedContext* ctx"), "VerilatedContext constructor");
    CHECK(contains(r.header_source, "VerilatedContext* contextp() const"), "contextp() accessor");
    CHECK(contains(r.header_source, "bool eventsPending() const") && contains(r.header_source, "nextTimeSlot() const"), "eventsPending/nextTimeSlot");
    CHECK(contains(r.header_source, "void _register_vpi()"), "VPI registration emitted");
    CHECK(contains(r.header_source, "rt.add_scope(\"top\"") && contains(r.header_source, "rt.add_scope(\"u\""), "hierarchical scopes registered");
    CHECK(contains(r.header_source, "\"w\", static_cast<void*>(&w), 200, 1"), "200-bit input port registered with direction");
    CHECK(contains(r.header_source, "rt.add_arr("), "array registered");
    CHECK(contains(r.header_source, "void trace(VerilatedVcdC* tfp"), "trace() emitted");
    // The default (non-compat) output must stay free of the runtime so bare headers stay minimal.
    auto plain = emit_text("module c(input logic clk, output logic q); always_ff @(posedge clk) q <= ~q; endmodule\n", "c");
    CHECK(plain.ok() && !contains(plain.header_source, "velosim_verilated.hpp") && !contains(plain.header_source, "_register_vpi"), "plain output has no runtime dependency");
    auto rg = emit_text("module rg(input logic clk, input logic [15:8] a, input logic [3:10] b, output logic [15:8] y);\n"
                        "  always_ff @(posedge clk) y <= a;\nendmodule\n", "rg", o);
    CHECK(rg.ok(), "declared-range design emits");
    CHECK(contains(rg.header_source, "\"a\", static_cast<void*>(&a), 8, 1, false, 15, 8, true"), "range [15:8] registered");
    CHECK(contains(rg.header_source, "\"b\", static_cast<void*>(&b), 8, 1, false, 3, 10, true"), "range [3:10] registered");
    // Four-state mode: Lv<W> storage, X initial values, IEEE edge/compare helpers, and plane pointers for VPI.
    velosim::compiler::EmitOptions f4 = o;
    f4.four_state = true;
    auto fs = emit_text("module f4(input logic clk, input logic [199:0] w, input bit [3:0] k, output logic [199:0] y, output logic eq);\n"
                        "  logic [7:0] u;\n  assign eq = (w === y);\n  always_ff @(posedge clk) y <= w;\nendmodule\n", "f4", f4);
    CHECK(fs.ok(), "four-state design emits");
    CHECK(contains(fs.header_source, "vsim_rt::Lv<200> y = vsim_rt::Lv<200>::allx();"), "logic ports start X");
    CHECK(contains(fs.header_source, "vsim_rt::Lv<4> k = vsim_rt::Lv<4>::zero();"), "bit ports start 0");
    CHECK(contains(fs.header_source, "vsim_rt::lv_ceq(") && contains(fs.header_source, "vsim_rt::lv_posedge("), "=== and posedge use IEEE helpers");
    CHECK(contains(fs.header_source, "static_cast<void*>(&y.b[0])"), "VPI registration passes the unknown plane");
    CHECK(contains(fs.header_source, "#include \"velosim_lv.hpp\""), "four-state runtime header included");
}
} // namespace

void signed_array_bounds() {
    velosim::compiler::EmitOptions four;
    four.verilator_compat = four.four_state = true;
    auto array = emit_text("module t; logic [7:0] mem [-1:1]; initial mem[-1]=8'd33; endmodule", "t", four);
    CHECK(array.ok() && contains(array.header_source, ".assign(3,"), "negative lower bound has three entries");
}

void incompatible_class_cast() {
    auto r = emit_text("class A; endclass class B; endclass module t; A a; B b; initial a = A'(b); endmodule", "t");
    CHECK(!r.ok() && !r.errors.empty() && contains(r.errors.front(), "VSIM_UNSUPPORTED test.sv:1:"),
          "an unrelated static class cast must not silently produce null");
    // Reject invalid construction and unsupported conversions or methods
    // before a placeholder can reach a dereference.
    for (const auto& source : {
        "interface class I; pure virtual function int f(); endclass "
        "class C; virtual function int f(); return 1; endfunction endclass "
        "module t; C c; I i; initial begin c=new; i=c; end endmodule",
        "interface class I; pure virtual function int f(); endclass "
        "class C implements I; endclass module t; endmodule",
        "interface class I; pure virtual function int f(); endclass "
        "class C implements I; function int f(); return 1; endfunction endclass module t; endmodule",
        "interface class I; endclass module t; I i; initial i=new; endmodule",
        "interface class I; pure virtual function int f(); endclass "
        "class C implements I; virtual function bit f(); return 1; endfunction endclass "
        "module t; C c; I i; initial begin c=new; i=c; end endmodule",
        "module t; class B; endclass class C; endclass B b; initial b=C::new; endmodule",
        "module t; class B; function new(int x); endfunction endclass B b; initial b=new; endmodule",
        "module t; class B; endclass B b; initial b=B::new(4); endmodule",
        "module t; int d[int]; initial if (d.next(1)) $stop; endmodule",
        "module t; int d[string]; int key; initial if (d.prev(key)) $stop; endmodule",
        "module t; int d[int]; initial if (d.first()) $stop; endmodule",
        "module t; int a[int], b[string]; initial if (a==b) $stop; endmodule",
        "module t; int a[int]; initial if (a==1) $stop; endmodule",
        "module t; class K; endclass int d[K]; initial d[3]=1; endmodule"
    }) {
        auto unsupported = emit_text(source, "t");
        CHECK(!unsupported.ok() && unsupported.header_source.empty() && !unsupported.errors.empty() &&
              contains(unsupported.errors.front(), "VSIM_UNSUPPORTED test.sv:1:"),
              "missing interface conversion or scoped constructor must reject generation with a location");
    }
}

void sva_assertions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    auto r = emit_text("module a(input logic clk, input logic rst, input logic req, input logic ack, input logic [3:0] oh);\n"
                       "  assert property (@(posedge clk) disable iff (rst) req |=> ack);\n"
                       "  assert property (@(posedge clk) req |-> ##[1:3] ack);\n"
                       "  assert property (@(posedge clk) $onehot(oh));\n"
                       "  assert property (@(posedge clk) $rose(req) |=> $fell(req));\n"
                       "  cover property (@(posedge clk) req ##1 ack);\n"
                       "  always @(posedge clk) assert (req || !ack) else $error(\"x\");\n"
                       "endmodule\n", "a", o);
    CHECK(r.ok(), "SVA design emits");
    CHECK(contains(r.header_source, "vsim_rt::sva::Prop _sva0;"), "concurrent assertion state emitted");
    CHECK(contains(r.header_source, "P.nonoverlap = true"), "non-overlapping implication recorded");
    CHECK(contains(r.header_source, "void _sva_tick()"), "assertion tick emitted");
    CHECK(contains(r.header_source, "edge && _ctx->assertOn()"), "clocked assertions respect the host context");
    auto four = o;
    four.four_state = true;
    auto missing = emit_text("module a(input clk, input d); assert property (@(posedge clk) d); endmodule", "a", four);
    CHECK(!missing.ok(), "never silently omit an unsupported four-state property");
    CHECK(contains(r.header_source, "_svh"), "sampled-value history emitted");
    CHECK(contains(r.header_source, "++_sva_fail_count"), "immediate assertion failure counter emitted");
    auto goto_ok = emit_text("module b(input logic clk, input logic a);\n  assert property (@(posedge clk) a[->2] |-> a);\nendmodule\n", "b", o);
    CHECK(goto_ok.ok() && contains(goto_ok.header_source, "steps.push_back({0, 0, 0, 2, 2, false, 1})"), "goto repetition emits rep_kind=1");
    auto nonconsec_ok = emit_text("module b(input logic clk, input logic a);\n  assert property (@(posedge clk) a[=2] |-> a);\nendmodule\n", "b", o);
    CHECK(nonconsec_ok.ok() && contains(nonconsec_ok.header_source, ", false, 2})"), "non-consecutive repetition emits rep_kind=2");
    auto bad = emit_text("module b(input logic clk, input logic a);\n  assert property (@(posedge clk) (a[*1:$] intersect a) |-> a);\nendmodule\n", "b", o);
    CHECK(!bad.ok(), "unsupported SVA construct is rejected explicitly");
}

void sv_oop_and_containers() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    auto r = emit_text(R"SV(
class Base;
  int x;
  function new(int v);
    this.x = v;
  endfunction
  virtual function int get();
    return x;
  endfunction
endclass

class Derived extends Base;
  int y;
  function new(int a, int b);
    super.new(a);
    y = b;
  endfunction
  virtual function int get();
    return super.get() + y;
  endfunction
endclass

module top(output logic [31:0] out_v);
  Derived d;
  int q[$];
  int dyn[];
  int m[int];
  initial begin
    d = new(10, 32);
    q.push_back(d.get());
    dyn = new[4];
    dyn[0] = q.pop_front();
    m[7] = dyn[0];
    out_v = m[7];
  end
endmodule
)SV", "top", o);
    CHECK(r.ok(), "SV OOP + containers design emits");
    CHECK(contains(r.header_source, "struct cls_0_Base"), "Base class struct emitted");
    CHECK(contains(r.header_source, ": public cls_0_Base"), "Derived inherits from Base");
    CHECK(contains(r.header_source, "std::make_shared<cls_1_Derived>()"), "new() emits make_shared");
    CHECK(contains(r.header_source, "std::deque<"), "queue emits std::deque");
    CHECK(contains(r.header_source, "VsimMap<int64_t,") && contains(r.header_source, "struct VsimMap final : std::map<K, T"), "assoc array uses ordered storage with a separate default");
}

// Phase 1 (unified name resolution) guard: every form here must emit with no codegen errors.
void name_resolution() {
    auto ok = [](const char* src, const char* top, const char* what) {
        auto r = emit_text(src, top);
        std::string e; for (const auto& m : r.errors) e += m + "; ";
        if (!r.ok()) std::cerr << "  " << what << ": " << e << "\n";
        CHECK(r.ok(), what);
    };
    ok("module sub #(parameter int W = 4)(input logic [W-1:0] a, output logic [W-1:0] y); assign y = a; endmodule\n"
       "module t; logic [3:0] a, y; sub #(.W(4)) u(.a(a), .y(y)); initial begin a = 1; #1 if (u.W != 4) $stop; end endmodule\n",
       "t", "inst.PARAM hierarchical parameter");
    ok("module t; typedef struct packed { logic [3:0] hi; logic [3:0] lo; } s_t; s_t s;\n"
       "  initial begin s.hi = 4'h3; s.lo = 4'h5; if (s.hi != 3) $stop; end endmodule\n",
       "t", "packed struct member read/write");
    ok("class C; int a[4]; endclass\n"
       "module t; C c; initial begin c = new; c.a[1] = 7; if (c.a[1] != 7) $stop; end endmodule\n",
       "t", "class handle unpacked-array field");
    ok("module t; int q[$]; int r[$]; initial begin q.push_back(1); r = q; if (r.size() != 1) $stop; end endmodule\n",
       "t", "whole-queue assignment");
    ok("module t; int a[2][3]; initial begin a = '{default: 0}; a[1][2] = 5; if (a[1][2] != 5) $stop; end endmodule\n",
       "t", "default pattern on multi-dim static array");
    {
        // Literal coordinates should not build a runtime bounds lambda.
        auto r = emit_text("module t; int a[2][-2:0]; int x; initial x=a[1][-1]; endmodule\n", "t");
        CHECK(r.errors.empty() && contains(r.header_source, "vsim_ard(a0_a, 4LL, 0)") &&
              !contains(r.header_source, "bool _valid = true"), "checked constant coordinate folds to slot four");
    }
    ok("module sub #(parameter int IN = 0); logic [3:0] v; endmodule\n"
       "module t; for (genvar g = 1; g < 3; ++g) begin : gblk sub #(.IN(g)) u (); end\n"
       "  initial begin t.gblk[1].u.v = 4'h1; if (t.gblk[2].u.IN != 2) $stop; if (gblk[1].u.v != 1) $stop; end endmodule\n",
       "t", "generate-array index in hierarchical path");
    ok("module t; typedef struct { int a; logic [7:0] b; } e_t; e_t arr[2];\n"
       "  initial begin arr[1].a = 3; arr[0].b = 8'h5; if (arr[1].a != 3 || arr[0].b != 5) $stop; end endmodule\n",
       "t", "member of unpacked struct array element");
    ok("class Foo; int x[3]; endclass\n"
       "class Bar; Foo foo; function new; foo = new; endfunction function void f; this.foo.x[1] = 2; if (this.foo.x[1] != 2) $stop; endfunction endclass\n"
       "module t; initial begin automatic Bar b = new; b.f; end endmodule\n",
       "t", "nested HierPath prefix (this.foo.x)");
    ok("class B; int m; endclass class C extends B; function void f; this.super.m = 1; if (super.m != 1) $stop; endfunction endclass\n"
       "module t; initial begin automatic C c = new; c.f; end endmodule\n",
       "t", "this.super.member");
    {
        auto r = emit_text("module t; typedef struct { int a; int b; } s_t; s_t arr[2];\n"
                           "  initial begin arr = '{'{default: 1}, '{default: 2}}; if (arr[0].b != 1) $stop; end endmodule\n", "t");
        CHECK(r.ok(), "nested default pattern on array of structs");
        // each element is the whole struct {1, 1} (both 32-bit members), not the bare scalar 1
        CHECK(!contains(r.header_source, "static_cast<uint64_t>(vsim_sext(0x1ULL, 32)));"),
              "nested default pattern fills every struct member");
    }
    {
        auto r = emit_text("class C; int a[3]; endclass\n"
                           "module t; C c; int n; initial begin c = new; n = 0; foreach (c.a[i]) n++; if (n != 3) $stop; end endmodule\n", "t");
        CHECK(r.ok(), "foreach over class-field array");
        CHECK(contains(r.header_source, "3ULL"), "foreach over class-field array bounds by its size");
    }
    ok("interface ifc(input logic clk); logic [3:0] d; endinterface\n"
       "module m(ifc a); always @(posedge a.clk) a.d <= a.d + 1; endmodule\n"
       "module t(input logic clk); ifc i(clk); m u(i); endmodule\n",
       "t", "interface header port through interface port (a.clk)");
    ok("interface ifc #(parameter int P = 3); logic [3:0] v; endinterface\n"
       "module m(ifc a[1:0]); initial begin a[0].v = 1; if (a[1].P != 3) $stop; if (a[0].v != 1) $stop; end endmodule\n"
       "module t; ifc i[1:0] (); m u(i); endmodule\n",
       "t", "interface-array port element member and parameter (a[0].v, a[1].P)");
    ok("interface ifc; logic [1:0] v; modport mp(output v); endinterface\n"
       "module t; ifc i (); initial begin i.v = 2; if ($bits(i.mp.v) != 2) $stop; if (i.mp.v != 2) $stop; end endmodule\n",
       "t", "modport element in an interface-instance path (i.mp.v)");
    ok("interface ifc; generate integer g; endgenerate endinterface\n"
       "module m(ifc a); initial a.g = 5; endmodule\n"
       "module t; ifc i (); m u(i); endmodule\n",
       "t", "interface member declared inside a generate region (a.g)");
    {
        auto r = emit_text("interface ifc; integer value; endinterface\n"
                           "module lower(ifc isub, input integer v); always @* isub.value = v; endmodule\n"
                           "module wrapper(ifc isuba, input integer v); lower s(.isub(isuba), .v(v)); endmodule\n"
                           "module t; ifc i(); wrapper w(.isuba(i), .v(14)); initial begin #1; if (i.value != 14) $stop; end endmodule\n", "t");
        CHECK(r.ok(), "interface port passed down two levels");
        // the inner write must land in the instance member itself (aliased storage), not a one-way copy
        CHECK(!contains(r.header_source, "isub_value = 0;"), "interface port member aliases the instance member");
    }
    {
        auto r = emit_text("interface pi; integer e[4]; function automatic integer fIn(integer i); fIn = e[i]; endfunction\n"
                           "  task automatic fOut(integer i); e[i] = 33; endtask endinterface\n"
                           "module t; pi p(); pi pa[1:0] (); initial begin p.fOut(1); if (p.fIn(1) != 33) $stop;\n"
                           "  pa[1].fOut(2); if (pa[1].fIn(2) != 33) $stop; end endmodule\n", "t");
        CHECK(r.ok(), "hierarchical function/task call on an interface instance");
        CHECK(!contains(r.header_source, "(void)(0ULL);"), "inst.task() is not dropped");
    }
    ok("interface if1; integer var1; endinterface\ninterface if2; if1 i1 (); integer var2; endinterface\n"
       "module m(if2 foo); initial begin #1; if (foo.i1.var1 != 1) $stop; end endmodule\n"
       "module t; if2 i2a (); m u(.foo(i2a)); initial i2a.i1.var1 = 1; endmodule\n",
       "t", "nested interface member through an interface port (foo.i1.var1)");
    ok("interface ifc; integer value; modport i(output value); endinterface\n"
       "module w(ifc.i a, b); always @* begin a.value = 1; b.value = 2; end endmodule\n"
       "module t; ifc x (), y (); w u(.a(x), .b(y)); endmodule\n",
       "t", "ANSI port without header inherits the previous interface port type (ifc.i a, b)");
    ok("interface intf; logic val; endinterface\n"
       "module m(intf p); logic q; initial q = p.val; endmodule\n"
       "module t; intf i (); for (genvar g = 0; g < 2; g++) begin : B m u (.p(i)); end endmodule\n",
       "t", "interface instance connected inside a generate loop is not shadowed by an implicit net");
    ok("interface bus_if; logic [7:0] data; endinterface\n"
       "module l1(bus_if bus); initial bus.data = 8'h5A; endmodule\n"
       "module l0(bus_if bus); l1 u (bus); endmodule\n"
       "module am(bus_if bus[2]); initial bus[1].data = 8'hA1; endmodule\n"
       "module t; bus_if b (); l0 x (b); bus_if ba[2] (); am a (ba);\n"
       "  initial begin #1; if (x.bus.data != 8'h5A) $stop; if (x.u.bus.data != 8'h5A) $stop; if (a.bus[1].data != 8'hA1) $stop; end endmodule\n",
       "t", "downward paths through instance interface ports (x.u.bus.data, a.bus[1].data)");
    {
        auto r = emit_text("interface bus_if(input logic clk); logic [7:0] data; endinterface\n"
                           "module t(input logic clk); bus_if ba[2] (clk); endmodule\n", "t");
        CHECK(r.ok(), "interface array with header port connection");
        CHECK(contains(r.header_source, "_clk = static_cast<uint8_t>(static_cast<uint64_t>(clk));"), "interface-array elements get their header port bound");
    }
    ok("module sub(input logic x); logic internal; assign internal = x; endmodule\n"
       "module t; wire [2:0] X = 3'b011; sub subs[3] (.x(X)); sub b[1:3] (.x(1'b1));\n"
       "  initial begin if (subs[0].x !== 1'b0) $stop; if (subs[2].internal !== 1'b1) $stop; if (b[3].x !== 1'b1) $stop; end endmodule\n",
       "t", "module instance arrays: per-element scopes, sliced and broadcast port actuals");
    {
        auto r = emit_text("module sub(input logic x); endmodule\n"
                           "module t; wire [2:0] X = 3'b011; sub subs[3] (.x(X)); endmodule\n", "t");
        CHECK(r.ok(), "module instance array");
        CHECK(contains(r.header_source, ">> 2) & 1ULL"), "instance subs[0] gets X[2] (leftmost element takes the MSB slice)");
    }
    ok("interface ifc(input int p); int data; endinterface\n"
       "module sub(ifc i); int internal; assign internal = i.data; endmodule\n"
       "module t; int ps[3]; ifc ii[3] (ps[2:0]); sub s[2] (.i(ii[0:1]));\n"
       "  initial begin ps[0] = 30; ps[1] = 31; ii[0].data = 10; ii[1].data = 11; #1;\n"
       "    if (ii[1].p != 31) $stop; if (s[0].internal != 10) $stop; if (s[1].internal != 11) $stop; end endmodule\n",
       "t", "array-range actuals split per instance element (ifa[0:1] to an instance array, ps[2:0] to an interface array)");
    ok("module t; bit [1:0] a[2] = {{1'b1, 1'b0}, {1'b0, 1'b1}}; bit [1:0] b[2]; bit x;\n"
       "  initial begin x = 1; b = {{x, 1'b0}, {1'b0, 1'b1}};\n"
       "    if (a[0] != 2'h2 || a[1] != 2'h1) $stop; if (b[0] != 2'h2 || b[1] != 2'h1) $stop; end endmodule\n",
       "t", "unpacked-array concatenation: nested {..} items are separate elements");
    ok("module c(input logic [1:0] i, output logic [7:0] o); assign o = {6'd0, i}; endmodule\n"
       "module t; wire [7:0] v1[0:1]; wire [7:0] v2[1:0]; wire [3:0] in = 4'b1101;\n"
       "  c u1[1:0] (.i(in), .o(v1)); c u2[1:0] (.i(in), .o(v2));\n"
       "  initial begin #1; if (v1[0] != 8'd3 || v1[1] != 8'd1) $stop; if (v2[1] != 8'd3 || v2[0] != 8'd1) $stop; end endmodule\n",
       "t", "instance-array elements pair with array actual elements by declared position (ascending and descending)");
    ok("module t; logic [1:0] a[3:0]; logic [1:0] u[0:3];\n"
       "  initial begin a = '{2'h0, 2'h1, 2'h2, 2'h3}; u = '{2'h0, 2'h1, 2'h2, 2'h3};\n"
       "    if (a[3] != 2'h0 || a[0] != 2'h3) $stop; if (u[0] != 2'h0 || u[3] != 2'h3) $stop; end endmodule\n",
       "t", "procedural '{..} on a descending array fills the left (high) index first");    {
        auto r = emit_text("module t; logic [1:0] a[3:0]; initial a = '{2'h0, 2'h1, 2'h2, 2'h3}; endmodule\n", "t");
        CHECK(r.ok(), "pattern assignment to a descending array");
        CHECK(contains(r.header_source, "a0_a[3] = static_cast<uint8_t>(0x0ULL);") && contains(r.header_source, "a0_a[0] = static_cast<uint8_t>(0x3ULL);"),
              "a[3:0] = '{0,1,2,3} puts the first item in a[3]");
    }    {
        auto r = emit_text("module t; class Foo; int x = 1; string s = \"hi\"; endclass Foo f; initial f = new; endmodule\n", "t");
        CHECK(r.ok(), "class with property initializers and no explicit new");
        CHECK(contains(r.header_source, "void __sv_finit() {\n    f_x = static_cast<uint32_t>(0x1ULL);"),
              "constant property initialization runs in the declaring class phase");
    }
    ok("module t; class Foo; int x = 1; function int get_3; return 3; endfunction endclass\n"
       "  class Bar #(type T = Foo) extends T; endclass\n"
       "  class EB extends Bar; function int get_6; return 2 * get_3(); endfunction endclass\n"
       "  EB e; initial begin e = new; if (e.get_6() != 6) $stop; if (e.x != 1) $stop; end endmodule\n",
       "t", "type-parameter base class (extends T) and unqualified inherited method calls");    {
        auto r = emit_text("module t; class In; int y = 10; endclass\n"
                           "  class Foo; int x = 1; int z = x + 4; In foo = new; logic [3:0] p = '1; endclass\n"
                           "  Foo f; initial f = new; endmodule\n", "t");
        CHECK(r.ok(), "class with non-constant property initializers");
        CHECK(contains(r.header_source, "f_foo = [&]{ auto _o = std::make_shared<cls_0_In>(); _o->__sv_new(); return _o; }();"),
              "handle property initialized with new in __sv_finit");
        CHECK(contains(r.header_source, "f_p = static_cast<uint8_t>(0xfULL);"), "'1 property initializer fills the width");
        CHECK(contains(r.header_source, "void __sv_new() {\n    __sv_finit();"), "implicit new runs own property initializers");
    }    {
        auto r = emit_text("module t; int q[$]; int qv[$]; int m[int]; int s;\n"
                           "  initial begin q.sort; qv = q.min; qv = q.max; s = m.sum; end endmodule\n", "t");
        CHECK(r.ok(), "array methods: bare q.sort, queue-valued min/max, assoc sum");
        CHECK(contains(r.header_source, "std::sort(a0_q.begin(), a0_q.end())"), "parenthesis-free method call statement q.sort;");
        CHECK(contains(r.header_source, "if (_found) a1_qv.push_back("), "qv = q.min returns a queue (empty for an empty source)");
    }    {
        auto r = emit_text("module t; int q[$]; int qv[$]; int qi[$]; int s;\n"
                           "  initial begin q.sort with (item == 2); q.rsort(x) with (10 - x); s = q.sum with (item * 2);\n"
                           "    qv = q.find with (item > 1); qi = q.find_last_index with (item == 2); qv = q.map(x) with (x + x.index);\n"
                           "    qv = q.max with (-item); end endmodule\n", "t");
        CHECK(r.ok(), "array methods with `with` clauses (sort/rsort/sum/find*/map/max, it.index)");
        CHECK(contains(r.header_source, "std::stable_sort(a0_q.begin(), a0_q.end()"), "q.sort with (...) sorts by the key");
        CHECK(contains(r.header_source, "const uint64_t _wp = static_cast<uint64_t>(_p);"), "it.index binds the element position");
    }
    {
        auto r = emit_text("module s(input logic [1:0] a, output logic [1:0] o); assign o = a; endmodule\n"
                           "module m(output logic [1:0] o[1:0]); logic [1:0] a[1:0]; s u[1:0] (.a(a), .o(o)); endmodule\n"
                           "module t; logic [1:0] o[1:0]; m x (.o(o)); endmodule\n", "t");
        CHECK(r.ok(), "array output port through an instance array");
        CHECK(!contains(r.header_source, "void init_static() {\n    a0_o = "), "whole-array port copy is combinational, not a one-time static init");
    }
    {
        auto r = emit_text("module t; logic [7:0] a; wire [7:0] w = a; logic [7:0] v;\n"
                           "initial begin a = 1; force w = 8'h55; force v[3:0] = 4'h6; #1 release w; release v; end endmodule\n", "t");
        CHECK(r.ok(), "force/release on nets, variables and part-selects");
        CHECK(contains(r.header_source, "void _force_settle()"), "releasing a net re-evaluates its drivers");
        CHECK(contains(r.header_source, " |= ((0xfULL << ("), "part-select force sets only its bits in the force mask");
    }
    {
        auto r = emit_text("module t; logic a,b; initial begin force a=b; force b=a; end endmodule\n", "t");
        CHECK(!r.ok() && !r.errors.empty() && contains(r.errors.front(), "VSIM_UNSUPPORTED test.sv:1:") &&
              contains(r.errors.front(), "cycle in live force"), "cyclic force must not emit a stale one-pass model");
    }
    {
        auto r = emit_text("module t; logic a,b,c; initial begin force a=b; force b=c; end endmodule\n", "t");
        CHECK(r.ok(), "an acyclic chain of whole-variable startup forces is supported");
        const std::string sample = "if (_force_from1 == 2)";
        const auto pos = r.header_source.find(sample);
        CHECK(pos != std::string::npos && pos < r.header_source.find("if (_force_from0 == 1)") &&
              r.header_source.rfind(sample) == pos, "emit the upstream binding once before its dependent");
    }
    {
        auto r = emit_text("module t; wire [31:0] a = 32'hdeadbeef; wire [31:0] b; wire [31:0] c; alias a = b = c; wire [31:0] d = c; endmodule\n", "t");
        CHECK(r.ok(), "net alias chain");
        CHECK(contains(r.header_source, "s3_d = static_cast<uint32_t>(static_cast<uint64_t>(s0_a));"), "reads of an aliased net use the shared storage");
    }
    {
        auto r = emit_text("module m1; localparam A = B - 3; localparam B = P + 2; parameter P = 0; int x = A; endmodule\n"
                           "module t; m1 #(3) u(); endmodule\n", "t");
        CHECK(r.ok(), "forward-referenced localparams");
        CHECK(contains(r.header_source, "0x2ULL"), "localparam A = B - 3 evaluates after B = P + 2 (P overridden to 3)");
    }
    {
        auto r = emit_text("module m; parameter real R = 99.99; real x; int i; initial begin x = R * 2.0; i = x; end endmodule\n"
                           "module t; m #(1.25) u(); endmodule\n", "t");
        CHECK(r.ok(), "real parameter override and real arithmetic");
        CHECK(contains(r.header_source, "REAL") || contains(r.header_source, "std::bit_cast<double>"), "real operands are evaluated as doubles");
        CHECK(contains(r.header_source, "(std::bit_cast<double>(static_cast<uint64_t>(0x3ff4000000000000ULL)) * std::bit_cast<double>"), "real multiply is a double multiply on the overridden R = 1.25");
        CHECK(contains(r.header_source, "vsim_rt::sv_real_to_u64("), "real -> int assignment rounds");
    }
    {
        auto r = emit_text("module t; function integer c; input n; real n; c = n; endfunction\n"
                           "reg signed [47:0] s; reg [95:0] w; real r; int i;\n"
                           "initial begin r = real'(s); r = real'(w); w = r; r = 1_00_0.0_1; i = integer'(r); r = r++; i = c(2.5); end endmodule\n", "t");
        CHECK(r.ok(), "real casts, wide conversions, underscore literal, real post-increment");
        CHECK(contains(r.header_source, "std::bit_cast<double>(static_cast<uint64_t>(static_cast<uint64_t>(a0)))"), "non-ANSI `input n; real n;` types the argument as real");
        CHECK(contains(r.header_source, "vsim_sext(static_cast<uint64_t>(static_cast<uint64_t>(s0_s)), 48)"), "real'(signed) sign-extends");
        CHECK(contains(r.header_source, ".to_double(false)") && contains(r.header_source, "::from_double("), "wide <-> real conversions");
        CHECK(contains(r.header_source, "0x408f40147ae147aeULL"), "1_00_0.0_1 is 1000.01");
        CHECK(contains(r.header_source, "const double _old = "), "real post-increment yields the old value");
    }
    {
        auto r = emit_text("module t; function real f(real x); f = x; endfunction\n"
                           "localparam real C = $ceil((real'(20) - 14.0) / 2.0);\n"
                           "real r; reg [31:0] v;\n"
                           "initial begin r = f(2); r = $realtime; v = 1.0e22; r = C; end endmodule\n", "t");
        CHECK(r.ok(), "real function args, $realtime, constant real math, out-of-range real->int");
        CHECK(contains(r.header_source, "std::bit_cast<uint64_t>(static_cast<double>(static_cast<double>(vsim_sext("), "integral actual to a real formal converts by value");
        CHECK(contains(r.header_source, "vsim_rt::sv_real_to_u64("), "real -> vector keeps the low bits of the integer");
        CHECK(contains(r.header_source, "0x4008000000000000ULL"), "localparam real C = $ceil(3.0) folds to 3.0");
    }
    {
        auto r = emit_text("module m; parameter P = 1; int x = P; endmodule\n"
                           "module t; m u(); defparam u.P = 77; endmodule\n", "t");
        CHECK(r.ok(), "defparam on a child instance");
        CHECK(contains(r.header_source, "0x4dULL"), "defparam u.P = 77 overrides the default");
    }}
// Unsupported semantics must fail before a fresh model can be published.
void qualification_boundaries() {
    for (bool four : {false, true}) {
        velosim::compiler::EmitOptions mode;
        mode.four_state = four;
        auto equal = emit_text("module top; logic [3:0] a[2:0], b[1:3]; initial if (a == b) $stop; endmodule", "top", mode);
        CHECK(equal.ok() && contains(equal.header_source, four ? "_b[_a.size()-1-_i]" : "_b.rbegin()"),
              "fixed equality pairs elements by declaration position");
        auto bad = emit_text("module top; logic [3:0] a[2:0], b[1:2]; initial if (a != b) $stop; endmodule", "top", mode);
        CHECK(!bad.ok(), "incompatible fixed depths must not become scalar comparisons");
    }
    velosim::compiler::EmitOptions opts;
    opts.verilator_compat = true;
    opts.require_executable_timing = true;
    const char* hierarchy =
        "module child(input logic a, output logic b); assign b = !a; endmodule "
        "module top(input logic a, output logic y); wire x; child u(a,x); child v(x,y); endmodule";
    auto normal = emit_text(hierarchy, "top", opts);
    opts.inline_processes = false;
    auto separate = emit_text(hierarchy, "top", opts);
    CHECK(normal.ok() && !contains(normal.header_source, "_vs_process_"), "default preserves fused evaluation");
    CHECK(separate.ok() && contains(separate.header_source, "__attribute__((noinline))") &&
          contains(separate.header_source, "_u();") && contains(separate.header_source, "_v();"),
          "child instance processes must retain distinct callable boundaries");
    opts.four_state = true;
    CHECK(!emit_text(hierarchy, "top", opts).ok(), "reject unsupported four-state outlining");
    opts.inline_processes = true;
    for (bool four : {false, true}) {
        opts.four_state = four;
        for (const char* body : {"#d $finish;", "$not_a_real_system_task();"}) {
            auto r = emit_text(std::string("module top; int d; initial ") + body + " endmodule", "top", opts);
            CHECK(!r.ok(), "unsupported operation must fail");
            CHECK(!r.errors.empty() && contains(r.errors.front(), "VSIM_UNSUPPORTED test.sv:1:"),
                  "diagnostic identifies the unsupported source operation");
        }
    }
    opts.four_state = false;
    auto timed = emit_text("module top; initial #1 $finish; endmodule", "top", opts);
    CHECK(timed.ok() && contains(timed.header_source, "1000ULL"), "literal delay has a precision tick deadline");
    auto wide = emit_text("module top; logic [80:0] x; initial begin x <= 1; #1 $finish; end endmodule", "top", opts);
    CHECK(!wide.ok(), "a scalar pending mask cannot preserve a wide NBA");
    opts.allow_delays = false;
    CHECK(!emit_text("module top; initial #0 $finish; endmodule", "top", opts).ok(),
          "no-timing must not erase a zero delay");
    opts.allow_delays = true;
    opts.uniform_timescale = false;
    CHECK(!emit_text("module top; initial #1 $finish; endmodule", "top", opts).ok(),
          "do not infer a scale across conflicting source defaults");
    opts.uniform_timescale = true;
    auto live = emit_text("module top; logic a; wire b; assign b=0; initial begin force b=a; #1 release b; end endmodule", "top", opts);
    CHECK(live.ok() && contains(live.header_source, "_force_from"), "timed force keeps a live source");
    auto live_expr = emit_text("module top; logic a; wire b; assign b=0; initial begin force b=~a; #1 release b; end endmodule", "top", opts);
    CHECK(live_expr.ok() && contains(live_expr.header_source, "_force_from"), "timed unary force expression keeps a live source");
    for (const char* bad : {"force b=b;", "force a=b;", "force b=a+b;"}) {
        auto rejected = emit_text(std::string("module top; logic a; wire b; initial begin ") +
                                  bad + " #1 $finish; end endmodule", "top", opts);
        CHECK(!rejected.ok(), "unsupported force dependency must not become a snapshot");
    }
    auto no_delay_slice = emit_text("module top; logic [3:0] a, b; initial begin force a[1:0] = b[1:0]; end endmodule", "top", opts);
    CHECK(!no_delay_slice.ok(), "non-delayed dynamic slice force must fail honestly");
    opts.four_state = true;
    auto four_force = emit_text("module top; logic a; initial begin force a = 1; end endmodule", "top", opts);
    CHECK(!four_force.ok(), "four-state mode must reject unsupported force rather than substituting two-state");
    opts.four_state = false;
    auto random = emit_text("class C; rand bit x; endclass module top; C c; int r; "
                            "initial begin c = new; r = c.randomize(); end endmodule", "top", opts);
    // The executable object_random regression requires both bit values
    // and a successful status. A constant-success stub fails that check.
    CHECK(random.ok() && contains(random.header_source, "f_x = static_cast<uint8_t>(_rng() & 0x1ULL)") &&
          contains(random.header_source, "->_randomize()"), "randomize must update the one-bit field");
    for (const char* body : {"constraint bad { x==0; x!=0; }", "extern constraint bad;"}) {
        auto blocked = emit_text(std::string("class C; rand bit x; ") + body +
                                 " endclass module top; C c; int r; initial begin c = new; r = c.randomize(); end endmodule",
                                 "top", opts);
        CHECK(!blocked.ok(), "never manufacture constrained randomization success");
    }
    auto member = emit_text("module top; typedef struct packed { logic signed [3:0] b; } pair; "
                            "pair x[2]; logic signed [3:0] raw; "
                            "initial $display(\"%d %d\", x[1].b, raw[3:0]); endmodule", "top", opts);
    CHECK(member.ok(), "member and explicit slice emit");
    CHECK(contains(member.header_source, ", 4, true).live_number(), vsim_rt::FmtArg::u64") &&
          contains(member.header_source, ", 4, false).live_number()}"), "member sign differs from explicit slice");
}

void wave231_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        o.enable_coroutines = true;
        o.require_executable_timing = true;
        o.allow_delays = true;
        o.uniform_timescale = true;
        o.time_unit_exponent = -9;
        o.time_precision_exponent = -12;
        o.timescale_override = false;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name, int tunit, int tprec) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        top->set_int("VpiTimeUnit", tunit);
        top->set_int("VpiTimePrecision", tprec);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* parent, UhdmNode* target) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = parent;
        r->set_string("VpiName", target->name());
        r->set_ref("Actual_group", target);
        return r;
    };
    auto make_var = [](UhdmDatabase& db, UhdmNode* scope, const char* nm, int width = 32) {
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = scope;
        v->set_string("VpiName", nm);
        auto* ts = db.create(UhdmObjectType::LogicTypespec);
        ts->parent = v;
        if (width > 1) {
            auto* rng = db.create(UhdmObjectType::Range);
            rng->parent = ts;
            auto* hi = db.create(UhdmObjectType::Constant);
            hi->parent = rng;
            hi->set_string("VpiValue", "UINT:" + std::to_string(width - 1));
            auto* lo = db.create(UhdmObjectType::Constant);
            lo->parent = rng;
            lo->set_string("VpiValue", "UINT:0");
            rng->set_ref("Left_expr", hi);
            rng->set_ref("Right_expr", lo);
            ts->add_list_ref("Ranges", rng);
        }
        v->set_ref("Typespec", ts);
        scope->add_list_ref("Variables", v);
        return v;
    };
    auto make_finish = [](UhdmDatabase& db, UhdmNode* parent) {
        auto* st = db.create(UhdmObjectType::SysTaskCall);
        st->parent = parent;
        st->set_string("VpiName", "$finish");
        return st;
    };

    // 1. #1step literal delay emits 1 precision tick in coroutine mode.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t", 1, 0);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* blk = db.create(UhdmObjectType::Begin);
        blk->parent = init;
        auto* rep = db.create(UhdmObjectType::Repeat);
        rep->parent = blk;
        auto* cnt = db.create(UhdmObjectType::Constant);
        cnt->parent = rep;
        cnt->set_string("VpiValue", "UINT:10");
        rep->set_ref("VpiCondition", cnt);
        auto* dly = db.create(UhdmObjectType::DelayControl);
        dly->parent = rep;
        dly->set_string("VpiDelay", "#1step");
        rep->set_ref("VpiStmt", dly);
        blk->add_list_ref("Stmts", rep);
        blk->add_list_ref("Stmts", make_finish(db, blk));
        init->set_ref("Stmt", blk);
        top->add_list_ref("Process", init);
        auto opts = mk_opts();
        opts.time_unit_exponent = 1;
        opts.time_precision_exponent = 0;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok(), "#1step emission succeeds");
        CHECK(contains(r.header_source, "_coro_sched.delay(") && contains(r.header_source, "1ULL, _proc)"),
              "#1step emits 1-tick delay");
    }

    // 2. Blocking and non-blocking intra-assignment delay and event controls.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t", -9, -12);
        auto* a = make_var(db, top, "a");
        auto* b = make_var(db, top, "b");
        auto* c = make_var(db, top, "c");
        auto* d = make_var(db, top, "d");
        auto* ev = db.create(UhdmObjectType::NamedEvent);
        ev->parent = top;
        ev->set_string("VpiName", "ev");
        top->add_list_ref("Named_events", ev);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* blk = db.create(UhdmObjectType::Begin);
        blk->parent = init;
        // a = #2 b;
        auto* as1 = db.create(UhdmObjectType::Assignment);
        as1->parent = blk;
        as1->set_bool("VpiBlocking", true);
        as1->set_ref("Lhs", make_ref(db, as1, a));
        as1->set_ref("Rhs", make_ref(db, as1, b));
        auto* dc1 = db.create(UhdmObjectType::DelayControl);
        dc1->parent = as1;
        dc1->set_string("VpiDelay", "#2");
        as1->set_ref("Delay_control", dc1);
        blk->add_list_ref("Stmts", as1);
        // c <= #3 d;
        auto* as2 = db.create(UhdmObjectType::Assignment);
        as2->parent = blk;
        as2->set_bool("VpiBlocking", false);
        as2->set_ref("Lhs", make_ref(db, as2, c));
        as2->set_ref("Rhs", make_ref(db, as2, d));
        auto* dc2 = db.create(UhdmObjectType::DelayControl);
        dc2->parent = as2;
        dc2->set_string("VpiDelay", "#3");
        as2->set_ref("Delay_control", dc2);
        blk->add_list_ref("Stmts", as2);
        // d <= @ev b;
        auto* as3 = db.create(UhdmObjectType::Assignment);
        as3->parent = blk;
        as3->set_bool("VpiBlocking", false);
        as3->set_ref("Lhs", make_ref(db, as3, d));
        as3->set_ref("Rhs", make_ref(db, as3, b));
        auto* ec3 = db.create(UhdmObjectType::EventControl);
        ec3->parent = as3;
        ec3->set_ref("VpiCondition", make_ref(db, ec3, ev));
        as3->set_ref("Event_control", ec3);
        blk->add_list_ref("Stmts", as3);
        blk->add_list_ref("Stmts", make_finish(db, blk));
        init->set_ref("Stmt", blk);
        top->add_list_ref("Process", init);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok(), "intra-assignment delay/event control emission succeeds");
        CHECK(contains(r.header_source, "_coro_intra_"), "non-blocking intra-assign emits detached helper");
        CHECK(contains(r.header_source, "_coro_sched.delay("), "intra-assign delay emits scheduler delay");
    }

    // 3. $unit package named event pre-registration and trigger.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t", -9, -12);
        auto* pkg = db.create(UhdmObjectType::Package);
        pkg->parent = design;
        pkg->set_string("VpiName", "$unit");
        pkg->set_string("VpiFullName", "$unit");
        pkg->set_int("VpiTimeUnit", -9);
        pkg->set_int("VpiTimePrecision", -12);
        auto* uev = db.create(UhdmObjectType::NamedEvent);
        uev->parent = pkg;
        uev->set_string("VpiName", "unit_ev");
        pkg->add_list_ref("Named_events", uev);
        design->add_list_ref("AllPackages", pkg);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* blk = db.create(UhdmObjectType::Begin);
        blk->parent = init;
        auto* trig = db.create(UhdmObjectType::SysTaskCall);
        trig->parent = blk;
        trig->set_string("VpiName", "vfe.event.trigger");
        trig->add_list_ref("Tf_call_args", make_ref(db, trig, uev));
        blk->add_list_ref("Stmts", trig);
        blk->add_list_ref("Stmts", make_finish(db, blk));
        init->set_ref("Stmt", blk);
        top->add_list_ref("Process", init);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok(), "$unit named event emission succeeds");
    }

    // 4. $printtimescale inside a $unit task resolves package name and timescale.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t", -9, -12);
        auto* pkg = db.create(UhdmObjectType::Package);
        pkg->parent = design;
        pkg->set_string("VpiName", "$unit");
        pkg->set_string("VpiFullName", "$unit");
        pkg->set_int("VpiTimeUnit", -9);
        pkg->set_int("VpiTimePrecision", -12);
        auto* task = db.create(UhdmObjectType::Task);
        task->parent = pkg;
        task->set_string("VpiName", "show");
        task->set_ref("Instance", pkg);
        auto* pt = db.create(UhdmObjectType::SysTaskCall);
        pt->parent = task;
        pt->set_string("VpiName", "$printtimescale");
        task->set_ref("Stmt", pt);
        pkg->add_list_ref("Task_funcs", task);
        design->add_list_ref("AllPackages", pkg);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* blk = db.create(UhdmObjectType::Begin);
        blk->parent = init;
        auto* tc = db.create(UhdmObjectType::TaskCall);
        tc->parent = blk;
        tc->set_string("VpiName", "show");
        tc->set_ref("Task", task);
        blk->add_list_ref("Stmts", tc);
        blk->add_list_ref("Stmts", make_finish(db, blk));
        init->set_ref("Stmt", blk);
        top->add_list_ref("Process", init);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok(), "$printtimescale in $unit emission succeeds");
        CHECK(contains(r.header_source, "Time scale of $unit is "), "$printtimescale prints $unit name");
    }

    // 5. always process::self() emits persistent handle (direct UHDM matching C# std::process).
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t", -9, -12);
        auto* pdefn = db.create(UhdmObjectType::ClassDefn);
        pdefn->parent = design;
        pdefn->set_string("VpiName", "std::process");
        auto* pattr = db.create(UhdmObjectType::Attribute);
        pattr->parent = pdefn;
        pattr->set_string("VpiName", "vfe.process.1");
        pattr->set_string("VpiValue", "1");
        pdefn->add_list_ref("Attributes", pattr);
        auto* self_fn = db.create(UhdmObjectType::Function);
        self_fn->parent = pdefn;
        self_fn->set_string("VpiName", "self");
        self_fn->set_bool("VpiAutomatic", false);
        pdefn->add_list_ref("Task_funcs", self_fn);
        design->add_list_ref("AllClasses", pdefn);
        auto* pvar = db.create(UhdmObjectType::ClassVar);
        pvar->parent = top;
        pvar->set_string("VpiName", "p");
        auto* pcls = db.create(UhdmObjectType::ClassTypespec);
        pcls->parent = pvar;
        pcls->set_string("VpiName", "std::process");
        pcls->set_ref("Class_defn", pdefn);
        pvar->set_ref("Typespec", pcls);
        top->add_list_ref("Variables", pvar);
        auto* alw = db.create(UhdmObjectType::Always);
        alw->parent = top;
        alw->set_int("VpiAlwaysType", UhdmVpi::VpiAlways);
        auto* blk = db.create(UhdmObjectType::Begin);
        blk->parent = alw;
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = blk;
        asgn->set_bool("VpiBlocking", true);
        asgn->set_ref("Lhs", make_ref(db, asgn, pvar));
        auto* fc = db.create(UhdmObjectType::FuncCall);
        fc->parent = asgn;
        fc->set_string("VpiName", "self");
        fc->set_ref("Function", self_fn);
        asgn->set_ref("Rhs", fc);
        blk->add_list_ref("Stmts", asgn);
        blk->add_list_ref("Stmts", make_finish(db, blk));
        alw->set_ref("Stmt", blk);
        top->add_list_ref("Process", alw);
        auto opts = mk_opts();
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "_always_proc_"), "always process::self() emits persistent handle");
    }

    // 6. _VRec_ unpacked struct equality and $assertcontrol(100).
    {
        auto opts = mk_opts();
        auto eq = emit_text("module top; typedef struct { string txt; bit [3:0] b; } S; S s1, s2; "
                            "initial if (s1 == s2) $finish; endmodule", "top", opts);
        CHECK(eq.ok() && contains(eq.header_source, "operator==(const _VRec_") &&
              contains(eq.header_source, ") == ("), "_VRec_ struct equality emits operator== and comparison");
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto ac = emit_text("module top; initial begin $assertcontrol(100); $finish; end endmodule", "top", opts);
        CHECK(ac.ok() && contains(ac.header_source, "_ctx->assertControl(") &&
              contains(ac.header_source, "0x64ULL"), "$assertcontrol(100) calls context assertControl");
    }

    // 7. B1: Non-coro class method NBA sets _g_top->_coro_nba_pending in coroutine mode.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t", -9, -12);
        auto* x = make_var(db, top, "x");
        auto* cdefn = db.create(UhdmObjectType::ClassDefn);
        cdefn->parent = design;
        cdefn->set_string("VpiName", "Drv");
        auto* fn = db.create(UhdmObjectType::Task);
        fn->parent = cdefn;
        fn->set_string("VpiName", "drive");
        auto* nb = db.create(UhdmObjectType::Assignment);
        nb->parent = fn;
        nb->set_bool("VpiBlocking", false);
        nb->set_ref("Lhs", make_ref(db, nb, x));
        auto* eight = db.create(UhdmObjectType::Constant);
        eight->parent = nb;
        eight->set_string("VpiValue", "UINT:8");
        nb->set_ref("Rhs", eight);
        fn->set_ref("Stmt", nb);
        cdefn->add_list_ref("Task_funcs", fn);
        design->add_list_ref("AllClasses", cdefn);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* dly = db.create(UhdmObjectType::DelayControl);
        dly->parent = init;
        dly->set_string("VpiDelay", "#1");
        auto* rep = db.create(UhdmObjectType::Repeat);
        rep->parent = top;
        auto* two = db.create(UhdmObjectType::Constant);
        two->parent = rep;
        two->set_string("VpiValue", "UINT:2");
        rep->set_ref("VpiCondition", two);
        rep->set_ref("VpiStmt", dly);
        dly->parent = rep;
        init->set_ref("Stmt", rep);
        top->add_list_ref("Process", init);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_g_top->_coro_nba_pending = true;"),
              "B1: non-coro class method NBA sets _g_top->_coro_nba_pending");
    }

    // 8. B2: Multi-top sibling task resolution and %m without synthetic top. prefix.
    {
        UhdmDatabase db;
        auto [design, m1] = make_design(db, "m1", -9, -12);
        auto* m2 = db.create(UhdmObjectType::ModuleInst);
        m2->parent = design;
        m2->set_string("VpiName", "m2");
        m2->set_string("VpiDefName", "m2");
        m2->set_string("VpiFullName", "m2");
        m2->set_int("VpiTimeUnit", -9);
        m2->set_int("VpiTimePrecision", -12);
        auto* fin = db.create(UhdmObjectType::Task);
        fin->parent = m2;
        fin->set_string("VpiName", "fin");
        auto* disp = db.create(UhdmObjectType::SysTaskCall);
        disp->parent = fin;
        disp->set_string("VpiName", "$display");
        auto* fmt = db.create(UhdmObjectType::Constant);
        fmt->parent = disp;
        fmt->set_string("VpiValue", "STRING:%m");
        disp->add_list_ref("Tf_call_args", fmt);
        fin->set_ref("Stmt", disp);
        m2->add_list_ref("Task_funcs", fin);
        design->add_list_ref("TopModules", m2);
        design->add_list_ref("AllModules", m2);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m1;
        auto* mc = db.create(UhdmObjectType::MethodTaskCall);
        mc->parent = init;
        mc->set_string("VpiName", "fin");
        auto* pfx = db.create(UhdmObjectType::RefObj);
        pfx->parent = mc;
        pfx->set_string("VpiName", "m2");
        mc->set_ref("Prefix", pfx);
        init->set_ref("Stmt", mc);
        m1->add_list_ref("Process", init);
        auto opts = mk_opts();
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok(), "B2: multi-top sibling task call emits cleanly");
        CHECK(contains(r.header_source, "\"m2.fin\"") && !contains(r.header_source, "\"top.m2.fin\""),
              "B2: multi-top %m omits synthetic top. prefix");
    }

    // 9. B3: Level-sensitive always @(expr) with NBA uses change-detection prev_c.
    {
        auto opts = mk_opts();
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = emit_text("module top; int a, b, last; always @(a + b) last <= a + b; endmodule", "top", opts);
        CHECK(r.ok() && contains(r.header_source, "prev_c0_"),
              "B3: always @(expr) with NBA emits prev_c change detection");
    }

    // 10. P3-1: Clocking input #0 sampled on named event @e emits _cb_evg_ and _cb_obs_.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -3, -9);
        auto* ev = db.create(UhdmObjectType::NamedEvent);
        ev->parent = m; ev->set_string("VpiName", "e");
        m->add_list_ref("Named_events", ev);
        auto* data = db.create(UhdmObjectType::BitVar);
        data->parent = m; data->set_string("VpiName", "data"); data->set_int("VpiSize", 1);
        m->add_list_ref("Variables", data);
        auto* cb = db.create(UhdmObjectType::ClockingBlock);
        cb->parent = m; cb->set_string("VpiName", "cb");
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = cb;
        auto* evr = db.create(UhdmObjectType::RefObj);
        evr->parent = ec; evr->set_string("VpiName", "e"); evr->set_ref("Actual_group", ev);
        ec->set_ref("VpiCondition", evr);
        cb->set_ref("Clocking_event", ec);
        auto* cio = db.create(UhdmObjectType::ClockingIoDecl);
        cio->parent = cb; cio->set_string("VpiName", "data");
        cio->set_int("VpiDirection", UhdmVpi::VpiInput);
        auto* dr = db.create(UhdmObjectType::RefObj);
        dr->parent = cio; dr->set_string("VpiName", "data"); dr->set_ref("Actual_group", data);
        cio->set_ref("Expr", dr);
        auto* sk = db.create(UhdmObjectType::DelayControl);
        sk->parent = cio; sk->set_string("VpiDelay", "#0");
        cio->set_ref("Input_skew", sk);
        cb->add_list_ref("Clocking_io_decls", cio);
        m->add_list_ref("Clocking_blocks", cb);
        auto opts = mk_opts();
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "_cb_evg_") && contains(r.header_source, "_cb_obs_"),
              "P3-1: clocking @e input #0 emits event-gen sampling and observed commit");
    }

    // 11. P3-2: 4-state constant parameter ===/!== in 2-state mode.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto* pxx = db.create(UhdmObjectType::Parameter);
        pxx->parent = m;
        pxx->set_string("VpiName", "XX");
        pxx->set_int("VpiSize", 2);
        auto* cxx = db.create(UhdmObjectType::Constant);
        cxx->parent = pxx;
        cxx->set_int("VpiSize", 2);
        cxx->set_int("VpiConstType", UhdmVpi::VpiBinaryConst);
        cxx->set_string("VpiValue", "BIN:xx");
        pxx->set_ref("Expr", cxx);
        auto* pa = db.create(UhdmObjectType::ParamAssign);
        pa->parent = m;
        pa->set_ref("Lhs", pxx);
        pa->set_ref("Rhs", cxx);
        m->add_list_ref("Parameters", pxx);
        m->add_list_ref("Param_assigns", pa);

        auto* out0 = db.create(UhdmObjectType::LogicVar);
        out0->parent = m; out0->set_string("VpiName", "o0"); out0->set_int("VpiSize", 1);
        auto* out1 = db.create(UhdmObjectType::LogicVar);
        out1->parent = m; out1->set_string("VpiName", "o1"); out1->set_int("VpiSize", 1);
        auto* out2 = db.create(UhdmObjectType::LogicVar);
        out2->parent = m; out2->set_string("VpiName", "o2"); out2->set_int("VpiSize", 1);
        m->add_list_ref("Variables", out0);
        m->add_list_ref("Variables", out1);
        m->add_list_ref("Variables", out2);

        auto add_cmp = [&](UhdmObjectType, UhdmNode* dst, UhdmNode* rhs) {
            auto* ca = db.create(UhdmObjectType::ContAssign);
            ca->parent = m;
            auto* lref = db.create(UhdmObjectType::RefObj);
            lref->parent = ca; lref->set_string("VpiName", dst->name()); lref->set_ref("Actual_group", dst);
            auto* op = db.create(UhdmObjectType::Operation);
            op->parent = ca; op->set_int("VpiOpType", UhdmVpi::VpiCaseEqOp);
            auto* xref = db.create(UhdmObjectType::RefObj);
            xref->parent = op; xref->set_string("VpiName", "XX"); xref->set_ref("Actual_group", pxx);
            op->add_list_ref("Operands", xref);
            op->add_list_ref("Operands", rhs);
            ca->set_ref("Lhs", lref);
            ca->set_ref("Rhs", op);
            m->add_list_ref("Cont_assigns", ca);
        };
        auto* c0 = db.create(UhdmObjectType::Constant);
        c0->set_int("VpiSize", 32); c0->set_int("VpiConstType", UhdmVpi::VpiIntConst); c0->set_string("VpiValue", "INT:0");
        auto* cxx2 = db.create(UhdmObjectType::Constant);
        cxx2->set_int("VpiSize", 2); cxx2->set_int("VpiConstType", UhdmVpi::VpiBinaryConst); cxx2->set_string("VpiValue", "BIN:xx");
        auto* czz2 = db.create(UhdmObjectType::Constant);
        czz2->set_int("VpiSize", 2); czz2->set_int("VpiConstType", UhdmVpi::VpiBinaryConst); czz2->set_string("VpiValue", "BIN:zz");
        add_cmp(UhdmObjectType::Operation, out0, c0);
        add_cmp(UhdmObjectType::Operation, out1, cxx2);
        add_cmp(UhdmObjectType::Operation, out2, czz2);

        auto opts = mk_opts();
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "s0_o0 = static_cast<uint8_t>(0ULL);") &&
              contains(r.header_source, "s1_o1 = static_cast<uint8_t>(1ULL);") &&
              contains(r.header_source, "s2_o2 = static_cast<uint8_t>(0ULL);"),
              "P3-2: 4-state parameter === compares 4-state planes (0, 1, 0)");
    }

    // 12. P3-3: Coroutine mode honors --split-initial.
    {
        auto opts = mk_opts();
        opts.initial_source_filename = "Vt_coro___024root__build0__Slow.cpp";
        auto r = emit_text("module top; event e; initial begin @e; $finish; end endmodule", "top", opts);
        CHECK(r.ok() && !r.initial_source.empty() &&
              contains(r.header_source, "\n#include \"Vt_coro___024root__build0__Slow.cpp\"\n"),
              "P3-3: coroutine _coro_start emits split initial include at column 0");
    }

    // 13. P3-4: Delayed bit-select continuous assigns emit masked _inertial commits and reject --no-timing.
    {
        auto opts = mk_opts();
        auto r = emit_text("module top; reg in; wire [2:0] w; assign #1 w[0] = 0, w[1] = w[2], w[2] = in; endmodule", "top", opts);
        CHECK(r.ok() && contains(r.header_source, "_inertial") && contains(r.header_source, ".commit() & 0x1ULL"),
              "P3-4: delayed bit-select continuous assign emits masked inertial commit");
        opts.allow_delays = false;
        opts.require_executable_timing = false;
        auto r_nt = emit_text("module top; reg in; wire [2:0] w; assign #1 w[0] = 0, w[1] = w[2], w[2] = in; endmodule", "top", opts);
        CHECK(!r_nt.ok(), "P3-4: delayed bit-select continuous assign rejects --no-timing");
    }
}

void wave232_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions opts;
        opts.verilator_compat = true;
        opts.enable_coroutines = true;
        opts.allow_delays = true;
        opts.require_executable_timing = true;
        return opts;
    };

    auto make_design = [](UhdmDatabase& db, const char* top_name, int tunit, int tprec) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        top->set_int("VpiTimeUnit", tunit);
        top->set_int("VpiTimePrecision", tprec);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };

    // B1: Coroutine task scalar `ref` uses VScalarRef by value (no copy-out temp).
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto* int_ts = db.create(UhdmObjectType::IntTypespec);
        int_ts->parent = m; int_ts->set_bool("VpiSigned", true);
        auto* x = db.create(UhdmObjectType::IntVar);
        x->parent = m; x->set_string("VpiName", "x"); x->set_int("VpiSize", 32); x->set_bool("VpiSigned", true);
        x->set_ref("Typespec", int_ts);
        auto* c1 = db.create(UhdmObjectType::Constant);
        c1->parent = x; c1->set_int("VpiSize", 32); c1->set_int("VpiConstType", UhdmVpi::VpiIntConst); c1->set_string("VpiValue", "INT:1");
        x->set_ref("Expr", c1);
        m->add_list_ref("Variables", x);
        auto* ev = db.create(UhdmObjectType::NamedEvent);
        ev->parent = m; ev->set_string("VpiName", "ev");
        m->add_list_ref("Named_events", ev);

        auto* task = db.create(UhdmObjectType::Task);
        task->parent = m; task->set_string("VpiName", "wait_inc"); task->set_bool("VpiAutomatic", true);
        auto* io = db.create(UhdmObjectType::IoDecl);
        io->parent = task; io->set_string("VpiName", "v"); io->set_int("VpiDirection", UhdmVpi::VpiRef);
        io->set_int("VpiSize", 32); io->set_bool("VpiSigned", true); io->set_ref("Typespec", int_ts);
        task->add_list_ref("Io_decls", io);

        auto* tbegin = db.create(UhdmObjectType::Begin);
        tbegin->parent = task;
        auto* dly = db.create(UhdmObjectType::DelayControl);
        dly->parent = tbegin; dly->set_string("VpiDelay", "#1");
        auto* dc = db.create(UhdmObjectType::Constant);
        dc->parent = dly; dc->set_int("VpiSize", 32); dc->set_int("VpiConstType", UhdmVpi::VpiIntConst); dc->set_string("VpiValue", "INT:1");
        dly->set_ref("Delay", dc);
        tbegin->add_list_ref("Stmts", dly);

        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = tbegin; asgn->set_bool("VpiBlocking", true);
        auto* lhs = db.create(UhdmObjectType::RefObj);
        lhs->parent = asgn; lhs->set_string("VpiName", "v"); lhs->set_ref("Actual_group", io);
        auto* add = db.create(UhdmObjectType::Operation);
        add->parent = asgn; add->set_int("VpiOpType", UhdmVpi::VpiAddOp);
        auto* vr = db.create(UhdmObjectType::RefObj);
        vr->parent = add; vr->set_string("VpiName", "v"); vr->set_ref("Actual_group", io);
        auto* one = db.create(UhdmObjectType::Constant);
        one->parent = add; one->set_int("VpiSize", 32); one->set_int("VpiConstType", UhdmVpi::VpiIntConst); one->set_string("VpiValue", "INT:1");
        add->add_list_ref("Operands", vr); add->add_list_ref("Operands", one);
        asgn->set_ref("Lhs", lhs); asgn->set_ref("Rhs", add);
        tbegin->add_list_ref("Stmts", asgn);
        task->set_ref("Stmt", tbegin);
        m->add_list_ref("Task_funcs", task);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* ibegin = db.create(UhdmObjectType::Begin);
        ibegin->parent = init;
        auto* tc = db.create(UhdmObjectType::TaskCall);
        tc->parent = ibegin; tc->set_string("VpiName", "wait_inc"); tc->set_ref("Task", task);
        auto* xref = db.create(UhdmObjectType::RefObj);
        xref->parent = tc; xref->set_string("VpiName", "x"); xref->set_ref("Actual_group", x);
        tc->add_list_ref("Tf_call_args", xref);
        ibegin->add_list_ref("Stmts", tc);
        auto* fin = db.create(UhdmObjectType::SysTaskCall);
        fin->parent = ibegin; fin->set_string("VpiName", "$finish");
        ibegin->add_list_ref("Stmts", fin);
        init->set_ref("Stmt", ibegin);
        m->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "vsim_rt::VScalarRef") &&
              contains(r.header_source, "VScalarRef::of(") &&
              contains(r.header_source, ".store("),
              "B1: coroutine scalar ref parameter lowers to VScalarRef");
    }

    // B2: Negative runtime lo in slice_read and partial-overlap narrow write.
    {
        auto opts = mk_opts();
        opts.enable_coroutines = false;
        auto r = emit_text(
            "module top; input clk; input int idx; logic [7:0] a, b; "
            "always @(posedge clk) begin b <= a[idx+:4]; a[idx+:4] <= 4'hA; end endmodule",
            "top", opts);
        CHECK(r.ok() && contains(r.header_source, "vsim_slice_shr(") &&
              contains(r.header_source, "l < 0 ? ((-l >= 64) ? 0ULL") &&
              contains(r.header_source, "static_cast<uint64_t>(-"),
              "B2: negative runtime lo supported in vsim_slice_shr and narrow emit_store");
    }

    // B3: Plain case with X/Z item emits false in 2-state mode.
    {
        auto opts = mk_opts();
        opts.enable_coroutines = false;
        auto r = emit_text(
            "module top; logic [3:0] v; logic hit; "
            "always_comb begin hit = 0; case (v) 4'b1xxx: hit = 1; 4'b1001: hit = 0; default: hit = 0; endcase end endmodule",
            "top", opts);
        CHECK(r.ok() && contains(r.header_source, "if (false)"),
              "B3: plain case X/Z item emits false in 2-state mode");
    }

    // B4: Mixed-record unpacked fixed array member generates std::array inside _VRec.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto make_uconst = [&](UhdmNode* parent, uint64_t v) {
            auto* c = db.create(UhdmObjectType::Constant);
            c->parent = parent; c->set_int("VpiSize", 32); c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
            c->set_string("VpiValue", "UINT:" + std::to_string(v));
            return c;
        };
        auto make_range = [&](UhdmNode* parent, uint64_t l, uint64_t r) {
            auto* rng = db.create(UhdmObjectType::Range);
            rng->parent = parent;
            rng->set_ref("Left_expr", make_uconst(rng, l));
            rng->set_ref("Right_expr", make_uconst(rng, r));
            return rng;
        };

        auto* st_ts = db.create(UhdmObjectType::StructTypespec);
        st_ts->parent = m; st_ts->set_string("VpiName", "st_t"); st_ts->set_bool("VpiPacked", false);
        auto* tm_s = db.create(UhdmObjectType::TypespecMember);
        tm_s->parent = st_ts; tm_s->set_string("VpiName", "s");
        auto* str_ts = db.create(UhdmObjectType::StringTypespec);
        str_ts->parent = tm_s;
        tm_s->set_ref("Typespec", str_ts);
        st_ts->add_list_ref("Members", tm_s);

        auto* tm_a = db.create(UhdmObjectType::TypespecMember);
        tm_a->parent = st_ts; tm_a->set_string("VpiName", "a");
        auto* arr_out = db.create(UhdmObjectType::ArrayTypespec);
        arr_out->parent = tm_a; arr_out->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        arr_out->add_list_ref("Ranges", make_range(arr_out, 0, 1));
        auto* arr_in = db.create(UhdmObjectType::ArrayTypespec);
        arr_in->parent = arr_out; arr_in->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        arr_in->add_list_ref("Ranges", make_range(arr_in, 0, 2));
        auto* b8 = db.create(UhdmObjectType::BitTypespec);
        b8->parent = arr_in; b8->add_list_ref("Ranges", make_range(b8, 7, 0));
        arr_in->set_ref("Elem_typespec", b8);
        arr_out->set_ref("Elem_typespec", arr_in);
        tm_a->set_ref("Typespec", arr_out);
        st_ts->add_list_ref("Members", tm_a);

        auto* vx = db.create(UhdmObjectType::StructVar);
        vx->parent = m; vx->set_string("VpiName", "x"); vx->set_ref("Typespec", st_ts);
        auto* vy = db.create(UhdmObjectType::StructVar);
        vy->parent = m; vy->set_string("VpiName", "y"); vy->set_ref("Typespec", st_ts);
        auto* eq = db.create(UhdmObjectType::LogicVar);
        eq->parent = m; eq->set_string("VpiName", "eq"); eq->set_int("VpiSize", 1);
        m->add_list_ref("Variables", vx);
        m->add_list_ref("Variables", vy);
        m->add_list_ref("Variables", eq);

        auto* ca = db.create(UhdmObjectType::ContAssign);
        ca->parent = m;
        auto* lref = db.create(UhdmObjectType::RefObj);
        lref->parent = ca; lref->set_string("VpiName", "eq"); lref->set_ref("Actual_group", eq);
        auto* op = db.create(UhdmObjectType::Operation);
        op->parent = ca; op->set_int("VpiOpType", UhdmVpi::VpiEqOp);
        auto* rx = db.create(UhdmObjectType::RefObj);
        rx->parent = op; rx->set_string("VpiName", "x"); rx->set_ref("Actual_group", vx);
        auto* ry = db.create(UhdmObjectType::RefObj);
        ry->parent = op; ry->set_string("VpiName", "y"); ry->set_ref("Actual_group", vy);
        op->add_list_ref("Operands", rx); op->add_list_ref("Operands", ry);
        ca->set_ref("Lhs", lref); ca->set_ref("Rhs", op);
        m->add_list_ref("Cont_assigns", ca);

        auto opts = mk_opts();
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "std::array<std::array<uint8_t, 3>, 2>") &&
              contains(r.header_source, "== ("),
              "B4: mixed-record unpacked fixed 2D array emits nested std::array and equality");
    }

    // B5: Clocking ##0, positive input skew history deque, and output skew drive helper.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto* clk = db.create(UhdmObjectType::BitVar);
        clk->parent = m; clk->set_string("VpiName", "clk"); clk->set_int("VpiSize", 1);
        auto* d = db.create(UhdmObjectType::LogicVar);
        d->parent = m; d->set_string("VpiName", "d"); d->set_int("VpiSize", 1);
        auto* q = db.create(UhdmObjectType::LogicVar);
        q->parent = m; q->set_string("VpiName", "q"); q->set_int("VpiSize", 1);
        m->add_list_ref("Variables", clk);
        m->add_list_ref("Variables", d);
        m->add_list_ref("Variables", q);

        auto* cb = db.create(UhdmObjectType::ClockingBlock);
        cb->parent = m; cb->set_string("VpiName", "cb");
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = cb;
        auto* pos = db.create(UhdmObjectType::Operation);
        pos->parent = ec; pos->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        auto* clkr = db.create(UhdmObjectType::RefObj);
        clkr->parent = pos; clkr->set_string("VpiName", "clk"); clkr->set_ref("Actual_group", clk);
        pos->add_list_ref("Operands", clkr);
        ec->set_ref("VpiCondition", pos);
        cb->set_ref("Clocking_event", ec);

        auto* cio_q = db.create(UhdmObjectType::ClockingIoDecl);
        cio_q->parent = cb; cio_q->set_string("VpiName", "q"); cio_q->set_int("VpiDirection", UhdmVpi::VpiInput);
        auto* qr = db.create(UhdmObjectType::RefObj);
        qr->parent = cio_q; qr->set_string("VpiName", "q"); qr->set_ref("Actual_group", q);
        cio_q->set_ref("Expr", qr);
        auto* in_sk = db.create(UhdmObjectType::DelayControl);
        in_sk->parent = cio_q; in_sk->set_string("VpiDelay", "#3");
        cio_q->set_ref("Input_skew", in_sk);
        cb->add_list_ref("Clocking_io_decls", cio_q);

        auto* cio_d = db.create(UhdmObjectType::ClockingIoDecl);
        cio_d->parent = cb; cio_d->set_string("VpiName", "d"); cio_d->set_int("VpiDirection", UhdmVpi::VpiOutput);
        auto* dr = db.create(UhdmObjectType::RefObj);
        dr->parent = cio_d; dr->set_string("VpiName", "d"); dr->set_ref("Actual_group", d);
        cio_d->set_ref("Expr", dr);
        auto* out_sk = db.create(UhdmObjectType::DelayControl);
        out_sk->parent = cio_d; out_sk->set_string("VpiDelay", "#2");
        cio_d->set_ref("Output_skew", out_sk);
        cb->add_list_ref("Clocking_io_decls", cio_d);
        m->add_list_ref("Clocking_blocks", cb);

        auto make_cycle_delay = [&](UhdmNode* parent, int n) {
            auto* dc = db.create(UhdmObjectType::DelayControl);
            dc->parent = parent; dc->set_string("VpiDelay", "##" + std::to_string(n));
            auto* c = db.create(UhdmObjectType::Constant);
            c->parent = dc; c->set_int("VpiSize", 32); c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
            c->set_string("VpiValue", "INT:" + std::to_string(n));
            dc->set_ref("Delay", c);
            auto* attr = db.create(UhdmObjectType::Attribute);
            attr->parent = dc; attr->set_string("VpiName", "vfe.cycle_delay.1"); attr->set_string("VpiValue", "1");
            dc->add_list_ref("Attributes", attr);
            return dc;
        };

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* ibegin = db.create(UhdmObjectType::Begin);
        ibegin->parent = init;
        ibegin->add_list_ref("Stmts", make_cycle_delay(ibegin, 0));
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = ibegin; asgn->set_bool("VpiBlocking", false);
        asgn->set_ref("Delay_control", make_cycle_delay(asgn, 1));
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = asgn; hp->set_string("VpiName", "cb.d");
        auto* p0 = db.create(UhdmObjectType::RefObj);
        p0->parent = hp; p0->set_string("VpiName", "cb"); p0->set_ref("Actual_group", cb);
        auto* p1 = db.create(UhdmObjectType::RefObj);
        p1->parent = hp; p1->set_string("VpiName", "d");
        hp->add_list_ref("Path_elems", p0); hp->add_list_ref("Path_elems", p1);
        auto* rhs1 = db.create(UhdmObjectType::Constant);
        rhs1->parent = asgn; rhs1->set_int("VpiSize", 1); rhs1->set_int("VpiConstType", UhdmVpi::VpiIntConst); rhs1->set_string("VpiValue", "UINT:1");
        asgn->set_ref("Lhs", hp); asgn->set_ref("Rhs", rhs1);
        ibegin->add_list_ref("Stmts", asgn);
        auto* fin = db.create(UhdmObjectType::SysTaskCall);
        fin->parent = ibegin; fin->set_string("VpiName", "$finish");
        ibegin->add_list_ref("Stmts", fin);
        init->set_ref("Stmt", ibegin);
        m->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "last_fire_time != _coro_now()") &&
              contains(r.header_source, "_cb_hist_") &&
              contains(r.header_source, "_coro_cb_drv_"),
              "B5: clocking ##0, positive input skew deque, and output skew coroutine emitted");
    }

    // B6: $info and $warning emit Verilator-compatible prefix in compat mode.
    {
        auto opts = mk_opts();
        opts.enable_coroutines = false;
        auto r = emit_text(
            "module top; initial begin $info(\"hello\"); $warning; $finish; end endmodule",
            "top", opts);
        CHECK(r.ok() && contains(r.header_source, "[%0t] -Info:") &&
              contains(r.header_source, "[%0t] %%Warning:"),
              "B6: $info and $warning emit compat location/scope prefixes");
    }

    // B7: Packed union/struct member with non-zero range [6:1] remaps PartSelect [6:5] to shift 4.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto make_uconst = [&](UhdmNode* parent, uint64_t v) {
            auto* c = db.create(UhdmObjectType::Constant);
            c->parent = parent; c->set_int("VpiSize", 32); c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
            c->set_string("VpiValue", "UINT:" + std::to_string(v));
            return c;
        };
        auto make_range = [&](UhdmNode* parent, uint64_t l, uint64_t r) {
            auto* rng = db.create(UhdmObjectType::Range);
            rng->parent = parent;
            rng->set_ref("Left_expr", make_uconst(rng, l));
            rng->set_ref("Right_expr", make_uconst(rng, r));
            return rng;
        };
        auto* ut = db.create(UhdmObjectType::UnionTypespec);
        ut->parent = m; ut->set_bool("VpiPacked", true);
        auto* tm = db.create(UhdmObjectType::TypespecMember);
        tm->parent = ut; tm->set_string("VpiName", "pvec");
        auto* bt = db.create(UhdmObjectType::BitTypespec);
        bt->parent = tm; bt->add_list_ref("Ranges", make_range(bt, 6, 1));
        tm->set_ref("Typespec", bt);
        ut->add_list_ref("Members", tm);

        auto* tsu = db.create(UhdmObjectType::UnionVar);
        tsu->parent = m; tsu->set_string("VpiName", "tsu"); tsu->set_int("VpiSize", 6); tsu->set_ref("Typespec", ut);
        auto* out = db.create(UhdmObjectType::LogicVar);
        out->parent = m; out->set_string("VpiName", "out"); out->set_int("VpiSize", 2);
        m->add_list_ref("Variables", tsu);
        m->add_list_ref("Variables", out);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = init; asgn->set_bool("VpiBlocking", true);
        auto* lref = db.create(UhdmObjectType::RefObj);
        lref->parent = asgn; lref->set_string("VpiName", "out"); lref->set_ref("Actual_group", out);
        auto* ps = db.create(UhdmObjectType::PartSelect);
        ps->parent = asgn; ps->set_bool("VpiConstantSelect", true);
        ps->set_ref("Left_range", make_uconst(ps, 6));
        ps->set_ref("Right_range", make_uconst(ps, 5));
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = ps; hp->set_string("VpiName", "tsu.pvec");
        auto* p0 = db.create(UhdmObjectType::RefObj);
        p0->parent = hp; p0->set_string("VpiName", "tsu"); p0->set_ref("Actual_group", tsu);
        auto* p1 = db.create(UhdmObjectType::RefObj);
        p1->parent = hp; p1->set_string("VpiName", "pvec");
        hp->add_list_ref("Path_elems", p0); hp->add_list_ref("Path_elems", p1);
        ps->set_ref("Actual_group", hp);
        asgn->set_ref("Lhs", lref); asgn->set_ref("Rhs", ps);
        init->set_ref("Stmt", asgn);
        m->add_list_ref("Process", init);

        auto opts = mk_opts();
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "static_cast<int64_t>(4)") &&
              !contains(r.header_source, "static_cast<int64_t>(5)"),
              "B7: HierPath PartSelect on packed member [6:1] shifts [6:5] by 4");
    }

    // B8: 32-bit unsigned IndexedPartSelect base interprets as signed int32_t; narrow unsigned stays positive.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto make_sconst = [&](UhdmNode* parent, int64_t v, int sz = 32) {
            auto* c = db.create(UhdmObjectType::Constant);
            c->parent = parent; c->set_int("VpiSize", sz); c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
            c->set_string("VpiValue", (v < 0 ? "INT:" : "UINT:") + std::to_string(v));
            return c;
        };
        auto make_range = [&](UhdmNode* parent, int64_t l, int64_t r) {
            auto* rng = db.create(UhdmObjectType::Range);
            rng->parent = parent;
            rng->set_ref("Left_expr", make_sconst(rng, l));
            rng->set_ref("Right_expr", make_sconst(rng, r));
            return rng;
        };
        auto* sel2 = db.create(UhdmObjectType::LogicVar);
        sel2->parent = m; sel2->set_string("VpiName", "sel2"); sel2->set_int("VpiSize", 32);
        sel2->add_list_ref("Ranges", make_range(sel2, 15, -16));
        auto* u5 = db.create(UhdmObjectType::LogicVar);
        u5->parent = m; u5->set_string("VpiName", "u5"); u5->set_int("VpiSize", 5);
        auto* out_w = db.create(UhdmObjectType::LogicVar);
        out_w->parent = m; out_w->set_string("VpiName", "out_w"); out_w->set_int("VpiSize", 4);
        auto* out_n = db.create(UhdmObjectType::LogicVar);
        out_n->parent = m; out_n->set_string("VpiName", "out_n"); out_n->set_int("VpiSize", 4);
        m->add_list_ref("Variables", sel2);
        m->add_list_ref("Variables", u5);
        m->add_list_ref("Variables", out_w);
        m->add_list_ref("Variables", out_n);

        // out_w = sel2[(u5 - 32'd16) +: 4];
        auto* ca_w = db.create(UhdmObjectType::ContAssign);
        ca_w->parent = m;
        auto* lw = db.create(UhdmObjectType::RefObj);
        lw->parent = ca_w; lw->set_string("VpiName", "out_w"); lw->set_ref("Actual_group", out_w);
        auto* ips_w = db.create(UhdmObjectType::IndexedPartSelect);
        ips_w->parent = ca_w; ips_w->set_int("VpiIndexedPartSelectType", UhdmVpi::VpiPosIndexed);
        auto* s2rw = db.create(UhdmObjectType::RefObj);
        s2rw->parent = ips_w; s2rw->set_string("VpiName", "sel2"); s2rw->set_ref("Actual_group", sel2);
        ips_w->set_ref("Actual_group", s2rw);
        auto* sub = db.create(UhdmObjectType::Operation);
        sub->parent = ips_w; sub->set_int("VpiOpType", UhdmVpi::VpiSubOp);
        auto* u5rw = db.create(UhdmObjectType::RefObj);
        u5rw->parent = sub; u5rw->set_string("VpiName", "u5"); u5rw->set_ref("Actual_group", u5);
        sub->add_list_ref("Operands", u5rw);
        sub->add_list_ref("Operands", make_sconst(sub, 16, 32));
        ips_w->set_ref("Base_expr", sub);
        ips_w->set_ref("Width_expr", make_sconst(ips_w, 4, 32));
        ca_w->set_ref("Lhs", lw); ca_w->set_ref("Rhs", ips_w);
        m->add_list_ref("Cont_assigns", ca_w);

        // out_n = sel2[u5 +: 4];
        auto* ca_n = db.create(UhdmObjectType::ContAssign);
        ca_n->parent = m;
        auto* ln = db.create(UhdmObjectType::RefObj);
        ln->parent = ca_n; ln->set_string("VpiName", "out_n"); ln->set_ref("Actual_group", out_n);
        auto* ips_n = db.create(UhdmObjectType::IndexedPartSelect);
        ips_n->parent = ca_n; ips_n->set_int("VpiIndexedPartSelectType", UhdmVpi::VpiPosIndexed);
        auto* s2rn = db.create(UhdmObjectType::RefObj);
        s2rn->parent = ips_n; s2rn->set_string("VpiName", "sel2"); s2rn->set_ref("Actual_group", sel2);
        ips_n->set_ref("Actual_group", s2rn);
        auto* u5rn = db.create(UhdmObjectType::RefObj);
        u5rn->parent = ips_n; u5rn->set_string("VpiName", "u5"); u5rn->set_ref("Actual_group", u5);
        ips_n->set_ref("Base_expr", u5rn);
        ips_n->set_ref("Width_expr", make_sconst(ips_n, 4, 32));
        ca_n->set_ref("Lhs", ln); ca_n->set_ref("Rhs", ips_n);
        m->add_list_ref("Cont_assigns", ca_n);

        auto opts = mk_opts();
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        constexpr const char* cast32 = "static_cast<int32_t>(static_cast<uint32_t>(";
        CHECK(r.ok() && contains(r.header_source, cast32) &&
              !contains(r.header_source, "static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint64_t>(R0.s1_u5))"),
              "B8: 32-bit unsigned IndexedPartSelect sign-extends int32_t; 5-bit unsigned stays positive");
    }
}

void wave233_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions opts;
        opts.verilator_compat = true;
        opts.enable_coroutines = true;
        opts.allow_delays = true;
        opts.require_executable_timing = true;
        return opts;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name, int tunit, int tprec) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        top->set_int("VpiTimeUnit", tunit);
        top->set_int("VpiTimePrecision", tprec);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_int_c = [&](UhdmDatabase& db, UhdmNode* parent, int64_t v, int sz = 32) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent; c->set_int("VpiSize", sz); c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_string("VpiValue", (v < 0 ? "INT:" : "UINT:") + std::to_string(v));
        return c;
    };
    auto make_rng = [&](UhdmDatabase& db, UhdmNode* parent, int64_t l, int64_t r) {
        auto* rng = db.create(UhdmObjectType::Range);
        rng->parent = parent;
        rng->set_ref("Left_expr", make_int_c(db, rng, l));
        rng->set_ref("Right_expr", make_int_c(db, rng, r));
        return rng;
    };

    // W233-1: Builtin mailbox m_get keeps _MbElem& (never rewritten to VScalarRef).
    {
        // Direct-UHDM builtin mailbox check for m_get signature and call site.
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto* cls = db.create(UhdmObjectType::ClassDefn);
        cls->parent = m; cls->set_string("VpiName", "std__mailbox__int");
        auto* elem_ts = db.create(UhdmObjectType::IntTypespec);
        elem_ts->parent = cls; elem_ts->set_bool("VpiSigned", true);
        auto* elem_p = db.create(UhdmObjectType::Parameter);
        elem_p->parent = cls; elem_p->set_string("VpiName", "vfe_elem"); elem_p->set_ref("Typespec", elem_ts);
        cls->add_list_ref("Parameters", elem_p);
        auto* attr = db.create(UhdmObjectType::Attribute);
        attr->parent = cls; attr->set_string("VpiName", "vfe.mailbox.1"); attr->set_string("VpiValue", "1");
        cls->add_list_ref("Attributes", attr);
        auto* tget = db.create(UhdmObjectType::Task);
        tget->parent = cls; tget->set_string("VpiName", "get");
        auto* io = db.create(UhdmObjectType::IoDecl);
        io->parent = tget; io->set_string("VpiName", "msg"); io->set_int("VpiDirection", UhdmVpi::VpiRef);
        io->set_int("VpiSize", 32); io->set_ref("Typespec", elem_ts);
        tget->add_list_ref("Io_decls", io);
        cls->add_list_ref("Task_funcs", tget);
        design->add_list_ref("AllClasses", cls);

        auto* mb_ts = db.create(UhdmObjectType::ClassTypespec);
        mb_ts->parent = m; mb_ts->set_string("VpiName", "std__mailbox__int"); mb_ts->set_ref("Class_defn", cls);
        auto* mb_v = db.create(UhdmObjectType::ClassVar);
        mb_v->parent = m; mb_v->set_string("VpiName", "mb"); mb_v->set_ref("Typespec", mb_ts);
        auto* out_v = db.create(UhdmObjectType::IntVar);
        out_v->parent = m; out_v->set_string("VpiName", "out_v"); out_v->set_int("VpiSize", 32); out_v->set_bool("VpiSigned", true);
        m->add_list_ref("Variables", mb_v);
        m->add_list_ref("Variables", out_v);

        auto* init = db.create(UhdmObjectType::Initial); init->parent = m;
        auto* bg = db.create(UhdmObjectType::Begin); bg->parent = init;
        auto* call = db.create(UhdmObjectType::MethodTaskCall); call->parent = bg; call->set_string("VpiName", "get");
        auto* pfx = db.create(UhdmObjectType::RefObj); pfx->parent = call; pfx->set_string("VpiName", "mb"); pfx->set_ref("Actual_group", mb_v);
        auto* arg = db.create(UhdmObjectType::RefObj); arg->parent = call; arg->set_string("VpiName", "out_v"); arg->set_ref("Actual_group", out_v);
        call->set_ref("Prefix", pfx);
        call->add_list_ref("Tf_call_args", arg);
        bg->add_list_ref("Stmts", call);
        auto* fin = db.create(UhdmObjectType::SysTaskCall); fin->parent = bg; fin->set_string("VpiName", "$finish");
        bg->add_list_ref("Stmts", fin);
        init->set_ref("Stmt", bg);
        m->add_list_ref("Process", init);

        auto r2 = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r2.ok() && contains(r2.header_source, "m_get(std::shared_ptr<vsim_rt::VProc> _proc, _MbElem& msg)") &&
              !contains(r2.header_source, "VScalarRef::of("),
              "W233-1: builtin mailbox m_get keeps _MbElem& without VScalarRef");
    }

    // W233-2: HierPath packed array-of-struct does not double-remap PartSelect.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto* ab = db.create(UhdmObjectType::StructTypespec);
        ab->parent = m; ab->set_string("VpiName", "ab_t"); ab->set_bool("VpiPacked", true);
        auto* m_a = db.create(UhdmObjectType::TypespecMember);
        m_a->parent = ab; m_a->set_string("VpiName", "a");
        auto* bt6 = db.create(UhdmObjectType::BitTypespec);
        bt6->parent = m_a; bt6->add_list_ref("Ranges", make_rng(db, bt6, 5, 0));
        m_a->set_ref("Typespec", bt6);
        ab->add_list_ref("Members", m_a);
        auto* c_arr = db.create(UhdmObjectType::PackedArrayTypespec);
        c_arr->parent = m; c_arr->set_string("VpiName", "c_t");
        c_arr->add_list_ref("Ranges", make_rng(db, c_arr, 17, 16));
        c_arr->set_ref("Elem_typespec", ab);
        auto* e_st = db.create(UhdmObjectType::StructTypespec);
        e_st->parent = m; e_st->set_string("VpiName", "e_t"); e_st->set_bool("VpiPacked", true);
        auto* m_d = db.create(UhdmObjectType::TypespecMember);
        m_d->parent = e_st; m_d->set_string("VpiName", "d"); m_d->set_ref("Typespec", c_arr);
        e_st->add_list_ref("Members", m_d);

        auto* ev = db.create(UhdmObjectType::StructVar);
        ev->parent = m; ev->set_string("VpiName", "e"); ev->set_int("VpiSize", 12); ev->set_ref("Typespec", e_st);
        auto* out = db.create(UhdmObjectType::LogicVar);
        out->parent = m; out->set_string("VpiName", "out"); out->set_int("VpiSize", 6);
        m->add_list_ref("Variables", ev);
        m->add_list_ref("Variables", out);

        auto* init = db.create(UhdmObjectType::Initial); init->parent = m;
        auto* asgn = db.create(UhdmObjectType::Assignment); asgn->parent = init; asgn->set_bool("VpiBlocking", true);
        auto* lref = db.create(UhdmObjectType::RefObj); lref->parent = asgn; lref->set_string("VpiName", "out"); lref->set_ref("Actual_group", out);
        auto* ps = db.create(UhdmObjectType::PartSelect); ps->parent = asgn; ps->set_bool("VpiConstantSelect", true);
        ps->set_ref("Left_range", make_int_c(db, ps, 5));
        ps->set_ref("Right_range", make_int_c(db, ps, 0));
        auto* hp = db.create(UhdmObjectType::HierPath); hp->parent = ps; hp->set_string("VpiName", "e.d");
        auto* p0 = db.create(UhdmObjectType::RefObj); p0->parent = hp; p0->set_string("VpiName", "e"); p0->set_ref("Actual_group", ev);
        auto* p1 = db.create(UhdmObjectType::RefObj); p1->parent = hp; p1->set_string("VpiName", "d");
        hp->add_list_ref("Path_elems", p0); hp->add_list_ref("Path_elems", p1);
        ps->set_ref("Actual_group", hp);
        asgn->set_ref("Lhs", lref); asgn->set_ref("Rhs", ps);
        init->set_ref("Stmt", asgn);
        m->add_list_ref("Process", init);

        auto opts = mk_opts();
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && !contains(r.header_source, "static_cast<int64_t>(-16)"),
              "W233-2: HierPath packed array-of-struct avoids bogus range remap");
    }

    // W233-3: 68-bit HEX:x... !== DEC:x folds to 0ULL under IEEE 1800 §5.7.1.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto* out = db.create(UhdmObjectType::LogicVar);
        out->parent = m; out->set_string("VpiName", "out"); out->set_int("VpiSize", 1);
        m->add_list_ref("Variables", out);
        auto* ca = db.create(UhdmObjectType::ContAssign); ca->parent = m;
        auto* lr = db.create(UhdmObjectType::RefObj); lr->parent = ca; lr->set_string("VpiName", "out"); lr->set_ref("Actual_group", out);
        auto* op = db.create(UhdmObjectType::Operation); op->parent = ca; op->set_int("VpiOpType", UhdmVpi::VpiCaseNeqOp);
        auto* hx = db.create(UhdmObjectType::Constant);
        hx->parent = op; hx->set_int("VpiSize", 68); hx->set_int("VpiConstType", UhdmVpi::VpiHexConst);
        hx->set_string("VpiValue", "HEX:xxxxxxxxxxxxxxxxx");
        auto* dx = db.create(UhdmObjectType::Constant);
        dx->parent = op; dx->set_int("VpiSize", 32); dx->set_int("VpiConstType", UhdmVpi::VpiDecConst);
        dx->set_string("VpiValue", "DEC:x");
        op->add_list_ref("Operands", hx); op->add_list_ref("Operands", dx);
        ca->set_ref("Lhs", lr); ca->set_ref("Rhs", op);
        m->add_list_ref("Cont_assigns", ca);

        auto opts = mk_opts();
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "s0_out = static_cast<uint8_t>(0ULL);"),
              "W233-3: 68-bit HEX:x !== DEC:x folds to 0ULL");
    }

    // W233-4: --no-timing accepts intra-assignment #delay.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = m; v->set_string("VpiName", "v"); v->set_int("VpiSize", 7);
        m->add_list_ref("Variables", v);
        auto* init = db.create(UhdmObjectType::Initial); init->parent = m;
        auto* asgn = db.create(UhdmObjectType::Assignment); asgn->parent = init; asgn->set_bool("VpiBlocking", true);
        auto* dc = db.create(UhdmObjectType::DelayControl); dc->parent = asgn; dc->set_string("VpiDelay", "#10");
        dc->set_ref("Delay", make_int_c(db, dc, 10));
        asgn->set_ref("Delay_control", dc);
        auto* lr = db.create(UhdmObjectType::RefObj); lr->parent = asgn; lr->set_string("VpiName", "v"); lr->set_ref("Actual_group", v);
        asgn->set_ref("Lhs", lr); asgn->set_ref("Rhs", make_int_c(db, asgn, 5, 7));
        init->set_ref("Stmt", asgn);
        m->add_list_ref("Process", init);

        auto opts = mk_opts();
        opts.enable_coroutines = false;
        opts.allow_delays = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "s0_v = static_cast<uint8_t>(0x5ULL);"),
              "W233-4: --no-timing ignores intra-assignment delay");
    }

    // W233-5: VpiInout clocking block drives underlying target and samples shadow signal via rd_raw.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto* clk = db.create(UhdmObjectType::BitVar); clk->parent = m; clk->set_string("VpiName", "clk"); clk->set_int("VpiSize", 1);
        auto* bar = db.create(UhdmObjectType::LogicVar); bar->parent = m; bar->set_string("VpiName", "bar"); bar->set_int("VpiSize", 1);
        auto* seen = db.create(UhdmObjectType::LogicVar); seen->parent = m; seen->set_string("VpiName", "seen"); seen->set_int("VpiSize", 1);
        m->add_list_ref("Variables", clk); m->add_list_ref("Variables", bar); m->add_list_ref("Variables", seen);

        auto* cb = db.create(UhdmObjectType::ClockingBlock); cb->parent = m; cb->set_string("VpiName", "cb");
        auto* ec = db.create(UhdmObjectType::EventControl); ec->parent = cb;
        auto* pos = db.create(UhdmObjectType::Operation); pos->parent = ec; pos->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        auto* clkr = db.create(UhdmObjectType::RefObj); clkr->parent = pos; clkr->set_string("VpiName", "clk"); clkr->set_ref("Actual_group", clk);
        pos->add_list_ref("Operands", clkr);
        ec->set_ref("VpiCondition", pos);
        cb->set_ref("Clocking_event", ec);
        auto* cio = db.create(UhdmObjectType::ClockingIoDecl);
        cio->parent = cb; cio->set_string("VpiName", "bar"); cio->set_int("VpiDirection", UhdmVpi::VpiInout);
        auto* br = db.create(UhdmObjectType::RefObj); br->parent = cio; br->set_string("VpiName", "bar"); br->set_ref("Actual_group", bar);
        cio->set_ref("Expr", br);
        auto* isk = db.create(UhdmObjectType::DelayControl); isk->parent = cio; isk->set_string("VpiDelay", "#3");
        cio->set_ref("Input_skew", isk);
        auto* osk = db.create(UhdmObjectType::DelayControl); osk->parent = cio; osk->set_string("VpiDelay", "#2");
        cio->set_ref("Output_skew", osk);
        cb->add_list_ref("Clocking_io_decls", cio);
        m->add_list_ref("Clocking_blocks", cb);

        auto make_cb_hp = [&](UhdmNode* parent) {
            auto* hp = db.create(UhdmObjectType::HierPath); hp->parent = parent; hp->set_string("VpiName", "cb.bar");
            auto* p0 = db.create(UhdmObjectType::RefObj); p0->parent = hp; p0->set_string("VpiName", "cb"); p0->set_ref("Actual_group", cb);
            auto* p1 = db.create(UhdmObjectType::RefObj); p1->parent = hp; p1->set_string("VpiName", "bar");
            hp->add_list_ref("Path_elems", p0); hp->add_list_ref("Path_elems", p1);
            return hp;
        };
        auto* init = db.create(UhdmObjectType::Initial); init->parent = m;
        auto* bg = db.create(UhdmObjectType::Begin); bg->parent = init;
        auto* drv = db.create(UhdmObjectType::Assignment); drv->parent = bg; drv->set_bool("VpiBlocking", false);
        drv->set_ref("Lhs", make_cb_hp(drv)); drv->set_ref("Rhs", make_int_c(db, drv, 1, 1));
        bg->add_list_ref("Stmts", drv);
        auto* rd = db.create(UhdmObjectType::Assignment); rd->parent = bg; rd->set_bool("VpiBlocking", true);
        auto* sr = db.create(UhdmObjectType::RefObj); sr->parent = rd; sr->set_string("VpiName", "seen"); sr->set_ref("Actual_group", seen);
        rd->set_ref("Lhs", sr); rd->set_ref("Rhs", make_cb_hp(rd));
        bg->add_list_ref("Stmts", rd);
        auto* fin = db.create(UhdmObjectType::SysTaskCall); fin->parent = bg; fin->set_string("VpiName", "$finish");
        bg->add_list_ref("Stmts", fin);
        init->set_ref("Stmt", bg);
        m->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "N0.s1_bar =") &&
              contains(r.header_source, "R0.s1_bar") &&
              contains(r.header_source, "_cb_hist_"),
              "W233-5: VpiInout clocking drives N0.s1_bar and samples via R0.s1_bar");
    }

    // W233-6: VifAccess intra-assignment NBA emits _coro_intra_ helper.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto* ifc = db.create(UhdmObjectType::ModuleInst);
        ifc->parent = m; ifc->set_string("VpiName", "ifc0"); ifc->set_string("VpiDefName", "my_if");
        auto* sig_r = db.create(UhdmObjectType::LogicVar);
        sig_r->parent = ifc; sig_r->set_string("VpiName", "ready"); sig_r->set_int("VpiSize", 1);
        ifc->add_list_ref("Variables", sig_r);
        m->add_list_ref("Modules", ifc);

        auto* if_ts = db.create(UhdmObjectType::InterfaceTypespec);
        if_ts->parent = m; if_ts->set_string("VpiName", "my_if"); if_ts->set_string("VpiDefName", "my_if");
        auto* vif_v = db.create(UhdmObjectType::LogicVar);
        vif_v->parent = m; vif_v->set_string("VpiName", "vi"); vif_v->set_ref("Typespec", if_ts);
        m->add_list_ref("Variables", vif_v);

        auto* init = db.create(UhdmObjectType::Initial); init->parent = m;
        auto* bg = db.create(UhdmObjectType::Begin); bg->parent = init;
        auto* asgn = db.create(UhdmObjectType::Assignment); asgn->parent = bg; asgn->set_bool("VpiBlocking", false);
        auto* dc = db.create(UhdmObjectType::DelayControl); dc->parent = asgn; dc->set_string("VpiDelay", "#5");
        dc->set_ref("Delay", make_int_c(db, dc, 5));
        asgn->set_ref("Delay_control", dc);
        auto* hp = db.create(UhdmObjectType::HierPath); hp->parent = asgn; hp->set_string("VpiName", "vi.ready");
        auto* p0 = db.create(UhdmObjectType::RefObj); p0->parent = hp; p0->set_string("VpiName", "vi"); p0->set_ref("Actual_group", vif_v);
        auto* p1 = db.create(UhdmObjectType::RefObj); p1->parent = hp; p1->set_string("VpiName", "ready");
        hp->add_list_ref("Path_elems", p0); hp->add_list_ref("Path_elems", p1);
        asgn->set_ref("Lhs", hp); asgn->set_ref("Rhs", make_int_c(db, asgn, 1, 1));
        bg->add_list_ref("Stmts", asgn);
        auto* fin = db.create(UhdmObjectType::SysTaskCall); fin->parent = bg; fin->set_string("VpiName", "$finish");
        bg->add_list_ref("Stmts", fin);
        init->set_ref("Stmt", bg);
        m->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_coro_intra_") &&
              contains(r.header_source, "._n_ready"),
              "W233-6: VifAccess intra-assignment NBA lowers to _coro_intra_ helper");
    }

    // W233-7: VpiStructMember PartSelect with 2-D LogicTypespec does not remap slice via outer range.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto* sv = db.create(UhdmObjectType::StructVar);
        sv->parent = m; sv->set_string("VpiName", "e"); sv->set_int("VpiSize", 24);
        auto* out = db.create(UhdmObjectType::LogicVar);
        out->parent = m; out->set_string("VpiName", "out"); out->set_int("VpiSize", 2);
        m->add_list_ref("Variables", sv); m->add_list_ref("Variables", out);

        auto* lt = db.create(UhdmObjectType::LogicTypespec);
        lt->parent = m;
        lt->add_list_ref("Ranges", make_rng(db, lt, 5, 4));
        lt->add_list_ref("Ranges", make_rng(db, lt, 3, 2));

        auto* member_ps = db.create(UhdmObjectType::PartSelect);
        member_ps->parent = m; member_ps->set_bool("VpiStructMember", true);
        member_ps->set_int("VpiSize", 4); member_ps->set_ref("Typespec", lt);
        auto* sref = db.create(UhdmObjectType::RefObj);
        sref->parent = member_ps; sref->set_string("VpiName", "e"); sref->set_ref("Actual_group", sv);
        member_ps->set_ref("Actual_group", sref);
        member_ps->set_ref("Left_range", make_int_c(db, member_ps, 3));
        member_ps->set_ref("Right_range", make_int_c(db, member_ps, 0));

        auto* slice_ps = db.create(UhdmObjectType::PartSelect);
        slice_ps->parent = m; slice_ps->set_bool("VpiConstantSelect", true);
        slice_ps->set_ref("Actual_group", member_ps);
        slice_ps->set_ref("Left_range", make_int_c(db, slice_ps, 3));
        slice_ps->set_ref("Right_range", make_int_c(db, slice_ps, 2));

        auto* init = db.create(UhdmObjectType::Initial); init->parent = m;
        auto* asgn = db.create(UhdmObjectType::Assignment); asgn->parent = init; asgn->set_bool("VpiBlocking", true);
        auto* oref = db.create(UhdmObjectType::RefObj); oref->parent = asgn; oref->set_string("VpiName", "out"); oref->set_ref("Actual_group", out);
        asgn->set_ref("Lhs", slice_ps); asgn->set_ref("Rhs", make_int_c(db, asgn, 2, 2));
        init->set_ref("Stmt", asgn);
        m->add_list_ref("Process", init);

        auto opts = mk_opts();
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && !contains(r.header_source, "-2") &&
              contains(r.header_source, "+ 2"),
              "W233-7: 2-D LogicTypespec on VpiStructMember PartSelect skips outer range remap");
    }

    // W233-8: TimeVar initialized from VpiRealConst converts via sv_real_to_u64.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto* tv = db.create(UhdmObjectType::TimeVar);
        tv->parent = m; tv->set_string("VpiName", "TA"); tv->set_int("VpiSize", 64);
        auto* rc = db.create(UhdmObjectType::Constant);
        rc->parent = tv; rc->set_int("VpiConstType", UhdmVpi::VpiRealConst);
        rc->set_string("VpiValue", "REAL:5");
        tv->set_ref("Expr", rc);
        m->add_list_ref("Variables", tv);

        auto opts = mk_opts();
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "s0_TA = static_cast<uint64_t>(vsim_rt::sv_real_to_u64(") &&
              !contains(r.header_source, "s0_TA = static_cast<uint64_t>(0x4014000000000000ULL)"),
              "W233-8: TimeVar initialized from REAL:5 converts via sv_real_to_u64");
    }
}

void wave234_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions opts;
        opts.verilator_compat = true;
        opts.enable_coroutines = true;
        opts.allow_delays = true;
        opts.require_executable_timing = true;
        return opts;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name, int tunit, int tprec) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        top->set_int("VpiTimeUnit", tunit);
        top->set_int("VpiTimePrecision", tprec);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_var = [](UhdmDatabase& db, UhdmNode* parent, const char* name, int sz) {
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = parent;
        v->set_string("VpiName", name);
        v->set_int("VpiSize", sz);
        return v;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* parent, const char* name, UhdmNode* target) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = parent;
        r->set_string("VpiName", name);
        r->set_ref("Actual_group", target);
        return r;
    };

    // W234-1: ClockingBlock input driven by VpiConcatOp samples concatenated expression.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto* clk = make_var(db, m, "clk", 1);
        auto* a = make_var(db, m, "a", 4);
        auto* b = make_var(db, m, "b", 4);
        auto* out = make_var(db, m, "out", 8);
        m->add_list_ref("Variables", clk);
        m->add_list_ref("Variables", a);
        m->add_list_ref("Variables", b);
        m->add_list_ref("Variables", out);

        auto* cb = db.create(UhdmObjectType::ClockingBlock);
        cb->parent = m; cb->set_string("VpiName", "cb");
        auto* ev = db.create(UhdmObjectType::EventControl);
        ev->parent = cb;
        auto* pos = db.create(UhdmObjectType::Operation);
        pos->parent = ev; pos->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        auto* ev_clk = make_ref(db, pos, "clk", clk);
        pos->add_list_ref("Operands", ev_clk);
        ev->set_ref("VpiCondition", pos);
        cb->set_ref("Clocking_event", ev);

        auto* cio = db.create(UhdmObjectType::ClockingIoDecl);
        cio->parent = cb; cio->set_string("VpiName", "ab");
        cio->set_int("VpiDirection", UhdmVpi::VpiInput);
        auto* cat = db.create(UhdmObjectType::Operation);
        cat->parent = cio; cat->set_int("VpiOpType", UhdmVpi::VpiConcatOp);
        cat->add_list_ref("Operands", make_ref(db, cat, "a", a));
        cat->add_list_ref("Operands", make_ref(db, cat, "b", b));
        cio->set_ref("Expr", cat);
        cb->add_list_ref("Clocking_io_decls", cio);
        m->add_list_ref("Clocking_blocks", cb);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* seq = db.create(UhdmObjectType::Begin);
        seq->parent = init;
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = seq;
        auto* cb_ref = db.create(UhdmObjectType::RefObj);
        cb_ref->parent = ec; cb_ref->set_string("VpiName", "cb");
        cb_ref->set_ref("Actual_group", cb);
        ec->set_ref("VpiCondition", cb_ref);
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = ec; asgn->set_int("VpiBlocking", 1);
        asgn->set_ref("Lhs", make_ref(db, asgn, "out", out));
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = asgn; hp->set_string("VpiName", "cb.ab");
        hp->add_list_ref("Path_elems", make_ref(db, hp, "cb", cb));
        hp->add_list_ref("Path_elems", make_ref(db, hp, "ab", cio));
        asgn->set_ref("Rhs", hp);
        ec->set_ref("Stmt", asgn);
        seq->add_list_ref("Stmts", ec);
        init->set_ref("Stmt", seq);
        m->add_list_ref("Process", init);

        auto opts = mk_opts();
        opts.enable_coroutines = true;
        opts.require_executable_timing = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "cb_cb_ab = static_cast<uint8_t>(") &&
              contains(r.header_source, "s1_a") && contains(r.header_source, "s2_b"),
              "W234-1: ClockingBlock input VpiConcatOp samples concatenated expression");
    }

    // W234-2: string.compare() returns signed 32-bit int so compare("c") >= 0 is false.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top", -9, -12);
        auto* sv = db.create(UhdmObjectType::StringVar);
        sv->parent = m; sv->set_string("VpiName", "s"); sv->set_int("VpiSize", 64);
        m->add_list_ref("Variables", sv);
        auto* out = make_var(db, m, "out", 1);
        m->add_list_ref("Variables", out);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = init; asgn->set_int("VpiBlocking", 1);
        asgn->set_ref("Lhs", make_ref(db, asgn, "out", out));
        auto* ge = db.create(UhdmObjectType::Operation);
        ge->parent = asgn; ge->set_int("VpiOpType", UhdmVpi::VpiGeOp);
        auto* mc = db.create(UhdmObjectType::MethodFuncCall);
        mc->parent = ge; mc->set_string("VpiName", "compare");
        mc->set_ref("Prefix", make_ref(db, mc, "s", sv));
        auto* litc = db.create(UhdmObjectType::Constant);
        litc->parent = mc; litc->set_int("VpiConstType", UhdmVpi::VpiStringConst);
        litc->set_string("VpiValue", "STRING:c"); litc->set_int("VpiSize", 8);
        mc->add_list_ref("Tf_call_args", litc);
        auto* zero = db.create(UhdmObjectType::Constant);
        zero->parent = ge; zero->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        zero->set_string("VpiValue", "INT:0"); zero->set_int("VpiSize", 32);
        ge->add_list_ref("Operands", mc);
        ge->add_list_ref("Operands", zero);
        asgn->set_ref("Rhs", ge);
        init->set_ref("Stmt", asgn);
        m->add_list_ref("Process", init);

        auto opts = mk_opts();
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "int32_t") && contains(r.header_source, "sv_str_compare("),
              "W234-2: string.compare() uses signed 32-bit comparison");
    }
}

void wave235_regressions() {
    // W235-1: enum .name() on a class-member HierPath receiver lowers via enum_receiver().
    {
        UhdmDatabase db;
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", "top");
        top->set_string("VpiDefName", "top");
        top->set_string("VpiFullName", "top");
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);

        auto* ets = db.create(UhdmObjectType::EnumTypespec);
        ets->parent = design; ets->set_string("VpiName", "enum_t");
        auto* bts = db.create(UhdmObjectType::IntTypespec);
        bts->parent = ets; bts->set_bool("VpiSigned", true);
        ets->set_ref("Base_typespec", bts);
        auto* ec0 = db.create(UhdmObjectType::EnumConst);
        ec0->parent = ets; ec0->set_string("VpiName", "ENUM_VALUE");
        ec0->set_int("VpiSize", 32);
        ec0->set_string("VpiValue", "INT:0");
        ets->add_list_ref("Enum_consts", ec0);

        auto* cls = db.create(UhdmObjectType::ClassDefn);
        cls->parent = design; cls->set_string("VpiName", "Foo"); cls->set_string("VpiFullName", "Foo");
        design->add_list_ref("AllClasses", cls);
        auto* m_en = db.create(UhdmObjectType::EnumVar);
        m_en->parent = cls; m_en->set_string("VpiName", "m_en"); m_en->set_int("VpiSize", 32);
        m_en->set_ref("Typespec", ets);
        cls->add_list_ref("Variables", m_en);

        auto* cts = db.create(UhdmObjectType::ClassTypespec);
        cts->parent = top; cts->set_string("VpiName", "Foo"); cts->set_ref("Class_defn", cls);
        auto* obj = db.create(UhdmObjectType::ClassVar);
        obj->parent = top; obj->set_string("VpiName", "foo"); obj->set_int("VpiSize", 64);
        obj->set_ref("Typespec", cts);
        top->add_list_ref("Variables", obj);

        auto* s_out = db.create(UhdmObjectType::StringVar);
        s_out->parent = top; s_out->set_string("VpiName", "s_out"); s_out->set_int("VpiSize", 64);
        top->add_list_ref("Variables", s_out);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = init; asgn->set_int("VpiBlocking", 1);
        auto* lhs = db.create(UhdmObjectType::RefObj);
        lhs->parent = asgn; lhs->set_string("VpiName", "s_out"); lhs->set_ref("Actual_group", s_out);
        asgn->set_ref("Lhs", lhs);

        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = asgn; hp->set_string("VpiName", "foo.m_en");
        auto* pe0 = db.create(UhdmObjectType::RefObj);
        pe0->parent = hp; pe0->set_string("VpiName", "foo"); pe0->set_ref("Actual_group", obj);
        auto* pe1 = db.create(UhdmObjectType::RefObj);
        pe1->parent = hp; pe1->set_string("VpiName", "m_en"); pe1->set_ref("Actual_group", m_en);
        hp->add_list_ref("Path_elems", pe0);
        hp->add_list_ref("Path_elems", pe1);

        auto* mc = db.create(UhdmObjectType::MethodFuncCall);
        mc->parent = asgn; mc->set_string("VpiName", "name");
        mc->set_ref("Prefix", hp);
        asgn->set_ref("Rhs", mc);
        init->set_ref("Stmt", asgn);
        top->add_list_ref("Process", init);

        velosim::compiler::EmitOptions opts;
        opts.verilator_compat = true;
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "ENUM_VALUE"),
              "W235-1: enum .name() on class-member HierPath lowers ENUM_VALUE");
    }
}

int main() {
    qualification_boundaries();
    counter();
    name_resolution();
    signed_fir();
    functions_arrays();
    hierarchy();
    wide_signals_and_structs();
    partitioned_multithreading();
    riscue_soc_if_present();
    png_axi_if_present();
    verilator_compat_and_vpi();
    signed_array_bounds();
    incompatible_class_cast();
    sva_assertions();
    sv_oop_and_containers();
    wave231_regressions();
    wave232_regressions();
    wave233_regressions();
    wave234_regressions();
    wave235_regressions();
    if (failures) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "compiler_codegen: all checks passed\n";
    return 0;
}
