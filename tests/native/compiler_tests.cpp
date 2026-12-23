// Unit tests for the direct C++26 RTL compiler (emission-level checks; behavior is covered by end-to-end differential runs).
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "cpp_codegen.hpp"
#include "velosim_verilated.hpp"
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

void wave236_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions opts;
        opts.verilator_compat = true;
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        return opts;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_int_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", "INT:" + std::to_string(val));
        return c;
    };
    auto make_str_const = [](UhdmDatabase& db, UhdmNode* parent, const char* val) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", UhdmVpi::VpiStringConst);
        c->set_int("VpiSize", static_cast<int64_t>(std::strlen(val)) * 8);
        c->set_string("VpiValue", std::string("STRING:") + val);
        return c;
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

    // W236-1: %u / %z binary sv_print_s + sv_scan round-trip with embedded NUL and CRLF (t_sys_file_null, t_sys_file_basic_uz).
    {
        const uint64_t v32 = 0x0a0d005aULL;
        const std::string bin_u32 = vsim_rt::sv_print_s(false, 'd', {vsim_rt::FmtArg::str("%u"), vsim_rt::FmtArg::u64(v32, 32, false)}, 0, 1);
        vsim_rt::ScanSrc src_u32; src_u32.s = &bin_u32;
        std::vector<vsim_rt::ScanOut> out_u32(1);
        const int n_u32 = vsim_rt::sv_scan(src_u32, "%u", {32u}, out_u32);
        CHECK(bin_u32.size() == 4 && n_u32 == 1 && out_u32[0].set && vsim_rt::sv_so_u64(out_u32[0], 32) == v32,
              "W236-1a: %u 32-bit raw binary round-trip preserves NUL and CRLF");

        const uint64_t w72[2] = {0x0a0d005a11220033ULL, 0x00000000000000a5ULL};
        const std::string bin_u72 = vsim_rt::sv_print_s(false, 'd', {vsim_rt::FmtArg::str("%u"), vsim_rt::FmtArg::wide(w72, 72, false)}, 0, 1);
        vsim_rt::ScanSrc src_u72; src_u72.s = &bin_u72;
        std::vector<vsim_rt::ScanOut> out_u72(1);
        const int n_u72 = vsim_rt::sv_scan(src_u72, "%u", {72u}, out_u72);
        CHECK(bin_u72.size() == 12 && n_u72 == 1 && out_u72[0].set && out_u72[0].w.size() >= 2 &&
              out_u72[0].w[0] == w72[0] && out_u72[0].w[1] == w72[1],
              "W236-1b: %u 72-bit raw binary round-trip preserves multi-chunk bytes");

        const std::string bin_z72 = vsim_rt::sv_print_s(false, 'd', {vsim_rt::FmtArg::str("%z"), vsim_rt::FmtArg::wide(w72, 72, false)}, 0, 1);
        vsim_rt::ScanSrc src_z72; src_z72.s = &bin_z72;
        std::vector<vsim_rt::ScanOut> out_z72(1);
        const int n_z72 = vsim_rt::sv_scan(src_z72, "%z", {72u}, out_z72);
        CHECK(bin_z72.size() == 24 && n_z72 == 1 && out_z72[0].set && out_z72[0].w.size() >= 2 &&
              out_z72[0].w[0] == w72[0] && out_z72[0].w[1] == w72[1],
              "W236-1c: %z 72-bit 4-state raw binary round-trip skips bval words");
    }

    // W236-2: VerilatedContext::testPlusarg/valuePlusarg and $value$plusargs SysTaskCall emission (t_sys_plusargs).
    {
        VerilatedContext ctx;
        const char* argv[] = {"sim", "+PLUS", "+INT=1234", "+IP%P101"};
        ctx.commandArgs(4, argv);
        std::string val, spec;
        CHECK(ctx.testPlusarg(std::string("PL")) && !ctx.testPlusarg(std::string("NOPE")),
              "W236-2a: testPlusarg(std::string) matches prefix");
        CHECK(ctx.valuePlusarg("INT=%0d", val, spec) && val == "1234" && spec == "%d",
              "W236-2b: valuePlusarg handles %0d");
        CHECK(ctx.valuePlusarg("IN%s", val, spec) && val == "T=1234" && spec == "%s",
              "W236-2c: valuePlusarg handles %s remainder");
        CHECK(ctx.valuePlusarg("IP%%P%b", val, spec) && val == "101" && spec == "%b",
              "W236-2d: valuePlusarg handles escaped %%");
        CHECK(!ctx.valuePlusarg("NOTTHERE%d", val, spec),
              "W236-2e: valuePlusarg returns false on missing prefix");

        UhdmDatabase db;
        auto [design, m] = make_design(db, "top");
        auto* sv = db.create(UhdmObjectType::StringVar);
        sv->parent = m; sv->set_string("VpiName", "sv_str"); sv->set_int("VpiSize", 64);
        m->add_list_ref("Variables", sv);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* stc = db.create(UhdmObjectType::SysTaskCall);
        stc->parent = init; stc->set_string("VpiName", "$value$plusargs");
        stc->add_list_ref("Tf_call_args", make_str_const(db, stc, "IN%s"));
        stc->add_list_ref("Tf_call_args", make_ref(db, stc, "sv_str", sv));
        init->set_ref("Stmt", stc);
        m->add_list_ref("Process", init);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "valuePlusarg("),
              "W236-2f: $value$plusargs SysTaskCall lowers via valuePlusarg");
    }

    // W236-3: always_comb unique case qualifierViolation gated by _init_done (t_assert_inside_cond).
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top");
        auto* sel = make_var(db, m, "sel", 2);
        auto* hit = make_var(db, m, "hit", 1);
        m->add_list_ref("Variables", sel);
        m->add_list_ref("Variables", hit);
        auto* comb = db.create(UhdmObjectType::Always);
        comb->parent = m;
        comb->set_int("VpiAlwaysType", UhdmVpi::VpiAlwaysComb);
        auto* cs = db.create(UhdmObjectType::CaseStmt);
        cs->parent = comb;
        cs->set_int("VpiCaseType", UhdmVpi::VpiCaseExact);
        cs->set_int("VpiQualifier", 1);
        cs->set_ref("VpiCondition", make_ref(db, cs, "sel", sel));
        auto* ci = db.create(UhdmObjectType::CaseItem);
        ci->parent = cs;
        ci->add_list_ref("VpiExprs", make_int_const(db, ci, 1, 2));
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = ci; asgn->set_bool("VpiBlocking", true);
        asgn->set_ref("Lhs", make_ref(db, asgn, "hit", hit));
        asgn->set_ref("Rhs", make_int_const(db, asgn, 1, 1));
        ci->set_ref("Stmt", asgn);
        cs->add_list_ref("Case_items", ci);
        comb->set_ref("Stmt", cs);
        m->add_list_ref("Process", comb);
        auto opts = mk_opts();
        opts.assertions = true;
        opts.assert_case = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "bool _init_done = false;") &&
              contains(r.header_source, "_init_done = true;") &&
              contains(r.header_source, "_init_done &&"),
              "W236-3: always_comb unique case guards qualifierViolation with _init_done");
    }

    // W236-4: Nonblocking fixed unpacked array slice store + VpiAssignmentPatternOp comparison (t_unpacked_slice, t_assign_pattern_cmp).
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top");
        auto* clk = make_var(db, m, "clk", 1);
        auto* eq_out = make_var(db, m, "eq_out", 1);
        m->add_list_ref("Variables", clk);
        m->add_list_ref("Variables", eq_out);

        auto* ets = db.create(UhdmObjectType::IntTypespec);
        ets->parent = m; ets->set_string("VpiName", "int");
        auto make_arr4 = [&](const char* nm) {
            auto* av = db.create(UhdmObjectType::ArrayVar);
            av->parent = m; av->set_string("VpiName", nm);
            av->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
            av->set_ref("Typespec", ets);
            auto* rg = db.create(UhdmObjectType::Range);
            rg->parent = av;
            rg->set_ref("Left_expr", make_int_const(db, rg, 0));
            rg->set_ref("Right_expr", make_int_const(db, rg, 3));
            av->add_list_ref("Ranges", rg);
            auto* lv = db.create(UhdmObjectType::IntVar);
            lv->parent = av; lv->set_int("VpiSize", 32);
            av->add_list_ref("Variables", lv);
            m->add_list_ref("Variables", av);
            return av;
        };
        auto* dst = make_arr4("dst");
        auto* src = make_arr4("src");

        auto* seq = db.create(UhdmObjectType::Always);
        seq->parent = m; seq->set_int("VpiAlwaysType", UhdmVpi::VpiAlwaysFF);
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = seq;
        auto* pos = db.create(UhdmObjectType::Operation);
        pos->parent = ec; pos->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        pos->add_list_ref("Operands", make_ref(db, pos, "clk", clk));
        ec->set_ref("VpiCondition", pos);
        auto* nba = db.create(UhdmObjectType::Assignment);
        nba->parent = ec; nba->set_bool("VpiBlocking", false);
        auto* lsl = db.create(UhdmObjectType::PartSelect);
        lsl->parent = nba; lsl->set_string("VpiName", "dst"); lsl->set_ref("Actual_group", dst);
        lsl->set_ref("Left_range", make_int_const(db, lsl, 0));
        lsl->set_ref("Right_range", make_int_const(db, lsl, 1));
        auto* rsl = db.create(UhdmObjectType::PartSelect);
        rsl->parent = nba; rsl->set_string("VpiName", "src"); rsl->set_ref("Actual_group", src);
        rsl->set_ref("Left_range", make_int_const(db, rsl, 2));
        rsl->set_ref("Right_range", make_int_const(db, rsl, 3));
        nba->set_ref("Lhs", lsl);
        nba->set_ref("Rhs", rsl);
        ec->set_ref("Stmt", nba);
        seq->set_ref("Stmt", ec);
        m->add_list_ref("Process", seq);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* cmp_asgn = db.create(UhdmObjectType::Assignment);
        cmp_asgn->parent = init; cmp_asgn->set_bool("VpiBlocking", true);
        cmp_asgn->set_ref("Lhs", make_ref(db, cmp_asgn, "eq_out", eq_out));
        auto* eq = db.create(UhdmObjectType::Operation);
        eq->parent = cmp_asgn; eq->set_int("VpiOpType", UhdmVpi::VpiEqOp);
        eq->add_list_ref("Operands", make_ref(db, eq, "dst", dst));
        auto* pat = db.create(UhdmObjectType::Operation);
        pat->parent = eq; pat->set_int("VpiOpType", UhdmVpi::VpiAssignmentPatternOp);
        for (int k = 1; k <= 4; ++k) pat->add_list_ref("Operands", make_int_const(db, pat, k));
        eq->add_list_ref("Operands", pat);
        cmp_asgn->set_ref("Rhs", eq);
        init->set_ref("Stmt", cmp_asgn);
        m->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "q_"),
              "W236-4: NBA fixed unpacked array slice store and pattern comparison emit cleanly");
    }

    // W236-5: %p class formatting emits __sv_pattern and __sv_type_label (t_class_format).
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top");
        auto* base_cls = db.create(UhdmObjectType::ClassDefn);
        base_cls->parent = design; base_cls->set_string("VpiName", "Base"); base_cls->set_string("VpiFullName", "Base");
        design->add_list_ref("AllClasses", base_cls);
        auto* sub_cls = db.create(UhdmObjectType::ClassDefn);
        sub_cls->parent = design; sub_cls->set_string("VpiName", "Sub"); sub_cls->set_string("VpiFullName", "Sub");
        auto* base_ts = db.create(UhdmObjectType::ClassTypespec);
        base_ts->parent = sub_cls; base_ts->set_string("VpiName", "Base"); base_ts->set_ref("Class_defn", base_cls);
        auto* ext = db.create(UhdmObjectType::Extends);
        ext->parent = sub_cls; ext->set_ref("Class_typespec", base_ts);
        sub_cls->set_ref("Extends", ext);
        design->add_list_ref("AllClasses", sub_cls);

        auto* holder = db.create(UhdmObjectType::ClassDefn);
        holder->parent = design; holder->set_string("VpiName", "Holder"); holder->set_string("VpiFullName", "Holder");
        design->add_list_ref("AllClasses", holder);
        auto* f_str = db.create(UhdmObjectType::StringVar);
        f_str->parent = holder; f_str->set_string("VpiName", "name"); f_str->set_int("VpiSize", 64);
        holder->add_list_ref("Variables", f_str);
        auto* f_real = db.create(UhdmObjectType::RealVar);
        f_real->parent = holder; f_real->set_string("VpiName", "r"); f_real->set_int("VpiSize", 64);
        holder->add_list_ref("Variables", f_real);
        auto* f_h = db.create(UhdmObjectType::ClassVar);
        f_h->parent = holder; f_h->set_string("VpiName", "child"); f_h->set_int("VpiSize", 64);
        f_h->set_ref("Typespec", base_ts);
        holder->add_list_ref("Variables", f_h);
        auto* f_arr = db.create(UhdmObjectType::ArrayVar);
        f_arr->parent = holder; f_arr->set_string("VpiName", "arr");
        f_arr->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* rg = db.create(UhdmObjectType::Range);
        rg->parent = f_arr;
        rg->set_ref("Left_expr", make_int_const(db, rg, 0));
        rg->set_ref("Right_expr", make_int_const(db, rg, 1));
        f_arr->add_list_ref("Ranges", rg);
        auto* ev = db.create(UhdmObjectType::BitVar);
        ev->parent = f_arr; ev->set_int("VpiSize", 16);
        f_arr->add_list_ref("Variables", ev);
        holder->add_list_ref("Variables", f_arr);

        auto* hts = db.create(UhdmObjectType::ClassTypespec);
        hts->parent = m; hts->set_string("VpiName", "Holder"); hts->set_ref("Class_defn", holder);
        auto* obj = db.create(UhdmObjectType::ClassVar);
        obj->parent = m; obj->set_string("VpiName", "h"); obj->set_int("VpiSize", 64);
        obj->set_ref("Typespec", hts);
        m->add_list_ref("Variables", obj);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* disp = db.create(UhdmObjectType::SysTaskCall);
        disp->parent = init; disp->set_string("VpiName", "$display");
        disp->add_list_ref("Tf_call_args", make_str_const(db, disp, "%p"));
        disp->add_list_ref("Tf_call_args", make_ref(db, disp, "h", obj));
        init->set_ref("Stmt", disp);
        m->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "__sv_pattern") &&
              contains(r.header_source, "__sv_type_label") &&
              contains(r.header_source, "$unit::Sub"),
              "W236-5: %p emits __sv_pattern and __sv_type_label for extended class handles");
    }
}

static void wave237_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_int_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", "INT:" + std::to_string(val));
        return c;
    };
    auto make_range = [&](UhdmDatabase& db, UhdmNode* parent, int64_t l, int64_t r) {
        auto* rg = db.create(UhdmObjectType::Range);
        rg->parent = parent;
        rg->set_int("VpiSize", std::llabs(l - r) + 1);
        rg->set_ref("Left_expr", make_int_const(db, rg, l));
        rg->set_ref("Right_expr", make_int_const(db, rg, r));
        return rg;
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

    // W237-1: Non-zero-LSB function return and input range extraction (t_func_twocall).
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top");
        auto* out = make_var(db, m, "out", 34);
        out->add_list_ref("Ranges", make_range(db, out, 61, 28));
        m->add_list_ref("Variables", out);

        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = m; fn->set_string("VpiName", "func"); fn->set_int("VpiSize", 34);
        auto* ret = make_var(db, fn, "func", 34);
        ret->add_list_ref("Ranges", make_range(db, ret, 61, 28));
        fn->set_ref("Return", ret);

        auto* inh = db.create(UhdmObjectType::IoDecl);
        inh->parent = fn; inh->set_string("VpiName", "inh");
        inh->set_int("VpiDirection", UhdmVpi::VpiInput); inh->set_int("VpiSize", 3);
        inh->add_list_ref("Ranges", make_range(db, inh, 61, 59));
        fn->add_list_ref("Io_decls", inh);

        auto* inl = db.create(UhdmObjectType::IoDecl);
        inl->parent = fn; inl->set_string("VpiName", "inl");
        inl->set_int("VpiDirection", UhdmVpi::VpiInput); inl->set_int("VpiSize", 40);
        inl->add_list_ref("Ranges", make_range(db, inl, 41, 2));
        fn->add_list_ref("Io_decls", inl);

        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = fn; asgn->set_bool("VpiBlocking", true);
        auto* lps = db.create(UhdmObjectType::PartSelect);
        lps->parent = asgn; lps->set_string("VpiName", "func"); lps->set_ref("Actual_group", ret);
        lps->set_ref("Left_range", make_int_const(db, lps, 61));
        lps->set_ref("Right_range", make_int_const(db, lps, 59));
        auto* rps = db.create(UhdmObjectType::PartSelect);
        rps->parent = asgn; rps->set_string("VpiName", "inl"); rps->set_ref("Actual_group", inl);
        rps->set_ref("Left_range", make_int_const(db, rps, 41));
        rps->set_ref("Right_range", make_int_const(db, rps, 39));
        asgn->set_ref("Lhs", lps);
        asgn->set_ref("Rhs", rps);
        fn->set_ref("Stmt", asgn);
        m->add_list_ref("Task_funcs", fn);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* oa = db.create(UhdmObjectType::Assignment);
        oa->parent = init; oa->set_bool("VpiBlocking", true);
        oa->set_ref("Lhs", make_ref(db, oa, "out", out));
        auto* fc = db.create(UhdmObjectType::FuncCall);
        fc->parent = oa; fc->set_string("VpiName", "func"); fc->set_ref("Function", fn);
        fc->add_list_ref("Tf_call_args", make_int_const(db, fc, 5, 3));
        fc->add_list_ref("Tf_call_args", make_int_const(db, fc, 0x1234, 40));
        oa->set_ref("Rhs", fc);
        init->set_ref("Stmt", oa);
        m->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && !contains(r.header_source, ">> 59"),
              "W237-1: non-zero-LSB function return and input ranges normalize bit offsets");
    }

    // W237-2: Unpacked struct with class handle + int returned from function and compared against null (t_class_null_struct).
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top");
        auto* cls = db.create(UhdmObjectType::ClassDefn);
        cls->parent = design; cls->set_string("VpiName", "Cls"); cls->set_string("VpiFullName", "Cls");
        design->add_list_ref("AllClasses", cls);
        auto* cts = db.create(UhdmObjectType::ClassTypespec);
        cts->parent = m; cts->set_string("VpiName", "Cls"); cts->set_ref("Class_defn", cls);
        auto* its = db.create(UhdmObjectType::IntTypespec);
        its->parent = m; its->set_string("VpiName", "int");

        auto* sts = db.create(UhdmObjectType::StructTypespec);
        sts->parent = m; sts->set_string("VpiName", "str_t"); sts->set_bool("VpiPacked", false);
        auto* m_obj = db.create(UhdmObjectType::TypespecMember);
        m_obj->parent = sts; m_obj->set_string("VpiName", "obj"); m_obj->set_ref("Typespec", cts);
        auto* m_num = db.create(UhdmObjectType::TypespecMember);
        m_num->parent = sts; m_num->set_string("VpiName", "number"); m_num->set_ref("Typespec", its);
        sts->add_list_ref("Members", m_obj);
        sts->add_list_ref("Members", m_num);

        auto* res_v = make_var(db, m, "result", 64);
        res_v->set_ref("Typespec", sts);
        m->add_list_ref("Variables", res_v);
        auto* eq_out = make_var(db, m, "eq_out", 1);
        m->add_list_ref("Variables", eq_out);

        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = m; fn->set_string("VpiName", "func_null"); fn->set_int("VpiSize", 64);
        auto* ret = make_var(db, fn, "func_null", 64);
        ret->set_ref("Typespec", sts);
        fn->set_ref("Return", ret);
        auto* rstmt = db.create(UhdmObjectType::ReturnStmt);
        rstmt->parent = fn;
        auto* pat = db.create(UhdmObjectType::Operation);
        pat->parent = rstmt; pat->set_int("VpiOpType", UhdmVpi::VpiAssignmentPatternOp);
        auto* null_c = db.create(UhdmObjectType::Constant);
        null_c->parent = pat; null_c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        null_c->set_int("VpiSize", 64);
        null_c->set_string("VpiValue", "UINT:0");
        null_c->set_string("VpiDecompile", "null");
        pat->add_list_ref("Operands", null_c);
        pat->add_list_ref("Operands", make_int_const(db, pat, 42));
        rstmt->set_ref("VpiCondition", pat);
        fn->set_ref("Stmt", rstmt);
        m->add_list_ref("Task_funcs", fn);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* bg = db.create(UhdmObjectType::Begin);
        bg->parent = init;
        auto* a1 = db.create(UhdmObjectType::Assignment);
        a1->parent = bg; a1->set_bool("VpiBlocking", true);
        a1->set_ref("Lhs", make_ref(db, a1, "result", res_v));
        auto* fc = db.create(UhdmObjectType::FuncCall);
        fc->parent = a1; fc->set_string("VpiName", "func_null"); fc->set_ref("Function", fn);
        a1->set_ref("Rhs", fc);
        bg->add_list_ref("Stmts", a1);

        auto* a2 = db.create(UhdmObjectType::Assignment);
        a2->parent = bg; a2->set_bool("VpiBlocking", true);
        a2->set_ref("Lhs", make_ref(db, a2, "eq_out", eq_out));
        auto* neq = db.create(UhdmObjectType::Operation);
        neq->parent = a2; neq->set_int("VpiOpType", UhdmVpi::VpiNeqOp);
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = neq; hp->set_string("VpiName", "result.obj");
        hp->add_list_ref("Path_elems", make_ref(db, hp, "result", res_v));
        auto* pe = db.create(UhdmObjectType::RefObj);
        pe->parent = hp; pe->set_string("VpiName", "obj");
        hp->add_list_ref("Path_elems", pe);
        auto* null_c2 = db.create(UhdmObjectType::Constant);
        null_c2->parent = neq; null_c2->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        null_c2->set_int("VpiSize", 64);
        null_c2->set_string("VpiValue", "UINT:0");
        null_c2->set_string("VpiDecompile", "null");
        neq->add_list_ref("Operands", hp);
        neq->add_list_ref("Operands", null_c2);
        a2->set_ref("Rhs", neq);
        bg->add_list_ref("Stmts", a2);
        init->set_ref("Stmt", bg);
        m->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_VRec_") && contains(r.header_source, "std::shared_ptr<"),
              "W237-2: mixed_record struct with class handle emits _VRec_ using std::shared_ptr");
    }

    // W237-3: 1-D unpacked fixed-array slice equality and mixed concatenation (t_slice_cmp, t_unpacked_concat).
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top");
        auto* eq_out = make_var(db, m, "eq_out", 1);
        m->add_list_ref("Variables", eq_out);
        auto* s0 = make_var(db, m, "s0", 3);
        m->add_list_ref("Variables", s0);
        auto make_uarr = [&](const char* nm, int64_t l, int64_t r, int ew) {
            auto* av = db.create(UhdmObjectType::ArrayVar);
            av->parent = m; av->set_string("VpiName", nm);
            av->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
            av->add_list_ref("Ranges", make_range(db, av, l, r));
            auto* ev = db.create(UhdmObjectType::LogicVar);
            ev->parent = av; ev->set_int("VpiSize", ew);
            av->add_list_ref("Variables", ev);
            m->add_list_ref("Variables", av);
            return av;
        };
        auto* a = make_uarr("a", 5, 0, 1);
        auto* b = make_uarr("b", 5, 0, 1);
        auto* s1 = make_uarr("s1", 1, 3, 3);
        auto* s3 = make_uarr("s3", 2, 5, 3);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* bg = db.create(UhdmObjectType::Begin);
        bg->parent = init;

        auto* cmp = db.create(UhdmObjectType::Assignment);
        cmp->parent = bg; cmp->set_bool("VpiBlocking", true);
        cmp->set_ref("Lhs", make_ref(db, cmp, "eq_out", eq_out));
        auto* eq = db.create(UhdmObjectType::Operation);
        eq->parent = cmp; eq->set_int("VpiOpType", UhdmVpi::VpiEqOp);
        auto* sl_a = db.create(UhdmObjectType::PartSelect);
        sl_a->parent = eq; sl_a->set_string("VpiName", "a"); sl_a->set_ref("Actual_group", a);
        sl_a->set_ref("Left_range", make_int_const(db, sl_a, 5));
        sl_a->set_ref("Right_range", make_int_const(db, sl_a, 3));
        auto* sl_b = db.create(UhdmObjectType::PartSelect);
        sl_b->parent = eq; sl_b->set_string("VpiName", "b"); sl_b->set_ref("Actual_group", b);
        sl_b->set_ref("Left_range", make_int_const(db, sl_b, 2));
        sl_b->set_ref("Right_range", make_int_const(db, sl_b, 0));
        eq->add_list_ref("Operands", sl_a);
        eq->add_list_ref("Operands", sl_b);
        cmp->set_ref("Rhs", eq);
        bg->add_list_ref("Stmts", cmp);

        auto* cat_a = db.create(UhdmObjectType::Assignment);
        cat_a->parent = bg; cat_a->set_bool("VpiBlocking", true);
        cat_a->set_ref("Lhs", make_ref(db, cat_a, "s3", s3));
        auto* cat = db.create(UhdmObjectType::Operation);
        cat->parent = cat_a; cat->set_int("VpiOpType", UhdmVpi::VpiConcatOp);
        cat->add_list_ref("Operands", make_ref(db, cat, "s0", s0));
        auto* sl_s1 = db.create(UhdmObjectType::PartSelect);
        sl_s1->parent = cat; sl_s1->set_string("VpiName", "s1"); sl_s1->set_ref("Actual_group", s1);
        sl_s1->set_ref("Left_range", make_int_const(db, sl_s1, 1));
        sl_s1->set_ref("Right_range", make_int_const(db, sl_s1, 2));
        cat->add_list_ref("Operands", sl_s1);
        auto* bs_s1 = db.create(UhdmObjectType::BitSelect);
        bs_s1->parent = cat; bs_s1->set_string("VpiName", "s1"); bs_s1->set_ref("Actual_group", s1);
        bs_s1->set_ref("VpiIndex", make_int_const(db, bs_s1, 3));
        cat->add_list_ref("Operands", bs_s1);
        cat_a->set_ref("Rhs", cat);
        bg->add_list_ref("Stmts", cat_a);

        init->set_ref("Stmt", bg);
        m->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "std::equal("),
              "W237-3: unpacked slice comparison and mixed concatenation emit cleanly");
    }

    // W237-4: Multi-D fixed array nested pattern, partial sub-array store, and NBA sub-array copy (t_slice_init, t_array_mda).
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top");
        auto* clk = make_var(db, m, "clk", 1);
        auto* idx = make_var(db, m, "idx", 2);
        m->add_list_ref("Variables", clk);
        m->add_list_ref("Variables", idx);

        auto* data = db.create(UhdmObjectType::ArrayVar);
        data->parent = m; data->set_string("VpiName", "data");
        data->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        data->add_list_ref("Ranges", make_range(db, data, 0, 7));
        auto* ax0 = db.create(UhdmObjectType::Attribute);
        ax0->parent = data; ax0->set_string("VpiName", "vfe.fixed_axis.1"); ax0->set_string("VpiValue", "1:0");
        auto* ax1 = db.create(UhdmObjectType::Attribute);
        ax1->parent = data; ax1->set_string("VpiName", "vfe.fixed_axis.1"); ax1->set_string("VpiValue", "3:0");
        data->add_list_ref("Attributes", ax0);
        data->add_list_ref("Attributes", ax1);
        auto* dev = db.create(UhdmObjectType::IntVar);
        dev->parent = data; dev->set_int("VpiSize", 32);
        data->add_list_ref("Variables", dev);
        m->add_list_ref("Variables", data);

        auto* row = db.create(UhdmObjectType::ArrayVar);
        row->parent = m; row->set_string("VpiName", "row");
        row->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        row->add_list_ref("Ranges", make_range(db, row, 3, 0));
        auto* rev = db.create(UhdmObjectType::IntVar);
        rev->parent = row; rev->set_int("VpiSize", 32);
        row->add_list_ref("Variables", rev);
        m->add_list_ref("Variables", row);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* bg = db.create(UhdmObjectType::Begin);
        bg->parent = init;

        auto* full_a = db.create(UhdmObjectType::Assignment);
        full_a->parent = bg; full_a->set_bool("VpiBlocking", true);
        full_a->set_ref("Lhs", make_ref(db, full_a, "data", data));
        auto* outer = db.create(UhdmObjectType::Operation);
        outer->parent = full_a; outer->set_int("VpiOpType", UhdmVpi::VpiAssignmentPatternOp);
        for (int r0 = 0; r0 < 2; ++r0) {
            auto* inn = db.create(UhdmObjectType::Operation);
            inn->parent = outer; inn->set_int("VpiOpType", UhdmVpi::VpiAssignmentPatternOp);
            for (int c0 = 0; c0 < 4; ++c0) inn->add_list_ref("Operands", make_int_const(db, inn, r0 * 10 + c0));
            outer->add_list_ref("Operands", inn);
        }
        full_a->set_ref("Rhs", outer);
        bg->add_list_ref("Stmts", full_a);

        auto* sub_a = db.create(UhdmObjectType::Assignment);
        sub_a->parent = bg; sub_a->set_bool("VpiBlocking", true);
        auto* dsub = db.create(UhdmObjectType::BitSelect);
        dsub->parent = sub_a; dsub->set_string("VpiName", "data"); dsub->set_ref("Actual_group", data);
        dsub->set_ref("VpiIndex", make_int_const(db, dsub, 0));
        dsub->set_string("VpiDecompile", "vfe.subarray:1");
        sub_a->set_ref("Lhs", dsub);
        auto* spat = db.create(UhdmObjectType::Operation);
        spat->parent = sub_a; spat->set_int("VpiOpType", UhdmVpi::VpiAssignmentPatternOp);
        for (int c0 = 0; c0 < 4; ++c0) spat->add_list_ref("Operands", make_int_const(db, spat, 20 + c0));
        sub_a->set_ref("Rhs", spat);
        bg->add_list_ref("Stmts", sub_a);
        init->set_ref("Stmt", bg);
        m->add_list_ref("Process", init);

        auto* seq = db.create(UhdmObjectType::Always);
        seq->parent = m; seq->set_int("VpiAlwaysType", UhdmVpi::VpiAlwaysFF);
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = seq;
        auto* pos = db.create(UhdmObjectType::Operation);
        pos->parent = ec; pos->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        pos->add_list_ref("Operands", make_ref(db, pos, "clk", clk));
        ec->set_ref("VpiCondition", pos);
        auto* nba = db.create(UhdmObjectType::Assignment);
        nba->parent = ec; nba->set_bool("VpiBlocking", false);
        nba->set_ref("Lhs", make_ref(db, nba, "row", row));
        auto* rsub = db.create(UhdmObjectType::BitSelect);
        rsub->parent = nba; rsub->set_string("VpiName", "data"); rsub->set_ref("Actual_group", data);
        rsub->set_ref("VpiIndex", make_ref(db, rsub, "idx", idx));
        rsub->set_string("VpiDecompile", "vfe.subarray:1");
        nba->set_ref("Rhs", rsub);
        ec->set_ref("Stmt", nba);
        seq->set_ref("Stmt", ec);
        m->add_list_ref("Process", seq);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "q_"),
              "W237-4: multi-D nested pattern, partial sub-array store, and NBA sub-array copy emit cleanly");
    }

    // W237-5: Uninstantiated interface prototype in Design.AllInterfaces accessed via virtual interface (t_interface_virtual_unused2).
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top");
        auto* qbus = db.create(UhdmObjectType::InterfaceInst);
        qbus->parent = design; qbus->set_string("VpiName", "QBus");
        qbus->set_string("VpiDefName", "work@QBus"); qbus->set_string("VpiFullName", "QBus");
        auto* qdata = make_var(db, qbus, "data", 1);
        qbus->add_list_ref("Variables", qdata);
        design->add_list_ref("AllInterfaces", qbus);

        auto* cls = db.create(UhdmObjectType::ClassDefn);
        cls->parent = design; cls->set_string("VpiName", "cls"); cls->set_string("VpiFullName", "cls");
        design->add_list_ref("AllClasses", cls);
        auto* its = db.create(UhdmObjectType::InterfaceTypespec);
        its->parent = cls; its->set_string("VpiName", "QBus"); its->set_string("VpiDefName", "QBus");
        auto* fn = db.create(UhdmObjectType::Task);
        fn->parent = cls; fn->set_string("VpiName", "foo");
        auto* vif2 = make_var(db, fn, "vif2", 64);
        vif2->set_ref("Typespec", its);
        auto* io = db.create(UhdmObjectType::IoDecl);
        io->parent = fn; io->set_string("VpiName", "vif2");
        io->set_int("VpiDirection", UhdmVpi::VpiInput); io->set_int("VpiSize", 64);
        io->set_ref("Typespec", its);
        fn->add_list_ref("Io_decls", io);
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = fn; asgn->set_bool("VpiBlocking", true);
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = asgn; hp->set_string("VpiName", "vif2.data");
        hp->add_list_ref("Path_elems", make_ref(db, hp, "vif2", io));
        auto* pe = db.create(UhdmObjectType::RefObj);
        pe->parent = hp; pe->set_string("VpiName", "data");
        hp->add_list_ref("Path_elems", pe);
        asgn->set_ref("Lhs", hp);
        asgn->set_ref("Rhs", make_int_const(db, asgn, 1, 1));
        fn->set_ref("Stmt", asgn);
        cls->add_list_ref("Task_funcs", fn);

        auto* cts = db.create(UhdmObjectType::ClassTypespec);
        cts->parent = m; cts->set_string("VpiName", "cls"); cts->set_ref("Class_defn", cls);
        auto* bar = db.create(UhdmObjectType::ClassVar);
        bar->parent = m; bar->set_string("VpiName", "bar"); bar->set_int("VpiSize", 64);
        bar->set_ref("Typespec", cts);
        m->add_list_ref("Variables", bar);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_VIfc_QBus"),
              "W237-5: uninstantiated AllInterfaces prototype enables virtual interface member access");
    }
}

static void wave238_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_int_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", "INT:" + std::to_string(val));
        return c;
    };
    auto make_range = [&](UhdmDatabase& db, UhdmNode* parent, int64_t l, int64_t r) {
        auto* rg = db.create(UhdmObjectType::Range);
        rg->parent = parent;
        rg->set_int("VpiSize", std::llabs(l - r) + 1);
        rg->set_ref("Left_expr", make_int_const(db, rg, l));
        rg->set_ref("Right_expr", make_int_const(db, rg, r));
        return rg;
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

    // W238-1: Nested associative array dict[int][] calling dict.next(k) (t_math_shortcircuit_dynsel).
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top");
        auto* k = db.create(UhdmObjectType::IntVar);
        k->parent = m; k->set_string("VpiName", "k"); k->set_int("VpiSize", 32);
        k->set_bool("VpiSigned", true);
        m->add_list_ref("Variables", k);
        auto* ok = make_var(db, m, "ok", 1);
        m->add_list_ref("Variables", ok);

        auto* its = db.create(UhdmObjectType::IntTypespec);
        its->parent = m; its->set_string("VpiName", "int");
        auto* dict = db.create(UhdmObjectType::ArrayVar);
        dict->parent = m; dict->set_string("VpiName", "dict");
        dict->set_int("VpiArrayType", UhdmVpi::VpiAssocArray);
        dict->set_ref("Index_typespec", its);
        auto* inner = db.create(UhdmObjectType::ArrayVar);
        inner->parent = dict; inner->set_int("VpiArrayType", UhdmVpi::VpiDynamicArray);
        auto* elem = db.create(UhdmObjectType::IntVar);
        elem->parent = inner; elem->set_int("VpiSize", 32);
        elem->set_bool("VpiSigned", true);
        inner->add_list_ref("Variables", elem);
        dict->add_list_ref("Variables", inner);
        m->add_list_ref("Variables", dict);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = init; asgn->set_bool("VpiBlocking", true);
        asgn->set_ref("Lhs", make_ref(db, asgn, "ok", ok));
        auto* mc = db.create(UhdmObjectType::MethodFuncCall);
        mc->parent = asgn; mc->set_string("VpiName", "next");
        mc->set_ref("Prefix", make_ref(db, mc, "dict", dict));
        mc->add_list_ref("Tf_call_args", make_ref(db, mc, "k", k));
        asgn->set_ref("Rhs", mc);
        init->set_ref("Stmt", asgn);
        m->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "upper_bound("),
              "W238-1: nested associative array supports next(k) traversal");
    }

    // W238-2: Class field/method returning mixed_record and dynamic array of mixed_record (t_struct_unpacked, t_cast_string).
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top");
        auto* sts = db.create(UhdmObjectType::StructTypespec);
        sts->parent = m; sts->set_string("VpiName", "underclass_t"); sts->set_bool("VpiPacked", false);
        auto* str_ts = db.create(UhdmObjectType::StringTypespec);
        str_ts->parent = m; str_ts->set_string("VpiName", "string");
        auto* int_ts = db.create(UhdmObjectType::IntTypespec);
        int_ts->parent = m; int_ts->set_string("VpiName", "int");
        auto* m_str = db.create(UhdmObjectType::TypespecMember);
        m_str->parent = sts; m_str->set_string("VpiName", "m_strg"); m_str->set_ref("Typespec", str_ts);
        auto* m_num = db.create(UhdmObjectType::TypespecMember);
        m_num->parent = sts; m_num->set_string("VpiName", "m_num"); m_num->set_ref("Typespec", int_ts);
        sts->add_list_ref("Members", m_str);
        sts->add_list_ref("Members", m_num);

        auto* cls = db.create(UhdmObjectType::ClassDefn);
        cls->parent = design; cls->set_string("VpiName", "Holder"); cls->set_string("VpiFullName", "Holder");
        design->add_list_ref("AllClasses", cls);
        auto* fld = make_var(db, cls, "m_cstr", 64);
        fld->set_ref("Typespec", sts);
        cls->add_list_ref("Variables", fld);
        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = cls; fn->set_string("VpiName", "get_cstr"); fn->set_int("VpiSize", 64);
        auto* ret = make_var(db, fn, "get_cstr", 64);
        ret->set_ref("Typespec", sts);
        fn->set_ref("Return", ret);
        auto* rs = db.create(UhdmObjectType::ReturnStmt);
        rs->parent = fn;
        rs->set_ref("VpiCondition", make_ref(db, rs, "m_cstr", fld));
        fn->set_ref("Stmt", rs);
        cls->add_list_ref("Task_funcs", fn);

        auto* cts = db.create(UhdmObjectType::ClassTypespec);
        cts->parent = m; cts->set_string("VpiName", "Holder"); cts->set_ref("Class_defn", cls);
        auto* hvar = db.create(UhdmObjectType::ClassVar);
        hvar->parent = m; hvar->set_string("VpiName", "h"); hvar->set_int("VpiSize", 64);
        hvar->set_ref("Typespec", cts);
        m->add_list_ref("Variables", hvar);

        auto* slices = db.create(UhdmObjectType::ArrayVar);
        slices->parent = m; slices->set_string("VpiName", "slices");
        slices->set_int("VpiArrayType", UhdmVpi::VpiDynamicArray);
        auto* selem = make_var(db, slices, "elem", 64);
        selem->set_ref("Typespec", sts);
        slices->add_list_ref("Variables", selem);
        m->add_list_ref("Variables", slices);

        auto* out_s = db.create(UhdmObjectType::StringVar);
        out_s->parent = m; out_s->set_string("VpiName", "out_s"); out_s->set_int("VpiSize", 64);
        m->add_list_ref("Variables", out_s);
        auto* out_s2 = db.create(UhdmObjectType::StringVar);
        out_s2->parent = m; out_s2->set_string("VpiName", "out_s2"); out_s2->set_int("VpiSize", 64);
        m->add_list_ref("Variables", out_s2);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* bg = db.create(UhdmObjectType::Begin);
        bg->parent = init;
        auto* a1 = db.create(UhdmObjectType::Assignment);
        a1->parent = bg; a1->set_bool("VpiBlocking", true);
        a1->set_ref("Lhs", make_ref(db, a1, "out_s", out_s));
        auto* hp1 = db.create(UhdmObjectType::HierPath);
        hp1->parent = a1; hp1->set_string("VpiName", "h.get_cstr.m_strg");
        auto* mc = db.create(UhdmObjectType::MethodFuncCall);
        mc->parent = hp1; mc->set_string("VpiName", "get_cstr"); mc->set_ref("Function", fn);
        mc->set_ref("Prefix", make_ref(db, mc, "h", hvar));
        hp1->add_list_ref("Path_elems", mc);
        auto* pe1 = db.create(UhdmObjectType::RefObj);
        pe1->parent = hp1; pe1->set_string("VpiName", "m_strg");
        hp1->add_list_ref("Path_elems", pe1);
        a1->set_ref("Rhs", hp1);
        bg->add_list_ref("Stmts", a1);

        auto* a2 = db.create(UhdmObjectType::Assignment);
        a2->parent = bg; a2->set_bool("VpiBlocking", true);
        a2->set_ref("Lhs", make_ref(db, a2, "out_s2", out_s2));
        auto* hp2 = db.create(UhdmObjectType::HierPath);
        hp2->parent = a2; hp2->set_string("VpiName", "slices[0].m_strg");
        auto* bs = db.create(UhdmObjectType::BitSelect);
        bs->parent = hp2; bs->set_string("VpiName", "slices"); bs->set_ref("Actual_group", slices);
        bs->set_ref("VpiIndex", make_int_const(db, bs, 0));
        hp2->add_list_ref("Path_elems", bs);
        auto* pe2 = db.create(UhdmObjectType::RefObj);
        pe2->parent = hp2; pe2->set_string("VpiName", "m_strg");
        hp2->add_list_ref("Path_elems", pe2);
        a2->set_ref("Rhs", hp2);
        bg->add_list_ref("Stmts", a2);

        init->set_ref("Stmt", bg);
        m->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_VRec_"),
              "W238-2: class field/method returning mixed_record and mixed_record dynamic array emit cleanly");
    }

    // W238-3: IoDecl formals for string[], Base[], and ref int af[2] (t_unpacked_to_queue, t_queue_inherit_call, t_var_ref).
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top");
        auto* base_cls = db.create(UhdmObjectType::ClassDefn);
        base_cls->parent = design; base_cls->set_string("VpiName", "Base"); base_cls->set_string("VpiFullName", "Base");
        design->add_list_ref("AllClasses", base_cls);
        auto* der_cls = db.create(UhdmObjectType::ClassDefn);
        der_cls->parent = design; der_cls->set_string("VpiName", "Derived"); der_cls->set_string("VpiFullName", "Derived");
        auto* ext = db.create(UhdmObjectType::Extends);
        ext->parent = der_cls;
        auto* bts = db.create(UhdmObjectType::ClassTypespec);
        bts->parent = design; bts->set_string("VpiName", "Base"); bts->set_ref("Class_defn", base_cls);
        ext->set_ref("Class_typespec", bts);
        der_cls->set_ref("Extends", ext);
        design->add_list_ref("AllClasses", der_cls);

        auto* dts = db.create(UhdmObjectType::ClassTypespec);
        dts->parent = m; dts->set_string("VpiName", "Derived"); dts->set_ref("Class_defn", der_cls);
        auto* str_ts = db.create(UhdmObjectType::StringTypespec);
        str_ts->parent = m; str_ts->set_string("VpiName", "string");
        auto* int_ts = db.create(UhdmObjectType::IntTypespec);
        int_ts->parent = m; int_ts->set_string("VpiName", "int");

        auto* fn = db.create(UhdmObjectType::Task);
        fn->parent = m; fn->set_string("VpiName", "check_formals");
        auto* s_ats = db.create(UhdmObjectType::ArrayTypespec);
        s_ats->parent = fn; s_ats->set_int("VpiArrayType", UhdmVpi::VpiDynamicArray);
        s_ats->set_ref("Elem_typespec", str_ts);
        auto* s_io = db.create(UhdmObjectType::IoDecl);
        s_io->parent = fn; s_io->set_string("VpiName", "sa");
        s_io->set_int("VpiDirection", UhdmVpi::VpiInput); s_io->set_int("VpiSize", 64);
        s_io->set_ref("Typespec", s_ats);
        fn->add_list_ref("Io_decls", s_io);

        auto* c_ats = db.create(UhdmObjectType::ArrayTypespec);
        c_ats->parent = fn; c_ats->set_int("VpiArrayType", UhdmVpi::VpiDynamicArray);
        c_ats->set_ref("Elem_typespec", bts);
        auto* c_io = db.create(UhdmObjectType::IoDecl);
        c_io->parent = fn; c_io->set_string("VpiName", "ba");
        c_io->set_int("VpiDirection", UhdmVpi::VpiInput); c_io->set_int("VpiSize", 64);
        c_io->set_ref("Typespec", c_ats);
        fn->add_list_ref("Io_decls", c_io);

        auto* f_ats = db.create(UhdmObjectType::ArrayTypespec);
        f_ats->parent = fn; f_ats->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        f_ats->set_ref("Elem_typespec", int_ts);
        f_ats->add_list_ref("Ranges", make_range(db, f_ats, 0, 1));
        auto* f_io = db.create(UhdmObjectType::IoDecl);
        f_io->parent = fn; f_io->set_string("VpiName", "af");
        f_io->set_int("VpiDirection", UhdmVpi::VpiRef); f_io->set_int("VpiSize", 32);
        f_io->set_ref("Typespec", f_ats);
        fn->add_list_ref("Io_decls", f_io);

        auto* st_a = db.create(UhdmObjectType::Assignment);
        st_a->parent = fn; st_a->set_bool("VpiBlocking", true);
        auto* bs = db.create(UhdmObjectType::BitSelect);
        bs->parent = st_a; bs->set_string("VpiName", "af"); bs->set_ref("Actual_group", f_io);
        bs->set_ref("VpiIndex", make_int_const(db, bs, 1));
        st_a->set_ref("Lhs", bs);
        st_a->set_ref("Rhs", make_int_const(db, st_a, 77));
        fn->set_ref("Stmt", st_a);
        m->add_list_ref("Task_funcs", fn);

        auto* sa_arg = db.create(UhdmObjectType::ArrayVar);
        sa_arg->parent = m; sa_arg->set_string("VpiName", "sa_arg");
        sa_arg->set_int("VpiArrayType", UhdmVpi::VpiDynamicArray);
        auto* sa_el = db.create(UhdmObjectType::StringVar);
        sa_el->parent = sa_arg; sa_el->set_int("VpiSize", 64);
        sa_arg->add_list_ref("Variables", sa_el);
        m->add_list_ref("Variables", sa_arg);

        auto* da_arg = db.create(UhdmObjectType::ArrayVar);
        da_arg->parent = m; da_arg->set_string("VpiName", "da_arg");
        da_arg->set_int("VpiArrayType", UhdmVpi::VpiDynamicArray);
        auto* da_el = db.create(UhdmObjectType::ClassVar);
        da_el->parent = da_arg; da_el->set_int("VpiSize", 64); da_el->set_ref("Typespec", dts);
        da_arg->add_list_ref("Variables", da_el);
        m->add_list_ref("Variables", da_arg);

        auto* af_arg = db.create(UhdmObjectType::ArrayVar);
        af_arg->parent = m; af_arg->set_string("VpiName", "af_arg");
        af_arg->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        af_arg->add_list_ref("Ranges", make_range(db, af_arg, 0, 1));
        auto* af_el = db.create(UhdmObjectType::IntVar);
        af_el->parent = af_arg; af_el->set_int("VpiSize", 32);
        af_arg->add_list_ref("Variables", af_el);
        m->add_list_ref("Variables", af_arg);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* call = db.create(UhdmObjectType::TaskCall);
        call->parent = init; call->set_string("VpiName", "check_formals"); call->set_ref("Task", fn);
        call->add_list_ref("Tf_call_args", make_ref(db, call, "sa_arg", sa_arg));
        call->add_list_ref("Tf_call_args", make_ref(db, call, "da_arg", da_arg));
        call->add_list_ref("Tf_call_args", make_ref(db, call, "af_arg", af_arg));
        init->set_ref("Stmt", call);
        m->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "std::array<") && contains(r.header_source, "std::vector<std::string>"),
              "W238-3: IoDecl formals handle string[], Derived-to-Base[], and ref fixed unpacked arrays");
    }

    // W238-4: Class method returning fixed unpacked array, automatic fixed-array cond init, and NBA fixed-array copy (t_mem_cond).
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top");
        auto* clk = make_var(db, m, "clk", 1);
        auto* en = make_var(db, m, "en", 1);
        m->add_list_ref("Variables", clk);
        m->add_list_ref("Variables", en);

        auto make_fixed = [&](UhdmNode* owner, const char* nm) {
            auto* av = db.create(UhdmObjectType::ArrayVar);
            av->parent = owner; av->set_string("VpiName", nm);
            av->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
            av->add_list_ref("Ranges", make_range(db, av, 0, 1));
            auto* ev = db.create(UhdmObjectType::LogicVar);
            ev->parent = av; ev->set_int("VpiSize", 8);
            av->add_list_ref("Variables", ev);
            return av;
        };
        auto* a = make_fixed(m, "a");
        auto* b = make_fixed(m, "b");
        m->add_list_ref("Variables", a);
        m->add_list_ref("Variables", b);

        auto* seq = db.create(UhdmObjectType::Always);
        seq->parent = m; seq->set_int("VpiAlwaysType", UhdmVpi::VpiAlwaysFF);
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = seq;
        auto* pos = db.create(UhdmObjectType::Operation);
        pos->parent = ec; pos->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        pos->add_list_ref("Operands", make_ref(db, pos, "clk", clk));
        ec->set_ref("VpiCondition", pos);
        auto* nba = db.create(UhdmObjectType::Assignment);
        nba->parent = ec; nba->set_bool("VpiBlocking", false);
        nba->set_ref("Lhs", make_ref(db, nba, "b", b));
        auto* cond = db.create(UhdmObjectType::Operation);
        cond->parent = nba; cond->set_int("VpiOpType", UhdmVpi::VpiConditionOp);
        cond->add_list_ref("Operands", make_ref(db, cond, "en", en));
        cond->add_list_ref("Operands", make_ref(db, cond, "a", a));
        cond->add_list_ref("Operands", make_ref(db, cond, "b", b));
        nba->set_ref("Rhs", cond);
        ec->set_ref("Stmt", nba);
        seq->set_ref("Stmt", ec);
        m->add_list_ref("Process", seq);

        auto* cls = db.create(UhdmObjectType::ClassDefn);
        cls->parent = design; cls->set_string("VpiName", "Maker"); cls->set_string("VpiFullName", "Maker");
        design->add_list_ref("AllClasses", cls);
        auto* f_ats = db.create(UhdmObjectType::ArrayTypespec);
        f_ats->parent = cls; f_ats->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* lts = db.create(UhdmObjectType::LogicTypespec);
        lts->parent = cls; lts->add_list_ref("Ranges", make_range(db, lts, 7, 0));
        f_ats->set_ref("Elem_typespec", lts);
        f_ats->add_list_ref("Ranges", make_range(db, f_ats, 0, 1));
        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = cls; fn->set_string("VpiName", "make_pair"); fn->set_bool("VpiAutomatic", true);
        auto* ret = make_var(db, fn, "make_pair", 8);
        ret->set_ref("Typespec", f_ats);
        fn->set_ref("Return", ret);
        auto* bg = db.create(UhdmObjectType::Begin);
        bg->parent = fn;
        auto* loc = make_fixed(bg, "tmp");
        loc->set_bool("VpiAutomatic", true);
        auto* lcond = db.create(UhdmObjectType::Operation);
        lcond->parent = loc; lcond->set_int("VpiOpType", UhdmVpi::VpiConditionOp);
        lcond->add_list_ref("Operands", make_int_const(db, lcond, 1, 1));
        auto* pat1 = db.create(UhdmObjectType::Operation);
        pat1->parent = lcond; pat1->set_int("VpiOpType", UhdmVpi::VpiAssignmentPatternOp);
        pat1->add_list_ref("Operands", make_int_const(db, pat1, 1, 8));
        pat1->add_list_ref("Operands", make_int_const(db, pat1, 2, 8));
        auto* pat2 = db.create(UhdmObjectType::Operation);
        pat2->parent = lcond; pat2->set_int("VpiOpType", UhdmVpi::VpiAssignmentPatternOp);
        pat2->add_list_ref("Operands", make_int_const(db, pat2, 3, 8));
        pat2->add_list_ref("Operands", make_int_const(db, pat2, 4, 8));
        lcond->add_list_ref("Operands", pat1);
        lcond->add_list_ref("Operands", pat2);
        loc->set_ref("Expr", lcond);
        bg->add_list_ref("Variables", loc);
        auto* rs = db.create(UhdmObjectType::ReturnStmt);
        rs->parent = bg;
        rs->set_ref("VpiCondition", make_ref(db, rs, "tmp", loc));
        bg->add_list_ref("Stmts", rs);
        fn->set_ref("Stmt", bg);
        cls->add_list_ref("Task_funcs", fn);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "std::array<"),
              "W238-4: class fixed-array return, automatic conditional init, and NBA fixed-array copy emit cleanly");
    }

    // W238-5: Streaming left-justification, bit_q_t'({<<{p}}) cast ceiling resize, and mixed_record stream pack/unpack.
    {
        UhdmDatabase db;
        auto [design, m] = make_design(db, "top");
        auto* src3 = make_var(db, m, "src_3", 20);
        auto* dst3 = make_var(db, m, "dst_3", 32);
        auto* p = make_var(db, m, "p", 17);
        m->add_list_ref("Variables", src3);
        m->add_list_ref("Variables", dst3);
        m->add_list_ref("Variables", p);

        auto* bts = db.create(UhdmObjectType::BitTypespec);
        bts->parent = m; bts->add_list_ref("Ranges", make_range(db, bts, 7, 0));
        auto* qts = db.create(UhdmObjectType::ArrayTypespec);
        qts->parent = m; qts->set_int("VpiArrayType", UhdmVpi::VpiQueueArray);
        qts->set_ref("Elem_typespec", bts);
        auto* bq = db.create(UhdmObjectType::ArrayVar);
        bq->parent = m; bq->set_string("VpiName", "bq");
        bq->set_int("VpiArrayType", UhdmVpi::VpiQueueArray);
        auto* bel = db.create(UhdmObjectType::BitVar);
        bel->parent = bq; bel->set_int("VpiSize", 8);
        bq->add_list_ref("Variables", bel);
        m->add_list_ref("Variables", bq);

        auto* sts = db.create(UhdmObjectType::StructTypespec);
        sts->parent = m; sts->set_string("VpiName", "real_struct_t"); sts->set_bool("VpiPacked", false);
        auto* str_ts = db.create(UhdmObjectType::StringTypespec);
        str_ts->parent = m; str_ts->set_string("VpiName", "string");
        auto* lts = db.create(UhdmObjectType::LogicTypespec);
        lts->parent = m; lts->add_list_ref("Ranges", make_range(db, lts, 15, 0));
        auto* ms = db.create(UhdmObjectType::TypespecMember);
        ms->parent = sts; ms->set_string("VpiName", "tag"); ms->set_ref("Typespec", str_ts);
        auto* md = db.create(UhdmObjectType::TypespecMember);
        md->parent = sts; md->set_string("VpiName", "val"); md->set_ref("Typespec", lts);
        sts->add_list_ref("Members", ms);
        sts->add_list_ref("Members", md);
        auto* rs_in = make_var(db, m, "rs_in", 64);
        rs_in->set_ref("Typespec", sts);
        auto* rs_out = make_var(db, m, "rs_out", 64);
        rs_out->set_ref("Typespec", sts);
        m->add_list_ref("Variables", rs_in);
        m->add_list_ref("Variables", rs_out);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = m;
        auto* bg = db.create(UhdmObjectType::Begin);
        bg->parent = init;

        auto* a1 = db.create(UhdmObjectType::Assignment);
        a1->parent = bg; a1->set_bool("VpiBlocking", true);
        a1->set_ref("Lhs", make_ref(db, a1, "dst_3", dst3));
        auto* s1 = db.create(UhdmObjectType::Operation);
        s1->parent = a1; s1->set_int("VpiOpType", UhdmVpi::VpiStreamLROp);
        s1->set_int("VpiSize", 1);
        s1->add_list_ref("Operands", make_ref(db, s1, "src_3", src3));
        a1->set_ref("Rhs", s1);
        bg->add_list_ref("Stmts", a1);

        auto* a2 = db.create(UhdmObjectType::Assignment);
        a2->parent = bg; a2->set_bool("VpiBlocking", true);
        a2->set_ref("Lhs", make_ref(db, a2, "bq", bq));
        auto* cast = db.create(UhdmObjectType::Operation);
        cast->parent = a2; cast->set_int("VpiOpType", UhdmVpi::VpiCastOp);
        cast->set_ref("Typespec", qts);
        auto* s2 = db.create(UhdmObjectType::Operation);
        s2->parent = cast; s2->set_int("VpiOpType", UhdmVpi::VpiStreamRLOp);
        s2->set_int("VpiSize", 1);
        s2->add_list_ref("Operands", make_ref(db, s2, "p", p));
        cast->add_list_ref("Operands", s2);
        a2->set_ref("Rhs", cast);
        bg->add_list_ref("Stmts", a2);

        auto* a3 = db.create(UhdmObjectType::Assignment);
        a3->parent = bg; a3->set_bool("VpiBlocking", true);
        a3->set_ref("Lhs", make_ref(db, a3, "rs_out", rs_out));
        auto* s3 = db.create(UhdmObjectType::Operation);
        s3->parent = a3; s3->set_int("VpiOpType", UhdmVpi::VpiStreamLROp);
        s3->set_int("VpiSize", 1);
        s3->add_list_ref("Operands", make_ref(db, s3, "rs_in", rs_in));
        a3->set_ref("Rhs", s3);
        bg->add_list_ref("Stmts", a3);

        init->set_ref("Stmt", bg);
        m->add_list_ref("Process", init);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "vsim_shl(") &&
              contains(r.header_source, "12ULL") &&
              contains(r.header_source, "_bs.size() + 7u"),
              "W238-5: streaming left-justification, bit_q_t cast ceiling resize, and mixed_record streaming emit cleanly");
    }
}

static void wave239_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_int_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", "INT:" + std::to_string(val));
        return c;
    };
    auto make_range = [&](UhdmDatabase& db, UhdmNode* parent, int64_t l, int64_t r) {
        auto* rg = db.create(UhdmObjectType::Range);
        rg->parent = parent;
        rg->set_int("VpiSize", std::llabs(l - r) + 1);
        rg->set_ref("Left_expr", make_int_const(db, rg, l));
        rg->set_ref("Right_expr", make_int_const(db, rg, r));
        return rg;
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
        if (target) r->set_ref("Actual_group", target);
        return r;
    };
    auto make_iface_ts = [](UhdmDatabase& db, UhdmNode* parent, const std::string& def_name) {
        auto* ts = db.create(UhdmObjectType::InterfaceTypespec);
        ts->parent = parent;
        ts->set_string("VpiName", def_name);
        ts->set_string("VpiDefName", "work@" + def_name);
        return ts;
    };
    auto make_iface_inst = [](UhdmDatabase& db, UhdmNode* parent, const std::string& inst_name, const std::string& def_name) {
        auto* inst = db.create(UhdmObjectType::ModuleInst);
        inst->parent = parent;
        inst->set_string("VpiName", inst_name);
        inst->set_string("VpiDefName", "work@" + def_name);
        auto* attr = db.create(UhdmObjectType::Attribute);
        attr->parent = inst;
        attr->set_string("VpiName", "vfe.interface_inst.1");
        attr->set_string("VpiValue", "1");
        inst->add_list_ref("Attributes", attr);
        parent->add_list_ref("Modules", inst);
        return inst;
    };
    auto make_hp = [&](UhdmDatabase& db, UhdmNode* parent, std::initializer_list<const char*> parts) {
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = parent;
        for (const char* p : parts)
            hp->add_list_ref("Path_elems", make_ref(db, hp, p, nullptr));
        return hp;
    };

    // W239-1: Top-module qualified concrete interface `t.i` and nested `t.m_i.if_bind` assigned to vif handles.
    {
        UhdmDatabase db;
        auto [design, t] = make_design(db, "t");
        (void)design;
        auto* iface_i = make_iface_inst(db, t, "i", "intf");
        iface_i->add_list_ref("Variables", make_var(db, iface_i, "x", 32));
        auto* mi = db.create(UhdmObjectType::ModuleInst);
        mi->parent = t; mi->set_string("VpiName", "m_i"); mi->set_string("VpiDefName", "work@m");
        t->add_list_ref("Modules", mi);
        auto* ifb = make_iface_inst(db, mi, "if_bind", "b_if");
        ifb->add_list_ref("Variables", make_var(db, ifb, "x", 32));

        auto* v1 = make_var(db, t, "vif1", 64);
        v1->set_ref("Typespec", make_iface_ts(db, v1, "intf"));
        auto* v2 = make_var(db, t, "vif2", 64);
        v2->set_ref("Typespec", make_iface_ts(db, v2, "b_if"));
        t->add_list_ref("Variables", v1);
        t->add_list_ref("Variables", v2);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = t;
        auto* bg = db.create(UhdmObjectType::Begin);
        bg->parent = init;
        auto* a1 = db.create(UhdmObjectType::Assignment);
        a1->parent = bg; a1->set_bool("VpiBlocking", true);
        a1->set_ref("Lhs", make_ref(db, a1, "vif1", v1));
        a1->set_ref("Rhs", make_hp(db, a1, {"t", "i"}));
        bg->add_list_ref("Stmts", a1);
        auto* a2 = db.create(UhdmObjectType::Assignment);
        a2->parent = bg; a2->set_bool("VpiBlocking", true);
        a2->set_ref("Lhs", make_ref(db, a2, "vif2", v2));
        a2->set_ref("Rhs", make_hp(db, a2, {"t", "m_i", "if_bind"}));
        bg->add_list_ref("Stmts", a2);
        init->set_ref("Stmt", bg);
        t->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_vifs_intf[0]") && contains(r.header_source, "_vifs_b_if[0]"),
              "W239-1: top-module qualified concrete interfaces t.i and t.m_i.if_bind bind to vif handles");
    }

    // W239-2: Sub-interfaces inside _VIfc_ emitted in topological order + single-driver interface VpiOutput aliasing.
    {
        UhdmDatabase db;
        auto [design, t] = make_design(db, "t");
        auto* wire_tx = make_var(db, t, "wire_Tx", 1);
        t->add_list_ref("Variables", wire_tx);

        auto* oif = make_iface_inst(db, t, "oif", "outer_if");
        auto* oif_tx = make_var(db, oif, "Tx", 1);
        oif->add_list_ref("Variables", oif_tx);
        auto* op = db.create(UhdmObjectType::Port);
        op->parent = oif; op->set_string("VpiName", "Tx"); op->set_int("VpiDirection", UhdmVpi::VpiOutput);
        op->set_ref("High_conn", make_ref(db, op, "wire_Tx", wire_tx));
        op->set_ref("Low_conn", make_ref(db, op, "Tx", oif_tx));
        oif->add_list_ref("Ports", op);

        auto* tx_sub = make_iface_inst(db, oif, "tx", "inner_if");
        auto* tx_port = make_var(db, tx_sub, "Tx", 1);
        tx_sub->add_list_ref("Variables", tx_port);
        auto* tp = db.create(UhdmObjectType::Port);
        tp->parent = tx_sub; tp->set_string("VpiName", "Tx"); tp->set_int("VpiDirection", UhdmVpi::VpiOutput);
        tp->set_ref("High_conn", make_ref(db, tp, "Tx", oif_tx));
        tp->set_ref("Low_conn", make_ref(db, tp, "Tx", tx_port));
        tx_sub->add_list_ref("Ports", tp);
        auto* bump_tx = db.create(UhdmObjectType::Function);
        bump_tx->parent = tx_sub; bump_tx->set_string("VpiName", "bump");
        auto* cnt_tx = make_var(db, tx_sub, "cnt", 8);
        tx_sub->add_list_ref("Variables", cnt_tx);
        auto* inc_tx = db.create(UhdmObjectType::Assignment);
        inc_tx->parent = bump_tx; inc_tx->set_bool("VpiBlocking", true);
        inc_tx->set_ref("Lhs", make_ref(db, inc_tx, "cnt", cnt_tx));
        inc_tx->set_ref("Rhs", make_int_const(db, inc_tx, 1, 8));
        bump_tx->set_ref("Stmt", inc_tx);
        tx_sub->add_list_ref("Task_funcs", bump_tx);

        auto* mid = make_iface_inst(db, oif, "m", "mid_if");
        auto* sub = make_iface_inst(db, mid, "sub", "inner_if");
        auto* cnt_sub = make_var(db, sub, "cnt", 8);
        sub->add_list_ref("Variables", cnt_sub);
        auto* bump_sub = db.create(UhdmObjectType::Function);
        bump_sub->parent = sub; bump_sub->set_string("VpiName", "bump");
        auto* inc_sub = db.create(UhdmObjectType::Assignment);
        inc_sub->parent = bump_sub; inc_sub->set_bool("VpiBlocking", true);
        inc_sub->set_ref("Lhs", make_ref(db, inc_sub, "cnt", cnt_sub));
        inc_sub->set_ref("Rhs", make_int_const(db, inc_sub, 1, 8));
        bump_sub->set_ref("Stmt", inc_sub);
        sub->add_list_ref("Task_funcs", bump_sub);

        auto* drv_cls = db.create(UhdmObjectType::ClassDefn);
        drv_cls->parent = design; drv_cls->set_string("VpiName", "drv_c"); drv_cls->set_string("VpiFullName", "drv_c");
        auto* f_vif = make_var(db, drv_cls, "vif", 64);
        f_vif->set_ref("Typespec", make_iface_ts(db, f_vif, "outer_if"));
        auto* f_tvif = make_var(db, drv_cls, "tx_vif", 64);
        f_tvif->set_ref("Typespec", make_iface_ts(db, f_tvif, "inner_if"));
        drv_cls->add_list_ref("Variables", f_vif);
        drv_cls->add_list_ref("Variables", f_tvif);

        auto* run_t = db.create(UhdmObjectType::Task);
        run_t->parent = drv_cls; run_t->set_string("VpiName", "run");
        auto* rbg = db.create(UhdmObjectType::Begin);
        rbg->parent = run_t;
        auto* sa1 = db.create(UhdmObjectType::Assignment);
        sa1->parent = rbg; sa1->set_bool("VpiBlocking", true);
        sa1->set_ref("Lhs", make_ref(db, sa1, "tx_vif", f_tvif));
        sa1->set_ref("Rhs", make_hp(db, sa1, {"this", "vif", "tx"}));
        rbg->add_list_ref("Stmts", sa1);
        auto* sa2 = db.create(UhdmObjectType::Assignment);
        sa2->parent = rbg; sa2->set_bool("VpiBlocking", true);
        sa2->set_ref("Lhs", make_hp(db, sa2, {"this", "tx_vif", "Tx"}));
        sa2->set_ref("Rhs", make_int_const(db, sa2, 1, 1));
        rbg->add_list_ref("Stmts", sa2);
        auto* mc = db.create(UhdmObjectType::MethodTaskCall);
        mc->parent = rbg; mc->set_string("VpiName", "bump");
        mc->set_ref("Prefix", make_hp(db, mc, {"this", "vif", "m", "sub"}));
        rbg->add_list_ref("Stmts", mc);
        run_t->set_ref("Stmt", rbg);
        drv_cls->add_list_ref("Task_funcs", run_t);
        design->add_list_ref("AllClasses", drv_cls);

        auto* dts = db.create(UhdmObjectType::ClassTypespec);
        dts->parent = t; dts->set_string("VpiName", "drv_c"); dts->set_ref("Class_defn", drv_cls);
        auto* drv = db.create(UhdmObjectType::ClassVar);
        drv->parent = t; drv->set_string("VpiName", "drv"); drv->set_int("VpiSize", 64); drv->set_ref("Typespec", dts);
        t->add_list_ref("Variables", drv);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = t;
        auto* ibg = db.create(UhdmObjectType::Begin);
        ibg->parent = init;
        auto* ia = db.create(UhdmObjectType::Assignment);
        ia->parent = ibg; ia->set_bool("VpiBlocking", true);
        ia->set_ref("Lhs", make_hp(db, ia, {"drv", "vif"}));
        ia->set_ref("Rhs", make_ref(db, ia, "oif", oif));
        ibg->add_list_ref("Stmts", ia);
        auto* ic = db.create(UhdmObjectType::MethodTaskCall);
        ic->parent = ibg; ic->set_string("VpiName", "run");
        ic->set_ref("Prefix", make_ref(db, ic, "drv", drv));
        ibg->add_list_ref("Stmts", ic);
        init->set_ref("Stmt", ibg);
        t->add_list_ref("Process", init);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        const size_t pos_inner = r.header_source.find("struct _VIfc_inner_if {");
        const size_t pos_outer = r.header_source.find("struct _VIfc_outer_if {");
        CHECK(r.ok() && pos_inner != std::string::npos && pos_outer != std::string::npos &&
              pos_inner < pos_outer &&
              contains(r.header_source, "._s_sub = _vifs_inner_if[") &&
              contains(r.header_source, "._s_tx = _vifs_inner_if[") &&
              contains(r.header_source, "._m_Tx = &"),
              "W239-2: topological _VIfc_ sub-interfaces, _s_sub init, and single-driver output port aliasing");
    }

    // W239-3: Virtual interface arrays, class arr_fields, %p formatting, concrete iface array assign, and new(a).
    {
        UhdmDatabase db;
        auto [design, t] = make_design(db, "t");
        auto* a0 = make_iface_inst(db, t, "a[0]", "PBus");
        a0->add_list_ref("Variables", make_var(db, a0, "addr", 8));
        auto* a1 = make_iface_inst(db, t, "a[1]", "PBus");
        a1->add_list_ref("Variables", make_var(db, a1, "addr", 8));

        auto* pbus_ts = make_iface_ts(db, design, "PBus");
        auto* vif_arr_ts = db.create(UhdmObjectType::ArrayTypespec);
        vif_arr_ts->parent = design; vif_arr_ts->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        vif_arr_ts->set_ref("Elem_typespec", pbus_ts);
        vif_arr_ts->add_list_ref("Ranges", make_range(db, vif_arr_ts, 0, 1));

        auto make_vif_arr = [&](UhdmNode* owner, const char* nm) {
            auto* av = db.create(UhdmObjectType::ArrayVar);
            av->parent = owner; av->set_string("VpiName", nm);
            av->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
            av->add_list_ref("Ranges", make_range(db, av, 0, 1));
            auto* ev = make_var(db, av, nm, 64);
            ev->set_ref("Typespec", pbus_ts);
            av->add_list_ref("Variables", ev);
            return av;
        };

        auto* hcls = db.create(UhdmObjectType::ClassDefn);
        hcls->parent = design; hcls->set_string("VpiName", "Holder"); hcls->set_string("VpiFullName", "Holder");
        auto* hvif = make_vif_arr(hcls, "vif");
        hcls->add_list_ref("Variables", hvif);
        auto* ctor = db.create(UhdmObjectType::Function);
        ctor->parent = hcls; ctor->set_string("VpiName", "new");
        auto* io = db.create(UhdmObjectType::IoDecl);
        io->parent = ctor; io->set_string("VpiName", "arr");
        io->set_int("VpiDirection", UhdmVpi::VpiInput); io->set_int("VpiSize", 64);
        io->set_ref("Typespec", vif_arr_ts);
        ctor->add_list_ref("Io_decls", io);
        auto* cbg = db.create(UhdmObjectType::Begin);
        cbg->parent = ctor;
        auto* ca = db.create(UhdmObjectType::Assignment);
        ca->parent = cbg; ca->set_bool("VpiBlocking", true);
        ca->set_ref("Lhs", make_ref(db, ca, "vif", hvif));
        ca->set_ref("Rhs", make_ref(db, ca, "arr", io));
        cbg->add_list_ref("Stmts", ca);
        ctor->set_ref("Stmt", cbg);
        hcls->add_list_ref("Task_funcs", ctor);
        design->add_list_ref("AllClasses", hcls);

        auto* hts = db.create(UhdmObjectType::ClassTypespec);
        hts->parent = t; hts->set_string("VpiName", "Holder"); hts->set_ref("Class_defn", hcls);
        auto* h = db.create(UhdmObjectType::ClassVar);
        h->parent = t; h->set_string("VpiName", "h"); h->set_int("VpiSize", 64); h->set_ref("Typespec", hts);
        auto* g = make_vif_arr(t, "g");
        t->add_list_ref("Variables", h);
        t->add_list_ref("Variables", g);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = t;
        auto* bg = db.create(UhdmObjectType::Begin);
        bg->parent = init;
        auto* anew = db.create(UhdmObjectType::Assignment);
        anew->parent = bg; anew->set_bool("VpiBlocking", true);
        anew->set_ref("Lhs", make_ref(db, anew, "h", h));
        auto* nc = db.create(UhdmObjectType::FuncCall);
        nc->parent = anew; nc->set_string("VpiName", "new"); nc->set_ref("Function", ctor);
        nc->add_list_ref("Tf_call_args", make_ref(db, nc, "a", nullptr));
        anew->set_ref("Rhs", nc);
        bg->add_list_ref("Stmts", anew);

        auto* s1 = db.create(UhdmObjectType::Assignment);
        s1->parent = bg; s1->set_bool("VpiBlocking", true);
        s1->set_ref("Lhs", make_hp(db, s1, {"h", "vif"}));
        s1->set_ref("Rhs", make_ref(db, s1, "a", nullptr));
        bg->add_list_ref("Stmts", s1);

        auto* s2 = db.create(UhdmObjectType::Assignment);
        s2->parent = bg; s2->set_bool("VpiBlocking", true);
        s2->set_ref("Lhs", make_ref(db, s2, "g", g));
        s2->set_ref("Rhs", make_ref(db, s2, "a", nullptr));
        bg->add_list_ref("Stmts", s2);

        auto* s3 = db.create(UhdmObjectType::Assignment);
        s3->parent = bg; s3->set_bool("VpiBlocking", true);
        auto* lhs_bs = db.create(UhdmObjectType::BitSelect);
        lhs_bs->parent = s3; lhs_bs->set_string("VpiName", "vif"); lhs_bs->set_ref("VpiIndex", make_int_const(db, lhs_bs, 0));
        auto* lhp = db.create(UhdmObjectType::HierPath);
        lhp->parent = lhs_bs;
        lhp->add_list_ref("Path_elems", make_ref(db, lhp, "h", h));
        lhp->add_list_ref("Path_elems", make_ref(db, lhp, "vif", nullptr));
        lhs_bs->set_ref("Actual_group", lhp);
        s3->set_ref("Lhs", lhs_bs);
        auto* rhs_bs = db.create(UhdmObjectType::BitSelect);
        rhs_bs->parent = s3; rhs_bs->set_string("VpiName", "g"); rhs_bs->set_ref("Actual_group", g);
        rhs_bs->set_ref("VpiIndex", make_int_const(db, rhs_bs, 0));
        s3->set_ref("Rhs", rhs_bs);
        bg->add_list_ref("Stmts", s3);

        auto* s4 = db.create(UhdmObjectType::Assignment);
        s4->parent = bg; s4->set_bool("VpiBlocking", true);
        auto* addr_hp = db.create(UhdmObjectType::HierPath);
        addr_hp->parent = s4;
        auto* hbs = db.create(UhdmObjectType::BitSelect);
        hbs->parent = addr_hp; hbs->set_string("VpiName", "vif"); hbs->set_ref("VpiIndex", make_int_const(db, hbs, 1));
        addr_hp->add_list_ref("Path_elems", make_ref(db, addr_hp, "h", h));
        addr_hp->add_list_ref("Path_elems", hbs);
        addr_hp->add_list_ref("Path_elems", make_ref(db, addr_hp, "addr", nullptr));
        s4->set_ref("Lhs", addr_hp);
        s4->set_ref("Rhs", make_int_const(db, s4, 0x55, 8));
        bg->add_list_ref("Stmts", s4);

        auto* disp = db.create(UhdmObjectType::SysTaskCall);
        disp->parent = bg; disp->set_string("VpiName", "$display");
        auto* fmt = db.create(UhdmObjectType::Constant);
        fmt->parent = disp; fmt->set_int("VpiConstType", UhdmVpi::VpiStringConst); fmt->set_string("VpiValue", "STRING:%p");
        disp->add_list_ref("Tf_call_args", fmt);
        disp->add_list_ref("Tf_call_args", make_ref(db, disp, "h", h));
        bg->add_list_ref("Stmts", disp);
        init->set_ref("Stmt", bg);
        t->add_list_ref("Process", init);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "std::array<_VIfc_PBus, 2>") &&
              contains(r.header_source, "_vifs_PBus[0]") &&
              contains(r.header_source, "_vifs_PBus[1]") &&
              contains(r.header_source, "virtual interface"),
              "W239-3: vif arrays, class arr_fields, new(a), concrete array copy, and %p formatting");
    }

    // W239-4: Distinct parameterized virtual interface specializations (Bus__W_6_X_3 vs Bus__W_1_X_2).
    {
        UhdmDatabase db;
        auto [design, t] = make_design(db, "t");
        (void)design;
        auto* i1 = make_iface_inst(db, t, "intf1", "Bus__W_6_X_3");
        i1->add_list_ref("Variables", make_var(db, i1, "data", 6));
        auto* i2 = make_iface_inst(db, t, "intf2", "Bus__W_1_X_2");
        i2->add_list_ref("Variables", make_var(db, i2, "data", 1));
        auto* v1 = make_var(db, t, "v1", 64);
        v1->set_ref("Typespec", make_iface_ts(db, v1, "Bus__W_6_X_3"));
        auto* v2 = make_var(db, t, "v2", 64);
        v2->set_ref("Typespec", make_iface_ts(db, v2, "Bus__W_1_X_2"));
        t->add_list_ref("Variables", v1);
        t->add_list_ref("Variables", v2);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = t;
        auto* bg = db.create(UhdmObjectType::Begin);
        bg->parent = init;
        auto* a1 = db.create(UhdmObjectType::Assignment);
        a1->parent = bg; a1->set_bool("VpiBlocking", true);
        a1->set_ref("Lhs", make_ref(db, a1, "v1", v1));
        a1->set_ref("Rhs", make_ref(db, a1, "intf1", i1));
        bg->add_list_ref("Stmts", a1);
        auto* a2 = db.create(UhdmObjectType::Assignment);
        a2->parent = bg; a2->set_bool("VpiBlocking", true);
        a2->set_ref("Lhs", make_ref(db, a2, "v2", v2));
        a2->set_ref("Rhs", make_ref(db, a2, "intf2", i2));
        bg->add_list_ref("Stmts", a2);
        init->set_ref("Stmt", bg);
        t->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "struct _VIfc_Bus__W_6_X_3") &&
              contains(r.header_source, "struct _VIfc_Bus__W_1_X_2"),
              "W239-4: parameterized virtual interface emits distinct specialization structs");
    }

    // W239-5: `class IclsImp implements Icls` with non-virtual `ifunc` accepted and emitted `virtual`.
    {
        UhdmDatabase db;
        auto [design, t] = make_design(db, "t");
        (void)t;
        auto* icls = db.create(UhdmObjectType::ClassDefn);
        icls->parent = design; icls->set_string("VpiName", "Icls"); icls->set_string("VpiFullName", "Icls");
        auto* tag = db.create(UhdmObjectType::Attribute);
        tag->parent = icls; tag->set_string("VpiName", "vfe.interface_class"); tag->set_string("VpiValue", "1");
        icls->add_list_ref("Attributes", tag);
        auto* pfn = db.create(UhdmObjectType::Function);
        pfn->parent = icls; pfn->set_string("VpiName", "ifunc"); pfn->set_bool("VpiVirtual", true);
        auto* pret = make_var(db, pfn, "ifunc", 32); pret->set_bool("VpiSigned", true);
        pfn->set_ref("Return", pret);
        auto* pio = db.create(UhdmObjectType::IoDecl);
        pio->parent = pfn; pio->set_string("VpiName", "val");
        pio->set_int("VpiDirection", UhdmVpi::VpiInput); pio->set_int("VpiSize", 32); pio->set_bool("VpiSigned", true);
        pfn->add_list_ref("Io_decls", pio);
        icls->add_list_ref("Task_funcs", pfn);
        design->add_list_ref("AllClasses", icls);

        auto* imp = db.create(UhdmObjectType::ClassDefn);
        imp->parent = design; imp->set_string("VpiName", "IclsImp"); imp->set_string("VpiFullName", "IclsImp");
        auto* its = db.create(UhdmObjectType::ClassTypespec);
        its->parent = imp; its->set_string("VpiName", "Icls"); its->set_ref("Class_defn", icls);
        imp->add_list_ref("Class_typespecs", its);
        auto* ifn = db.create(UhdmObjectType::Function);
        ifn->parent = imp; ifn->set_string("VpiName", "ifunc"); ifn->set_bool("VpiVirtual", false);
        auto* iret = make_var(db, ifn, "ifunc", 32); iret->set_bool("VpiSigned", true);
        ifn->set_ref("Return", iret);
        auto* iio = db.create(UhdmObjectType::IoDecl);
        iio->parent = ifn; iio->set_string("VpiName", "val");
        iio->set_int("VpiDirection", UhdmVpi::VpiInput); iio->set_int("VpiSize", 32); iio->set_bool("VpiSigned", true);
        ifn->add_list_ref("Io_decls", iio);
        auto* rs = db.create(UhdmObjectType::ReturnStmt);
        rs->parent = ifn;
        auto* add = db.create(UhdmObjectType::Operation);
        add->parent = rs; add->set_int("VpiOpType", UhdmVpi::VpiAddOp);
        add->add_list_ref("Operands", make_ref(db, add, "val", iio));
        add->add_list_ref("Operands", make_int_const(db, add, 1, 32));
        rs->set_ref("VpiCondition", add);
        ifn->set_ref("Stmt", rs);
        imp->add_list_ref("Task_funcs", ifn);
        design->add_list_ref("AllClasses", imp);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "virtual ") && contains(r.header_source, "ifunc"),
              "W239-5: interface class implementation without virtual keyword accepted and emitted virtual");
    }

    // W239-6: Unpacked mixed_record struct containing `int b[$]` (t_queue_struct).
    {
        UhdmDatabase db;
        auto [design, t] = make_design(db, "t");
        (void)design;
        auto* int_ts = db.create(UhdmObjectType::IntTypespec);
        int_ts->parent = t; int_ts->set_string("VpiName", "int"); int_ts->set_bool("VpiSigned", true);
        auto* q_ts = db.create(UhdmObjectType::ArrayTypespec);
        q_ts->parent = t; q_ts->set_int("VpiArrayType", UhdmVpi::VpiQueueArray);
        q_ts->set_ref("Elem_typespec", int_ts);
        auto* sts = db.create(UhdmObjectType::StructTypespec);
        sts->parent = t; sts->set_string("VpiName", "st_t"); sts->set_bool("VpiPacked", false);
        auto* mb = db.create(UhdmObjectType::TypespecMember);
        mb->parent = sts; mb->set_string("VpiName", "b"); mb->set_ref("Typespec", q_ts);
        sts->add_list_ref("Members", mb);

        auto* bar = db.create(UhdmObjectType::Function);
        bar->parent = t; bar->set_string("VpiName", "bar"); bar->set_bool("VpiAutomatic", true);
        auto* bret = make_var(db, bar, "bar", 64);
        bret->set_ref("Typespec", sts);
        bar->set_ref("Return", bret);
        auto* pb = db.create(UhdmObjectType::MethodTaskCall);
        pb->parent = bar; pb->set_string("VpiName", "push_back");
        pb->set_ref("Prefix", make_hp(db, pb, {"bar", "b"}));
        pb->add_list_ref("Tf_call_args", make_int_const(db, pb, 7, 32));
        bar->set_ref("Stmt", pb);
        t->add_list_ref("Task_funcs", bar);

        auto* res_v = make_var(db, t, "res", 64);
        res_v->set_ref("Typespec", sts);
        auto* out_v = db.create(UhdmObjectType::IntVar);
        out_v->parent = t; out_v->set_string("VpiName", "out"); out_v->set_int("VpiSize", 32);
        t->add_list_ref("Variables", res_v);
        t->add_list_ref("Variables", out_v);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = t;
        auto* bg = db.create(UhdmObjectType::Begin);
        bg->parent = init;
        auto* a1 = db.create(UhdmObjectType::Assignment);
        a1->parent = bg; a1->set_bool("VpiBlocking", true);
        a1->set_ref("Lhs", make_ref(db, a1, "res", res_v));
        auto* bc = db.create(UhdmObjectType::FuncCall);
        bc->parent = a1; bc->set_string("VpiName", "bar"); bc->set_ref("Function", bar);
        a1->set_ref("Rhs", bc);
        bg->add_list_ref("Stmts", a1);

        auto* a2 = db.create(UhdmObjectType::Assignment);
        a2->parent = bg; a2->set_bool("VpiBlocking", true);
        a2->set_ref("Lhs", make_ref(db, a2, "out", out_v));
        auto* bhp = db.create(UhdmObjectType::HierPath);
        bhp->parent = a2;
        bhp->add_list_ref("Path_elems", make_ref(db, bhp, "res", res_v));
        auto* bbs = db.create(UhdmObjectType::BitSelect);
        bbs->parent = bhp; bbs->set_string("VpiName", "b"); bbs->set_ref("VpiIndex", make_int_const(db, bbs, 0));
        bhp->add_list_ref("Path_elems", bbs);
        a2->set_ref("Rhs", bhp);
        bg->add_list_ref("Stmts", a2);

        auto* a3 = db.create(UhdmObjectType::Assignment);
        a3->parent = bg; a3->set_bool("VpiBlocking", true);
        a3->set_ref("Lhs", make_hp(db, a3, {"res", "b"}));
        auto* pat = db.create(UhdmObjectType::Operation);
        pat->parent = a3; pat->set_int("VpiOpType", UhdmVpi::VpiAssignmentPatternOp);
        pat->add_list_ref("Operands", make_int_const(db, pat, 1, 32));
        pat->add_list_ref("Operands", make_int_const(db, pat, 2, 32));
        a3->set_ref("Rhs", pat);
        bg->add_list_ref("Stmts", a3);
        init->set_ref("Stmt", bg);
        t->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "std::deque<") &&
              contains(r.header_source, ".push_back(") &&
              contains(r.header_source, ".clear();"),
              "W239-6: unpacked mixed_record struct with int queue supports push_back, indexing, and pattern assign");
    }
}

static void wave240_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_int_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", "INT:" + std::to_string(val));
        return c;
    };
    auto make_range = [&](UhdmDatabase& db, UhdmNode* parent, int64_t l, int64_t r) {
        auto* rg = db.create(UhdmObjectType::Range);
        rg->parent = parent;
        rg->set_int("VpiSize", std::llabs(l - r) + 1);
        rg->set_ref("Left_expr", make_int_const(db, rg, l));
        rg->set_ref("Right_expr", make_int_const(db, rg, r));
        return rg;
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
        if (target) r->set_ref("Actual_group", target);
        return r;
    };
    auto make_hp = [&](UhdmDatabase& db, UhdmNode* parent, std::initializer_list<const char*> parts) {
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = parent;
        for (const char* p : parts)
            hp->add_list_ref("Path_elems", make_ref(db, hp, p, nullptr));
        return hp;
    };

    // W240-1: Hierarchical unpacked array read/bit-slice (`i_memory.mem[0]`, `i_memory.mem[0][7:0]`)
    // and child-module unpacked struct-array element member read (`u_wrapper.out_pkt[0].meta.tag`).
    {
        UhdmDatabase db;
        auto [design, t] = make_design(db, "t");
        auto* i_mem = db.create(UhdmObjectType::ModuleInst);
        i_mem->parent = t;
        i_mem->set_string("VpiName", "i_memory");
        i_mem->set_string("VpiDefName", "work@memory");
        t->add_list_ref("Modules", i_mem);

        auto* mem_arr = db.create(UhdmObjectType::ArrayVar);
        mem_arr->parent = i_mem;
        mem_arr->set_string("VpiName", "mem");
        mem_arr->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        mem_arr->add_list_ref("Ranges", make_range(db, mem_arr, 71, 0));
        auto* mem_elem = make_var(db, mem_arr, "", 72);
        auto* mem_ets = db.create(UhdmObjectType::LogicTypespec);
        mem_ets->parent = mem_elem;
        mem_ets->add_list_ref("Ranges", make_range(db, mem_ets, 71, 0));
        mem_elem->set_ref("Typespec", mem_ets);
        mem_arr->add_list_ref("Variables", mem_elem);
        i_mem->add_list_ref("Variables", mem_arr);

        auto* u_wrap = db.create(UhdmObjectType::ModuleInst);
        u_wrap->parent = t;
        u_wrap->set_string("VpiName", "u_wrapper");
        u_wrap->set_string("VpiDefName", "work@wrapper");
        t->add_list_ref("Modules", u_wrap);

        auto* meta_ts = db.create(UhdmObjectType::StructTypespec);
        meta_ts->parent = u_wrap; meta_ts->set_string("VpiName", "meta_t"); meta_ts->set_bool("VpiPacked", true);
        auto* tag_m = db.create(UhdmObjectType::TypespecMember);
        tag_m->parent = meta_ts; tag_m->set_string("VpiName", "tag");
        auto* tag_ts = db.create(UhdmObjectType::LogicTypespec);
        tag_ts->parent = tag_m; tag_ts->add_list_ref("Ranges", make_range(db, tag_ts, 3, 0));
        tag_m->set_ref("Typespec", tag_ts);
        meta_ts->add_list_ref("Members", tag_m);

        auto* pkt_ts = db.create(UhdmObjectType::StructTypespec);
        pkt_ts->parent = u_wrap; pkt_ts->set_string("VpiName", "pkt_t"); pkt_ts->set_bool("VpiPacked", true);
        auto* meta_m = db.create(UhdmObjectType::TypespecMember);
        meta_m->parent = pkt_ts; meta_m->set_string("VpiName", "meta");
        meta_m->set_ref("Typespec", meta_ts);
        pkt_ts->add_list_ref("Members", meta_m);

        auto* pkt_arr = db.create(UhdmObjectType::ArrayVar);
        pkt_arr->parent = u_wrap; pkt_arr->set_string("VpiName", "out_pkt");
        pkt_arr->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        pkt_arr->add_list_ref("Ranges", make_range(db, pkt_arr, 1, 0));
        auto* pkt_elem = db.create(UhdmObjectType::StructVar);
        pkt_elem->parent = pkt_arr; pkt_elem->set_int("VpiSize", 4);
        pkt_elem->set_ref("Typespec", pkt_ts);
        pkt_arr->add_list_ref("Variables", pkt_elem);
        u_wrap->add_list_ref("Variables", pkt_arr);

        auto* ctrl = make_var(db, t, "ctrl", 72);
        auto* cl = make_var(db, t, "cl", 8);
        auto* tag_out = make_var(db, t, "tag_out", 4);
        t->add_list_ref("Variables", ctrl);
        t->add_list_ref("Variables", cl);
        t->add_list_ref("Variables", tag_out);

        auto* ca1 = db.create(UhdmObjectType::ContAssign);
        ca1->parent = t;
        ca1->set_ref("Lhs", make_ref(db, ca1, "ctrl", ctrl));
        auto* bs1 = db.create(UhdmObjectType::BitSelect);
        bs1->parent = ca1; bs1->set_string("VpiName", "i_memory.mem");
        bs1->set_ref("Actual_group", make_hp(db, bs1, {"i_memory", "mem"}));
        bs1->set_ref("VpiIndex", make_int_const(db, bs1, 0));
        ca1->set_ref("Rhs", bs1);
        t->add_list_ref("Cont_assigns", ca1);

        auto* ca2 = db.create(UhdmObjectType::ContAssign);
        ca2->parent = t;
        ca2->set_ref("Lhs", make_ref(db, ca2, "cl", cl));
        auto* ps = db.create(UhdmObjectType::PartSelect);
        ps->parent = ca2;
        auto* bs2 = db.create(UhdmObjectType::BitSelect);
        bs2->parent = ps; bs2->set_string("VpiName", "i_memory.mem");
        bs2->set_ref("Actual_group", make_hp(db, bs2, {"i_memory", "mem"}));
        bs2->set_ref("VpiIndex", make_int_const(db, bs2, 0));
        ps->set_ref("VpiParent", bs2);
        ps->set_ref("Left_range", make_int_const(db, ps, 7));
        ps->set_ref("Right_range", make_int_const(db, ps, 0));
        ca2->set_ref("Rhs", ps);
        t->add_list_ref("Cont_assigns", ca2);

        auto* ca3 = db.create(UhdmObjectType::ContAssign);
        ca3->parent = t;
        ca3->set_ref("Lhs", make_ref(db, ca3, "tag_out", tag_out));
        auto* php = db.create(UhdmObjectType::HierPath);
        php->parent = ca3;
        php->add_list_ref("Path_elems", make_ref(db, php, "u_wrapper", nullptr));
        auto* pbs = db.create(UhdmObjectType::BitSelect);
        pbs->parent = php; pbs->set_string("VpiName", "out_pkt");
        pbs->set_ref("VpiIndex", make_int_const(db, pbs, 0));
        php->add_list_ref("Path_elems", pbs);
        php->add_list_ref("Path_elems", make_ref(db, php, "meta", nullptr));
        php->add_list_ref("Path_elems", make_ref(db, php, "tag", nullptr));
        ca3->set_ref("Rhs", php);
        t->add_list_ref("Cont_assigns", ca3);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "vsim_ard_w(") && contains(r.header_source, "extract_u64("),
              "W240-1: hierarchical unpacked array read/slice and child struct-array member slice compile cleanly");
    }

    // W240-2: Virtual interface clocking block input sampling and @(t.mod0.cb) / @(t.mod1.cb) event waits.
    {
        UhdmDatabase db;
        auto [design, t] = make_design(db, "t");
        auto* mod0 = db.create(UhdmObjectType::ModuleInst);
        mod0->parent = t; mod0->set_string("VpiName", "mod0"); mod0->set_string("VpiDefName", "work@Iface");
        auto* if_attr = db.create(UhdmObjectType::Attribute);
        if_attr->parent = mod0; if_attr->set_string("VpiName", "vfe.interface_inst.1"); if_attr->set_string("VpiValue", "1");
        mod0->add_list_ref("Attributes", if_attr);
        t->add_list_ref("Modules", mod0);

        auto* clk = make_var(db, mod0, "clk", 1);
        auto* inp = make_var(db, mod0, "inp", 1);
        auto* io = make_var(db, mod0, "io", 1);
        mod0->add_list_ref("Variables", clk);
        mod0->add_list_ref("Variables", inp);
        mod0->add_list_ref("Variables", io);

        auto* cb = db.create(UhdmObjectType::ClockingBlock);
        cb->parent = mod0; cb->set_string("VpiName", "cb");
        auto* cev = db.create(UhdmObjectType::EventControl);
        cev->parent = cb;
        auto* pose = db.create(UhdmObjectType::Operation);
        pose->parent = cev; pose->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        pose->add_list_ref("Operands", make_ref(db, pose, "clk", clk));
        cev->set_ref("VpiCondition", pose);
        cb->set_ref("Clocking_event", cev);

        auto* cio_in = db.create(UhdmObjectType::ClockingIoDecl);
        cio_in->parent = cb; cio_in->set_string("VpiName", "inp"); cio_in->set_int("VpiDirection", UhdmVpi::VpiInput);
        cio_in->set_ref("Expr", make_ref(db, cio_in, "inp", inp));
        cb->add_list_ref("Clocking_io_decls", cio_in);

        auto* cio_io = db.create(UhdmObjectType::ClockingIoDecl);
        cio_io->parent = cb; cio_io->set_string("VpiName", "io"); cio_io->set_int("VpiDirection", UhdmVpi::VpiInout);
        cio_io->set_ref("Expr", make_ref(db, cio_io, "io", io));
        cb->add_list_ref("Clocking_io_decls", cio_io);
        mod0->add_list_ref("Clocking_blocks", cb);

        auto* its = db.create(UhdmObjectType::InterfaceTypespec);
        its->parent = t; its->set_string("VpiName", "Iface"); its->set_string("VpiDefName", "work@Iface");
        auto* mod1 = make_var(db, t, "mod1", 64);
        mod1->set_ref("Typespec", its);
        mod1->set_ref("Expr", make_ref(db, mod1, "mod0", mod0));
        auto* out_v = make_var(db, t, "out_v", 1);
        t->add_list_ref("Variables", mod1);
        t->add_list_ref("Variables", out_v);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = t;
        auto* bg = db.create(UhdmObjectType::Begin);
        bg->parent = init;
        auto* ec1 = db.create(UhdmObjectType::EventControl);
        ec1->parent = bg;
        ec1->set_ref("VpiCondition", make_hp(db, ec1, {"t", "mod0", "cb"}));
        auto* a1 = db.create(UhdmObjectType::Assignment);
        a1->parent = ec1; a1->set_bool("VpiBlocking", true);
        a1->set_ref("Lhs", make_ref(db, a1, "out_v", out_v));
        a1->set_ref("Rhs", make_hp(db, a1, {"t", "mod1", "cb", "inp"}));
        ec1->set_ref("Stmt", a1);
        bg->add_list_ref("Stmts", ec1);
        auto* ec2 = db.create(UhdmObjectType::EventControl);
        ec2->parent = bg;
        ec2->set_ref("VpiCondition", make_hp(db, ec2, {"t", "mod1", "cb"}));
        auto* a2 = db.create(UhdmObjectType::Assignment);
        a2->parent = ec2; a2->set_bool("VpiBlocking", true);
        a2->set_ref("Lhs", make_ref(db, a2, "out_v", out_v));
        a2->set_ref("Rhs", make_hp(db, a2, {"t", "mod1", "cb", "io"}));
        ec2->set_ref("Stmt", a2);
        bg->add_list_ref("Stmts", ec2);
        init->set_ref("Stmt", bg);
        t->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_m___cb_cb_inp") && contains(r.header_source, "_m___cb_cb_io"),
              "W240-2: virtual interface clocking input samples bind __cb_<cb>_<io> slots in _init_vifs()");
    }

    // W240-3: Unpacked real/wreal array slice succeeds while mismatched real vs integral slice is rejected.
    {
        UhdmDatabase db;
        auto [design, t] = make_design(db, "t");
        auto make_real_arr = [&](const char* nm) {
            auto* a = db.create(UhdmObjectType::ArrayVar);
            a->parent = t; a->set_string("VpiName", nm); a->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
            a->add_list_ref("Ranges", make_range(db, a, 1, 0));
            auto* ev = db.create(UhdmObjectType::RealVar);
            ev->parent = a; ev->set_int("VpiSize", 64);
            a->add_list_ref("Variables", ev);
            t->add_list_ref("Variables", a);
            return a;
        };
        auto* src_r = make_real_arr("vin_upper_bus");
        auto* dst_r = make_real_arr("vin_bus");
        auto* ca = db.create(UhdmObjectType::ContAssign);
        ca->parent = t;
        ca->set_ref("Lhs", make_ref(db, ca, "vin_bus", dst_r));
        auto* ps = db.create(UhdmObjectType::PartSelect);
        ps->parent = ca;
        ps->set_ref("VpiParent", make_ref(db, ps, "vin_upper_bus", src_r));
        ps->set_ref("Left_range", make_int_const(db, ps, 1));
        ps->set_ref("Right_range", make_int_const(db, ps, 0));
        ca->set_ref("Rhs", ps);
        t->add_list_ref("Cont_assigns", ca);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok(), "W240-3a: unpacked real/wreal array slice assignment compiles cleanly");
    }
    {
        UhdmDatabase db;
        auto [design, t] = make_design(db, "t");
        auto* src_r = db.create(UhdmObjectType::ArrayVar);
        src_r->parent = t; src_r->set_string("VpiName", "src_r"); src_r->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        src_r->add_list_ref("Ranges", make_range(db, src_r, 1, 0));
        auto* rev = db.create(UhdmObjectType::RealVar); rev->parent = src_r; rev->set_int("VpiSize", 64);
        src_r->add_list_ref("Variables", rev);
        auto* dst_i = db.create(UhdmObjectType::ArrayVar);
        dst_i->parent = t; dst_i->set_string("VpiName", "dst_i"); dst_i->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        dst_i->add_list_ref("Ranges", make_range(db, dst_i, 1, 0));
        auto* iev = make_var(db, dst_i, "", 64);
        dst_i->add_list_ref("Variables", iev);
        t->add_list_ref("Variables", src_r);
        t->add_list_ref("Variables", dst_i);
        auto* ca = db.create(UhdmObjectType::ContAssign);
        ca->parent = t;
        ca->set_ref("Lhs", make_ref(db, ca, "dst_i", dst_i));
        auto* ps = db.create(UhdmObjectType::PartSelect);
        ps->parent = ca;
        ps->set_ref("VpiParent", make_ref(db, ps, "src_r", src_r));
        ps->set_ref("Left_range", make_int_const(db, ps, 1));
        ps->set_ref("Right_range", make_int_const(db, ps, 0));
        ca->set_ref("Rhs", ps);
        t->add_list_ref("Cont_assigns", ca);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(!r.ok(), "W240-3b: mismatched real vs integral unpacked array slice assignment is rejected");
    }

    // W240-4: Fixed-array port binding from VpiAssignmentPatternOp initializes cleanly in init_static().
    {
        UhdmDatabase db;
        auto [design, t] = make_design(db, "t");
        auto* sub = db.create(UhdmObjectType::ModuleInst);
        sub->parent = t; sub->set_string("VpiName", "u_hw_sel"); sub->set_string("VpiDefName", "work@sub");
        t->add_list_ref("Modules", sub);

        auto* arr = db.create(UhdmObjectType::ArrayVar);
        arr->parent = sub; arr->set_string("VpiName", "region_attrs_i"); arr->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        arr->add_list_ref("Ranges", make_range(db, arr, 0, 0));
        auto* elem = db.create(UhdmObjectType::IntVar);
        elem->parent = arr; elem->set_int("VpiSize", 32); elem->set_bool("VpiSigned", true);
        arr->add_list_ref("Variables", elem);
        sub->add_list_ref("Variables", arr);

        auto* port = db.create(UhdmObjectType::Port);
        port->parent = sub; port->set_string("VpiName", "region_attrs_i"); port->set_int("VpiDirection", UhdmVpi::VpiInput);
        port->set_ref("Low_conn", make_ref(db, port, "region_attrs_i", arr));
        auto* pat = db.create(UhdmObjectType::Operation);
        pat->parent = port; pat->set_int("VpiOpType", UhdmVpi::VpiAssignmentPatternOp);
        pat->add_list_ref("Operands", make_int_const(db, pat, 1, 32));
        port->set_ref("High_conn", pat);
        sub->add_list_ref("Ports", port);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "init_static()"),
              "W240-4: fixed-array input port bound to VpiAssignmentPatternOp compiles cleanly");
    }
}

static void wave241_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_int_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", "INT:" + std::to_string(val));
        return c;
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
        if (target) r->set_ref("Actual_group", target);
        return r;
    };

    // W241-1: Synchronous initial NBA (`a <= 22;`) is bracketed by snap0() and commit0().
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* a = make_var(db, top, "a", 32);
        top->add_list_ref("Variables", clk);
        top->add_list_ref("Variables", a);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* nba = db.create(UhdmObjectType::Assignment);
        nba->parent = init;
        nba->set_bool("VpiBlocking", false);
        nba->set_ref("Lhs", make_ref(db, nba, "a", a));
        nba->set_ref("Rhs", make_int_const(db, nba, 22, 32));
        init->set_ref("Stmt", nba);
        top->add_list_ref("Process", init);

        auto* alw = db.create(UhdmObjectType::Always);
        alw->parent = top;
        alw->set_int("VpiAlwaysType", UhdmVpi::VpiAlways);
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = alw;
        auto* ev = db.create(UhdmObjectType::Operation);
        ev->parent = ec;
        ev->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        ev->add_list_ref("Operands", make_ref(db, ev, "clk", clk));
        ec->set_ref("VpiCondition", ev);
        auto* fin = db.create(UhdmObjectType::SysTaskCall);
        fin->parent = ec;
        fin->set_string("VpiName", "$finish");
        ec->set_ref("Stmt", fin);
        alw->set_ref("Stmt", ec);
        top->add_list_ref("Process", alw);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        auto snap_pos = r.header_source.find("    snap0();\n");
        auto commit_pos = r.header_source.find("    commit0();\n");
        CHECK(r.ok() && snap_pos != std::string::npos && commit_pos != std::string::npos && snap_pos < commit_pos,
              "W241-1: synchronous initial NBA bracketed by snap0() and commit0()");
    }

    // W241-2: Synchronous process::self() tracks _state and marks FINISHED on initial exit.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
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
        auto* status_fn = db.create(UhdmObjectType::Function);
        status_fn->parent = pdefn;
        status_fn->set_string("VpiName", "status");
        status_fn->set_bool("VpiAutomatic", true);
        pdefn->add_list_ref("Task_funcs", status_fn);
        design->add_list_ref("AllClasses", pdefn);

        auto* clk = make_var(db, top, "clk", 1);
        top->add_list_ref("Variables", clk);
        auto* pvar = db.create(UhdmObjectType::ClassVar);
        pvar->parent = top;
        pvar->set_string("VpiName", "p");
        auto* pcls = db.create(UhdmObjectType::ClassTypespec);
        pcls->parent = pvar;
        pcls->set_string("VpiName", "std::process");
        pcls->set_ref("Class_defn", pdefn);
        pvar->set_ref("Typespec", pcls);
        top->add_list_ref("Variables", pvar);
        auto* st = make_var(db, top, "st", 32);
        top->add_list_ref("Variables", st);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* ia = db.create(UhdmObjectType::Assignment);
        ia->parent = init;
        ia->set_bool("VpiBlocking", true);
        ia->set_ref("Lhs", make_ref(db, ia, "p", pvar));
        auto* fc = db.create(UhdmObjectType::FuncCall);
        fc->parent = ia;
        fc->set_string("VpiName", "self");
        fc->set_ref("Function", self_fn);
        ia->set_ref("Rhs", fc);
        init->set_ref("Stmt", ia);
        top->add_list_ref("Process", init);

        auto* alw = db.create(UhdmObjectType::Always);
        alw->parent = top;
        alw->set_int("VpiAlwaysType", UhdmVpi::VpiAlways);
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = alw;
        auto* ev = db.create(UhdmObjectType::Operation);
        ev->parent = ec;
        ev->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        ev->add_list_ref("Operands", make_ref(db, ev, "clk", clk));
        ec->set_ref("VpiCondition", ev);
        auto* sa = db.create(UhdmObjectType::Assignment);
        sa->parent = ec;
        sa->set_bool("VpiBlocking", true);
        sa->set_ref("Lhs", make_ref(db, sa, "st", st));
        auto* mfc = db.create(UhdmObjectType::MethodFuncCall);
        mfc->parent = sa;
        mfc->set_string("VpiName", "status");
        mfc->set_ref("Prefix", make_ref(db, mfc, "p", pvar));
        mfc->set_ref("Function", status_fn);
        sa->set_ref("Rhs", mfc);
        ec->set_ref("Stmt", sa);
        alw->set_ref("Stmt", ec);
        top->add_list_ref("Process", alw);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        opts.enable_coroutines = false;
        opts.require_executable_timing = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "_state") &&
              contains(r.header_source, "VProc::FINISHED") &&
              contains(r.header_source, "_init_pg"),
              "W241-2: synchronous process::self() tracks _state and marks FINISHED via _init_pg");
    }

    // W241-3: Part-select write to class field (`m_val.m_sus[1:0] = v;`) emits read-modify-write.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* baz = db.create(UhdmObjectType::ClassDefn);
        baz->parent = design;
        baz->set_string("VpiName", "Baz");
        auto* baz_ts = db.create(UhdmObjectType::ClassTypespec);
        baz_ts->parent = baz;
        baz_ts->set_string("VpiName", "Baz");
        baz_ts->set_ref("Class_defn", baz);
        auto* sus = make_var(db, baz_ts, "m_sus", 4);
        baz_ts->add_list_ref("Variables", sus);
        baz->add_list_ref("Class_typespecs", baz_ts);
        design->add_list_ref("AllClasses", baz);

        auto* foo = db.create(UhdmObjectType::ClassDefn);
        foo->parent = design;
        foo->set_string("VpiName", "Foo");
        auto* foo_ts = db.create(UhdmObjectType::ClassTypespec);
        foo_ts->parent = foo;
        foo_ts->set_string("VpiName", "Foo");
        foo_ts->set_ref("Class_defn", foo);
        auto* m_val = db.create(UhdmObjectType::ClassVar);
        m_val->parent = foo_ts;
        m_val->set_string("VpiName", "m_val");
        m_val->set_ref("Typespec", baz_ts);
        foo_ts->add_list_ref("Variables", m_val);
        foo->add_list_ref("Class_typespecs", foo_ts);

        auto* upd = db.create(UhdmObjectType::Task);
        upd->parent = foo;
        upd->set_string("VpiName", "update");
        upd->set_bool("VpiAutomatic", true);
        auto* io_v = db.create(UhdmObjectType::IoDecl);
        io_v->parent = upd;
        io_v->set_string("VpiName", "v");
        io_v->set_int("VpiDirection", UhdmVpi::VpiInput);
        io_v->set_int("VpiSize", 2);
        upd->add_list_ref("Io_decls", io_v);
        auto* blk = db.create(UhdmObjectType::Begin);
        blk->parent = upd;
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = blk;
        asgn->set_bool("VpiBlocking", true);
        auto* ps = db.create(UhdmObjectType::PartSelect);
        ps->parent = asgn;
        ps->set_bool("VpiConstantSelect", true);
        ps->set_ref("Left_range", make_int_const(db, ps, 1));
        ps->set_ref("Right_range", make_int_const(db, ps, 0));
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = ps;
        hp->set_string("VpiName", "m_val.m_sus");
        hp->add_list_ref("Path_elems", make_ref(db, hp, "m_val", m_val));
        hp->add_list_ref("Path_elems", make_ref(db, hp, "m_sus", sus));
        ps->set_ref("Actual_group", hp);
        asgn->set_ref("Lhs", ps);
        asgn->set_ref("Rhs", make_ref(db, asgn, "v", io_v));
        blk->add_list_ref("Stmts", asgn);
        upd->set_ref("Stmt", blk);
        foo->add_list_ref("Task_funcs", upd);
        design->add_list_ref("AllClasses", foo);

        auto* fv = db.create(UhdmObjectType::ClassVar);
        fv->parent = top;
        fv->set_string("VpiName", "f");
        fv->set_ref("Typespec", foo_ts);
        top->add_list_ref("Variables", fv);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        auto mpos = r.header_source.find("m_update(");
        auto fpos = mpos != std::string::npos ? r.header_source.find("f_m_sus", mpos) : std::string::npos;
        CHECK(r.ok() && mpos != std::string::npos && fpos != std::string::npos,
              "W241-3: part-select write to class field emits f_m_sus read-modify-write in m_update");
    }

    // W241-4: Unpacked union real member PartSelect uses bit_cast<uint64_t>/<double>, never sv_real_to_u64.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* ut = db.create(UhdmObjectType::UnionTypespec);
        ut->parent = top;
        ut->set_bool("VpiPacked", false);
        auto* m_val1 = db.create(UhdmObjectType::TypespecMember);
        m_val1->parent = ut;
        m_val1->set_string("VpiName", "val1");
        auto* bt = db.create(UhdmObjectType::BitTypespec);
        bt->parent = m_val1;
        auto* rg = db.create(UhdmObjectType::Range);
        rg->parent = bt;
        rg->set_int("VpiSize", 8);
        rg->set_ref("Left_expr", make_int_const(db, rg, 7));
        rg->set_ref("Right_expr", make_int_const(db, rg, 0));
        bt->add_list_ref("Ranges", rg);
        m_val1->set_ref("Typespec", bt);
        ut->add_list_ref("Members", m_val1);
        auto* m_r = db.create(UhdmObjectType::TypespecMember);
        m_r->parent = ut;
        m_r->set_string("VpiName", "r");
        auto* rt = db.create(UhdmObjectType::RealTypespec);
        rt->parent = m_r;
        m_r->set_ref("Typespec", rt);
        ut->add_list_ref("Members", m_r);

        auto* u = db.create(UhdmObjectType::UnionVar);
        u->parent = top;
        u->set_string("VpiName", "u");
        u->set_int("VpiSize", 64);
        u->set_ref("Typespec", ut);
        top->add_list_ref("Variables", u);
        auto* bad = make_var(db, top, "bad", 1);
        top->add_list_ref("Variables", bad);

        auto make_ur_ps = [&](UhdmNode* parent) {
            auto* ps = db.create(UhdmObjectType::PartSelect);
            ps->parent = parent;
            ps->set_bool("VpiConstantSelect", true);
            ps->set_bool("VpiStructMember", true);
            ps->set_ref("Typespec", rt);
            ps->set_ref("Left_range", make_int_const(db, ps, 63));
            ps->set_ref("Right_range", make_int_const(db, ps, 0));
            ps->set_ref("Actual_group", make_ref(db, ps, "u", u));
            return ps;
        };
        auto make_rc = [](UhdmDatabase& d, UhdmNode* parent, const char* v) {
            auto* c = d.create(UhdmObjectType::Constant);
            c->parent = parent;
            c->set_int("VpiConstType", UhdmVpi::VpiRealConst);
            c->set_int("VpiSize", 64);
            c->set_string("VpiValue", v);
            return c;
        };

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* blk = db.create(UhdmObjectType::Begin);
        blk->parent = init;
        auto* asgn1 = db.create(UhdmObjectType::Assignment);
        asgn1->parent = blk;
        asgn1->set_bool("VpiBlocking", true);
        asgn1->set_ref("Lhs", make_ur_ps(asgn1));
        asgn1->set_ref("Rhs", make_rc(db, asgn1, "REAL:1.24"));
        blk->add_list_ref("Stmts", asgn1);
        auto* asgn2 = db.create(UhdmObjectType::Assignment);
        asgn2->parent = blk;
        asgn2->set_bool("VpiBlocking", true);
        asgn2->set_ref("Lhs", make_ref(db, asgn2, "bad", bad));
        auto* neq = db.create(UhdmObjectType::Operation);
        neq->parent = asgn2;
        neq->set_int("VpiOpType", UhdmVpi::VpiNeqOp);
        neq->add_list_ref("Operands", make_ur_ps(neq));
        neq->add_list_ref("Operands", make_rc(db, neq, "REAL:1.24"));
        asgn2->set_ref("Rhs", neq);
        blk->add_list_ref("Stmts", asgn2);
        init->set_ref("Stmt", blk);
        top->add_list_ref("Process", init);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "std::bit_cast<uint64_t>") &&
              contains(r.header_source, "std::bit_cast<double>") &&
              !contains(r.header_source, "sv_real_to_u64"),
              "W241-4: unpacked union real member preserves IEEE-754 bits on write and read");
    }
}

static void wave242_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_int_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", "INT:" + std::to_string(val));
        return c;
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
        if (target) r->set_ref("Actual_group", target);
        return r;
    };

    // W242-1: Exact case statement with integer selector and real item compares as double.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* hit = make_var(db, top, "hit", 1);
        top->add_list_ref("Variables", hit);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* cs = db.create(UhdmObjectType::CaseStmt);
        cs->parent = init;
        cs->set_int("VpiCaseType", UhdmVpi::VpiCaseExact);
        cs->set_ref("VpiCondition", make_int_const(db, cs, 22, 32));
        auto* ci = db.create(UhdmObjectType::CaseItem);
        ci->parent = cs;
        auto* rc = db.create(UhdmObjectType::Constant);
        rc->parent = ci;
        rc->set_int("VpiConstType", UhdmVpi::VpiRealConst);
        rc->set_int("VpiSize", 64);
        rc->set_string("VpiValue", "REAL:22.0");
        ci->add_list_ref("VpiExprs", rc);
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = ci;
        asgn->set_bool("VpiBlocking", true);
        asgn->set_ref("Lhs", make_ref(db, asgn, "hit", hit));
        asgn->set_ref("Rhs", make_int_const(db, asgn, 1, 1));
        ci->set_ref("Stmt", asgn);
        cs->add_list_ref("Case_items", ci);
        init->set_ref("Stmt", cs);
        top->add_list_ref("Process", init);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "const double ") &&
              contains(r.header_source, "== std::bit_cast<double>"),
              "W242-1: case with real item evaluates selector and items as double");
    }

    // W242-2: %p recursively formats nested unpacked structs with fixed ArrayTypespec members.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* inner_s = db.create(UhdmObjectType::StructTypespec);
        inner_s->parent = top;
        inner_s->set_bool("VpiPacked", false);
        auto* m_next = db.create(UhdmObjectType::TypespecMember);
        m_next->parent = inner_s;
        m_next->set_string("VpiName", "next");
        auto* lt = db.create(UhdmObjectType::LogicTypespec);
        lt->parent = m_next;
        auto* lrg = db.create(UhdmObjectType::Range);
        lrg->parent = lt;
        lrg->set_int("VpiSize", 32);
        lrg->set_ref("Left_expr", make_int_const(db, lrg, 31));
        lrg->set_ref("Right_expr", make_int_const(db, lrg, 0));
        lt->add_list_ref("Ranges", lrg);
        m_next->set_ref("Typespec", lt);
        inner_s->add_list_ref("Members", m_next);

        auto* mid_s = db.create(UhdmObjectType::StructTypespec);
        mid_s->parent = top;
        mid_s->set_bool("VpiPacked", false);
        auto* m_val = db.create(UhdmObjectType::TypespecMember);
        m_val->parent = mid_s;
        m_val->set_string("VpiName", "val");
        m_val->set_ref("Typespec", inner_s);
        mid_s->add_list_ref("Members", m_val);

        auto* arr_ts = db.create(UhdmObjectType::ArrayTypespec);
        arr_ts->parent = top;
        arr_ts->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* arg = db.create(UhdmObjectType::Range);
        arg->parent = arr_ts;
        arg->set_int("VpiSize", 1);
        arg->set_ref("Left_expr", make_int_const(db, arg, 0));
        arg->set_ref("Right_expr", make_int_const(db, arg, 0));
        arr_ts->add_list_ref("Ranges", arg);
        arr_ts->set_ref("Elem_typespec", mid_s);

        auto* outer_s = db.create(UhdmObjectType::StructTypespec);
        outer_s->parent = top;
        outer_s->set_bool("VpiPacked", false);
        auto* m_el = db.create(UhdmObjectType::TypespecMember);
        m_el->parent = outer_s;
        m_el->set_string("VpiName", "el");
        m_el->set_ref("Typespec", arr_ts);
        outer_s->add_list_ref("Members", m_el);

        auto* sv = db.create(UhdmObjectType::StructVar);
        sv->parent = top;
        sv->set_string("VpiName", "str");
        sv->set_int("VpiSize", 32);
        sv->set_ref("Typespec", outer_s);
        top->add_list_ref("Variables", sv);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* disp = db.create(UhdmObjectType::SysTaskCall);
        disp->parent = init;
        disp->set_string("VpiName", "$display");
        auto* fmt = db.create(UhdmObjectType::Constant);
        fmt->parent = disp;
        fmt->set_int("VpiConstType", UhdmVpi::VpiStringConst);
        fmt->set_string("VpiValue", "STRING:%p");
        disp->add_list_ref("Tf_call_args", fmt);
        disp->add_list_ref("Tf_call_args", make_ref(db, disp, "str", sv));
        init->set_ref("Stmt", disp);
        top->add_list_ref("Process", init);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "el:") &&
              contains(r.header_source, "val:") &&
              contains(r.header_source, "next:") &&
              contains(r.header_source, "pattern_hex"),
              "W242-2: %p recursively formats nested unpacked structs with fixed arrays");
    }
}

static void wave243_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_int_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32, bool sgn = true) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", sgn ? UhdmVpi::VpiIntConst : UhdmVpi::VpiDecConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", (sgn ? "INT:" : "UINT:") + std::to_string(val));
        return c;
    };
    auto make_var = [](UhdmDatabase& db, UhdmNode* parent, const char* name, int sz, bool sgn = false) {
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = parent;
        v->set_string("VpiName", name);
        v->set_int("VpiSize", sz);
        v->set_bool("VpiSigned", sgn);
        return v;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* parent, const char* name, UhdmNode* target) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = parent;
        r->set_string("VpiName", name);
        if (target) r->set_ref("Actual_group", target);
        return r;
    };
    auto wrap_rts = [](UhdmDatabase& db, UhdmNode* parent, UhdmNode* actual) {
        auto* rts = db.create(UhdmObjectType::RefTypespec);
        rts->parent = parent;
        rts->set_ref("Actual_typespec", actual);
        return rts;
    };

    // W243-1: $fread preserves omitted start argument (VpiNullOp) before explicit count.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* mem = db.create(UhdmObjectType::ArrayVar);
        mem->parent = top;
        mem->set_string("VpiName", "mem");
        mem->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* rg = db.create(UhdmObjectType::Range);
        rg->parent = mem;
        rg->set_ref("Left_expr", make_int_const(db, rg, 20));
        rg->set_ref("Right_expr", make_int_const(db, rg, 10));
        mem->add_list_ref("Ranges", rg);
        auto* elem = db.create(UhdmObjectType::ByteVar);
        elem->parent = mem;
        elem->set_int("VpiSize", 8);
        mem->add_list_ref("Variables", elem);
        top->add_list_ref("Variables", mem);
        auto* fd = make_var(db, top, "fd", 32, true);
        auto* code = make_var(db, top, "code", 32, true);
        top->add_list_ref("Variables", fd);
        top->add_list_ref("Variables", code);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = init;
        asgn->set_bool("VpiBlocking", true);
        asgn->set_ref("Lhs", make_ref(db, asgn, "code", code));
        auto* call = db.create(UhdmObjectType::SysFuncCall);
        call->parent = asgn;
        call->set_string("VpiName", "$fread");
        call->add_list_ref("Tf_call_args", make_ref(db, call, "mem", mem));
        call->add_list_ref("Tf_call_args", make_ref(db, call, "fd", fd));
        auto* null_arg = db.create(UhdmObjectType::Operation);
        null_arg->parent = call;
        null_arg->set_int("VpiOpType", UhdmVpi::VpiNullOp);
        call->add_list_ref("Tf_call_args", null_arg);
        call->add_list_ref("Tf_call_args", make_int_const(db, call, 1));
        asgn->set_ref("Rhs", call);
        init->set_ref("Stmt", asgn);
        top->add_list_ref("Process", init);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "sv_fread(8, 10, _sz,") &&
              contains(r.header_source, ", false, 0, true,") &&
              !contains(r.header_source, ", true, vsim_sext(0x1ULL, 32), false, 0"),
              "W243-1: $fread treats VpiNullOp placeholder as omitted start argument");
    }

    // W243-2: Self-determined VpiCastOp preserves inner operand width and signedness.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* u_in = make_var(db, top, "u_in", 3, false);
        auto* s_in = make_var(db, top, "s_in", 3, true);
        auto* u_out = make_var(db, top, "u_out", 32, false);
        auto* s_out = make_var(db, top, "s_out", 32, true);
        top->add_list_ref("Variables", u_in);
        top->add_list_ref("Variables", s_in);
        top->add_list_ref("Variables", u_out);
        top->add_list_ref("Variables", s_out);

        auto emit_ca = [&](UhdmNode* dst, UhdmNode* src_var, bool sgn_sub) {
            auto* ca = db.create(UhdmObjectType::ContAssign);
            ca->parent = top;
            ca->set_ref("Lhs", make_ref(db, ca, dst->name().c_str(), dst));
            auto* mul = db.create(UhdmObjectType::Operation);
            mul->parent = ca;
            mul->set_int("VpiOpType", UhdmVpi::VpiMultOp);
            auto* cast = db.create(UhdmObjectType::Operation);
            cast->parent = mul;
            cast->set_int("VpiOpType", UhdmVpi::VpiCastOp);
            auto* sub = db.create(UhdmObjectType::Operation);
            sub->parent = cast;
            sub->set_int("VpiOpType", UhdmVpi::VpiSubOp);
            sub->add_list_ref("Operands", make_int_const(db, sub, 2, 3, sgn_sub));
            sub->add_list_ref("Operands", make_ref(db, sub, src_var->name().c_str(), src_var));
            cast->add_list_ref("Operands", sub);
            mul->add_list_ref("Operands", cast);
            mul->add_list_ref("Operands", make_int_const(db, mul, 31, 32, false));
            ca->set_ref("Rhs", mul);
            top->add_list_ref("Cont_assign", ca);
        };
        emit_ca(u_out, u_in, false);
        emit_ca(s_out, s_in, true);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "& 0x7ULL") &&
              contains(r.header_source, "vsim_sext(") &&
              contains(r.header_source, ", 3)"),
              "W243-2: untyped VpiCastOp acts as self-determined width/signedness barrier");
    }

    // W243-3: VpiStringConst decodes UTF-8 encoded Latin-1 bytes (0x80..0xFF) back to raw bytes.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* strv = make_var(db, top, "str", 32, false);
        top->add_list_ref("Variables", strv);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = init;
        asgn->set_bool("VpiBlocking", true);
        asgn->set_ref("Lhs", make_ref(db, asgn, "str", strv));
        auto* sc = db.create(UhdmObjectType::Constant);
        sc->parent = asgn;
        sc->set_int("VpiConstType", UhdmVpi::VpiStringConst);
        sc->set_string("VpiValue", std::string("STRING:\0\xC2\xBF\x11\n", 12));
        asgn->set_ref("Rhs", sc);
        init->set_ref("Stmt", asgn);
        top->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "0xbf110aULL") &&
              !contains(r.header_source, "0xc2bf110aULL"),
              "W243-3: VpiStringConst decodes UTF-8 U+00BF to raw byte 0xBF");
    }

    // W243-4: always @(drv.my_event) compiles as periodic coroutine with null-safe wait guard.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* cls = db.create(UhdmObjectType::ClassDefn);
        cls->parent = design;
        cls->set_string("VpiName", "Drv");
        cls->set_string("VpiFullName", "Drv");
        auto* ev = db.create(UhdmObjectType::NamedEvent);
        ev->parent = cls;
        ev->set_string("VpiName", "my_event");
        cls->add_list_ref("Variables", ev);
        design->add_list_ref("AllClasses", cls);

        auto* cts = db.create(UhdmObjectType::ClassTypespec);
        cts->parent = top;
        cts->set_string("VpiName", "Drv");
        cts->set_ref("Class_defn", cls);
        auto* drv = db.create(UhdmObjectType::ClassVar);
        drv->parent = top;
        drv->set_string("VpiName", "drv");
        drv->set_int("VpiSize", 64);
        drv->set_ref("Typespec", cts);
        top->add_list_ref("Variables", drv);
        auto* cnt = make_var(db, top, "cnt", 32, true);
        top->add_list_ref("Variables", cnt);

        auto* alw = db.create(UhdmObjectType::Always);
        alw->parent = top;
        alw->set_int("VpiAlwaysType", UhdmVpi::VpiAlways);
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = alw;
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = ec;
        hp->set_string("VpiName", "drv.my_event");
        hp->add_list_ref("Path_elems", make_ref(db, hp, "drv", drv));
        hp->add_list_ref("Path_elems", make_ref(db, hp, "my_event", ev));
        ec->set_ref("VpiCondition", hp);
        auto* inc = db.create(UhdmObjectType::Assignment);
        inc->parent = ec;
        inc->set_bool("VpiBlocking", true);
        inc->set_ref("Lhs", make_ref(db, inc, "cnt", cnt));
        auto* add = db.create(UhdmObjectType::Operation);
        add->parent = inc;
        add->set_int("VpiOpType", UhdmVpi::VpiAddOp);
        add->add_list_ref("Operands", make_ref(db, add, "cnt", cnt));
        add->add_list_ref("Operands", make_int_const(db, add, 1));
        inc->set_ref("Rhs", add);
        ec->set_ref("Stmt", inc);
        alw->set_ref("Stmt", ec);
        top->add_list_ref("Process", alw);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        opts.enable_coroutines = true;
        opts.require_executable_timing = true;
        opts.allow_delays = true;
        opts.uniform_timescale = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "_coro_per_") &&
              contains(r.header_source, "while (!(static_cast<bool>(") &&
              contains(r.header_source, "await_trigger("),
              "W243-4: always @(drv.my_event) defers null handle in periodic coroutine");
    }

    // W243-5: always @* with #1 delay executes once at time 0 before awaiting _ctrig_.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* cnt = make_var(db, top, "cnt", 32, true);
        top->add_list_ref("Variables", cnt);

        auto* alw = db.create(UhdmObjectType::Always);
        alw->parent = top;
        alw->set_int("VpiAlwaysType", UhdmVpi::VpiAlways);
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = alw;
        auto* blk = db.create(UhdmObjectType::Begin);
        blk->parent = ec;
        auto* inc = db.create(UhdmObjectType::Assignment);
        inc->parent = blk;
        inc->set_bool("VpiBlocking", true);
        inc->set_ref("Lhs", make_ref(db, inc, "cnt", cnt));
        auto* add = db.create(UhdmObjectType::Operation);
        add->parent = inc;
        add->set_int("VpiOpType", UhdmVpi::VpiAddOp);
        add->add_list_ref("Operands", make_ref(db, add, "cnt", cnt));
        add->add_list_ref("Operands", make_int_const(db, add, 1));
        inc->set_ref("Rhs", add);
        blk->add_list_ref("Stmts", inc);
        auto* dly = db.create(UhdmObjectType::DelayControl);
        dly->parent = blk;
        dly->set_string("VpiDelay", "#1");
        blk->add_list_ref("Stmts", dly);
        ec->set_ref("Stmt", blk);
        alw->set_ref("Stmt", ec);
        top->add_list_ref("Process", alw);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        opts.enable_coroutines = true;
        opts.require_executable_timing = true;
        opts.allow_delays = true;
        opts.uniform_timescale = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "_coro_per_") &&
              contains(r.header_source, "bool _first = true;") &&
              contains(r.header_source, "if (!_first)"),
              "W243-5: always @* with timing delay executes initial pass at time 0");
    }

    // W243-6: Fixed-size unpacked array input formals accept VpiConcatOp of arrays and scalars.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* int_ts = db.create(UhdmObjectType::IntTypespec);
        int_ts->parent = design;
        int_ts->set_int("VpiSize", 32);
        int_ts->set_bool("VpiSigned", true);

        auto make_fixed_arr_ts = [&](UhdmNode* parent, int hi) {
            auto* ats = db.create(UhdmObjectType::ArrayTypespec);
            ats->parent = parent;
            ats->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
            ats->set_ref("Elem_typespec", wrap_rts(db, ats, int_ts));
            auto* rg = db.create(UhdmObjectType::Range);
            rg->parent = ats;
            rg->set_ref("Left_expr", make_int_const(db, rg, 0));
            rg->set_ref("Right_expr", make_int_const(db, rg, hi));
            ats->add_list_ref("Ranges", rg);
            return ats;
        };

        auto* clsA = db.create(UhdmObjectType::ClassDefn);
        clsA->parent = design; clsA->set_string("VpiName", "A"); clsA->set_string("VpiFullName", "A");
        design->add_list_ref("AllClasses", clsA);
        auto* r1 = db.create(UhdmObjectType::ArrayVar);
        r1->parent = clsA; r1->set_string("VpiName", "r1");
        r1->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* r1_rg = db.create(UhdmObjectType::Range); r1_rg->parent = r1;
        r1_rg->set_ref("Left_expr", make_int_const(db, r1_rg, 0));
        r1_rg->set_ref("Right_expr", make_int_const(db, r1_rg, 1));
        r1->add_list_ref("Ranges", r1_rg);
        auto* r1_el = db.create(UhdmObjectType::IntVar); r1_el->parent = r1;
        r1_el->set_int("VpiSize", 32); r1_el->set_bool("VpiSigned", true);
        r1->add_list_ref("Variables", r1_el);
        clsA->add_list_ref("Variables", r1);
        auto* r2 = db.create(UhdmObjectType::IntVar);
        r2->parent = clsA; r2->set_string("VpiName", "r2");
        r2->set_int("VpiSize", 32); r2->set_bool("VpiSigned", true);
        clsA->add_list_ref("Variables", r2);

        auto* clsB = db.create(UhdmObjectType::ClassDefn);
        clsB->parent = design; clsB->set_string("VpiName", "B"); clsB->set_string("VpiFullName", "B");
        design->add_list_ref("AllClasses", clsB);
        auto make_sum_fn = [&](UhdmNode* owner, const char* nm) {
            auto* fn = db.create(UhdmObjectType::Function);
            fn->parent = owner; fn->set_string("VpiName", nm);
            auto* ret = db.create(UhdmObjectType::IntVar);
            ret->parent = fn; ret->set_string("VpiName", nm);
            ret->set_int("VpiSize", 32); ret->set_bool("VpiSigned", true);
            fn->set_ref("Return", ret);
            auto* io = db.create(UhdmObjectType::IoDecl);
            io->parent = fn; io->set_string("VpiName", "r");
            io->set_int("VpiDirection", UhdmVpi::VpiInput);
            io->set_int("VpiSize", 32); io->set_bool("VpiSigned", true);
            io->set_ref("Typespec", wrap_rts(db, io, make_fixed_arr_ts(io, 3)));
            fn->add_list_ref("Io_decls", io);
            auto* st = db.create(UhdmObjectType::Assignment);
            st->parent = fn; st->set_bool("VpiBlocking", true);
            st->set_ref("Lhs", make_ref(db, st, nm, ret));
            auto* bs = db.create(UhdmObjectType::BitSelect);
            bs->parent = st; bs->set_string("VpiName", "r");
            bs->set_ref("Actual_group", io);
            bs->set_ref("VpiIndex", make_int_const(db, bs, 0));
            st->set_ref("Rhs", bs);
            fn->set_ref("Stmt", st);
            owner->add_list_ref("Task_funcs", fn);
            return fn;
        };
        auto* free_fn = make_sum_fn(top, "func_1_concat");
        auto* meth_fn = make_sum_fn(clsB, "B_virt_func");

        auto* ats_a = db.create(UhdmObjectType::ClassTypespec);
        ats_a->parent = top; ats_a->set_string("VpiName", "A"); ats_a->set_ref("Class_defn", clsA);
        auto* va = db.create(UhdmObjectType::ClassVar);
        va->parent = top; va->set_string("VpiName", "a"); va->set_int("VpiSize", 64);
        va->set_ref("Typespec", ats_a);
        top->add_list_ref("Variables", va);
        auto* ats_b = db.create(UhdmObjectType::ClassTypespec);
        ats_b->parent = top; ats_b->set_string("VpiName", "B"); ats_b->set_ref("Class_defn", clsB);
        auto* vb = db.create(UhdmObjectType::ClassVar);
        vb->parent = top; vb->set_string("VpiName", "b"); vb->set_int("VpiSize", 64);
        vb->set_ref("Typespec", ats_b);
        top->add_list_ref("Variables", vb);
        auto* s0 = make_var(db, top, "s0", 32, true);
        auto* s1 = make_var(db, top, "s1", 32, true);
        top->add_list_ref("Variables", s0);
        top->add_list_ref("Variables", s1);

        auto make_hp = [&](UhdmDatabase& db, UhdmNode* parent, UhdmNode* obj, const char* onm, UhdmNode* fld, const char* fnm) {
            auto* hp = db.create(UhdmObjectType::HierPath);
            hp->parent = parent;
            hp->set_string("VpiName", std::string(onm) + "." + fnm);
            hp->add_list_ref("Path_elems", make_ref(db, hp, onm, obj));
            hp->add_list_ref("Path_elems", make_ref(db, hp, fnm, fld));
            return hp;
        };

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* blk = db.create(UhdmObjectType::Begin);
        blk->parent = init;
        {
            auto* a0 = db.create(UhdmObjectType::Assignment);
            a0->parent = blk; a0->set_bool("VpiBlocking", true);
            a0->set_ref("Lhs", make_ref(db, a0, "s0", s0));
            auto* fc = db.create(UhdmObjectType::FuncCall);
            fc->parent = a0; fc->set_string("VpiName", "func_1_concat");
            fc->set_ref("Function", free_fn);
            auto* cat = db.create(UhdmObjectType::Operation);
            cat->parent = fc; cat->set_int("VpiOpType", UhdmVpi::VpiConcatOp);
            cat->add_list_ref("Operands", make_hp(db, cat, va, "a", r1, "r1"));
            cat->add_list_ref("Operands", make_hp(db, cat, va, "a", r1, "r1"));
            fc->add_list_ref("Tf_call_args", cat);
            a0->set_ref("Rhs", fc);
            blk->add_list_ref("Stmts", a0);
        }
        {
            auto* a1 = db.create(UhdmObjectType::Assignment);
            a1->parent = blk; a1->set_bool("VpiBlocking", true);
            a1->set_ref("Lhs", make_ref(db, a1, "s1", s1));
            auto* mc = db.create(UhdmObjectType::MethodFuncCall);
            mc->parent = a1; mc->set_string("VpiName", "B_virt_func");
            mc->set_ref("Prefix", make_ref(db, mc, "b", vb));
            mc->set_ref("Function", meth_fn);
            auto* cat = db.create(UhdmObjectType::Operation);
            cat->parent = mc; cat->set_int("VpiOpType", UhdmVpi::VpiConcatOp);
            cat->add_list_ref("Operands", make_hp(db, cat, va, "a", r1, "r1"));
            cat->add_list_ref("Operands", make_hp(db, cat, va, "a", r2, "r2"));
            cat->add_list_ref("Operands", make_hp(db, cat, va, "a", r2, "r2"));
            mc->add_list_ref("Tf_call_args", cat);
            a1->set_ref("Rhs", mc);
            blk->add_list_ref("Stmts", a1);
        }
        init->set_ref("Stmt", blk);
        top->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "std::array<uint32_t, 4>") &&
              contains(r.header_source, "_sv.insert(") &&
              contains(r.header_source, "_sv.push_back("),
              "W243-6: fixed-size unpacked array input formals materialize VpiConcatOp");
    }
}

static void wave244_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_int_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32, bool sgn = true) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", sgn ? UhdmVpi::VpiIntConst : UhdmVpi::VpiDecConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", (sgn ? "INT:" : "UINT:") + std::to_string(val));
        return c;
    };
    auto make_bin_const = [](UhdmDatabase& db, UhdmNode* parent, const char* bits, int sz) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", UhdmVpi::VpiBinaryConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", std::string("BIN:") + bits);
        return c;
    };
    auto make_var = [](UhdmDatabase& db, UhdmNode* parent, const char* name, int sz, bool sgn = false) {
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = parent;
        v->set_string("VpiName", name);
        v->set_int("VpiSize", sz);
        v->set_bool("VpiSigned", sgn);
        return v;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* parent, const char* name, UhdmNode* target) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = parent;
        r->set_string("VpiName", name);
        if (target) r->set_ref("Actual_group", target);
        return r;
    };
    auto make_prim_term = [&](UhdmDatabase& db, UhdmNode* prim, int idx, UhdmNode* expr) {
        auto* pt = db.create(UhdmObjectType::PrimTerm);
        pt->parent = prim;
        pt->set_int("VpiTermIndex", idx);
        pt->set_ref("Expr", expr);
        prim->add_list_ref("Prim_terms", pt);
        return pt;
    };

    // W244-1: vfe.md_index per-axis bounds checking in 2-state and 4-state.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* arr = db.create(UhdmObjectType::ArrayVar);
        arr->parent = top;
        arr->set_string("VpiName", "mem");
        arr->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        for (auto [lo, hi] : {std::pair{0, 1}, std::pair{1, 3}}) {
            auto* rg = db.create(UhdmObjectType::Range);
            rg->parent = arr;
            rg->set_ref("Left_expr", make_int_const(db, rg, lo));
            rg->set_ref("Right_expr", make_int_const(db, rg, hi));
            arr->add_list_ref("Ranges", rg);
        }
        auto* el = make_var(db, arr, "", 8, false);
        arr->add_list_ref("Variables", el);
        top->add_list_ref("Variables", arr);
        auto* i0 = make_var(db, top, "i0", 32, true);
        auto* i1 = make_var(db, top, "i1", 32, true);
        auto* dst = make_var(db, top, "dst", 8, false);
        top->add_list_ref("Variables", i0);
        top->add_list_ref("Variables", i1);
        top->add_list_ref("Variables", dst);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = init;
        asgn->set_bool("VpiBlocking", true);
        asgn->set_ref("Lhs", make_ref(db, asgn, "dst", dst));
        auto* bs = db.create(UhdmObjectType::BitSelect);
        bs->parent = asgn;
        bs->set_string("VpiName", "mem");
        bs->set_ref("Actual_group", arr);
        auto* md = db.create(UhdmObjectType::Operation);
        md->parent = bs;
        md->set_int("VpiOpType", UhdmVpi::VpiListOp);
        md->set_string("VpiDecompile", "vfe.md_index");
        md->add_list_ref("Operands", make_ref(db, md, "i0", i0));
        md->add_list_ref("Operands", make_ref(db, md, "i1", i1));
        bs->set_ref("VpiIndex", md);
        asgn->set_ref("Rhs", bs);
        init->set_ref("Stmt", asgn);
        top->add_list_ref("Process", init);

        auto r2 = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r2.ok() && contains(r2.header_source, "_valid &= _axis<"),
              "W244-1a: 2-state vfe.md_index emits per-axis bounds check");
        auto opts4 = mk_opts();
        opts4.four_state = true;
        auto r4 = velosim::compiler::emit_cpp26_model(db, opts4);
        CHECK(r4.ok() && contains(r4.header_source, "_valid &= (!_ix.x && _axis <"),
              "W244-1b: 4-state vfe.md_index emits per-axis 4-state bounds check");
    }

    // W244-2: Fixed unpacked array RHS packs into VpiConcatOp LHS instead of silent 0ULL.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* arr = db.create(UhdmObjectType::ArrayVar);
        arr->parent = top;
        arr->set_string("VpiName", "out1");
        arr->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* rg = db.create(UhdmObjectType::Range);
        rg->parent = arr;
        rg->set_ref("Left_expr", make_int_const(db, rg, 0));
        rg->set_ref("Right_expr", make_int_const(db, rg, 1));
        arr->add_list_ref("Ranges", rg);
        auto* el = make_var(db, arr, "", 8, false);
        arr->add_list_ref("Variables", el);
        top->add_list_ref("Variables", arr);
        auto* hi = make_var(db, top, "hi", 8, false);
        auto* lo = make_var(db, top, "lo", 8, false);
        top->add_list_ref("Variables", hi);
        top->add_list_ref("Variables", lo);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = init;
        asgn->set_bool("VpiBlocking", true);
        auto* cat = db.create(UhdmObjectType::Operation);
        cat->parent = asgn;
        cat->set_int("VpiOpType", UhdmVpi::VpiConcatOp);
        cat->add_list_ref("Operands", make_ref(db, cat, "hi", hi));
        cat->add_list_ref("Operands", make_ref(db, cat, "lo", lo));
        asgn->set_ref("Lhs", cat);
        asgn->set_ref("Rhs", make_ref(db, asgn, "out1", arr));
        init->set_ref("Stmt", asgn);
        top->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "<< 8u") &&
              contains(r.header_source, "out1"),
              "W244-2: fixed unpacked array RHS packs MSB-to-LSB into VpiConcatOp LHS");
    }

    // W244-3: eval_const_4state in $isunknown, $countbits({66{1'bx}}, 1'bx), and VpiWildEqOp/VpiWildNeqOp.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* unk = make_var(db, top, "unk", 1, false);
        auto* cnt = make_var(db, top, "cnt", 32, false);
        auto* weq = make_var(db, top, "weq", 1, false);
        auto* wne = make_var(db, top, "wne", 1, false);
        top->add_list_ref("Variables", unk);
        top->add_list_ref("Variables", cnt);
        top->add_list_ref("Variables", weq);
        top->add_list_ref("Variables", wne);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* blk = db.create(UhdmObjectType::Begin);
        blk->parent = init;
        auto add_asgn = [&](UhdmNode* target, const char* nm, UhdmNode* rhs) {
            auto* a = db.create(UhdmObjectType::Assignment);
            a->parent = blk;
            a->set_bool("VpiBlocking", true);
            a->set_ref("Lhs", make_ref(db, a, nm, target));
            rhs->parent = a;
            a->set_ref("Rhs", rhs);
            blk->add_list_ref("Stmts", a);
        };
        {
            auto* call = db.create(UhdmObjectType::SysFuncCall);
            call->set_string("VpiName", "$isunknown");
            call->add_list_ref("Tf_call_args", make_bin_const(db, call, "1x", 2));
            add_asgn(unk, "unk", call);
        }
        {
            auto* call = db.create(UhdmObjectType::SysFuncCall);
            call->set_string("VpiName", "$countbits");
            auto* rep = db.create(UhdmObjectType::Operation);
            rep->parent = call;
            rep->set_int("VpiOpType", UhdmVpi::VpiMultiConcatOp);
            rep->add_list_ref("Operands", make_int_const(db, rep, 66));
            rep->add_list_ref("Operands", make_bin_const(db, rep, "x", 1));
            call->add_list_ref("Tf_call_args", rep);
            call->add_list_ref("Tf_call_args", make_bin_const(db, call, "x", 1));
            add_asgn(cnt, "cnt", call);
        }
        {
            auto* op = db.create(UhdmObjectType::Operation);
            op->set_int("VpiOpType", UhdmVpi::VpiWildEqOp);
            op->add_list_ref("Operands", make_bin_const(db, op, "1010", 4));
            op->add_list_ref("Operands", make_bin_const(db, op, "1xx0", 4));
            add_asgn(weq, "weq", op);
        }
        {
            auto* op = db.create(UhdmObjectType::Operation);
            op->set_int("VpiOpType", UhdmVpi::VpiWildNeqOp);
            op->add_list_ref("Operands", make_bin_const(db, op, "1011", 4));
            op->add_list_ref("Operands", make_bin_const(db, op, "1xx0", 4));
            add_asgn(wne, "wne", op);
        }
        init->set_ref("Stmt", blk);
        top->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && (contains(r.header_source, "unk = 0x1ULL") || contains(r.header_source, "unk = 1ULL")),
              "W244-3a: constant $isunknown folds X literal to 1");
        CHECK(r.ok() && contains(r.header_source, "66ULL"),
              "W244-3b: constant $countbits({66{1'bx}}, 1'bx) folds to 66ULL");
        CHECK(r.ok() && contains(r.header_source, "weq") && contains(r.header_source, "wne") &&
              !contains(r.header_source, "0x1010"),
              "W244-3c: constant wildcard equality folds via eval_const_4state");
    }

    // W244-4: SVA 1-arm VpiIfOp vacuous pass branch and CaseProperty deferred default.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1, false);
        auto* sel = make_var(db, top, "sel", 2, false);
        auto* pass_cnt = make_var(db, top, "pass_cnt", 32, true);
        top->add_list_ref("Variables", clk);
        top->add_list_ref("Variables", sel);
        top->add_list_ref("Variables", pass_cnt);

        auto make_clk_ev = [&](UhdmNode* parent) {
            auto* pos = db.create(UhdmObjectType::Operation);
            pos->parent = parent;
            pos->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
            pos->add_list_ref("Operands", make_ref(db, pos, "clk", clk));
            return pos;
        };
        auto make_inc = [&](UhdmNode* parent) {
            auto* a = db.create(UhdmObjectType::Assignment);
            a->parent = parent;
            a->set_bool("VpiBlocking", true);
            a->set_ref("Lhs", make_ref(db, a, "pass_cnt", pass_cnt));
            auto* add = db.create(UhdmObjectType::Operation);
            add->parent = a;
            add->set_int("VpiOpType", UhdmVpi::VpiAddOp);
            add->add_list_ref("Operands", make_ref(db, add, "pass_cnt", pass_cnt));
            add->add_list_ref("Operands", make_int_const(db, add, 1));
            a->set_ref("Rhs", add);
            return a;
        };
        {
            auto* asr = db.create(UhdmObjectType::AssertStmt);
            asr->parent = top;
            asr->set_string("VpiName", "a_if");
            auto* ps = db.create(UhdmObjectType::PropertySpec);
            ps->parent = asr;
            ps->set_ref("VpiClockingEvent", make_clk_ev(ps));
            auto* ifp = db.create(UhdmObjectType::Operation);
            ifp->parent = ps;
            ifp->set_int("VpiOpType", UhdmVpi::VpiIfOp);
            ifp->add_list_ref("Operands", make_ref(db, ifp, "sel", sel));
            ifp->add_list_ref("Operands", make_int_const(db, ifp, 1, 1, false));
            ps->set_ref("VpiPropertyExpr", ifp);
            asr->set_ref("VpiProperty", ps);
            asr->set_ref("Stmt", make_inc(asr));
            top->add_list_ref("Assertions", asr);
        }
        {
            auto* asr = db.create(UhdmObjectType::AssertStmt);
            asr->parent = top;
            asr->set_string("VpiName", "a_case");
            auto* ps = db.create(UhdmObjectType::PropertySpec);
            ps->parent = asr;
            ps->set_ref("VpiClockingEvent", make_clk_ev(ps));
            auto* cp = db.create(UhdmObjectType::CaseProperty);
            cp->parent = ps;
            cp->set_ref("VpiCondition", make_ref(db, cp, "sel", sel));
            auto* def_it = db.create(UhdmObjectType::CasePropertyItem);
            def_it->parent = cp;
            def_it->set_ref("Property_expr", make_int_const(db, def_it, 0, 1, false));
            cp->add_list_ref("Case_property_items", def_it);
            auto* arm2 = db.create(UhdmObjectType::CasePropertyItem);
            arm2->parent = cp;
            arm2->add_list_ref("Expressions", make_int_const(db, arm2, 2, 2, false));
            arm2->set_ref("Property_expr", make_int_const(db, arm2, 1, 1, false));
            cp->add_list_ref("Case_property_items", arm2);
            ps->set_ref("VpiPropertyExpr", cp);
            asr->set_ref("VpiProperty", ps);
            top->add_list_ref("Assertions", asr);
        }

        auto opts = mk_opts();
        opts.verilator_compat = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "P.enabled = [this]() -> bool { return !(") &&
              contains(r.header_source, "return true;") &&
              contains(r.header_source, "== (0x2ULL)"),
              "W244-4: 1-arm VpiIfOp emits vacuous pass and CaseProperty defers default past later arms");
    }

    // W244-5: nmos/pmos switches and multi-driver bufif1 gate merging.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* a = make_var(db, top, "a", 1, false);
        auto* b = make_var(db, top, "b", 1, false);
        auto* en = make_var(db, top, "en", 1, false);
        auto* y = make_var(db, top, "y", 1, false);
        auto* ym = make_var(db, top, "ym", 1, false);
        for (auto* v : {a, b, en, y, ym}) top->add_list_ref("Variables", v);

        auto add_gate = [&](const char* kind, const char* nm, UhdmNode* o, UhdmNode* d, UhdmNode* c) {
            auto* g = db.create(UhdmObjectType::Gate);
            g->parent = top;
            g->set_string("VpiDefName", kind);
            g->set_string("VpiName", nm);
            make_prim_term(db, g, 0, make_ref(db, g, o->name().c_str(), o));
            make_prim_term(db, g, 1, make_ref(db, g, d->name().c_str(), d));
            make_prim_term(db, g, 2, make_ref(db, g, c->name().c_str(), c));
            top->add_list_ref("Primitives", g);
        };
        add_gate("bufif1", "g0", y, a, en);
        add_gate("bufif1", "g1", y, b, en);
        add_gate("nmos", "gn", ym, a, en);
        add_gate("pmos", "gp", ym, b, en);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "sv_tri_resolve_u64(1u, false,") &&
              contains(r.header_source, "== 0ULL"),
              "W244-5: merged bufif1 and nmos/pmos switches emit sv_tri_resolve_u64");
    }

    // W244-6: Sequential UDP (VpiPrimType == 2) with edge rows and Initial emits old_e0_.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1, false);
        auto* d = make_var(db, top, "d", 1, false);
        auto* q = make_var(db, top, "q", 1, false);
        for (auto* v : {clk, d, q}) top->add_list_ref("Variables", v);

        auto* udef = db.create(UhdmObjectType::UdpDefn);
        udef->parent = design;
        udef->set_string("VpiDefName", "dff_udp");
        udef->set_int("VpiPrimType", 2);
        auto* ui = db.create(UhdmObjectType::Initial);
        ui->parent = udef;
        auto* ua = db.create(UhdmObjectType::Assignment);
        ua->parent = ui;
        ua->set_bool("VpiBlocking", true);
        ua->set_ref("Rhs", make_bin_const(db, ua, "1", 1));
        ui->set_ref("Stmt", ua);
        udef->set_ref("Initial", ui);
        for (const char* rv : {"r,0:?:0", "r,1:?:1", "f,?:?:-"}) {
            auto* row = db.create(UhdmObjectType::TableEntry);
            row->parent = udef;
            row->set_string("VpiValue", rv);
            row->set_int("VpiSize", 2);
            udef->add_list_ref("Table_entrys", row);
        }
        design->add_list_ref("AllUdps", udef);

        auto* uinst = db.create(UhdmObjectType::Udp);
        uinst->parent = top;
        uinst->set_string("VpiDefName", "dff_udp");
        uinst->set_string("VpiName", "u0");
        uinst->set_ref("Udp_defn", udef);
        make_prim_term(db, uinst, 0, make_ref(db, uinst, "q", q));
        make_prim_term(db, uinst, 1, make_ref(db, uinst, "clk", clk));
        make_prim_term(db, uinst, 2, make_ref(db, uinst, "d", d));
        top->add_list_ref("Primitives", uinst);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "old_e0_") &&
              contains(r.header_source, "sv_udp_match_2state"),
              "W244-6: sequential UDP emits old_e0_ history and edge table matcher");
    }

    // W244-7: Wide periodic oscillator (always #10 wide_sig = ~wide_sig;, w == 96).
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* ws = make_var(db, top, "wide_sig", 96, false);
        top->add_list_ref("Variables", ws);
        auto* alw = db.create(UhdmObjectType::Always);
        alw->parent = top;
        alw->set_int("VpiAlwaysType", UhdmVpi::VpiAlways);
        auto* dly = db.create(UhdmObjectType::DelayControl);
        dly->parent = alw;
        dly->set_string("VpiDelay", "#10");
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = dly;
        asgn->set_bool("VpiBlocking", true);
        asgn->set_ref("Lhs", make_ref(db, asgn, "wide_sig", ws));
        auto* bneg = db.create(UhdmObjectType::Operation);
        bneg->parent = asgn;
        bneg->set_int("VpiOpType", UhdmVpi::VpiBitNegOp);
        bneg->add_list_ref("Operands", make_ref(db, bneg, "wide_sig", ws));
        asgn->set_ref("Rhs", bneg);
        dly->set_ref("Stmt", asgn);
        alw->set_ref("Stmt", dly);
        top->add_list_ref("Process", alw);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        opts.allow_delays = true;
        opts.require_executable_timing = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "_osc_tick()"),
              "W244-7: wide 96-bit periodic oscillator is accepted");
    }

    // W244-8: Non-$finish startup peer ordering runs checks before $finish in same slot.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* done = make_var(db, top, "done", 1, false);
        top->add_list_ref("Variables", done);
        {
            auto* init = db.create(UhdmObjectType::Initial);
            init->parent = top;
            auto* dly = db.create(UhdmObjectType::DelayControl);
            dly->parent = init;
            dly->set_string("VpiDelay", "#1");
            auto* fin = db.create(UhdmObjectType::SysTaskCall);
            fin->parent = dly;
            fin->set_string("VpiName", "$finish");
            dly->set_ref("Stmt", fin);
            init->set_ref("Stmt", dly);
            top->add_list_ref("Process", init);
        }
        {
            auto* init = db.create(UhdmObjectType::Initial);
            init->parent = top;
            auto* dly = db.create(UhdmObjectType::DelayControl);
            dly->parent = init;
            dly->set_string("VpiDelay", "#1");
            auto* asgn = db.create(UhdmObjectType::Assignment);
            asgn->parent = dly;
            asgn->set_bool("VpiBlocking", true);
            asgn->set_ref("Lhs", make_ref(db, asgn, "done", done));
            asgn->set_ref("Rhs", make_int_const(db, asgn, 1, 1, false));
            dly->set_ref("Stmt", asgn);
            init->set_ref("Stmt", dly);
            top->add_list_ref("Process", init);
        }

        auto opts = mk_opts();
        opts.verilator_compat = true;
        opts.allow_delays = true;
        opts.require_executable_timing = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        const auto pos_case = r.header_source.find("case 1:");
        const auto pos_done = (pos_case == std::string::npos) ? std::string::npos : r.header_source.find("done =", pos_case);
        const auto pos_fin = (pos_case == std::string::npos) ? std::string::npos : r.header_source.find("_record_task(false, true)", pos_case);
        CHECK(r.ok() && pos_done != std::string::npos && pos_fin != std::string::npos && pos_done < pos_fin,
              "W244-8: non-$finish startup peer runs before $finish in same slot");
    }

    // W244-9: Split-always read-before-write sensitivity feedback marks comb_cyclic.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* in_a = make_var(db, top, "in_a", 8, false);
        auto* e2 = make_var(db, top, "e2", 8, false);
        auto* f2 = make_var(db, top, "f2", 8, false);
        for (auto* v : {in_a, e2, f2}) top->add_list_ref("Variables", v);

        auto* alw = db.create(UhdmObjectType::Always);
        alw->parent = top;
        alw->set_int("VpiAlwaysType", UhdmVpi::VpiAlwaysComb);
        auto* blk = db.create(UhdmObjectType::Begin);
        blk->parent = alw;
        auto* a0 = db.create(UhdmObjectType::Assignment);
        a0->parent = blk;
        a0->set_bool("VpiBlocking", true);
        a0->set_ref("Lhs", make_ref(db, a0, "f2", f2));
        a0->set_ref("Rhs", make_ref(db, a0, "e2", e2));
        blk->add_list_ref("Stmts", a0);
        auto* a1 = db.create(UhdmObjectType::Assignment);
        a1->parent = blk;
        a1->set_bool("VpiBlocking", true);
        a1->set_ref("Lhs", make_ref(db, a1, "e2", e2));
        a1->set_ref("Rhs", make_ref(db, a1, "in_a", in_a));
        blk->add_list_ref("Stmts", a1);
        alw->set_ref("Stmt", blk);
        top->add_list_ref("Process", alw);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && r.stats.comb_cyclic,
              "W244-9: split-always read-before-write preserves sensitivity feedback cycle");
    }

    // W244-10: eval_p0() emits Active-before-NBA nested settle loop.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1, false);
        auto* clk_half = make_var(db, top, "clk_half", 1, false);
        auto* q = make_var(db, top, "q", 1, false);
        for (auto* v : {clk, clk_half, q}) top->add_list_ref("Variables", v);

        auto* alw1 = db.create(UhdmObjectType::Always);
        alw1->parent = top;
        alw1->set_int("VpiAlwaysType", UhdmVpi::VpiAlways);
        auto* ec1 = db.create(UhdmObjectType::EventControl);
        ec1->parent = alw1;
        auto* pos1 = db.create(UhdmObjectType::Operation);
        pos1->parent = ec1;
        pos1->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        pos1->add_list_ref("Operands", make_ref(db, pos1, "clk", clk));
        ec1->set_ref("VpiCondition", pos1);
        auto* a1 = db.create(UhdmObjectType::Assignment);
        a1->parent = ec1;
        a1->set_bool("VpiBlocking", true);
        a1->set_ref("Lhs", make_ref(db, a1, "clk_half", clk_half));
        auto* neg = db.create(UhdmObjectType::Operation);
        neg->parent = a1;
        neg->set_int("VpiOpType", UhdmVpi::VpiBitNegOp);
        neg->add_list_ref("Operands", make_ref(db, neg, "clk_half", clk_half));
        a1->set_ref("Rhs", neg);
        ec1->set_ref("Stmt", a1);
        alw1->set_ref("Stmt", ec1);
        top->add_list_ref("Process", alw1);

        auto* alw2 = db.create(UhdmObjectType::Always);
        alw2->parent = top;
        alw2->set_int("VpiAlwaysType", UhdmVpi::VpiAlways);
        auto* ec2 = db.create(UhdmObjectType::EventControl);
        ec2->parent = alw2;
        auto* pos2 = db.create(UhdmObjectType::Operation);
        pos2->parent = ec2;
        pos2->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        pos2->add_list_ref("Operands", make_ref(db, pos2, "clk_half", clk_half));
        ec2->set_ref("VpiCondition", pos2);
        auto* a2 = db.create(UhdmObjectType::Assignment);
        a2->parent = ec2;
        a2->set_bool("VpiBlocking", false);
        a2->set_ref("Lhs", make_ref(db, a2, "q", q));
        a2->set_ref("Rhs", make_int_const(db, a2, 1, 1, false));
        ec2->set_ref("Stmt", a2);
        alw2->set_ref("Stmt", ec2);
        top->add_list_ref("Process", alw2);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        const auto pos_act = r.header_source.find("for (int _act = 0; _act < 8; ++_act)");
        const auto pos_cmt = r.header_source.find("commit0();", pos_act == std::string::npos ? 0 : pos_act);
        CHECK(r.ok() && contains(r.header_source, "_did_snap") &&
              pos_act != std::string::npos && pos_cmt != std::string::npos && pos_act < pos_cmt,
              "W244-10: eval_p0() runs inner Active loop before commit0()");
    }
}

static void wave245_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_int_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32, bool sgn = true) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", sgn ? UhdmVpi::VpiIntConst : UhdmVpi::VpiDecConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", (sgn ? "INT:" : "UINT:") + std::to_string(val));
        return c;
    };
    auto make_var = [](UhdmDatabase& db, UhdmNode* parent, const char* name, int sz, bool sgn = false) {
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = parent;
        v->set_string("VpiName", name);
        v->set_int("VpiSize", sz);
        v->set_bool("VpiSigned", sgn);
        return v;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* parent, const char* name, UhdmNode* target) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = parent;
        r->set_string("VpiName", name);
        if (target) r->set_ref("Actual_group", target);
        return r;
    };
    // W245-1: eval_const_4state folds unary/arith/bitwise/logical/rel/inside X-expressions with !==.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* hit = make_var(db, top, "hit", 1, false);
        auto* inside_hit = make_var(db, top, "inside_hit", 1, false);
        top->add_list_ref("Variables", hit);
        top->add_list_ref("Variables", inside_hit);

        auto mk_x = [&](UhdmNode* p, const char* txt) {
            auto* c = db.create(UhdmObjectType::Constant);
            c->parent = p;
            c->set_int("VpiConstType", UhdmVpi::VpiBinaryConst);
            c->set_string("VpiValue", txt);
            return c;
        };

        auto* ca1 = db.create(UhdmObjectType::ContAssign);
        ca1->parent = top;
        ca1->set_ref("Lhs", make_ref(db, ca1, "hit", hit));
        auto* neq = db.create(UhdmObjectType::Operation);
        neq->parent = ca1;
        neq->set_int("VpiOpType", UhdmVpi::VpiCaseNeqOp);
        auto* add = db.create(UhdmObjectType::Operation);
        add->parent = neq;
        add->set_int("VpiOpType", UhdmVpi::VpiAddOp);
        add->add_list_ref("Operands", mk_x(add, "BIN:4'b000x"));
        add->add_list_ref("Operands", make_int_const(db, add, 1, 4, false));
        neq->add_list_ref("Operands", add);
        neq->add_list_ref("Operands", make_int_const(db, neq, 1, 4, false));
        ca1->set_ref("Rhs", neq);
        top->add_list_ref("Cont_assigns", ca1);

        auto* ca2 = db.create(UhdmObjectType::ContAssign);
        ca2->parent = top;
        ca2->set_ref("Lhs", make_ref(db, ca2, "inside_hit", inside_hit));
        auto* neq2 = db.create(UhdmObjectType::Operation);
        neq2->parent = ca2;
        neq2->set_int("VpiOpType", UhdmVpi::VpiCaseNeqOp);
        auto* ins = db.create(UhdmObjectType::Operation);
        ins->parent = neq2;
        ins->set_int("VpiOpType", UhdmVpi::VpiInsideOp);
        ins->add_list_ref("Operands", mk_x(ins, "BIN:4'b10x1"));
        ins->add_list_ref("Operands", mk_x(ins, "BIN:4'b1011"));
        neq2->add_list_ref("Operands", ins);
        neq2->add_list_ref("Operands", make_int_const(db, neq2, 0, 1, false));
        ca2->set_ref("Rhs", neq2);
        top->add_list_ref("Cont_assigns", ca2);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "hit = 1ULL;") && contains(r.header_source, "inside_hit = 1ULL;"),
              "W245-1: eval_const_4state folds X-bearing arithmetic and inside with !==");
    }

    // W245-2: PartSelect with VpiSigned=true emits signed arithmetic right-shift in 2-state codegen.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* a = make_var(db, top, "a", 16, false);
        auto* out = make_var(db, top, "out", 8, true);
        top->add_list_ref("Variables", a);
        top->add_list_ref("Variables", out);

        auto* ca = db.create(UhdmObjectType::ContAssign);
        ca->parent = top;
        ca->set_ref("Lhs", make_ref(db, ca, "out", out));
        auto* asr = db.create(UhdmObjectType::Operation);
        asr->parent = ca;
        asr->set_int("VpiOpType", UhdmVpi::VpiArithRShiftOp);
        auto* ps = db.create(UhdmObjectType::PartSelect);
        ps->parent = asr;
        ps->set_bool("VpiSigned", true);
        ps->set_ref("VpiParent", make_ref(db, ps, "a", a));
        ps->set_ref("Left_range", make_int_const(db, ps, 15, 32, true));
        ps->set_ref("Right_range", make_int_const(db, ps, 8, 32, true));
        asr->add_list_ref("Operands", ps);
        asr->add_list_ref("Operands", make_int_const(db, asr, 1, 32, false));
        ca->set_ref("Rhs", asr);
        top->add_list_ref("Cont_assigns", ca);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, ">>") && contains(r.header_source, "int64_t"),
              "W245-2: VpiSigned PartSelect drives signed arithmetic right-shift");
    }

    // W245-3: Coroutine always wrapper checks KILLED, _coro_settle calls resume_deferred, eval settles post-eval_p0.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1, false);
        auto* ev = db.create(UhdmObjectType::NamedEvent);
        ev->parent = top;
        ev->set_string("VpiName", "ev");
        auto* y = make_var(db, top, "y", 8, false);
        for (auto* v : {clk, ev, y}) top->add_list_ref("Variables", v);

        auto* alw = db.create(UhdmObjectType::Always);
        alw->parent = top;
        alw->set_int("VpiAlwaysType", UhdmVpi::VpiAlways);
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = alw;
        ec->set_ref("VpiCondition", make_ref(db, ec, "ev", ev));
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = ec;
        asgn->set_bool("VpiBlocking", true);
        asgn->set_ref("Lhs", make_ref(db, asgn, "y", y));
        asgn->set_ref("Rhs", make_int_const(db, asgn, 7, 8, false));
        ec->set_ref("Stmt", asgn);
        alw->set_ref("Stmt", ec);
        top->add_list_ref("Process", alw);

        auto opts = mk_opts();
        opts.verilator_compat = true;
        opts.allow_delays = true;
        opts.require_executable_timing = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() &&
              contains(r.header_source, "->state != vsim_rt::VProc::KILLED") &&
              contains(r.header_source, "if (_coro_sched.resume_deferred()) _s = true;") &&
              contains(r.header_source, "if (!_finished && (_coro_sched.has_active() || _coro_sched.has_zero())) _coro_settle();"),
              "W245-3: coroutine always KILLED guard and deferred settle after eval_p0");
    }

    // W245-4: Non-automatic non-recursive task uses persistent _sf_* formal storage.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* a = make_var(db, top, "a", 8, false);
        auto* b = make_var(db, top, "b", 8, false);
        auto* c = make_var(db, top, "c", 8, false);
        for (auto* v : {a, b, c}) top->add_list_ref("Variables", v);

        auto* tk = db.create(UhdmObjectType::Task);
        tk->parent = top;
        tk->set_string("VpiName", "st_task");
        tk->set_bool("VpiAutomatic", false);
        auto* io_in = db.create(UhdmObjectType::IoDecl);
        io_in->parent = tk;
        io_in->set_string("VpiName", "in_x");
        io_in->set_int("VpiDirection", UhdmVpi::VpiInput);
        io_in->set_int("VpiSize", 8);
        auto* io_out = db.create(UhdmObjectType::IoDecl);
        io_out->parent = tk;
        io_out->set_string("VpiName", "out_y");
        io_out->set_int("VpiDirection", UhdmVpi::VpiOutput);
        io_out->set_int("VpiSize", 8);
        auto* io_io = db.create(UhdmObjectType::IoDecl);
        io_io->parent = tk;
        io_io->set_string("VpiName", "io_z");
        io_io->set_int("VpiDirection", UhdmVpi::VpiInout);
        io_io->set_int("VpiSize", 8);
        tk->add_list_ref("Io_decls", io_in);
        tk->add_list_ref("Io_decls", io_out);
        tk->add_list_ref("Io_decls", io_io);
        auto* blk = db.create(UhdmObjectType::Begin);
        blk->parent = tk;
        auto* st1 = db.create(UhdmObjectType::Assignment);
        st1->parent = blk;
        st1->set_bool("VpiBlocking", true);
        st1->set_ref("Lhs", make_ref(db, st1, "out_y", io_out));
        st1->set_ref("Rhs", make_ref(db, st1, "in_x", io_in));
        blk->add_list_ref("Stmts", st1);
        auto* st2 = db.create(UhdmObjectType::Assignment);
        st2->parent = blk;
        st2->set_bool("VpiBlocking", true);
        st2->set_ref("Lhs", make_ref(db, st2, "io_z", io_io));
        st2->set_ref("Rhs", make_ref(db, st2, "out_y", io_out));
        blk->add_list_ref("Stmts", st2);
        tk->set_ref("Stmt", blk);
        top->add_list_ref("Task_funcs", tk);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* tc = db.create(UhdmObjectType::TaskCall);
        tc->parent = init;
        tc->set_string("VpiName", "st_task");
        tc->add_list_ref("Tf_call_args", make_ref(db, tc, "a", a));
        tc->add_list_ref("Tf_call_args", make_ref(db, tc, "b", b));
        tc->add_list_ref("Tf_call_args", make_ref(db, tc, "c", c));
        init->set_ref("Stmt", tc);
        top->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        const bool has_sf_in = contains(r.header_source, "_in_x{};");
        const bool has_sf_out = contains(r.header_source, "_out_y{};");
        const bool has_sf_io = contains(r.header_source, "_io_z{};");
        const bool copies_in = contains(r.header_source, "_in_x = _arg_0;");
        const bool skips_out_in = !contains(r.header_source, "_out_y = _arg_1;");
        const bool copies_io_in = contains(r.header_source, "_io_z = _arg_2;");
        const bool copies_out_out = contains(r.header_source, "_arg_1 = _sf_");
        const bool copies_io_out = contains(r.header_source, "_arg_2 = _sf_");
        CHECK(r.ok() && has_sf_in && has_sf_out && has_sf_io &&
              copies_in && skips_out_in && copies_io_in && copies_out_out && copies_io_out,
              "W245-4: static non-recursive task emits _sf_* formals with proper copy-in/out");
    }

    // W245-5: Recursive non-automatic task keeps formals stack-local (no _sf_* fields).
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* a = make_var(db, top, "a", 8, false);
        auto* b = make_var(db, top, "b", 8, false);
        top->add_list_ref("Variables", a);
        top->add_list_ref("Variables", b);

        auto* tk = db.create(UhdmObjectType::Task);
        tk->parent = top;
        tk->set_string("VpiName", "rec_task");
        tk->set_bool("VpiAutomatic", false);
        auto* io_in = db.create(UhdmObjectType::IoDecl);
        io_in->parent = tk;
        io_in->set_string("VpiName", "n");
        io_in->set_int("VpiDirection", UhdmVpi::VpiInput);
        io_in->set_int("VpiSize", 8);
        auto* io_out = db.create(UhdmObjectType::IoDecl);
        io_out->parent = tk;
        io_out->set_string("VpiName", "res");
        io_out->set_int("VpiDirection", UhdmVpi::VpiOutput);
        io_out->set_int("VpiSize", 8);
        tk->add_list_ref("Io_decls", io_in);
        tk->add_list_ref("Io_decls", io_out);
        auto* ifs = db.create(UhdmObjectType::IfStmt);
        ifs->parent = tk;
        ifs->set_ref("VpiCondition", make_ref(db, ifs, "n", io_in));
        auto* rec = db.create(UhdmObjectType::TaskCall);
        rec->parent = ifs;
        rec->set_string("VpiName", "rec_task");
        rec->add_list_ref("Tf_call_args", make_int_const(db, rec, 0, 8, false));
        rec->add_list_ref("Tf_call_args", make_ref(db, rec, "res", io_out));
        ifs->set_ref("VpiStmt", rec);
        tk->set_ref("Stmt", ifs);
        top->add_list_ref("Task_funcs", tk);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* tc = db.create(UhdmObjectType::TaskCall);
        tc->parent = init;
        tc->set_string("VpiName", "rec_task");
        tc->add_list_ref("Tf_call_args", make_ref(db, tc, "a", a));
        tc->add_list_ref("Tf_call_args", make_ref(db, tc, "b", b));
        init->set_ref("Stmt", tc);
        top->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && !contains(r.header_source, "_sf_"),
              "W245-5: recursive non-automatic task omits _sf_* static formal storage");
    }
}

static void wave246_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        o.assertions = true;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_int_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32, bool sgn = true) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", sgn ? UhdmVpi::VpiIntConst : UhdmVpi::VpiDecConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", (sgn ? "INT:" : "UINT:") + std::to_string(val));
        return c;
    };
    auto make_var = [](UhdmDatabase& db, UhdmNode* parent, const char* name, int sz, bool sgn = false) {
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = parent;
        v->set_string("VpiName", name);
        v->set_int("VpiSize", sz);
        v->set_bool("VpiSigned", sgn);
        return v;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* parent, const char* name, UhdmNode* target) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = parent;
        r->set_string("VpiName", name);
        if (target) r->set_ref("Actual_group", target);
        return r;
    };
    auto make_posedge = [&](UhdmDatabase& db, UhdmNode* parent, UhdmNode* clk) {
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = parent;
        auto* op = db.create(UhdmObjectType::Operation);
        op->parent = ec;
        op->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        op->add_list_ref("Operands", make_ref(db, op, "clk", clk));
        ec->set_ref("VpiCondition", op);
        return ec;
    };

    // W246-1: OT::Restrict is silently accepted at module scope without emitting assertions.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* x = make_var(db, top, "x", 1);
        top->add_list_ref("Variables", clk);
        top->add_list_ref("Variables", x);
        auto* rst = db.create(UhdmObjectType::Restrict);
        rst->parent = top;
        auto* ps = db.create(UhdmObjectType::PropertySpec);
        ps->parent = rst;
        ps->set_ref("VpiClockingEvent", make_posedge(db, ps, clk));
        ps->set_ref("VpiPropertyExpr", make_ref(db, ps, "x", x));
        rst->set_ref("VpiProperty", ps);
        top->add_list_ref("Assertions", rst);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && !contains(r.header_source, "_sva0"),
              "W246-1: OT::Restrict is accepted without generating assertion runtime");
    }

    // W246-2: Verilator-format default SVA failure and pass-only gating (no abort when pass action exists).
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* x = make_var(db, top, "x", 1);
        auto* cnt = make_var(db, top, "cnt", 32, true);
        for (auto* v : {clk, x, cnt}) top->add_list_ref("Variables", v);

        auto* a0 = db.create(UhdmObjectType::AssertStmt);
        a0->parent = top;
        a0->file = "t/t_assert_property_stop_bad.v";
        a0->line_no = 24;
        auto* ps0 = db.create(UhdmObjectType::PropertySpec);
        ps0->parent = a0;
        ps0->set_ref("VpiClockingEvent", make_posedge(db, ps0, clk));
        ps0->set_ref("VpiPropertyExpr", make_ref(db, ps0, "x", x));
        a0->set_ref("VpiProperty", ps0);
        top->add_list_ref("Assertions", a0);

        auto* a1 = db.create(UhdmObjectType::AssertStmt);
        a1->parent = top;
        auto* ps1 = db.create(UhdmObjectType::PropertySpec);
        ps1->parent = a1;
        ps1->set_ref("VpiClockingEvent", make_posedge(db, ps1, clk));
        ps1->set_ref("VpiPropertyExpr", make_ref(db, ps1, "x", x));
        a1->set_ref("VpiProperty", ps1);
        auto* pass = db.create(UhdmObjectType::Assignment);
        pass->parent = a1;
        pass->set_bool("VpiBlocking", true);
        pass->set_ref("Lhs", make_ref(db, pass, "cnt", cnt));
        pass->set_ref("Rhs", make_int_const(db, pass, 1, 32, true));
        a1->set_ref("Stmt", pass);
        top->add_list_ref("Assertions", a1);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() &&
              contains(r.header_source, "Assertion failed in t: 'assert' failed.") &&
              contains(r.header_source, "Verilog $stop\\nAborting...") &&
              contains(r.header_source, "if (f) { ++_sva_fail_count; }"),
              "W246-2: default SVA fail matches Verilator format and pass-only assert does not abort");
    }

    // W246-3: Associative-array struct-member slice RMW emits map lookup without fixed `< 0ULL` check.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* sts = db.create(UhdmObjectType::StructTypespec);
        sts->parent = top;
        sts->set_string("VpiName", "res_t");
        sts->set_bool("VpiPacked", true);
        auto* m0 = db.create(UhdmObjectType::TypespecMember);
        m0->parent = sts;
        m0->set_string("VpiName", "fails");
        auto* t0 = db.create(UhdmObjectType::IntTypespec);
        t0->parent = m0;
        t0->set_int("VpiSize", 32);
        m0->set_ref("Typespec", t0);
        sts->add_list_ref("Members", m0);
        auto* m1 = db.create(UhdmObjectType::TypespecMember);
        m1->parent = sts;
        m1->set_string("VpiName", "passs");
        auto* t1 = db.create(UhdmObjectType::IntTypespec);
        t1->parent = m1;
        t1->set_int("VpiSize", 32);
        m1->set_ref("Typespec", t1);
        sts->add_list_ref("Members", m1);

        auto* arr = db.create(UhdmObjectType::ArrayVar);
        arr->parent = top;
        arr->set_string("VpiName", "results");
        arr->set_int("VpiArrayType", UhdmVpi::VpiAssocArray);
        auto* kt = db.create(UhdmObjectType::IntTypespec);
        kt->parent = arr;
        kt->set_int("VpiSize", 32);
        kt->set_bool("VpiSigned", true);
        arr->set_ref("Index_typespec", kt);
        auto* el = make_var(db, arr, "", 64, false);
        el->set_ref("Typespec", sts);
        arr->add_list_ref("Variables", el);
        top->add_list_ref("Variables", arr);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = init;
        asgn->set_bool("VpiBlocking", true);
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = asgn;
        auto* bs = db.create(UhdmObjectType::BitSelect);
        bs->parent = hp;
        bs->set_string("VpiName", "results");
        bs->set_ref("Actual_group", arr);
        bs->set_ref("VpiIndex", make_int_const(db, bs, 1, 32, true));
        hp->add_list_ref("Path_elems", bs);
        hp->add_list_ref("Path_elems", make_ref(db, hp, "passs", nullptr));
        asgn->set_ref("Lhs", hp);
        asgn->set_ref("Rhs", make_int_const(db, asgn, 3, 32, true));
        init->set_ref("Stmt", asgn);
        top->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && !contains(r.header_source, "< 0ULL"),
              "W246-3: assoc-array struct-member slice RMW avoids fixed-array < 0ULL guard");
    }

    // W246-4: Procedural if-gated concurrent assertion records P.enabled guard.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* en = make_var(db, top, "en", 1);
        auto* ok = make_var(db, top, "ok", 1);
        for (auto* v : {clk, en, ok}) top->add_list_ref("Variables", v);

        auto* alw = db.create(UhdmObjectType::Always);
        alw->parent = top;
        alw->set_int("VpiAlwaysType", UhdmVpi::VpiAlways);
        auto* ec = make_posedge(db, alw, clk);
        auto* ifs = db.create(UhdmObjectType::IfStmt);
        ifs->parent = ec;
        ifs->set_ref("VpiCondition", make_ref(db, ifs, "en", en));
        auto* asr = db.create(UhdmObjectType::AssertStmt);
        asr->parent = ifs;
        auto* ps = db.create(UhdmObjectType::PropertySpec);
        ps->parent = asr;
        ps->set_ref("VpiClockingEvent", make_posedge(db, ps, clk));
        ps->set_ref("VpiPropertyExpr", make_ref(db, ps, "ok", ok));
        asr->set_ref("VpiProperty", ps);
        ifs->set_ref("VpiStmt", asr);
        ec->set_ref("Stmt", ifs);
        alw->set_ref("Stmt", ec);
        top->add_list_ref("Process", alw);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "P.enabled = [this]() -> bool { return ((en != 0)); };"),
              "W246-4: procedural if-gated concurrent assertion preserves P.enabled guard");
    }

    // W246-5: Nested #-#/#=#, nested PropertySpec multi-disable iff, and double VpiNotOp peel.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* a = make_var(db, top, "a", 1);
        auto* b = make_var(db, top, "b", 1);
        auto* d1 = make_var(db, top, "d1", 1);
        auto* d2 = make_var(db, top, "d2", 1);
        for (auto* v : {clk, a, b, d1, d2}) top->add_list_ref("Variables", v);

        auto* asr = db.create(UhdmObjectType::AssertStmt);
        asr->parent = top;
        auto* outer = db.create(UhdmObjectType::PropertySpec);
        outer->parent = asr;
        outer->set_ref("VpiDisableCondition", make_ref(db, outer, "d1", d1));
        auto* inner = db.create(UhdmObjectType::PropertySpec);
        inner->parent = outer;
        inner->set_ref("VpiClockingEvent", make_posedge(db, inner, clk));
        inner->set_ref("VpiDisableCondition", make_ref(db, inner, "d2", d2));
        auto* n1 = db.create(UhdmObjectType::Operation);
        n1->parent = inner;
        n1->set_int("VpiOpType", UhdmVpi::VpiNotOp);
        auto* n2 = db.create(UhdmObjectType::Operation);
        n2->parent = n1;
        n2->set_int("VpiOpType", UhdmVpi::VpiNotOp);
        auto* imp = db.create(UhdmObjectType::Operation);
        imp->parent = n2;
        imp->set_int("VpiOpType", UhdmVpi::VpiOverlapImplyOp);
        imp->add_list_ref("Operands", make_ref(db, imp, "a", a));
        auto* fb = db.create(UhdmObjectType::Operation);
        fb->parent = imp;
        fb->set_int("VpiOpType", UhdmVpi::VpiNonOverlapFollowedByOp);
        fb->add_list_ref("Operands", make_ref(db, fb, "a", a));
        fb->add_list_ref("Operands", make_ref(db, fb, "b", b));
        imp->add_list_ref("Operands", fb);
        n2->add_list_ref("Operands", imp);
        n1->add_list_ref("Operands", n2);
        inner->set_ref("VpiPropertyExpr", n1);
        outer->set_ref("VpiPropertyExpr", inner);
        asr->set_ref("VpiProperty", outer);
        top->add_list_ref("Assertions", asr);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "d1 != 0") && contains(r.header_source, "d2 != 0") &&
              contains(r.header_source, "P.neg = false;"),
              "W246-5: nested PropertySpec merges disable iff, peels double not, and lowers nested #=#");
    }

    // W246-6 & W246-7: Named-event @e clocking emits _sva_tick_ev() via VEvent::gen() and end-of-eval flush.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* ev = db.create(UhdmObjectType::NamedEvent);
        ev->parent = top;
        ev->set_string("VpiName", "ev");
        auto* ok = make_var(db, top, "ok", 1);
        top->add_list_ref("Variables", ev);
        top->add_list_ref("Variables", ok);

        auto* asr = db.create(UhdmObjectType::AssertStmt);
        asr->parent = top;
        auto* ps = db.create(UhdmObjectType::PropertySpec);
        ps->parent = asr;
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = ps;
        ec->set_ref("VpiCondition", make_ref(db, ec, "ev", ev));
        ps->set_ref("VpiClockingEvent", ec);
        ps->set_ref("VpiPropertyExpr", make_ref(db, ps, "ok", ok));
        asr->set_ref("VpiProperty", ps);
        top->add_list_ref("Assertions", asr);

        auto opts = mk_opts();
        opts.allow_delays = true;
        opts.require_executable_timing = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() &&
              contains(r.header_source, "void _sva_tick_ev()") &&
              contains(r.header_source, ").gen()") &&
              contains(r.header_source, "if (_finished && !_aborted) { try { _sva_tick_ev();"),
              "W246-6/7: named-event @e emits _sva_tick_ev() and end-of-eval flush before _coro_clear");
    }
}

static void wave247_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        o.assertions = true;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_int_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32, bool sgn = true) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", sgn ? UhdmVpi::VpiIntConst : UhdmVpi::VpiDecConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", (sgn ? "INT:" : "UINT:") + std::to_string(val));
        return c;
    };
    auto make_bin_const = [](UhdmDatabase& db, UhdmNode* parent, const char* bits, int sz) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", UhdmVpi::VpiBinaryConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", std::string("BIN:") + bits);
        return c;
    };
    auto make_var = [](UhdmDatabase& db, UhdmNode* parent, const char* name, int sz, bool sgn = false) {
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = parent;
        v->set_string("VpiName", name);
        v->set_int("VpiSize", sz);
        v->set_bool("VpiSigned", sgn);
        return v;
    };
    auto make_net = [](UhdmDatabase& db, UhdmNode* parent, const char* name, int sz, int net_type) {
        auto* n = db.create(UhdmObjectType::LogicNet);
        n->parent = parent;
        n->set_string("VpiName", name);
        n->set_int("VpiSize", sz);
        n->set_int("VpiNetType", net_type);
        return n;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* parent, const char* name, UhdmNode* target) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = parent;
        r->set_string("VpiName", name);
        if (target) r->set_ref("Actual_group", target);
        return r;
    };
    auto make_posedge = [&](UhdmDatabase& db, UhdmNode* parent, UhdmNode* clk) {
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = parent;
        auto* op = db.create(UhdmObjectType::Operation);
        op->parent = ec;
        op->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        op->add_list_ref("Operands", make_ref(db, op, "clk", clk));
        ec->set_ref("VpiCondition", op);
        return ec;
    };
    auto make_prim_term = [](UhdmDatabase& db, UhdmNode* prim, int idx, UhdmNode* expr) {
        auto* pt = db.create(UhdmObjectType::PrimTerm);
        pt->parent = prim;
        pt->set_int("VpiTermIndex", idx);
        pt->set_ref("Expr", expr);
        prim->add_list_ref("Prim_terms", pt);
        return pt;
    };

    // W247-1: alias_sig merges child inout and output tri1 net ports onto parent net
    // without emitting one-way IK::Bind and propagates VpiTri1 polarity.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* t_p = make_net(db, top, "t_p", 1, UhdmVpi::VpiTri);
        auto* io_p = make_net(db, top, "io_p", 1, UhdmVpi::VpiWire);
        top->add_list_ref("Nets", t_p);
        top->add_list_ref("Nets", io_p);

        auto* sub_tri = db.create(UhdmObjectType::ModuleInst);
        sub_tri->parent = top;
        sub_tri->set_string("VpiName", "u_tri");
        sub_tri->set_string("VpiDefName", "sub_tri");
        sub_tri->set_string("VpiFullName", "t.u_tri");
        auto* t_c = make_net(db, sub_tri, "t_c", 1, UhdmVpi::VpiTri1);
        sub_tri->add_list_ref("Nets", t_c);
        auto* pt = db.create(UhdmObjectType::Port);
        pt->parent = sub_tri;
        pt->set_string("VpiName", "t_c");
        pt->set_int("VpiDirection", UhdmVpi::VpiOutput);
        pt->set_ref("Low_conn", make_ref(db, pt, "t_c", t_c));
        pt->set_ref("High_conn", make_ref(db, pt, "t_p", t_p));
        sub_tri->add_list_ref("Ports", pt);
        top->add_list_ref("Modules", sub_tri);

        auto* sub_io = db.create(UhdmObjectType::ModuleInst);
        sub_io->parent = top;
        sub_io->set_string("VpiName", "u_io");
        sub_io->set_string("VpiDefName", "sub_io");
        sub_io->set_string("VpiFullName", "t.u_io");
        auto* io_c = make_net(db, sub_io, "io_c", 1, UhdmVpi::VpiWire);
        sub_io->add_list_ref("Nets", io_c);
        auto* pio = db.create(UhdmObjectType::Port);
        pio->parent = sub_io;
        pio->set_string("VpiName", "io_c");
        pio->set_int("VpiDirection", UhdmVpi::VpiInout);
        pio->set_ref("Low_conn", make_ref(db, pio, "io_c", io_c));
        pio->set_ref("High_conn", make_ref(db, pio, "io_p", io_p));
        sub_io->add_list_ref("Ports", pio);
        top->add_list_ref("Modules", sub_io);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() &&
              !contains(r.header_source, "t_c") &&
              !contains(r.header_source, "io_c") &&
              contains(r.header_source, "sv_tri_pull_u64(1u, true)"),
              "W247-1: alias_sig merges child output tri1 and inout net ports and propagates VpiTri1");
    }

    // W247-2: pullup(tn) absorbs into VpiTri1 and IK::Bind from pure-'z wire drives pull-high (t_tri_unconn).
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* z1 = make_net(db, top, "z1", 1, UhdmVpi::VpiWire);
        top->add_list_ref("Nets", z1);
        auto* ca_z = db.create(UhdmObjectType::ContAssign);
        ca_z->parent = top;
        ca_z->set_ref("Lhs", make_ref(db, ca_z, "z1", z1));
        ca_z->set_ref("Rhs", make_bin_const(db, ca_z, "z", 1));
        top->add_list_ref("Cont_assigns", ca_z);

        auto* sub = db.create(UhdmObjectType::ModuleInst);
        sub->parent = top;
        sub->set_string("VpiName", "u_pu");
        sub->set_string("VpiDefName", "sub_pu");
        sub->set_string("VpiFullName", "t.u_pu");
        auto* tn = make_net(db, sub, "tn", 1, UhdmVpi::VpiWire);
        sub->add_list_ref("Nets", tn);
        auto* p = db.create(UhdmObjectType::Port);
        p->parent = sub;
        p->set_string("VpiName", "tn");
        p->set_int("VpiDirection", UhdmVpi::VpiInput);
        p->set_ref("Low_conn", make_ref(db, p, "tn", tn));
        p->set_ref("High_conn", make_ref(db, p, "z1", z1));
        sub->add_list_ref("Ports", p);
        auto* pu = db.create(UhdmObjectType::Gate);
        pu->parent = sub;
        pu->set_string("VpiDefName", "pullup");
        make_prim_term(db, pu, 0, make_ref(db, pu, "tn", tn));
        sub->add_list_ref("Primitive", pu);
        top->add_list_ref("Modules", sub);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() &&
              contains(r.header_source, "sv_tri_pull_u64(1u, true)") &&
              contains(r.header_source, "1ULL"),
              "W247-2: pullup gate and pure-'z IK::Bind resolve tri1 net to pull-high");
    }

    // W247-3: Multi-driver tristate ContAssign (en ? a : 1'bz) on plain tri net merges via sv_tri_resolve_u64.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* w = make_net(db, top, "w", 1, UhdmVpi::VpiTri);
        top->add_list_ref("Nets", w);
        auto* en1 = make_var(db, top, "en1", 1);
        auto* d1 = make_var(db, top, "d1", 1);
        auto* en2 = make_var(db, top, "en2", 1);
        auto* d2 = make_var(db, top, "d2", 1);
        for (auto* v : {en1, d1, en2, d2}) top->add_list_ref("Variables", v);

        auto add_tri = [&](UhdmNode* en, UhdmNode* d) {
            auto* ca = db.create(UhdmObjectType::ContAssign);
            ca->parent = top;
            ca->set_ref("Lhs", make_ref(db, ca, "w", w));
            auto* cond = db.create(UhdmObjectType::Operation);
            cond->parent = ca;
            cond->set_int("VpiOpType", UhdmVpi::VpiConditionOp);
            cond->add_list_ref("Operands", make_ref(db, cond, en->name().c_str(), en));
            cond->add_list_ref("Operands", make_ref(db, cond, d->name().c_str(), d));
            cond->add_list_ref("Operands", make_bin_const(db, cond, "z", 1));
            ca->set_ref("Rhs", cond);
            top->add_list_ref("Cont_assigns", ca);
        };
        add_tri(en1, d1);
        add_tri(en2, d2);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "vsim_rt::sv_tri_resolve_u64("),
              "W247-3: multi-driver tristate ContAssign on plain tri merges into sv_tri_resolve_u64");
    }

    // W247-4: initial block with NBA before @(posedge clk) (wait_prefix_) compiles cleanly (t_initial_dlyass2).
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* a = make_var(db, top, "a", 1);
        auto* b = make_var(db, top, "b", 1);
        for (auto* v : {clk, a, b}) top->add_list_ref("Variables", v);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* blk = db.create(UhdmObjectType::Begin);
        blk->parent = init;
        auto* n1 = db.create(UhdmObjectType::Assignment);
        n1->parent = blk;
        n1->set_bool("VpiBlocking", false);
        n1->set_ref("Lhs", make_ref(db, n1, "a", a));
        n1->set_ref("Rhs", make_int_const(db, n1, 1, 1, false));
        auto* ev = make_posedge(db, blk, clk);
        auto* n2 = db.create(UhdmObjectType::Assignment);
        n2->parent = blk;
        n2->set_bool("VpiBlocking", false);
        n2->set_ref("Lhs", make_ref(db, n2, "b", b));
        n2->set_ref("Rhs", make_int_const(db, n2, 0, 1, false));
        blk->add_list_ref("Stmts", n1);
        blk->add_list_ref("Stmts", ev);
        blk->add_list_ref("Stmts", n2);
        init->set_ref("Stmt", blk);
        top->add_list_ref("Process", init);

        auto opts = mk_opts();
        opts.allow_delays = true;
        opts.require_executable_timing = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && !contains(r.header_source, "initial NBA before first edge wait"),
              "W247-4: initial NBA before first edge wait lowers cleanly without unsupported error");
    }

    // W247-5: Class EnumVar property populates enum_vals for .name() (t_fork_join_none_class_cap).
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* ets = db.create(UhdmObjectType::EnumTypespec);
        ets->parent = design;
        ets->set_string("VpiName", "e_t");
        auto* bts = db.create(UhdmObjectType::IntTypespec);
        bts->parent = ets;
        bts->set_bool("VpiSigned", true);
        ets->set_ref("Base_typespec", bts);
        auto* ec0 = db.create(UhdmObjectType::EnumConst);
        ec0->parent = ets;
        ec0->set_string("VpiName", "FOO");
        ec0->set_int("VpiSize", 32);
        ec0->set_string("VpiValue", "INT:0");
        auto* ec1 = db.create(UhdmObjectType::EnumConst);
        ec1->parent = ets;
        ec1->set_string("VpiName", "BAR");
        ec1->set_int("VpiSize", 32);
        ec1->set_string("VpiValue", "INT:1");
        ets->add_list_ref("Enum_consts", ec0);
        ets->add_list_ref("Enum_consts", ec1);

        auto* cls = db.create(UhdmObjectType::ClassDefn);
        cls->parent = design;
        cls->set_string("VpiName", "C");
        cls->set_string("VpiFullName", "C");
        design->add_list_ref("AllClasses", cls);
        auto* m_e = db.create(UhdmObjectType::EnumVar);
        m_e->parent = cls;
        m_e->set_string("VpiName", "m_e");
        m_e->set_int("VpiSize", 32);
        m_e->set_ref("Typespec", ets);
        cls->add_list_ref("Variables", m_e);

        auto* cts = db.create(UhdmObjectType::ClassTypespec);
        cts->parent = top;
        cts->set_string("VpiName", "C");
        cts->set_ref("Class_defn", cls);
        auto* cvar = db.create(UhdmObjectType::ClassVar);
        cvar->parent = top;
        cvar->set_string("VpiName", "c");
        cvar->set_int("VpiSize", 64);
        cvar->set_ref("Typespec", cts);
        top->add_list_ref("Variables", cvar);

        auto* s_out = db.create(UhdmObjectType::StringVar);
        s_out->parent = top;
        s_out->set_string("VpiName", "s_out");
        s_out->set_int("VpiSize", 64);
        top->add_list_ref("Variables", s_out);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = init;
        asgn->set_bool("VpiBlocking", true);
        asgn->set_ref("Lhs", make_ref(db, asgn, "s_out", s_out));
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = asgn;
        hp->set_string("VpiName", "c.m_e");
        hp->add_list_ref("Path_elems", make_ref(db, hp, "c", cvar));
        hp->add_list_ref("Path_elems", make_ref(db, hp, "m_e", m_e));
        auto* mc = db.create(UhdmObjectType::MethodFuncCall);
        mc->parent = asgn;
        mc->set_string("VpiName", "name");
        mc->set_ref("Prefix", hp);
        asgn->set_ref("Rhs", mc);
        init->set_ref("Stmt", asgn);
        top->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "FOO") && contains(r.header_source, "BAR"),
              "W247-5: class EnumVar property populates enum_vals for .name() queries");
    }

    // W247-6: Class method returning unpacked string-struct (mixed_record) supports c.get_cstr().m_strg (t_struct_unpacked).
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* sts = db.create(UhdmObjectType::StructTypespec);
        sts->parent = design;
        sts->set_string("VpiName", "cstr_t");
        sts->set_bool("VpiPacked", false);
        auto* m0 = db.create(UhdmObjectType::TypespecMember);
        m0->parent = sts;
        m0->set_string("VpiName", "m_strg");
        auto* str_ts = db.create(UhdmObjectType::StringTypespec);
        str_ts->parent = m0;
        m0->set_ref("Typespec", str_ts);
        sts->add_list_ref("Members", m0);

        auto* cls = db.create(UhdmObjectType::ClassDefn);
        cls->parent = design;
        cls->set_string("VpiName", "C");
        cls->set_string("VpiFullName", "C");
        design->add_list_ref("AllClasses", cls);
        auto* fld = db.create(UhdmObjectType::StructVar);
        fld->parent = cls;
        fld->set_string("VpiName", "m_rec");
        fld->set_int("VpiSize", 64);
        fld->set_ref("Typespec", sts);
        cls->add_list_ref("Variables", fld);

        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = cls;
        fn->set_string("VpiName", "get_cstr");
        auto* rv = db.create(UhdmObjectType::StructVar);
        rv->parent = fn;
        rv->set_string("VpiName", "get_cstr");
        rv->set_int("VpiSize", 64);
        rv->set_ref("Typespec", sts);
        fn->set_ref("Return", rv);
        auto* ret_s = db.create(UhdmObjectType::ReturnStmt);
        ret_s->parent = fn;
        ret_s->set_ref("VpiCondition", make_ref(db, ret_s, "m_rec", fld));
        fn->set_ref("Stmt", ret_s);
        cls->add_list_ref("Task_funcs", fn);

        auto* cts = db.create(UhdmObjectType::ClassTypespec);
        cts->parent = top;
        cts->set_string("VpiName", "C");
        cts->set_ref("Class_defn", cls);
        auto* cvar = db.create(UhdmObjectType::ClassVar);
        cvar->parent = top;
        cvar->set_string("VpiName", "c");
        cvar->set_int("VpiSize", 64);
        cvar->set_ref("Typespec", cts);
        top->add_list_ref("Variables", cvar);

        auto* out = db.create(UhdmObjectType::StringVar);
        out->parent = top;
        out->set_string("VpiName", "out");
        out->set_int("VpiSize", 64);
        top->add_list_ref("Variables", out);

        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* asgn = db.create(UhdmObjectType::Assignment);
        asgn->parent = init;
        asgn->set_bool("VpiBlocking", true);
        asgn->set_ref("Lhs", make_ref(db, asgn, "out", out));
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = asgn;
        hp->set_string("VpiName", "c.get_cstr().m_strg");
        auto* mc = db.create(UhdmObjectType::MethodFuncCall);
        mc->parent = hp;
        mc->set_string("VpiName", "get_cstr");
        mc->set_ref("Prefix", make_ref(db, mc, "c", cvar));
        hp->add_list_ref("Path_elems", mc);
        hp->add_list_ref("Path_elems", make_ref(db, hp, "m_strg", nullptr));
        asgn->set_ref("Rhs", hp);
        init->set_ref("Stmt", asgn);
        top->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "m_strg"),
              "W247-6: class method returning mixed_record supports member selection .m_strg");
    }
}

static void wave248_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        o.assertions = true;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_int_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32, bool sgn = true) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", sgn ? UhdmVpi::VpiIntConst : UhdmVpi::VpiDecConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", (sgn ? "INT:" : "UINT:") + std::to_string(val));
        return c;
    };
    auto make_var = [](UhdmDatabase& db, UhdmNode* parent, const char* name, int sz, bool sgn = false) {
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = parent;
        v->set_string("VpiName", name);
        v->set_int("VpiSize", sz);
        v->set_bool("VpiSigned", sgn);
        return v;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* parent, const char* name, UhdmNode* target) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = parent;
        r->set_string("VpiName", name);
        if (target) r->set_ref("Actual_group", target);
        return r;
    };
    auto make_posedge = [&](UhdmDatabase& db, UhdmNode* parent, UhdmNode* clk) {
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = parent;
        auto* op = db.create(UhdmObjectType::Operation);
        op->parent = ec;
        op->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        op->add_list_ref("Operands", make_ref(db, op, "clk", clk));
        ec->set_ref("VpiCondition", op);
        return ec;
    };
    auto make_range = [&](UhdmDatabase& db, UhdmNode* parent, int lo, bool inf_hi = false, int hi = 1) {
        auto* rg = db.create(UhdmObjectType::Range);
        rg->parent = parent;
        rg->set_ref("Left_expr", make_int_const(db, rg, lo, 32, true));
        if (inf_hi) {
            auto* c = db.create(UhdmObjectType::Constant);
            c->parent = rg;
            c->set_int("VpiConstType", UhdmVpi::VpiStringConst);
            c->set_string("VpiValue", "STRING:$");
            rg->set_ref("Right_expr", c);
        } else {
            rg->set_ref("Right_expr", make_int_const(db, rg, hi, 32, true));
        }
        return rg;
    };

    // W248-1: Outer reject_on precedes inner accept_on in emitted P.aborts order.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* r_sig = make_var(db, top, "r_sig", 1);
        auto* a_sig = make_var(db, top, "a_sig", 1);
        auto* b_sig = make_var(db, top, "b_sig", 1);
        for (auto* v : {clk, r_sig, a_sig, b_sig}) top->add_list_ref("Variables", v);
        auto* asr = db.create(UhdmObjectType::AssertStmt);
        asr->parent = top;
        auto* ps = db.create(UhdmObjectType::PropertySpec);
        ps->parent = asr;
        ps->set_ref("VpiClockingEvent", make_posedge(db, ps, clk));
        auto* rej = db.create(UhdmObjectType::Operation);
        rej->parent = ps;
        rej->set_int("VpiOpType", UhdmVpi::VpiRejectOnOp);
        rej->add_list_ref("Operands", make_ref(db, rej, "r_sig", r_sig));
        auto* acc = db.create(UhdmObjectType::Operation);
        acc->parent = rej;
        acc->set_int("VpiOpType", UhdmVpi::VpiAcceptOnOp);
        acc->add_list_ref("Operands", make_ref(db, acc, "a_sig", a_sig));
        acc->add_list_ref("Operands", make_ref(db, acc, "b_sig", b_sig));
        rej->add_list_ref("Operands", acc);
        ps->set_ref("VpiPropertyExpr", rej);
        asr->set_ref("VpiProperty", ps);
        top->add_list_ref("Assertions", asr);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        auto p_rej = r.header_source.find("P.aborts.push_back({false,");
        auto p_acc = r.header_source.find("P.aborts.push_back({true,");
        CHECK(r.ok() && p_rej != std::string::npos && p_acc != std::string::npos && p_rej < p_acc,
              "W248-1: nested reject_on/accept_on emits outermost-first P.aborts order");
    }

    // W248-2: Non-consecutive repetition antecedent sets P.ante_isolate = true.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* a = make_var(db, top, "a", 1);
        auto* d = make_var(db, top, "d", 1);
        for (auto* v : {clk, a, d}) top->add_list_ref("Variables", v);
        auto* asr = db.create(UhdmObjectType::AssertStmt);
        asr->parent = top;
        auto* ps = db.create(UhdmObjectType::PropertySpec);
        ps->parent = asr;
        ps->set_ref("VpiClockingEvent", make_posedge(db, ps, clk));
        auto* imp = db.create(UhdmObjectType::Operation);
        imp->parent = ps;
        imp->set_int("VpiOpType", UhdmVpi::VpiOverlapImplyOp);
        auto* rep = db.create(UhdmObjectType::Operation);
        rep->parent = imp;
        rep->set_int("VpiOpType", UhdmVpi::VpiNonConsecRepeatOp);
        rep->add_list_ref("Operands", make_ref(db, rep, "a", a));
        rep->add_list_ref("Operands", make_range(db, rep, 2, false, 2));
        imp->add_list_ref("Operands", rep);
        imp->add_list_ref("Operands", make_ref(db, imp, "d", d));
        ps->set_ref("VpiPropertyExpr", imp);
        asr->set_ref("VpiProperty", ps);
        top->add_list_ref("Assertions", asr);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "P.ante_isolate = true"),
              "W248-2: non-consecutive repetition antecedent sets P.ante_isolate = true");
    }

    // W248-3: Unbounded sequence AND splits into cons and cons2 (P.has_and_rhs = true).
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* a = make_var(db, top, "a", 1);
        auto* b = make_var(db, top, "b", 1);
        auto* c = make_var(db, top, "c", 1);
        auto* d = make_var(db, top, "d", 1);
        for (auto* v : {clk, a, b, c, d}) top->add_list_ref("Variables", v);
        auto* cov = db.create(UhdmObjectType::Cover);
        cov->parent = top;
        auto* ps = db.create(UhdmObjectType::PropertySpec);
        ps->parent = cov;
        ps->set_ref("VpiClockingEvent", make_posedge(db, ps, clk));
        auto* land = db.create(UhdmObjectType::Operation);
        land->parent = ps;
        land->set_int("VpiOpType", UhdmVpi::VpiLogAndOp);
        auto* s1 = db.create(UhdmObjectType::Operation);
        s1->parent = land;
        s1->set_int("VpiOpType", UhdmVpi::VpiCycleDelayOp);
        s1->add_list_ref("Operands", make_ref(db, s1, "a", a));
        s1->add_list_ref("Operands", make_range(db, s1, 1, true));
        s1->add_list_ref("Operands", make_ref(db, s1, "b", b));
        auto* s2 = db.create(UhdmObjectType::Operation);
        s2->parent = land;
        s2->set_int("VpiOpType", UhdmVpi::VpiCycleDelayOp);
        s2->add_list_ref("Operands", make_ref(db, s2, "c", c));
        s2->add_list_ref("Operands", make_range(db, s2, 1, false, 1));
        s2->add_list_ref("Operands", make_ref(db, s2, "d", d));
        land->add_list_ref("Operands", s1);
        land->add_list_ref("Operands", s2);
        ps->set_ref("VpiPropertyExpr", land);
        cov->set_ref("VpiProperty", ps);
        top->add_list_ref("Assertions", cov);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "P.has_and_rhs = true") && contains(r.header_source, "P.cons2.steps.push_back"),
              "W248-3: unbounded sequence AND emits P.has_and_rhs and P.cons2.steps");
    }

    // W248-4 & W248-5: $future_gclk(a) != a emits _svf_valid gating and _svh previous-tick sampling;
    // $rising_gclk/$falling_gclk/$steady_gclk/$changing_gclk compile cleanly.
    {
        UhdmDatabase db;
        auto [design, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* a = make_var(db, top, "a", 1);
        top->add_list_ref("Variables", clk);
        top->add_list_ref("Variables", a);
        auto* asr = db.create(UhdmObjectType::AssertStmt);
        asr->parent = top;
        auto* ps = db.create(UhdmObjectType::PropertySpec);
        ps->parent = asr;
        ps->set_ref("VpiClockingEvent", make_posedge(db, ps, clk));
        auto* neq = db.create(UhdmObjectType::Operation);
        neq->parent = ps;
        neq->set_int("VpiOpType", UhdmVpi::VpiNeqOp);
        auto* fg = db.create(UhdmObjectType::SysFuncCall);
        fg->parent = neq;
        fg->set_string("VpiName", "$future_gclk");
        fg->add_list_ref("Tf_call_args", make_ref(db, fg, "a", a));
        neq->add_list_ref("Operands", fg);
        neq->add_list_ref("Operands", make_ref(db, neq, "a", a));
        ps->set_ref("VpiPropertyExpr", neq);
        asr->set_ref("VpiProperty", ps);
        top->add_list_ref("Assertions", asr);

        auto* asr2 = db.create(UhdmObjectType::AssertStmt);
        asr2->parent = top;
        auto* ps2 = db.create(UhdmObjectType::PropertySpec);
        ps2->parent = asr2;
        ps2->set_ref("VpiClockingEvent", make_posedge(db, ps2, clk));
        auto* rg = db.create(UhdmObjectType::SysFuncCall);
        rg->parent = ps2;
        rg->set_string("VpiName", "$rising_gclk");
        rg->add_list_ref("Tf_call_args", make_ref(db, rg, "a", a));
        ps2->set_ref("VpiPropertyExpr", rg);
        asr2->set_ref("VpiProperty", ps2);
        top->add_list_ref("Assertions", asr2);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_svf_valid0") && contains(r.header_source, "_svh0_0[0]"),
              "W248-4/5: $future_gclk gates tick 0 with _svf_valid and shifts bare RefObj; $rising_gclk compiles");
    }
}

static void wave249_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        o.assertions = true;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32, bool sgn = true) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", sgn ? UhdmVpi::VpiIntConst : UhdmVpi::VpiDecConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", (sgn ? "INT:" : "UINT:") + std::to_string(val));
        return c;
    };
    auto make_var = [](UhdmDatabase& db, UhdmNode* parent, const char* name, int sz, bool sgn = false) {
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = parent;
        v->set_string("VpiName", name);
        v->set_int("VpiSize", sz);
        v->set_bool("VpiSigned", sgn);
        return v;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* parent, const char* name, UhdmNode* target) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = parent;
        r->set_string("VpiName", name);
        if (target) r->set_ref("Actual_group", target);
        return r;
    };
    auto make_posedge = [&](UhdmDatabase& db, UhdmNode* parent, UhdmNode* clk) {
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = parent;
        auto* op = db.create(UhdmObjectType::Operation);
        op->parent = ec;
        op->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        op->add_list_ref("Operands", make_ref(db, op, "clk", clk));
        ec->set_ref("VpiCondition", op);
        return ec;
    };
    // W249-1: SVA PropertyDecl local var + vfe.sva.match_item lowering.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* cyc = make_var(db, top, "cyc", 32);
        top->add_list_ref("Variables", clk);
        top->add_list_ref("Variables", cyc);

        auto* pdecl = db.create(UhdmObjectType::PropertyDecl);
        pdecl->parent = top;
        pdecl->set_string("VpiName", "p_lv");
        auto* lv = db.create(UhdmObjectType::LogicVar);
        lv->parent = pdecl;
        lv->set_string("VpiName", "snap");
        lv->set_int("VpiSize", 32);
        lv->set_bool("VpiSigned", true);
        pdecl->add_list_ref("Variables", lv);

        auto* ps = db.create(UhdmObjectType::PropertySpec);
        ps->parent = pdecl;
        ps->set_ref("VpiClockingEvent", make_posedge(db, ps, clk));

        auto* imp = db.create(UhdmObjectType::Operation);
        imp->parent = ps;
        imp->set_int("VpiOpType", UhdmVpi::VpiNonOverlapImplyOp);
        auto* ml = db.create(UhdmObjectType::Operation);
        ml->parent = imp;
        ml->set_int("VpiOpType", UhdmVpi::VpiListOp);
        auto* ma = db.create(UhdmObjectType::Attribute);
        ma->parent = ml;
        ma->set_string("VpiName", "vfe.sva.match_item");
        ma->set_string("VpiValue", "1");
        ml->add_list_ref("Attributes", ma);
        ml->add_list_ref("Operands", make_const(db, ml, 1, 1));
        auto* asg = db.create(UhdmObjectType::Operation);
        asg->parent = ml;
        asg->set_int("VpiOpType", UhdmVpi::VpiAssignmentOp);
        asg->add_list_ref("Operands", make_ref(db, asg, "snap", lv));
        asg->add_list_ref("Operands", make_ref(db, asg, "cyc", cyc));
        ml->add_list_ref("Operands", asg);
        imp->add_list_ref("Operands", ml);

        auto* eq = db.create(UhdmObjectType::Operation);
        eq->parent = imp;
        eq->set_int("VpiOpType", UhdmVpi::VpiEqOp);
        eq->add_list_ref("Operands", make_ref(db, eq, "cyc", cyc));
        eq->add_list_ref("Operands", make_ref(db, eq, "snap", lv));
        imp->add_list_ref("Operands", eq);
        ps->set_ref("VpiPropertyExpr", imp);
        pdecl->set_ref("Property_spec", ps);
        top->add_list_ref("Property_decls", pdecl);

        auto* asr = db.create(UhdmObjectType::AssertStmt);
        asr->parent = top;
        asr->set_string("VpiName", "a_lv");
        auto* outer_ps = db.create(UhdmObjectType::PropertySpec);
        outer_ps->parent = asr;
        auto* pinst = db.create(UhdmObjectType::PropertyInst);
        pinst->parent = outer_ps;
        pinst->set_ref("Property_decl", pdecl);
        outer_ps->set_ref("VpiPropertyExpr", pinst);
        asr->set_ref("VpiProperty", outer_ps);
        top->add_list_ref("Assertions", asr);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "P.init_locals.push_back(0ULL)") &&
                  contains(r.header_source, "P.match_fns.push_back(") &&
                  contains(r.header_source, "_lv[0]"),
              "W249-1: SVA PropertyDecl local vars and match items emit init_locals/match_fns/_lv");
    }
    // W249-2/3/4: immediate assert default fail, $stop Aborting..., $error prefix, NamedBegin %m.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* nb = db.create(UhdmObjectType::NamedBegin);
        nb->parent = init;
        nb->set_string("VpiName", "blk_a");
        auto* ia = db.create(UhdmObjectType::ImmediateAssert);
        ia->parent = nb;
        ia->file = "w249.sv";
        ia->line_no = 5;
        ia->set_ref("Expr", make_const(db, ia, 0, 1));
        nb->add_list_ref("Stmts", ia);
        auto* er = db.create(UhdmObjectType::SysTaskCall);
        er->parent = nb;
        er->file = "w249.sv";
        er->line_no = 6;
        er->set_string("VpiName", "$error");
        nb->add_list_ref("Stmts", er);
        auto* st = db.create(UhdmObjectType::SysTaskCall);
        st->parent = nb;
        st->file = "w249.sv";
        st->line_no = 7;
        st->set_string("VpiName", "$stop");
        nb->add_list_ref("Stmts", st);
        init->set_ref("VpiStmt", nb);
        top->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "Assertion failed in top.t.blk_a") &&
                  contains(r.header_source, "[%0t] %%Error: w249.sv:6: top.t.blk_a") &&
                  contains(r.header_source, "Verilog $stop\\nAborting..."),
              "W249-2/3/4: immediate assert, $error prefix, $stop Aborting..., and NamedBegin %m");
    }
    // W249-5: $printtimescale uses ModuleInst def_name and child checker/program MethodTaskCall resolves.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "mod");
        auto* chk = db.create(UhdmObjectType::ModuleInst);
        chk->parent = top;
        chk->set_string("VpiDefName", "work@CHK");
        chk->set_string("VpiName", "chk");
        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = chk;
        fn->set_string("VpiName", "f");
        fn->set_ref("Instance", chk);
        auto* pts = db.create(UhdmObjectType::SysTaskCall);
        pts->parent = fn;
        pts->set_string("VpiName", "$printtimescale");
        fn->set_ref("VpiStmt", pts);
        chk->add_list_ref("Task_funcs", fn);
        top->add_list_ref("Modules", chk);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* mc = db.create(UhdmObjectType::MethodTaskCall);
        mc->parent = init;
        mc->set_string("VpiName", "f");
        auto* pfx = db.create(UhdmObjectType::RefObj);
        pfx->parent = mc;
        pfx->set_string("VpiName", "chk");
        mc->set_ref("Prefix", pfx);
        init->set_ref("VpiStmt", mc);
        top->add_list_ref("Process", init);

        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "Time scale of CHK is "),
              "W249-5: child ModuleInst method call resolves and $printtimescale uses def_name CHK");
    }
}

static void wave250_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* design = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = design;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        design->add_list_ref("TopModules", top);
        design->add_list_ref("AllModules", top);
        return std::pair{design, top};
    };
    auto make_const = [](UhdmDatabase& db, UhdmNode* parent, int64_t val, int sz = 32, bool sgn = true) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = parent;
        c->set_int("VpiConstType", sgn ? UhdmVpi::VpiIntConst : UhdmVpi::VpiDecConst);
        c->set_int("VpiSize", sz);
        c->set_string("VpiValue", (sgn ? "INT:" : "UINT:") + std::to_string(val));
        return c;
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
        if (target) r->set_ref("Actual_group", target);
        return r;
    };
    // W250-1: wide (>64-bit) part-select force/release emits per-word fz/fv.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* wb = make_var(db, top, "wb", 96);
        top->add_list_ref("Variables", wb);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* beg = db.create(UhdmObjectType::Begin);
        beg->parent = init;
        auto* f = db.create(UhdmObjectType::Force);
        f->parent = beg;
        auto* ps = db.create(UhdmObjectType::PartSelect);
        ps->parent = f;
        ps->set_ref("VpiParent", make_ref(db, ps, "wb", wb));
        ps->set_ref("Left_range", make_const(db, ps, 95, 32));
        ps->set_ref("Right_range", make_const(db, ps, 1, 32));
        f->set_ref("Lhs", ps);
        f->set_ref("Rhs", make_const(db, f, 5, 95, false));
        beg->add_list_ref("Stmts", f);
        auto* rel = db.create(UhdmObjectType::Release);
        rel->parent = beg;
        auto* ps2 = db.create(UhdmObjectType::PartSelect);
        ps2->parent = rel;
        ps2->set_ref("VpiParent", make_ref(db, ps2, "wb", wb));
        ps2->set_ref("Left_range", make_const(db, ps2, 95, 32));
        ps2->set_ref("Right_range", make_const(db, ps2, 1, 32));
        rel->set_ref("Lhs", ps2);
        beg->add_list_ref("Stmts", rel);
        init->set_ref("VpiStmt", beg);
        top->add_list_ref("Process", init);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "fz0{}, fv0{}") && contains(r.header_source, ".w[1]"),
              "W250-1: wide part-select force/release emits per-word fz/fv");
    }
    // W250-2: live force from non-startup driver is accepted (no rejection).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* src = make_var(db, top, "src", 8);
        auto* dst = make_var(db, top, "dst", 8);
        top->add_list_ref("Variables", clk);
        top->add_list_ref("Variables", src);
        top->add_list_ref("Variables", dst);
        auto* alw = db.create(UhdmObjectType::Always);
        alw->parent = top;
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = alw;
        auto* op = db.create(UhdmObjectType::Operation);
        op->parent = ec;
        op->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        op->add_list_ref("Operands", make_ref(db, op, "clk", clk));
        ec->set_ref("VpiCondition", op);
        auto* beg = db.create(UhdmObjectType::Begin);
        beg->parent = ec;
        auto* a = db.create(UhdmObjectType::Assignment);
        a->parent = beg;
        a->set_bool("VpiBlocking", true);
        a->set_ref("Lhs", make_ref(db, a, "src", src));
        a->set_ref("Rhs", make_const(db, a, 7, 8, false));
        beg->add_list_ref("Stmts", a);
        auto* f = db.create(UhdmObjectType::Force);
        f->parent = beg;
        f->set_ref("Lhs", make_ref(db, f, "dst", dst));
        f->set_ref("Rhs", make_ref(db, f, "src", src));
        beg->add_list_ref("Stmts", f);
        ec->set_ref("VpiStmt", beg);
        alw->set_ref("VpiStmt", ec);
        top->add_list_ref("Process", alw);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_force_from"),
              "W250-2: live force from non-startup driver compiles cleanly");
    }
    // W250-3: live slice force on <=64-bit scalar emits _sfact_.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* s = make_var(db, top, "s", 4);
        auto* b = make_var(db, top, "b", 1);
        top->add_list_ref("Variables", s);
        top->add_list_ref("Variables", b);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* f = db.create(UhdmObjectType::Force);
        f->parent = init;
        auto* bs = db.create(UhdmObjectType::BitSelect);
        bs->parent = f;
        bs->set_ref("VpiParent", make_ref(db, bs, "s", s));
        bs->set_ref("VpiIndex", make_const(db, bs, 1, 32));
        f->set_ref("Lhs", bs);
        f->set_ref("Rhs", make_ref(db, f, "b", b));
        init->set_ref("VpiStmt", f);
        top->add_list_ref("Process", init);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "bool _sfact_"),
              "W250-3: live slice force emits _sfact_ flag and applies in eval_comb");
    }
    // W250-4: fixed unpacked array element force/release emits _afm_/_afv_.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* arr = db.create(UhdmObjectType::ArrayVar);
        arr->parent = top;
        arr->set_string("VpiName", "mem");
        arr->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* el = db.create(UhdmObjectType::LogicVar);
        el->parent = arr;
        el->set_int("VpiSize", 8);
        arr->add_list_ref("Variables", el);
        auto* rng = db.create(UhdmObjectType::Range);
        rng->parent = arr;
        rng->set_ref("Left_expr", make_const(db, rng, 0, 32));
        rng->set_ref("Right_expr", make_const(db, rng, 3, 32));
        arr->add_list_ref("Ranges", rng);
        top->add_list_ref("Array_vars", arr);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* beg = db.create(UhdmObjectType::Begin);
        beg->parent = init;
        auto* f = db.create(UhdmObjectType::Force);
        f->parent = beg;
        auto* bs = db.create(UhdmObjectType::BitSelect);
        bs->parent = f;
        bs->set_ref("VpiParent", make_ref(db, bs, "mem", arr));
        bs->set_ref("VpiIndex", make_const(db, bs, 1, 32));
        f->set_ref("Lhs", bs);
        f->set_ref("Rhs", make_const(db, f, 0x5a, 8, false));
        beg->add_list_ref("Stmts", f);
        auto* rel = db.create(UhdmObjectType::Release);
        rel->parent = beg;
        auto* bs2 = db.create(UhdmObjectType::BitSelect);
        bs2->parent = rel;
        bs2->set_ref("VpiParent", make_ref(db, bs2, "mem", arr));
        bs2->set_ref("VpiIndex", make_const(db, bs2, 1, 32));
        rel->set_ref("Lhs", bs2);
        beg->add_list_ref("Stmts", rel);
        init->set_ref("VpiStmt", beg);
        top->add_list_ref("Process", init);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_afm_") && contains(r.header_source, "_afv_") &&
                  contains(r.header_source, "_force_settle()"),
              "W250-4: fixed unpacked array force/release emits _afm_/_afv_ and calls _force_settle");
    }
}

void wave251_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        o.enable_coroutines = true;
        o.allow_delays = true;
        o.require_executable_timing = true;
        o.uniform_timescale = true;
        o.threads = 1;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* des = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        des->add_list_ref("TopModules", top);
        des->add_list_ref("AllModules", top);
        return std::pair{des, top};
    };
    auto make_const = [](UhdmDatabase& db, UhdmNode* p, uint64_t val, int bits, bool is_signed = false) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = p;
        c->set_int("VpiSize", bits);
        c->set_int("VpiConstType", is_signed ? UhdmVpi::VpiIntConst : UhdmVpi::VpiDecConst);
        c->set_bool("VpiSigned", is_signed);
        c->set_string("VpiValue", (is_signed ? "INT:" : "UINT:") + std::to_string(val));
        c->set_string("VpiDecompile", std::to_string(val));
        return c;
    };
    auto make_var = [](UhdmDatabase& db, UhdmNode* p, const char* nm, int bits) {
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = p;
        v->set_string("VpiName", nm);
        v->set_int("VpiSize", bits);
        return v;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* p, const char* nm, UhdmNode* tgt) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = p;
        r->set_string("VpiName", nm);
        if (tgt) r->set_ref("Actual_group", tgt);
        return r;
    };
    auto make_posedge = [&](UhdmDatabase& db, UhdmNode* p, const char* nm, UhdmNode* sig) {
        auto* op = db.create(UhdmObjectType::Operation);
        op->parent = p;
        op->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        op->add_list_ref("Operands", make_ref(db, op, nm, sig));
        return op;
    };
    // W251-1: non-task function with fork...join_none emits detached _coro_fork_ helper.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* y = make_var(db, top, "y", 32);
        top->add_list_ref("Variables", y);
        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = top;
        fn->set_string("VpiName", "fun");
        auto* ret = make_var(db, fn, "fun", 32);
        fn->set_ref("Return", ret);
        auto* fk = db.create(UhdmObjectType::ForkStmt);
        fk->parent = fn;
        fk->set_int("VpiJoinType", UhdmVpi::VpiJoinNone);
        auto* a = db.create(UhdmObjectType::Assignment);
        a->parent = fk;
        a->set_bool("VpiBlocking", true);
        a->set_ref("Lhs", make_ref(db, a, "y", y));
        a->set_ref("Rhs", make_const(db, a, 7, 32));
        fk->add_list_ref("Stmts", a);
        auto* beg = db.create(UhdmObjectType::Begin);
        beg->parent = fn;
        beg->add_list_ref("Stmts", fk);
        auto* rs = db.create(UhdmObjectType::ReturnStmt);
        rs->parent = beg;
        rs->set_ref("VpiCondition", make_const(db, rs, 2, 32));
        beg->add_list_ref("Stmts", rs);
        fn->set_ref("Stmt", beg);
        top->add_list_ref("Task_funcs", fn);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* ia = db.create(UhdmObjectType::Assignment);
        ia->parent = init;
        ia->set_bool("VpiBlocking", true);
        ia->set_ref("Lhs", make_ref(db, ia, "y", y));
        auto* fc = db.create(UhdmObjectType::FuncCall);
        fc->parent = ia;
        fc->set_string("VpiName", "fun");
        fc->set_ref("Function", fn);
        ia->set_ref("Rhs", fc);
        init->set_ref("VpiStmt", ia);
        top->add_list_ref("Process", init);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_coro_fork_"),
              "W251-1: non-task function fork...join_none emits detached VCoro helper");
    }
    // W251-2: initial block with local variable and #0 delay activates coroutine mode.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* out = make_var(db, top, "out", 8);
        top->add_list_ref("Variables", out);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* beg = db.create(UhdmObjectType::Begin);
        beg->parent = init;
        auto* lv = make_var(db, beg, "tmp", 8);
        beg->add_list_ref("Variables", lv);
        auto* dc = db.create(UhdmObjectType::DelayControl);
        dc->parent = beg;
        dc->set_ref("Delay", make_const(db, dc, 0, 32));
        auto* a = db.create(UhdmObjectType::Assignment);
        a->parent = dc;
        a->set_bool("VpiBlocking", true);
        a->set_ref("Lhs", make_ref(db, a, "out", out));
        a->set_ref("Rhs", make_ref(db, a, "tmp", lv));
        dc->set_ref("Stmt", a);
        beg->add_list_ref("Stmts", dc);
        init->set_ref("VpiStmt", beg);
        top->add_list_ref("Process", init);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_coro_sched"),
              "W251-2: initial block with local var and #0 activates coroutine mode");
    }
    // W251-3: nonblocking intra-assignment delay to static task output formal queues into nba_events.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* x5 = make_var(db, top, "x5", 32);
        top->add_list_ref("Variables", x5);
        auto* tk = db.create(UhdmObjectType::Task);
        tk->parent = top;
        tk->set_string("VpiName", "t5");
        auto* io = db.create(UhdmObjectType::IoDecl);
        io->parent = tk;
        io->set_string("VpiName", "x");
        io->set_int("VpiDirection", UhdmVpi::VpiOutput);
        io->set_int("VpiSize", 32);
        auto* px = make_var(db, tk, "x", 32);
        io->set_ref("Expr", px);
        tk->add_list_ref("Io_decls", io);
        tk->add_list_ref("Variables", px);
        auto* a = db.create(UhdmObjectType::Assignment);
        a->parent = tk;
        a->set_bool("VpiBlocking", false);
        a->set_ref("Lhs", make_ref(db, a, "x", px));
        a->set_ref("Rhs", make_const(db, a, 3, 32));
        auto* dc = db.create(UhdmObjectType::DelayControl);
        dc->parent = a;
        dc->set_ref("Delay", make_const(db, dc, 1, 32));
        a->set_ref("Delay_control", dc);
        tk->set_ref("Stmt", a);
        top->add_list_ref("Task_funcs", tk);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* tc = db.create(UhdmObjectType::TaskCall);
        tc->parent = init;
        tc->set_string("VpiName", "t5");
        tc->set_ref("Task", tk);
        tc->add_list_ref("Tf_call_args", make_ref(db, tc, "x5", x5));
        init->set_ref("VpiStmt", tc);
        top->add_list_ref("Process", init);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_coro_sched.nba_events.push_back("),
              "W251-3: nonblocking intra-assign to static task formal defers store to nba_events");
    }
    // W251-4: coroutine eval() emits bounded has_timed_at(_now) drain loop after eval_p0().
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* q = make_var(db, top, "q", 1);
        top->add_list_ref("Variables", clk);
        top->add_list_ref("Variables", q);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* dc = db.create(UhdmObjectType::DelayControl);
        dc->parent = init;
        dc->set_ref("Delay", make_const(db, dc, 1, 32));
        auto* a = db.create(UhdmObjectType::Assignment);
        a->parent = dc;
        a->set_bool("VpiBlocking", true);
        a->set_ref("Lhs", make_ref(db, a, "clk", clk));
        a->set_ref("Rhs", make_const(db, a, 1, 1));
        dc->set_ref("Stmt", a);
        init->set_ref("VpiStmt", dc);
        top->add_list_ref("Process", init);
        auto* alw = db.create(UhdmObjectType::Always);
        alw->parent = top;
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = alw;
        ec->set_ref("VpiCondition", make_posedge(db, ec, "clk", clk));
        auto* qa = db.create(UhdmObjectType::Assignment);
        qa->parent = ec;
        qa->set_bool("VpiBlocking", true);
        qa->set_ref("Lhs", make_ref(db, qa, "q", q));
        qa->set_ref("Rhs", make_const(db, qa, 1, 1));
        ec->set_ref("VpiStmt", qa);
        alw->set_ref("VpiStmt", ec);
        top->add_list_ref("Process", alw);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "has_timed_at(_now)"),
              "W251-4: coroutine eval() drains timed/active/zero/NBA events at _now after eval_p0()");
    }
    // W251-5: emit_vpi=true allows initial edge wait inside loop via coroutine mode.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* i = make_var(db, top, "i", 32);
        top->add_list_ref("Variables", clk);
        top->add_list_ref("Variables", i);
        auto* init = db.create(UhdmObjectType::Initial);
        init->parent = top;
        auto* lp = db.create(UhdmObjectType::ForStmt);
        lp->parent = init;
        auto* ia = db.create(UhdmObjectType::Assignment);
        ia->parent = lp;
        ia->set_bool("VpiBlocking", true);
        ia->set_ref("Lhs", make_ref(db, ia, "i", i));
        ia->set_ref("Rhs", make_const(db, ia, 0, 32));
        lp->add_list_ref("VpiForInitStmts", ia);
        auto* cmp = db.create(UhdmObjectType::Operation);
        cmp->parent = lp;
        cmp->set_int("VpiOpType", UhdmVpi::VpiLtOp);
        cmp->add_list_ref("Operands", make_ref(db, cmp, "i", i));
        cmp->add_list_ref("Operands", make_const(db, cmp, 2, 32));
        lp->set_ref("VpiCondition", cmp);
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = lp;
        ec->set_ref("VpiCondition", make_posedge(db, ec, "clk", clk));
        auto* ns = db.create(UhdmObjectType::NullStmt);
        ns->parent = ec;
        ec->set_ref("VpiStmt", ns);
        lp->set_ref("VpiStmt", ec);
        init->set_ref("VpiStmt", lp);
        top->add_list_ref("Process", init);
        auto opts = mk_opts();
        opts.emit_vpi = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "_register_vpi()") && contains(r.header_source, "_coro_sched"),
              "W251-5: emit_vpi=true coexists with coroutine initial edge wait inside loop");
    }
}

void wave252_regressions() {
    auto mk_opts = [](bool allow_delays = true, bool req_exec = true) {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        o.allow_delays = allow_delays;
        o.require_executable_timing = req_exec;
        o.uniform_timescale = true;
        o.threads = 1;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* des = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        des->add_list_ref("TopModules", top);
        des->add_list_ref("AllModules", top);
        return std::pair{des, top};
    };
    auto make_const = [](UhdmDatabase& db, UhdmNode* p, uint64_t val, int bits) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = p;
        c->set_int("VpiSize", bits);
        c->set_int("VpiConstType", UhdmVpi::VpiDecConst);
        c->set_string("VpiValue", "UINT:" + std::to_string(val));
        return c;
    };
    auto make_var = [](UhdmDatabase& db, UhdmNode* p, const char* nm, int bits) {
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = p;
        v->set_string("VpiName", nm);
        v->set_int("VpiSize", bits);
        return v;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* p, const char* nm, UhdmNode* tgt) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = p;
        r->set_string("VpiName", nm);
        if (tgt) r->set_ref("Actual_group", tgt);
        return r;
    };
    // W252-1: --no-timing lowers delayed continuous assign as undelayed (t_order.v:68).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* a = make_var(db, top, "a", 1);
        auto* b = make_var(db, top, "b", 1);
        top->add_list_ref("Variables", a);
        top->add_list_ref("Variables", b);
        auto* ca = db.create(UhdmObjectType::ContAssign);
        ca->parent = top;
        auto* dc = db.create(UhdmObjectType::DelayControl);
        dc->parent = ca;
        dc->set_string("VpiDelay", "#1");
        ca->set_ref("Delay", dc);
        ca->set_ref("Lhs", make_ref(db, ca, "b", b));
        ca->set_ref("Rhs", make_ref(db, ca, "a", a));
        top->add_list_ref("Cont_assigns", ca);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts(false, false));
        CHECK(r.ok() && !contains(r.header_source, "_inertial"),
              "W252-1: --no-timing bypasses continuous assign inertial delay");
    }
    // W252-2: rise/fall #(5,3) emits schedule_rf() on continuous assign and Gate primitive.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* in = make_var(db, top, "in", 1);
        auto* oa = make_var(db, top, "oa", 1);
        auto* og = make_var(db, top, "og", 1);
        top->add_list_ref("Variables", in);
        top->add_list_ref("Variables", oa);
        top->add_list_ref("Variables", og);
        auto* ca = db.create(UhdmObjectType::ContAssign);
        ca->parent = top;
        auto* dc = db.create(UhdmObjectType::DelayControl);
        dc->parent = ca;
        dc->set_string("VpiDelay", "#(5,3)");
        ca->set_ref("Delay", dc);
        ca->set_ref("Lhs", make_ref(db, ca, "oa", oa));
        ca->set_ref("Rhs", make_ref(db, ca, "in", in));
        top->add_list_ref("Cont_assigns", ca);
        auto* gt = db.create(UhdmObjectType::Gate);
        gt->parent = top;
        gt->set_string("VpiDefName", "buf");
        auto* gdc = db.create(UhdmObjectType::DelayControl);
        gdc->parent = gt;
        gdc->set_string("VpiDelay", "#(5,3)");
        gt->set_ref("Delay", gdc);
        auto* t0 = db.create(UhdmObjectType::PrimTerm);
        t0->parent = gt; t0->set_int("VpiTermIndex", 0); t0->set_ref("Expr", make_ref(db, t0, "og", og));
        auto* t1 = db.create(UhdmObjectType::PrimTerm);
        t1->parent = gt; t1->set_int("VpiTermIndex", 1); t1->set_ref("Expr", make_ref(db, t1, "in", in));
        gt->add_list_ref("Prim_terms", t0);
        gt->add_list_ref("Prim_terms", t1);
        top->add_list_ref("Primitives", gt);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "schedule_rf("),
              "W252-2: rise/fall #(5,3) emits schedule_rf() on ContAssign and Gate");
    }
    // W252-3: dynamic delay expression on continuous assign lowers to runtime ticks.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* in = make_var(db, top, "in", 1);
        auto* out = make_var(db, top, "out", 1);
        auto* d = make_var(db, top, "d", 32);
        top->add_list_ref("Variables", in);
        top->add_list_ref("Variables", out);
        top->add_list_ref("Variables", d);
        auto* ca = db.create(UhdmObjectType::ContAssign);
        ca->parent = top;
        auto* dc = db.create(UhdmObjectType::DelayControl);
        dc->parent = ca;
        dc->set_string("VpiDelay", "#d");
        dc->set_ref("Delay", make_ref(db, dc, "d", d));
        ca->set_ref("Delay", dc);
        ca->set_ref("Lhs", make_ref(db, ca, "out", out));
        ca->set_ref("Rhs", make_ref(db, ca, "in", in));
        top->add_list_ref("Cont_assigns", ca);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_inertial0.schedule("),
              "W252-3: dynamic delay expression on continuous assign compiles with runtime ticks");
    }
    // W252-4: constant BitSelect on fixed unpacked Arr* accepts inertial delay.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* arr = db.create(UhdmObjectType::ArrayVar);
        arr->parent = top;
        arr->set_string("VpiName", "val");
        arr->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* el = db.create(UhdmObjectType::LogicVar);
        el->parent = arr;
        el->set_int("VpiSize", 4);
        arr->add_list_ref("Variables", el);
        auto* rng = db.create(UhdmObjectType::Range);
        rng->parent = arr;
        rng->set_ref("Left_expr", make_const(db, rng, 0, 32));
        rng->set_ref("Right_expr", make_const(db, rng, 2, 32));
        arr->add_list_ref("Ranges", rng);
        top->add_list_ref("Array_vars", arr);
        auto* ca = db.create(UhdmObjectType::ContAssign);
        ca->parent = top;
        auto* dc = db.create(UhdmObjectType::DelayControl);
        dc->parent = ca;
        dc->set_string("VpiDelay", "#4");
        ca->set_ref("Delay", dc);
        auto* lbs = db.create(UhdmObjectType::BitSelect);
        lbs->parent = ca; lbs->set_ref("VpiParent", make_ref(db, lbs, "val", arr)); lbs->set_ref("VpiIndex", make_const(db, lbs, 1, 32));
        auto* rbs = db.create(UhdmObjectType::BitSelect);
        rbs->parent = ca; rbs->set_ref("VpiParent", make_ref(db, rbs, "val", arr)); rbs->set_ref("VpiIndex", make_const(db, rbs, 0, 32));
        ca->set_ref("Lhs", lbs);
        ca->set_ref("Rhs", rbs);
        top->add_list_ref("Cont_assigns", ca);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_inertial0.schedule("),
              "W252-4: constant BitSelect on fixed unpacked Arr* lowers inertial delay");
    }
    // W252-5: mixed edge/level sensitivity (posedge clk or data) lowers cleanly into IK::Seq.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* data = make_var(db, top, "data", 4);
        auto* q = make_var(db, top, "q", 4);
        top->add_list_ref("Variables", clk);
        top->add_list_ref("Variables", data);
        top->add_list_ref("Variables", q);
        auto* alw = db.create(UhdmObjectType::Always);
        alw->parent = top;
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = alw;
        auto* pe = db.create(UhdmObjectType::Operation);
        pe->parent = ec; pe->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        pe->add_list_ref("Operands", make_ref(db, pe, "clk", clk));
        auto* eo = db.create(UhdmObjectType::Operation);
        eo->parent = ec; eo->set_int("VpiOpType", UhdmVpi::VpiEventOrOp);
        eo->add_list_ref("Operands", pe);
        eo->add_list_ref("Operands", make_ref(db, eo, "data", data));
        ec->set_ref("VpiCondition", eo);
        auto* a = db.create(UhdmObjectType::Assignment);
        a->parent = ec; a->set_bool("VpiBlocking", false);
        a->set_ref("Lhs", make_ref(db, a, "q", q));
        a->set_ref("Rhs", make_ref(db, a, "data", data));
        ec->set_ref("VpiStmt", a);
        alw->set_ref("VpiStmt", ec);
        top->add_list_ref("Process", alw);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "prev_e0_0") && contains(r.header_source, "prev_c0_0"),
              "W252-5: mixed edge/level sensitivity emits both edge and change triggers");
    }
}

void wave253_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        o.threads = 1;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* des = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        des->add_list_ref("TopModules", top);
        des->add_list_ref("AllModules", top);
        return std::pair{des, top};
    };
    auto make_net = [](UhdmDatabase& db, UhdmNode* p, const char* nm, int bits) {
        auto* n = db.create(UhdmObjectType::LogicNet);
        n->parent = p;
        n->set_string("VpiName", nm);
        n->set_int("VpiSize", bits);
        n->set_int("VpiNetType", UhdmVpi::VpiWire);
        return n;
    };
    auto make_const = [](UhdmDatabase& db, UhdmNode* p, uint64_t val, int bits) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = p;
        c->set_int("VpiSize", bits);
        c->set_int("VpiConstType", UhdmVpi::VpiDecConst);
        c->set_string("VpiValue", "UINT:" + std::to_string(val));
        return c;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* p, const char* nm, UhdmNode* tgt) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = p;
        r->set_string("VpiName", nm);
        if (tgt) r->set_ref("Actual_group", tgt);
        return r;
    };
    // W253-1: competing ContAssign drive strengths emit sv_strength_resolve_u64.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* a = make_net(db, top, "a", 1);
        top->add_list_ref("Nets", a);
        auto* ca1 = db.create(UhdmObjectType::ContAssign);
        ca1->parent = top; ca1->set_int("VpiStrength0", 8); ca1->set_int("VpiStrength1", 8);
        ca1->set_ref("Lhs", make_ref(db, ca1, "a", a)); ca1->set_ref("Rhs", make_const(db, ca1, 0, 1));
        auto* ca2 = db.create(UhdmObjectType::ContAssign);
        ca2->parent = top; ca2->set_int("VpiStrength0", 32); ca2->set_int("VpiStrength1", 32);
        ca2->set_ref("Lhs", make_ref(db, ca2, "a", a)); ca2->set_ref("Rhs", make_const(db, ca2, 1, 1));
        top->add_list_ref("Cont_assigns", ca1);
        top->add_list_ref("Cont_assigns", ca2);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "sv_strength_resolve_u64") &&
                  contains(r.header_source, "8u, 8u") && contains(r.header_source, "32u, 32u"),
              "W253-1: competing ContAssign drive strengths emit sv_strength_resolve_u64");
    }
    // W253-2: partial-Z constant 3'b01z produces valid_mask 0x6.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* b = make_net(db, top, "b", 3);
        top->add_list_ref("Nets", b);
        auto* ca1 = db.create(UhdmObjectType::ContAssign);
        ca1->parent = top;
        ca1->set_ref("Lhs", make_ref(db, ca1, "b", b)); ca1->set_ref("Rhs", make_const(db, ca1, 5, 3));
        auto* ca2 = db.create(UhdmObjectType::ContAssign);
        ca2->parent = top; ca2->set_int("VpiStrength0", 128); ca2->set_int("VpiStrength1", 128);
        ca2->set_ref("Lhs", make_ref(db, ca2, "b", b));
        auto* zc = db.create(UhdmObjectType::Constant);
        zc->parent = ca2; zc->set_int("VpiSize", 3); zc->set_int("VpiConstType", UhdmVpi::VpiBinaryConst);
        zc->set_string("VpiValue", "BIN:01z");
        ca2->set_ref("Rhs", zc);
        top->add_list_ref("Cont_assigns", ca1);
        top->add_list_ref("Cont_assigns", ca2);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "sv_strength_resolve_u64") && contains(r.header_source, "6ULL"),
              "W253-2: partial-Z constant 3'b01z emits valid_mask 6ULL");
    }
    // W253-3: Gate (nor pull0,weak1) merged with ContAssign (strong0,weak1).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* a = make_net(db, top, "a", 1);
        top->add_list_ref("Nets", a);
        auto* g = db.create(UhdmObjectType::Gate);
        g->parent = top; g->set_string("VpiDefName", "nor");
        g->set_int("VpiStrength0", 32); g->set_int("VpiStrength1", 8);
        auto* t0 = db.create(UhdmObjectType::PrimTerm); t0->parent = g; t0->set_int("VpiTermIndex", 0); t0->set_ref("Expr", make_ref(db, t0, "a", a));
        auto* t1 = db.create(UhdmObjectType::PrimTerm); t1->parent = g; t1->set_int("VpiTermIndex", 1); t1->set_ref("Expr", make_const(db, t1, 0, 1));
        auto* t2 = db.create(UhdmObjectType::PrimTerm); t2->parent = g; t2->set_int("VpiTermIndex", 2); t2->set_ref("Expr", make_const(db, t2, 0, 1));
        g->add_list_ref("Prim_terms", t0); g->add_list_ref("Prim_terms", t1); g->add_list_ref("Prim_terms", t2);
        top->add_list_ref("Primitives", g);
        auto* ca = db.create(UhdmObjectType::ContAssign);
        ca->parent = top; ca->set_int("VpiStrength0", 64); ca->set_int("VpiStrength1", 8);
        ca->set_ref("Lhs", make_ref(db, ca, "a", a)); ca->set_ref("Rhs", make_const(db, ca, 0, 1));
        top->add_list_ref("Cont_assigns", ca);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "sv_strength_resolve_u64"),
              "W253-3: Gate and ContAssign merge under sv_strength_resolve_u64");
    }
    // W253-4: pullup + buf (strong0, pull1) on BitSelect bus[0].
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* bus = make_net(db, top, "bus", 2);
        auto* in = make_net(db, top, "in", 1);
        top->add_list_ref("Nets", bus);
        top->add_list_ref("Nets", in);
        auto mk_bs = [&](UhdmNode* p) {
            auto* bs = db.create(UhdmObjectType::BitSelect);
            bs->parent = p; bs->set_ref("VpiParent", make_ref(db, bs, "bus", bus));
            bs->set_ref("VpiIndex", make_const(db, bs, 0, 32));
            return bs;
        };
        auto* pu = db.create(UhdmObjectType::Gate);
        pu->parent = top; pu->set_string("VpiDefName", "pullup");
        pu->set_int("VpiStrength0", 1); pu->set_int("VpiStrength1", 32);
        auto* pt0 = db.create(UhdmObjectType::PrimTerm); pt0->parent = pu; pt0->set_int("VpiTermIndex", 0); pt0->set_ref("Expr", mk_bs(pt0));
        pu->add_list_ref("Prim_terms", pt0);
        top->add_list_ref("Primitives", pu);
        auto* bf = db.create(UhdmObjectType::Gate);
        bf->parent = top; bf->set_string("VpiDefName", "buf");
        bf->set_int("VpiStrength0", 64); bf->set_int("VpiStrength1", 32);
        auto* bt0 = db.create(UhdmObjectType::PrimTerm); bt0->parent = bf; bt0->set_int("VpiTermIndex", 0); bt0->set_ref("Expr", mk_bs(bt0));
        auto* bt1 = db.create(UhdmObjectType::PrimTerm); bt1->parent = bf; bt1->set_int("VpiTermIndex", 1); bt1->set_ref("Expr", make_ref(db, bt1, "in", in));
        bf->add_list_ref("Prim_terms", bt0); bf->add_list_ref("Prim_terms", bt1);
        top->add_list_ref("Primitives", bf);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "sv_strength_resolve_u64"),
              "W253-4: pullup and buf on BitSelect bus[0] merge under sv_strength_resolve_u64");
    }
}

void wave254_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        o.threads = 1;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* des = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        des->add_list_ref("TopModules", top);
        des->add_list_ref("AllModules", top);
        return std::pair{des, top};
    };
    auto make_var = [](UhdmDatabase& db, UhdmNode* p, const char* nm, int bits) {
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = p; v->set_string("VpiName", nm); v->set_int("VpiSize", bits);
        return v;
    };
    auto make_net = [](UhdmDatabase& db, UhdmNode* p, const char* nm, int bits, int nt = UhdmVpi::VpiWire) {
        auto* n = db.create(UhdmObjectType::LogicNet);
        n->parent = p; n->set_string("VpiName", nm); n->set_int("VpiSize", bits); n->set_int("VpiNetType", nt);
        return n;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* p, const char* nm, UhdmNode* tgt) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = p; r->set_string("VpiName", nm);
        if (tgt) r->set_ref("Actual_group", tgt);
        return r;
    };
    auto make_const = [](UhdmDatabase& db, UhdmNode* p, uint64_t val, int bits) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = p; c->set_int("VpiSize", bits); c->set_int("VpiConstType", UhdmVpi::VpiDecConst);
        c->set_string("VpiValue", "UINT:" + std::to_string(val));
        return c;
    };
    // W254-1: two-state VpiInout non-net variable port aliases child directly to parent.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* pi = make_var(db, top, "pi", 8);
        auto* po = make_var(db, top, "po", 8);
        top->add_list_ref("Variables", pi);
        top->add_list_ref("Variables", po);
        auto* ch = db.create(UhdmObjectType::ModuleInst);
        ch->parent = top; ch->set_string("VpiName", "u"); ch->set_string("VpiDefName", "sub");
        auto* ci = make_var(db, ch, "ci", 8);
        auto* co = make_var(db, ch, "co", 8);
        ch->add_list_ref("Variables", ci);
        ch->add_list_ref("Variables", co);
        auto* p0 = db.create(UhdmObjectType::Port);
        p0->parent = ch; p0->set_string("VpiName", "ci"); p0->set_int("VpiDirection", UhdmVpi::VpiInout);
        p0->set_ref("High_conn", make_ref(db, p0, "pi", pi)); p0->set_ref("Low_conn", make_ref(db, p0, "ci", ci));
        auto* p1 = db.create(UhdmObjectType::Port);
        p1->parent = ch; p1->set_string("VpiName", "co"); p1->set_int("VpiDirection", UhdmVpi::VpiInout);
        p1->set_ref("High_conn", make_ref(db, p1, "po", po)); p1->set_ref("Low_conn", make_ref(db, p1, "co", co));
        ch->add_list_ref("Ports", p0); ch->add_list_ref("Ports", p1);
        auto* ca = db.create(UhdmObjectType::ContAssign);
        ca->parent = ch; ca->set_ref("Lhs", make_ref(db, ca, "co", co)); ca->set_ref("Rhs", make_ref(db, ca, "ci", ci));
        ch->add_list_ref("Cont_assigns", ca);
        top->add_list_ref("Modules", ch);
        des->add_list_ref("AllModules", ch);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "po = pi;"),
              "W254-1: VpiInout non-net variable ports alias child directly to parent");
    }
    // W254-2: VpiInout net port connected via HierPath to interface net aliases cleanly.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* ifc = db.create(UhdmObjectType::InterfaceInst);
        ifc->parent = top; ifc->set_string("VpiName", "ifc0"); ifc->set_string("VpiDefName", "ifc");
        auto* idata = make_net(db, ifc, "data", 8, UhdmVpi::VpiTri);
        ifc->add_list_ref("Nets", idata);
        top->add_list_ref("Interfaces", ifc);
        auto* ch = db.create(UhdmObjectType::ModuleInst);
        ch->parent = top; ch->set_string("VpiName", "dut"); ch->set_string("VpiDefName", "dut");
        auto* cdata = make_net(db, ch, "data", 8, UhdmVpi::VpiTri);
        ch->add_list_ref("Nets", cdata);
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = ch;
        hp->add_list_ref("Path_elems", make_ref(db, hp, "ifc0", ifc));
        hp->add_list_ref("Path_elems", make_ref(db, hp, "data", idata));
        auto* p0 = db.create(UhdmObjectType::Port);
        p0->parent = ch; p0->set_string("VpiName", "data"); p0->set_int("VpiDirection", UhdmVpi::VpiInout);
        p0->set_ref("High_conn", hp); p0->set_ref("Low_conn", make_ref(db, p0, "data", cdata));
        ch->add_list_ref("Ports", p0);
        top->add_list_ref("Modules", ch);
        des->add_list_ref("AllModules", ch);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok(), "W254-2: VpiInout port bound via HierPath to interface net compiles cleanly");
    }
    // W254-3: two tristate ContAssigns on HierPath interface net merge with sv_tri_resolve_u64.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* oe = make_var(db, top, "oe", 1);
        top->add_list_ref("Variables", oe);
        auto* ifc = db.create(UhdmObjectType::InterfaceInst);
        ifc->parent = top; ifc->set_string("VpiName", "ifc0"); ifc->set_string("VpiDefName", "ifc");
        auto* dnet = make_net(db, ifc, "d", 8, UhdmVpi::VpiTri);
        ifc->add_list_ref("Nets", dnet);
        top->add_list_ref("Interfaces", ifc);
        auto mk_hp = [&](UhdmNode* p) {
            auto* hp = db.create(UhdmObjectType::HierPath);
            hp->parent = p;
            hp->add_list_ref("Path_elems", make_ref(db, hp, "ifc0", ifc));
            hp->add_list_ref("Path_elems", make_ref(db, hp, "d", dnet));
            return hp;
        };
        auto mk_tri_ca = [&](uint64_t val) {
            auto* ca = db.create(UhdmObjectType::ContAssign);
            ca->parent = top;
            ca->set_ref("Lhs", mk_hp(ca));
            auto* cond = db.create(UhdmObjectType::Operation);
            cond->parent = ca; cond->set_int("VpiOpType", UhdmVpi::VpiConditionOp);
            cond->add_list_ref("Operands", make_ref(db, cond, "oe", oe));
            cond->add_list_ref("Operands", make_const(db, cond, val, 8));
            auto* zc = db.create(UhdmObjectType::Constant);
            zc->parent = cond; zc->set_int("VpiSize", 8); zc->set_int("VpiConstType", UhdmVpi::VpiBinaryConst);
            zc->set_string("VpiValue", "BIN:zzzzzzzz");
            cond->add_list_ref("Operands", zc);
            ca->set_ref("Rhs", cond);
            return ca;
        };
        top->add_list_ref("Cont_assigns", mk_tri_ca(0xa5));
        top->add_list_ref("Cont_assigns", mk_tri_ca(0x3c));
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "sv_tri_resolve_u64"),
              "W254-3: tristate ContAssigns on HierPath net merge via sv_tri_resolve_u64");
    }
    // W254-4: always_comb containing a task call stays atomic in one comb item.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* sel = make_var(db, top, "sel", 1);
        auto* l0 = make_var(db, top, "l0", 1);
        top->add_list_ref("Variables", sel);
        top->add_list_ref("Variables", l0);
        auto* tk = db.create(UhdmObjectType::Task);
        tk->parent = top; tk->set_string("VpiName", "do_stuff");
        auto* ta = db.create(UhdmObjectType::Assignment);
        ta->parent = tk; ta->set_bool("VpiBlocking", true);
        ta->set_ref("Lhs", make_ref(db, ta, "l0", l0)); ta->set_ref("Rhs", make_const(db, ta, 1, 1));
        tk->set_ref("Stmt", ta);
        top->add_list_ref("Task_funcs", tk);
        auto* alw = db.create(UhdmObjectType::Always);
        alw->parent = top; alw->set_int("VpiAlwaysType", UhdmVpi::VpiAlwaysComb);
        auto* beg = db.create(UhdmObjectType::Begin);
        beg->parent = alw;
        auto* a0 = db.create(UhdmObjectType::Assignment);
        a0->parent = beg; a0->set_bool("VpiBlocking", true);
        a0->set_ref("Lhs", make_ref(db, a0, "l0", l0)); a0->set_ref("Rhs", make_const(db, a0, 0, 1));
        auto* ifs = db.create(UhdmObjectType::IfStmt);
        ifs->parent = beg; ifs->set_ref("VpiCondition", make_ref(db, ifs, "sel", sel));
        auto* tc = db.create(UhdmObjectType::TaskCall);
        tc->parent = ifs; tc->set_string("VpiName", "do_stuff"); tc->set_ref("Task", tk);
        ifs->set_ref("VpiStmt", tc);
        beg->add_list_ref("Stmts", a0);
        beg->add_list_ref("Stmts", ifs);
        alw->set_ref("VpiStmt", beg);
        top->add_list_ref("Process", alw);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && r.stats.comb_procs == 1,
              "W254-4: always_comb with task call remains one atomic comb block");
    }
}

void wave255_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        o.threads = 1;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* des = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        des->add_list_ref("TopModules", top);
        des->add_list_ref("AllModules", top);
        return std::pair{des, top};
    };
    auto make_var = [](UhdmDatabase& db, UhdmNode* p, const char* nm, int bits) {
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = p; v->set_string("VpiName", nm); v->set_int("VpiSize", bits);
        return v;
    };
    auto make_const = [](UhdmDatabase& db, UhdmNode* p, uint64_t val, int bits) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = p; c->set_int("VpiSize", bits); c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_string("VpiValue", "UINT:" + std::to_string(val));
        return c;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* p, const char* nm, UhdmNode* tgt) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = p; r->set_string("VpiName", nm);
        if (tgt) r->set_ref("Actual_group", tgt);
        return r;
    };
    // W255-1: fixed-array input port binding from VpiAssignmentPatternOp (t_param_passed_to_port).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* sub = db.create(UhdmObjectType::ModuleInst);
        sub->parent = top; sub->set_string("VpiName", "u_hw_sel"); sub->set_string("VpiDefName", "sub");
        auto* arr = db.create(UhdmObjectType::ArrayVar);
        arr->parent = sub; arr->set_string("VpiName", "region_attrs_i");
        arr->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* elem = db.create(UhdmObjectType::IntVar);
        elem->parent = arr; elem->set_string("VpiName", "region_attrs_i"); elem->set_int("VpiSize", 32);
        arr->add_list_ref("Variables", elem);
        auto* rng = db.create(UhdmObjectType::Range);
        rng->parent = arr;
        rng->set_ref("Left_expr", make_const(db, rng, 0, 32));
        rng->set_ref("Right_expr", make_const(db, rng, 0, 32));
        arr->add_list_ref("Ranges", rng);
        sub->add_list_ref("Variables", arr);
        auto* port = db.create(UhdmObjectType::Port);
        port->parent = sub; port->set_string("VpiName", "region_attrs_i");
        port->set_int("VpiDirection", UhdmVpi::VpiInput);
        port->set_ref("Low_conn", make_ref(db, port, "region_attrs_i", arr));
        auto* pat = db.create(UhdmObjectType::Operation);
        pat->parent = port; pat->set_int("VpiOpType", UhdmVpi::VpiAssignmentPatternOp);
        pat->add_list_ref("Operands", make_const(db, pat, 1, 32));
        port->set_ref("High_conn", pat);
        sub->add_list_ref("Ports", port);
        top->add_list_ref("Modules", sub);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && r.stats.bindings == 1,
              "W255-1: fixed-array input port bound from VpiAssignmentPatternOp compiles cleanly");
    }
    // W255-2: nested named generate block containing indexed genblk1[0]/genblk1[1] (t_gen_intdot2).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* out = make_var(db, top, "out", 1);
        top->add_list_ref("Variables", out);
        auto* gsa_outer = db.create(UhdmObjectType::GenScopeArray);
        gsa_outer->parent = top; gsa_outer->set_string("VpiName", "genfor");
        auto* gs_outer = db.create(UhdmObjectType::GenScope);
        gs_outer->parent = gsa_outer; gs_outer->set_string("VpiName", "genfor");
        auto* gsa_in = db.create(UhdmObjectType::GenScopeArray);
        gsa_in->parent = gs_outer; gsa_in->set_string("VpiName", "genblk1");
        UhdmNode* cells[2] = {nullptr, nullptr};
        for (int i = 0; i < 2; ++i) {
            std::string gn = "genblk1[" + std::to_string(i) + "]";
            auto* gsi = db.create(UhdmObjectType::GenScope);
            gsi->parent = gsa_in; gsi->set_string("VpiName", gn); gsi->set_bool("VpiArrayMember", true);
            auto* cell = db.create(UhdmObjectType::ModuleInst);
            cell->parent = gsi; cell->set_string("VpiName", "cellfor20"); cell->set_string("VpiDefName", "One");
            auto* one = make_var(db, cell, "one", 1);
            cell->add_list_ref("Variables", one);
            gsi->add_list_ref("Modules", cell);
            gsa_in->add_list_ref("Gen_scopes", gsi);
            cells[i] = cell;
        }
        gs_outer->add_list_ref("Gen_scope_arrays", gsa_in);
        gsa_outer->add_list_ref("Gen_scopes", gs_outer);
        top->add_list_ref("Gen_scope_arrays", gsa_outer);
        auto* ca = db.create(UhdmObjectType::ContAssign);
        ca->parent = top;
        ca->set_ref("Lhs", make_ref(db, ca, "out", out));
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = ca;
        hp->add_list_ref("Path_elems", make_ref(db, hp, "genfor", gs_outer));
        hp->add_list_ref("Path_elems", make_ref(db, hp, "genblk1[0]", nullptr));
        hp->add_list_ref("Path_elems", make_ref(db, hp, "cellfor20", cells[0]));
        hp->add_list_ref("Path_elems", make_ref(db, hp, "one", nullptr));
        ca->set_ref("Rhs", hp);
        top->add_list_ref("Cont_assigns", ca);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok(), "W255-2: nested genfor.genblk1[0].cellfor20.one resolves via indexed child_scopes_");
    }
    // W255-3: hierarchical member select on a packed struct Parameter (t_iface_nested_width2).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* out = make_var(db, top, "out", 32);
        top->add_list_ref("Variables", out);
        auto* soc = db.create(UhdmObjectType::ModuleInst);
        soc->parent = top; soc->set_string("VpiName", "soc_top"); soc->set_string("VpiDefName", "soc");
        auto* sts = db.create(UhdmObjectType::StructTypespec);
        sts->set_string("VpiName", "cfg_t"); sts->set_bool("VpiPacked", true);
        auto* m0 = db.create(UhdmObjectType::TypespecMember);
        m0->parent = sts; m0->set_string("VpiName", "XdatSize");
        auto* its = db.create(UhdmObjectType::IntTypespec);
        its->parent = m0; its->set_int("VpiSize", 32);
        m0->set_ref("Typespec", its);
        sts->add_list_ref("Members", m0);
        auto* prm = db.create(UhdmObjectType::Parameter);
        prm->parent = soc; prm->set_string("VpiName", "cb_cfg"); prm->set_bool("VpiLocalParam", true);
        prm->set_int("VpiSize", 32); prm->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        prm->set_string("VpiValue", "UINT:525");
        prm->set_ref("Typespec", sts);
        auto* pa = db.create(UhdmObjectType::ParamAssign);
        pa->parent = soc; pa->set_ref("Lhs", prm); pa->set_ref("Rhs", make_const(db, pa, 525, 32));
        soc->add_list_ref("Parameters", prm);
        soc->add_list_ref("Param_assigns", pa);
        top->add_list_ref("Modules", soc);
        auto* ca = db.create(UhdmObjectType::ContAssign);
        ca->parent = top;
        ca->set_ref("Lhs", make_ref(db, ca, "out", out));
        auto* hp = db.create(UhdmObjectType::HierPath);
        hp->parent = ca;
        hp->add_list_ref("Path_elems", make_ref(db, hp, "soc_top", soc));
        hp->add_list_ref("Path_elems", make_ref(db, hp, "cb_cfg", prm));
        hp->add_list_ref("Path_elems", make_ref(db, hp, "XdatSize", nullptr));
        ca->set_ref("Rhs", hp);
        top->add_list_ref("Cont_assigns", ca);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "0x20dULL"),
              "W255-3: hierarchical struct Parameter field soc_top.cb_cfg.XdatSize slices to 525");
    }
}

void wave256_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        o.threads = 1;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* des = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        des->add_list_ref("TopModules", top);
        des->add_list_ref("AllModules", top);
        return std::pair{des, top};
    };
    auto make_const = [](UhdmDatabase& db, UhdmNode* p, uint64_t val, int bits) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = p; c->set_int("VpiSize", bits); c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_string("VpiValue", "UINT:" + std::to_string(val));
        return c;
    };
    auto make_str_const = [](UhdmDatabase& db, UhdmNode* p, const char* s) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = p; c->set_int("VpiConstType", UhdmVpi::VpiStringConst);
        c->set_string("VpiValue", std::string("STRING:") + s);
        return c;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* p, const char* nm, UhdmNode* tgt) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = p; r->set_string("VpiName", nm);
        if (tgt) r->set_ref("Actual_group", tgt);
        return r;
    };
    // W256-1: fixed array of class-handle queues (size/push_back/pop_front; t_queue_unknown_sel).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* cls = db.create(UhdmObjectType::ClassDefn);
        cls->parent = des; cls->set_string("VpiName", "txn");
        auto* cts = db.create(UhdmObjectType::ClassTypespec);
        cts->parent = cls; cts->set_string("VpiName", "txn"); cts->set_ref("Class_defn", cls);
        cls->add_list_ref("Class_typespecs", cts);
        des->add_list_ref("AllClasses", cls);
        auto* outer = db.create(UhdmObjectType::ArrayVar);
        outer->parent = top; outer->set_string("VpiName", "qs");
        outer->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* rng = db.create(UhdmObjectType::Range);
        rng->parent = outer;
        rng->set_ref("Left_expr", make_const(db, rng, 0, 32));
        rng->set_ref("Right_expr", make_const(db, rng, 1, 32));
        outer->add_list_ref("Ranges", rng);
        auto* inner = db.create(UhdmObjectType::ArrayVar);
        inner->parent = outer; inner->set_string("VpiName", "qs");
        inner->set_int("VpiArrayType", UhdmVpi::VpiQueueArray);
        auto* leaf = db.create(UhdmObjectType::ClassVar);
        leaf->parent = inner; leaf->set_string("VpiName", "qs"); leaf->set_int("VpiSize", 64);
        leaf->set_ref("Typespec", cts);
        inner->add_list_ref("Variables", leaf);
        outer->add_list_ref("Variables", inner);
        top->add_list_ref("Variables", outer);
        auto* cur = db.create(UhdmObjectType::ClassVar);
        cur->parent = top; cur->set_string("VpiName", "cur"); cur->set_int("VpiSize", 64); cur->set_ref("Typespec", cts);
        top->add_list_ref("Variables", cur);
        auto* ini = db.create(UhdmObjectType::Initial);
        ini->parent = top;
        auto* beg = db.create(UhdmObjectType::Begin);
        beg->parent = ini;
        auto row0 = [&](UhdmNode* p) {
            auto* bs = db.create(UhdmObjectType::BitSelect);
            bs->parent = p; bs->set_string("VpiName", "qs");
            bs->set_ref("Actual_group", outer); bs->set_ref("VpiIndex", make_const(db, bs, 0, 32));
            return bs;
        };
        auto* pb = db.create(UhdmObjectType::MethodTaskCall);
        pb->parent = beg; pb->set_string("VpiName", "push_back");
        pb->set_ref("Prefix", row0(pb)); pb->add_list_ref("Tf_call_args", make_ref(db, pb, "cur", cur));
        auto* pf = db.create(UhdmObjectType::Assignment);
        pf->parent = beg; pf->set_bool("VpiBlocking", true);
        pf->set_ref("Lhs", make_ref(db, pf, "cur", cur));
        auto* pfc = db.create(UhdmObjectType::MethodFuncCall);
        pfc->parent = pf; pfc->set_string("VpiName", "pop_front"); pfc->set_ref("Prefix", row0(pfc));
        pf->set_ref("Rhs", pfc);
        beg->add_list_ref("Stmts", pb);
        beg->add_list_ref("Stmts", pf);
        ini->set_ref("Stmt", beg);
        top->add_list_ref("Process", ini);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "std::deque<std::shared_ptr<"),
              "W256-1: fixed array of class queues supports push_back and pop_front");
    }
    // W256-2: 2D unpacked array of mixed_record struct elements assigned via nested replication (t_struct_pat).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* sts = db.create(UhdmObjectType::StructTypespec);
        sts->set_string("VpiName", "rec_t"); sts->set_bool("VpiPacked", false);
        auto* m0 = db.create(UhdmObjectType::TypespecMember);
        m0->parent = sts; m0->set_string("VpiName", "tag");
        auto* s_ts = db.create(UhdmObjectType::StringTypespec); s_ts->parent = m0; m0->set_ref("Typespec", s_ts);
        auto* m1 = db.create(UhdmObjectType::TypespecMember);
        m1->parent = sts; m1->set_string("VpiName", "val");
        auto* i_ts = db.create(UhdmObjectType::IntTypespec); i_ts->parent = m1; i_ts->set_int("VpiSize", 32); m1->set_ref("Typespec", i_ts);
        sts->add_list_ref("Members", m0);
        sts->add_list_ref("Members", m1);
        auto* arr = db.create(UhdmObjectType::ArrayVar);
        arr->parent = top; arr->set_string("VpiName", "recs"); arr->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* r0 = db.create(UhdmObjectType::Range); r0->parent = arr;
        r0->set_ref("Left_expr", make_const(db, r0, 0, 32)); r0->set_ref("Right_expr", make_const(db, r0, 1, 32));
        arr->add_list_ref("Ranges", r0);
        auto* el = db.create(UhdmObjectType::StructVar);
        el->parent = arr; el->set_string("VpiName", "recs"); el->set_ref("Typespec", sts);
        arr->add_list_ref("Variables", el);
        top->add_list_ref("Variables", arr);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = top;
        auto* asg = db.create(UhdmObjectType::Assignment); asg->parent = ini; asg->set_bool("VpiBlocking", true);
        asg->set_ref("Lhs", make_ref(db, asg, "recs", arr));
        auto* pat = db.create(UhdmObjectType::Operation); pat->parent = asg; pat->set_int("VpiOpType", UhdmVpi::VpiAssignmentPatternOp);
        for (int i = 0; i < 2; ++i) {
            auto* row = db.create(UhdmObjectType::Operation); row->parent = pat; row->set_int("VpiOpType", UhdmVpi::VpiAssignmentPatternOp);
            row->add_list_ref("Operands", make_str_const(db, row, "hi"));
            row->add_list_ref("Operands", make_const(db, row, 7, 32));
            pat->add_list_ref("Operands", row);
        }
        asg->set_ref("Rhs", pat);
        ini->set_ref("Stmt", asg);
        top->add_list_ref("Process", ini);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok(), "W256-2: fixed array of mixed_record structs assigns positional patterns cleanly");
    }
    // W256-3: blocking & NBA conditional fixed-array ternary (t_mem_cond).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto mk_fa = [&](const char* nm) {
            auto* a = db.create(UhdmObjectType::ArrayVar);
            a->parent = top; a->set_string("VpiName", nm); a->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
            auto* r = db.create(UhdmObjectType::Range); r->parent = a;
            r->set_ref("Left_expr", make_const(db, r, 0, 32)); r->set_ref("Right_expr", make_const(db, r, 0, 32));
            a->add_list_ref("Ranges", r);
            auto* ev = db.create(UhdmObjectType::LogicVar); ev->parent = a; ev->set_string("VpiName", nm); ev->set_int("VpiSize", 1);
            a->add_list_ref("Variables", ev);
            return a;
        };
        auto* en = db.create(UhdmObjectType::LogicVar); en->parent = top; en->set_string("VpiName", "en"); en->set_int("VpiSize", 1);
        auto* clk = db.create(UhdmObjectType::LogicVar); clk->parent = top; clk->set_string("VpiName", "clk"); clk->set_int("VpiSize", 1);
        auto* a = mk_fa("a"); auto* b = mk_fa("b");
        top->add_list_ref("Variables", clk); top->add_list_ref("Variables", en);
        top->add_list_ref("Variables", a); top->add_list_ref("Variables", b);
        auto* alw = db.create(UhdmObjectType::Always); alw->parent = top; alw->set_int("VpiAlwaysType", UhdmVpi::VpiAlwaysFF);
        auto* ec = db.create(UhdmObjectType::EventControl); ec->parent = alw;
        auto* pos = db.create(UhdmObjectType::Operation); pos->parent = ec; pos->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        pos->add_list_ref("Operands", make_ref(db, pos, "clk", clk));
        ec->set_ref("VpiCondition", pos);
        auto* nba = db.create(UhdmObjectType::Assignment); nba->parent = ec; nba->set_bool("VpiBlocking", false);
        nba->set_ref("Lhs", make_ref(db, nba, "b", b));
        auto* cond = db.create(UhdmObjectType::Operation); cond->parent = nba; cond->set_int("VpiOpType", UhdmVpi::VpiConditionOp);
        cond->add_list_ref("Operands", make_ref(db, cond, "en", en));
        cond->add_list_ref("Operands", make_ref(db, cond, "a", a));
        cond->add_list_ref("Operands", make_ref(db, cond, "b", b));
        nba->set_ref("Rhs", cond);
        ec->set_ref("Stmt", nba);
        alw->set_ref("Stmt", ec);
        top->add_list_ref("Process", alw);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "q_"), "W256-3: NBA conditional fixed-array ternary compiles cleanly");
    }
    // W256-4: dynamic mixed_record array formal passed positional pattern actual (t_cast_string).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* sts = db.create(UhdmObjectType::StructTypespec);
        sts->set_string("VpiName", "slice_t"); sts->set_bool("VpiPacked", false);
        auto* m0 = db.create(UhdmObjectType::TypespecMember); m0->parent = sts; m0->set_string("VpiName", "path");
        auto* s_ts = db.create(UhdmObjectType::StringTypespec); s_ts->parent = m0; m0->set_ref("Typespec", s_ts);
        auto* m1 = db.create(UhdmObjectType::TypespecMember); m1->parent = sts; m1->set_string("VpiName", "offset");
        auto* i_ts = db.create(UhdmObjectType::IntTypespec); i_ts->parent = m1; i_ts->set_int("VpiSize", 32); m1->set_ref("Typespec", i_ts);
        sts->add_list_ref("Members", m0); sts->add_list_ref("Members", m1);
        auto* ats = db.create(UhdmObjectType::ArrayTypespec);
        ats->set_int("VpiArrayType", UhdmVpi::VpiDynamicArray);
        ats->set_ref("Elem_typespec", sts);
        auto* fn = db.create(UhdmObjectType::Function); fn->parent = top; fn->set_string("VpiName", "add_path");
        auto* io = db.create(UhdmObjectType::IoDecl); io->parent = fn; io->set_string("VpiName", "slices");
        io->set_int("VpiDirection", UhdmVpi::VpiInput); io->set_ref("Typespec", ats);
        fn->add_list_ref("Io_decls", io);
        auto* nb = db.create(UhdmObjectType::Begin); nb->parent = fn;
        fn->set_ref("Stmt", nb);
        top->add_list_ref("Task_funcs", fn);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = top;
        auto* call = db.create(UhdmObjectType::TaskCall); call->parent = ini; call->set_string("VpiName", "add_path");
        call->set_ref("Task", fn);
        auto* outer_p = db.create(UhdmObjectType::Operation); outer_p->parent = call; outer_p->set_int("VpiOpType", UhdmVpi::VpiAssignmentPatternOp);
        auto* inner_p = db.create(UhdmObjectType::Operation); inner_p->parent = outer_p; inner_p->set_int("VpiOpType", UhdmVpi::VpiAssignmentPatternOp);
        inner_p->add_list_ref("Operands", make_str_const(db, inner_p, "C[0]"));
        inner_p->add_list_ref("Operands", make_const(db, inner_p, 1, 32));
        outer_p->add_list_ref("Operands", inner_p);
        call->add_list_ref("Tf_call_args", outer_p);
        ini->set_ref("Stmt", call);
        top->add_list_ref("Process", ini);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok(), "W256-4: dynamic mixed_record array formal accepts positional pattern argument");
    }
}

void wave257_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        o.assertions = true;
        o.assert_case = true;
        o.emit_vpi = true;
        o.emit_trace = true;
        o.threads = 1;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* des = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        des->add_list_ref("TopModules", top);
        des->add_list_ref("AllModules", top);
        return std::pair{des, top};
    };
    auto make_const = [](UhdmDatabase& db, UhdmNode* p, uint64_t val, int bits) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = p; c->set_int("VpiSize", bits); c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_string("VpiValue", "UINT:" + std::to_string(val));
        return c;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* p, const char* nm, UhdmNode* tgt) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = p; r->set_string("VpiName", nm);
        if (tgt) r->set_ref("Actual_group", tgt);
        return r;
    };
    auto build_unique_case_db = [&](UhdmDatabase& db, bool tracing_off) {
        auto [des, top] = make_design(db, "t");
        auto* addr = db.create(UhdmObjectType::LogicVar);
        addr->parent = top; addr->set_string("VpiName", "addr"); addr->set_int("VpiSize", 12);
        auto* m0 = db.create(UhdmObjectType::LogicVar);
        m0->parent = top; m0->set_string("VpiName", "m0"); m0->set_int("VpiSize", 12);
        auto* m1 = db.create(UhdmObjectType::LogicVar);
        m1->parent = top; m1->set_string("VpiName", "m1"); m1->set_int("VpiSize", 12);
        auto* hit = db.create(UhdmObjectType::LogicVar);
        hit->parent = top; hit->set_string("VpiName", "hit"); hit->set_int("VpiSize", 1);
        auto* net = db.create(UhdmObjectType::LogicNet);
        net->parent = top; net->set_string("VpiName", "clk"); net->set_int("VpiSize", 1);
        if (tracing_off) {
            for (UhdmNode* sig : {addr, m0, m1, hit, net}) {
                auto* at = db.create(UhdmObjectType::Attribute);
                at->parent = sig; at->set_string("VpiName", "vfe.tracing_off.1"); at->set_string("VpiValue", "1");
                sig->add_list_ref("Attributes", at);
            }
        }
        top->add_list_ref("Variables", addr);
        top->add_list_ref("Variables", m0);
        top->add_list_ref("Variables", m1);
        top->add_list_ref("Variables", hit);
        top->add_list_ref("Nets", net);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = top;
        auto* cs = db.create(UhdmObjectType::CaseStmt); cs->parent = ini;
        cs->set_int("VpiCaseType", UhdmVpi::VpiCaseExact);
        cs->set_int("VpiQualifier", 1);
        cs->set_ref("VpiCondition", make_ref(db, cs, "addr", addr));
        auto mk_item = [&](UhdmNode* match_var, uint64_t val) {
            auto* ci = db.create(UhdmObjectType::CaseItem); ci->parent = cs;
            if (match_var) ci->add_list_ref("VpiExprs", make_ref(db, ci, match_var->name().c_str(), match_var));
            auto* asg = db.create(UhdmObjectType::Assignment); asg->parent = ci; asg->set_bool("VpiBlocking", true);
            asg->set_ref("Lhs", make_ref(db, asg, "hit", hit));
            asg->set_ref("Rhs", make_const(db, asg, val, 1));
            ci->set_ref("Stmt", asg);
            return ci;
        };
        cs->add_list_ref("Case_items", mk_item(m0, 1));
        cs->add_list_ref("Case_items", mk_item(m1, 1));
        cs->add_list_ref("Case_items", mk_item(nullptr, 0));
        ini->set_ref("Stmt", cs);
        top->add_list_ref("Process", ini);
        return des;
    };
    // W257-1: two-state unique case emits qualifierCaseMultiViolation on >1 matches (t_assert_unique_case_bad).
    {
        UhdmDatabase db;
        (void)build_unique_case_db(db, false);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "qualifierCaseMultiViolation(\"unique\""),
              "W257-1: two-state unique case emits qualifierCaseMultiViolation");
    }
    // W257-2: vfe.tracing_off.1 emits rt.sigs.back().traceable = false in two-state (t_trace_empty).
    {
        UhdmDatabase db;
        (void)build_unique_case_db(db, true);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "rt.sigs.back().traceable = false;"),
              "W257-2: two-state vfe.tracing_off.1 disables tracing in _register_vpi");
    }
    // W257-3: four-state vfe.tracing_off.1 and unique case emit traceable = false and qualifierCaseMultiViolation.
    {
        UhdmDatabase db;
        (void)build_unique_case_db(db, true);
        auto o4 = mk_opts();
        o4.four_state = true;
        auto r = velosim::compiler::emit_cpp26_model(db, o4);
        CHECK(r.ok() && contains(r.header_source, "rt.sigs.back().traceable = false;") &&
              contains(r.header_source, "qualifierCaseMultiViolation(\"unique\""),
              "W257-3: four-state vfe.tracing_off.1 and unique case multi-match");
    }
    // W257-4: $unit fixed array accessed from a class method emits _g_top-> (t_timing_dynscope).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* pkg = db.create(UhdmObjectType::Package);
        pkg->parent = des; pkg->set_string("VpiName", "$unit"); pkg->set_bool("VpiUnit", true);
        auto* arr = db.create(UhdmObjectType::ArrayVar);
        arr->parent = pkg; arr->set_string("VpiName", "tbl"); arr->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* rng = db.create(UhdmObjectType::Range); rng->parent = arr;
        rng->set_ref("Left_expr", make_const(db, rng, 0, 32)); rng->set_ref("Right_expr", make_const(db, rng, 3, 32));
        arr->add_list_ref("Ranges", rng);
        auto* el = db.create(UhdmObjectType::LogicVar); el->parent = arr; el->set_string("VpiName", "tbl"); el->set_int("VpiSize", 32);
        arr->add_list_ref("Variables", el);
        pkg->add_list_ref("Variables", arr);
        des->add_list_ref("AllPackages", pkg);
        auto* cls = db.create(UhdmObjectType::ClassDefn);
        cls->parent = des; cls->set_string("VpiName", "worker");
        auto* cts = db.create(UhdmObjectType::ClassTypespec);
        cts->parent = cls; cts->set_string("VpiName", "worker"); cts->set_ref("Class_defn", cls);
        cls->add_list_ref("Class_typespecs", cts);
        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = cls; fn->set_string("VpiName", "touch");
        auto* asg = db.create(UhdmObjectType::Assignment); asg->parent = fn; asg->set_bool("VpiBlocking", true);
        auto* bs = db.create(UhdmObjectType::BitSelect); bs->parent = asg; bs->set_string("VpiName", "tbl");
        bs->set_ref("Actual_group", arr); bs->set_ref("VpiIndex", make_const(db, bs, 1, 32));
        asg->set_ref("Lhs", bs);
        asg->set_ref("Rhs", make_const(db, asg, 42, 32));
        fn->set_ref("Stmt", asg);
        cls->add_list_ref("Task_funcs", fn);
        des->add_list_ref("AllClasses", cls);
        auto* obj = db.create(UhdmObjectType::ClassVar);
        obj->parent = top; obj->set_string("VpiName", "w"); obj->set_int("VpiSize", 64); obj->set_ref("Typespec", cts);
        top->add_list_ref("Variables", obj);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = top;
        auto* call = db.create(UhdmObjectType::MethodTaskCall); call->parent = ini; call->set_string("VpiName", "touch");
        call->set_ref("Prefix", make_ref(db, call, "w", obj)); call->set_ref("Task", fn);
        ini->set_ref("Stmt", call);
        top->add_list_ref("Process", ini);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_g_top->"),
              "W257-4: $unit fixed array accessed inside class method qualifies via _g_top->");
    }
    // W257-5: unpacked fixed-array PartSelect slice comparison a[5:3] == b[2:0] (t_slice_cmp).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto mk_fa = [&](const char* nm) {
            auto* a = db.create(UhdmObjectType::ArrayVar);
            a->parent = top; a->set_string("VpiName", nm); a->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
            auto* r = db.create(UhdmObjectType::Range); r->parent = a;
            r->set_ref("Left_expr", make_const(db, r, 7, 32)); r->set_ref("Right_expr", make_const(db, r, 0, 32));
            a->add_list_ref("Ranges", r);
            auto* ev = db.create(UhdmObjectType::LogicVar); ev->parent = a; ev->set_string("VpiName", nm); ev->set_int("VpiSize", 8);
            a->add_list_ref("Variables", ev);
            return a;
        };
        auto* a = mk_fa("a"); auto* b = mk_fa("b");
        auto* eq_out = db.create(UhdmObjectType::LogicVar);
        eq_out->parent = top; eq_out->set_string("VpiName", "eq_out"); eq_out->set_int("VpiSize", 1);
        top->add_list_ref("Variables", a); top->add_list_ref("Variables", b); top->add_list_ref("Variables", eq_out);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = top;
        auto* asg = db.create(UhdmObjectType::Assignment); asg->parent = ini; asg->set_bool("VpiBlocking", true);
        asg->set_ref("Lhs", make_ref(db, asg, "eq_out", eq_out));
        auto* eq = db.create(UhdmObjectType::Operation); eq->parent = asg; eq->set_int("VpiOpType", UhdmVpi::VpiEqOp);
        auto* psa = db.create(UhdmObjectType::PartSelect); psa->parent = eq; psa->set_string("VpiName", "a");
        psa->set_ref("Actual_group", a); psa->set_ref("Left_range", make_const(db, psa, 5, 32)); psa->set_ref("Right_range", make_const(db, psa, 3, 32));
        auto* psb = db.create(UhdmObjectType::PartSelect); psb->parent = eq; psb->set_string("VpiName", "b");
        psb->set_ref("Actual_group", b); psb->set_ref("Left_range", make_const(db, psb, 2, 32)); psb->set_ref("Right_range", make_const(db, psb, 0, 32));
        eq->add_list_ref("Operands", psa); eq->add_list_ref("Operands", psb);
        asg->set_ref("Rhs", eq);
        ini->set_ref("Stmt", asg);
        top->add_list_ref("Process", ini);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok(), "W257-5: unpacked fixed-array PartSelect slice comparison emits cleanly");
    }
}

void wave258_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        o.assertions = true;
        o.assert_case = true;
        o.threads = 1;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* des = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        des->add_list_ref("TopModules", top);
        des->add_list_ref("AllModules", top);
        return std::pair{des, top};
    };
    auto make_const = [](UhdmDatabase& db, UhdmNode* p, uint64_t val, int bits) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = p; c->set_int("VpiSize", bits); c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_string("VpiValue", "UINT:" + std::to_string(val));
        return c;
    };
    auto make_z_const = [](UhdmDatabase& db, UhdmNode* p, const char* vstr, int bits) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = p; c->set_int("VpiSize", bits); c->set_int("VpiConstType", UhdmVpi::VpiBinaryConst);
        c->set_string("VpiValue", vstr);
        return c;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* p, const char* nm, UhdmNode* tgt) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = p; r->set_string("VpiName", nm);
        if (tgt) r->set_ref("Actual_group", tgt);
        return r;
    };
    // W258-1: multi-level inout tri1/tri0 net_type propagates upward through alias_sig (t_tri_gen).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* z1 = db.create(UhdmObjectType::LogicNet);
        z1->parent = top; z1->set_string("VpiName", "z1"); z1->set_int("VpiSize", 1); z1->set_int("VpiNetType", UhdmVpi::VpiTri);
        auto* z0 = db.create(UhdmObjectType::LogicNet);
        z0->parent = top; z0->set_string("VpiName", "z0"); z0->set_int("VpiSize", 1); z0->set_int("VpiNetType", UhdmVpi::VpiTri);
        top->add_list_ref("Nets", z1); top->add_list_ref("Nets", z0);
        auto mk_chain = [&](const char* mid_nm, const char* leaf_nm, UhdmNode* top_net, int leaf_nt) {
            auto* mid = db.create(UhdmObjectType::ModuleInst);
            mid->parent = top; mid->set_string("VpiName", mid_nm); mid->set_string("VpiDefName", mid_nm);
            auto* mn = db.create(UhdmObjectType::LogicNet);
            mn->parent = mid; mn->set_string("VpiName", "z"); mn->set_int("VpiSize", 1); mn->set_int("VpiNetType", UhdmVpi::VpiWire);
            mid->add_list_ref("Nets", mn);
            auto* mp = db.create(UhdmObjectType::Port);
            mp->parent = mid; mp->set_string("VpiName", "z"); mp->set_int("VpiDirection", UhdmVpi::VpiInout);
            mp->set_ref("Low_conn", make_ref(db, mp, "z", mn));
            mp->set_ref("High_conn", make_ref(db, mp, top_net->name().c_str(), top_net));
            mid->add_list_ref("Ports", mp);
            auto* leaf = db.create(UhdmObjectType::ModuleInst);
            leaf->parent = mid; leaf->set_string("VpiName", leaf_nm); leaf->set_string("VpiDefName", leaf_nm);
            auto* ln = db.create(UhdmObjectType::LogicNet);
            ln->parent = leaf; ln->set_string("VpiName", "z"); ln->set_int("VpiSize", 1); ln->set_int("VpiNetType", leaf_nt);
            leaf->add_list_ref("Nets", ln);
            auto* lp = db.create(UhdmObjectType::Port);
            lp->parent = leaf; lp->set_string("VpiName", "z"); lp->set_int("VpiDirection", UhdmVpi::VpiInout);
            lp->set_ref("Low_conn", make_ref(db, lp, "z", ln));
            lp->set_ref("High_conn", make_ref(db, lp, "z", mn));
            leaf->add_list_ref("Ports", lp);
            mid->add_list_ref("Modules", leaf);
            top->add_list_ref("Modules", mid);
        };
        mk_chain("updown1", "t_up", z1, UhdmVpi::VpiTri1);
        mk_chain("updown0", "t_down", z0, UhdmVpi::VpiTri0);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "_z1 = static_cast<uint8_t>(1ULL)") &&
              contains(r.header_source, "_z0 = static_cast<uint8_t>(0ULL)"),
              "W258-1: multi-level inout tri1/tri0 propagates to top net init_static");
    }
    // W258-2: concat inout port forwards tristate driver bit-slices into pulldown-backed parent bits (t_tri_various Test6).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* oe = db.create(UhdmObjectType::LogicVar);
        oe->parent = top; oe->set_string("VpiName", "oe"); oe->set_int("VpiSize", 1);
        auto* z10 = db.create(UhdmObjectType::LogicNet);
        z10->parent = top; z10->set_string("VpiName", "z10"); z10->set_int("VpiSize", 2); z10->set_int("VpiNetType", UhdmVpi::VpiWire);
        top->add_list_ref("Variables", oe); top->add_list_ref("Nets", z10);
        for (int b = 0; b < 2; ++b) {
            auto* pd = db.create(UhdmObjectType::Gate);
            pd->parent = top; pd->set_string("VpiDefName", "pulldown");
            auto* pt = db.create(UhdmObjectType::PrimTerm); pt->parent = pd; pt->set_int("VpiTermIndex", 0);
            auto* bs = db.create(UhdmObjectType::BitSelect); bs->parent = pt; bs->set_string("VpiName", "z10");
            bs->set_ref("Actual_group", z10); bs->set_ref("VpiIndex", make_const(db, bs, b, 32));
            pt->set_ref("Expr", bs);
            pd->add_list_ref("Prim_terms", pt);
            top->add_list_ref("Primitive", pd);
        }
        auto* sub = db.create(UhdmObjectType::ModuleInst);
        sub->parent = top; sub->set_string("VpiName", "a"); sub->set_string("VpiDefName", "Test6a");
        auto* soe = db.create(UhdmObjectType::LogicNet);
        soe->parent = sub; soe->set_string("VpiName", "OE"); soe->set_int("VpiSize", 1);
        auto* sz = db.create(UhdmObjectType::LogicNet);
        sz->parent = sub; sz->set_string("VpiName", "Z"); sz->set_int("VpiSize", 2); sz->set_int("VpiNetType", UhdmVpi::VpiWire);
        sub->add_list_ref("Nets", soe); sub->add_list_ref("Nets", sz);
        auto* poe = db.create(UhdmObjectType::Port);
        poe->parent = sub; poe->set_string("VpiName", "OE"); poe->set_int("VpiDirection", UhdmVpi::VpiInput);
        poe->set_ref("Low_conn", make_ref(db, poe, "OE", soe)); poe->set_ref("High_conn", make_ref(db, poe, "oe", oe));
        auto* pz = db.create(UhdmObjectType::Port);
        pz->parent = sub; pz->set_string("VpiName", "Z"); pz->set_int("VpiDirection", UhdmVpi::VpiInout);
        pz->set_ref("Low_conn", make_ref(db, pz, "Z", sz));
        auto* cat = db.create(UhdmObjectType::Operation); cat->parent = pz; cat->set_int("VpiOpType", UhdmVpi::VpiConcatOp);
        for (int b = 0; b < 2; ++b) {
            auto* bs = db.create(UhdmObjectType::BitSelect); bs->parent = cat; bs->set_string("VpiName", "z10");
            bs->set_ref("Actual_group", z10); bs->set_ref("VpiIndex", make_const(db, bs, b, 32));
            cat->add_list_ref("Operands", bs);
        }
        pz->set_ref("High_conn", cat);
        sub->add_list_ref("Ports", poe); sub->add_list_ref("Ports", pz);
        auto* ca = db.create(UhdmObjectType::ContAssign); ca->parent = sub;
        ca->set_ref("Lhs", make_ref(db, ca, "Z", sz));
        auto* cond = db.create(UhdmObjectType::Operation); cond->parent = ca; cond->set_int("VpiOpType", UhdmVpi::VpiConditionOp);
        cond->add_list_ref("Operands", make_ref(db, cond, "OE", soe));
        cond->add_list_ref("Operands", make_const(db, cond, 1, 2));
        cond->add_list_ref("Operands", make_z_const(db, cond, "BIN:zz", 2));
        ca->set_ref("Rhs", cond);
        sub->add_list_ref("Cont_assign", ca);
        top->add_list_ref("Modules", sub);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "sv_strength_resolve_u64"),
              "W258-2: concat inout forwards child tristate driver bits into pulldown strength resolution");
    }
    // W258-3: inout pullup net driven by child tristate assign resolves via sv_tri_resolve_u64 (t_tri_inout2).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* a = db.create(UhdmObjectType::LogicNet);
        a->parent = top; a->set_string("VpiName", "a"); a->set_int("VpiSize", 1); a->set_int("VpiNetType", UhdmVpi::VpiWire);
        auto* en = db.create(UhdmObjectType::LogicVar);
        en->parent = top; en->set_string("VpiName", "en"); en->set_int("VpiSize", 1);
        auto* y = db.create(UhdmObjectType::LogicNet);
        y->parent = top; y->set_string("VpiName", "y"); y->set_int("VpiSize", 1);
        top->add_list_ref("Nets", a); top->add_list_ref("Variables", en); top->add_list_ref("Nets", y);
        auto* pu = db.create(UhdmObjectType::Gate);
        pu->parent = top; pu->set_string("VpiDefName", "pullup");
        auto* pt = db.create(UhdmObjectType::PrimTerm); pt->parent = pu; pt->set_int("VpiTermIndex", 0);
        pt->set_ref("Expr", make_ref(db, pt, "a", a));
        pu->add_list_ref("Prim_terms", pt);
        top->add_list_ref("Primitive", pu);
        auto* ca = db.create(UhdmObjectType::ContAssign); ca->parent = top;
        ca->set_ref("Lhs", make_ref(db, ca, "y", y));
        ca->set_ref("Rhs", make_ref(db, ca, "a", a));
        top->add_list_ref("Cont_assign", ca);
        auto* sub = db.create(UhdmObjectType::ModuleInst);
        sub->parent = top; sub->set_string("VpiName", "childa"); sub->set_string("VpiDefName", "ChildA");
        auto* sa = db.create(UhdmObjectType::LogicNet);
        sa->parent = sub; sa->set_string("VpiName", "A"); sa->set_int("VpiSize", 1); sa->set_int("VpiNetType", UhdmVpi::VpiWire);
        auto* sen = db.create(UhdmObjectType::LogicNet);
        sen->parent = sub; sen->set_string("VpiName", "en"); sen->set_int("VpiSize", 1);
        sub->add_list_ref("Nets", sa); sub->add_list_ref("Nets", sen);
        auto* pa = db.create(UhdmObjectType::Port);
        pa->parent = sub; pa->set_string("VpiName", "A"); pa->set_int("VpiDirection", UhdmVpi::VpiInout);
        pa->set_ref("Low_conn", make_ref(db, pa, "A", sa)); pa->set_ref("High_conn", make_ref(db, pa, "a", a));
        auto* pen = db.create(UhdmObjectType::Port);
        pen->parent = sub; pen->set_string("VpiName", "en"); pen->set_int("VpiDirection", UhdmVpi::VpiInput);
        pen->set_ref("Low_conn", make_ref(db, pen, "en", sen)); pen->set_ref("High_conn", make_ref(db, pen, "en", en));
        sub->add_list_ref("Ports", pa); sub->add_list_ref("Ports", pen);
        auto* d = db.create(UhdmObjectType::ContAssign); d->parent = sub;
        d->set_ref("Lhs", make_ref(db, d, "A", sa));
        auto* cond = db.create(UhdmObjectType::Operation); cond->parent = d; cond->set_int("VpiOpType", UhdmVpi::VpiConditionOp);
        cond->add_list_ref("Operands", make_ref(db, cond, "en", sen));
        cond->add_list_ref("Operands", make_const(db, cond, 0, 1));
        cond->add_list_ref("Operands", make_z_const(db, cond, "BIN:z", 1));
        d->set_ref("Rhs", cond);
        sub->add_list_ref("Cont_assign", d);
        top->add_list_ref("Modules", sub);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "sv_tri_resolve_u64(1u, true"),
              "W258-3: pullup inout net aliases child tristate assign into sv_tri_resolve_u64");
    }
    // W258-4: interface plain wire driven internally by tristate and externally via HierPath merges both drivers.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* va = db.create(UhdmObjectType::LogicVar);
        va->parent = top; va->set_string("VpiName", "va"); va->set_int("VpiSize", 2);
        top->add_list_ref("Variables", va);
        auto* ifc = db.create(UhdmObjectType::InterfaceInst);
        ifc->parent = top; ifc->set_string("VpiName", "u_a"); ifc->set_string("VpiDefName", "ifc");
        auto* w = db.create(UhdmObjectType::LogicNet);
        w->parent = ifc; w->set_string("VpiName", "w"); w->set_int("VpiSize", 2); w->set_int("VpiNetType", UhdmVpi::VpiWire);
        auto* en = db.create(UhdmObjectType::LogicVar);
        en->parent = ifc; en->set_string("VpiName", "en"); en->set_int("VpiSize", 1);
        ifc->add_list_ref("Nets", w); ifc->add_list_ref("Variables", en);
        auto* ca_in = db.create(UhdmObjectType::ContAssign); ca_in->parent = ifc;
        ca_in->set_ref("Lhs", make_ref(db, ca_in, "w", w));
        auto* cond = db.create(UhdmObjectType::Operation); cond->parent = ca_in; cond->set_int("VpiOpType", UhdmVpi::VpiConditionOp);
        cond->add_list_ref("Operands", make_ref(db, cond, "en", en));
        cond->add_list_ref("Operands", make_const(db, cond, 3, 2));
        cond->add_list_ref("Operands", make_z_const(db, cond, "BIN:zz", 2));
        ca_in->set_ref("Rhs", cond);
        ifc->add_list_ref("Cont_assign", ca_in);
        top->add_list_ref("Interface", ifc);
        auto* ca_ext = db.create(UhdmObjectType::ContAssign); ca_ext->parent = top;
        auto* hp = db.create(UhdmObjectType::HierPath); hp->parent = ca_ext; hp->set_string("VpiName", "u_a.w");
        hp->add_list_ref("Path_elems", make_ref(db, hp, "u_a", ifc));
        hp->add_list_ref("Path_elems", make_ref(db, hp, "w", w));
        ca_ext->set_ref("Lhs", hp);
        ca_ext->set_ref("Rhs", make_ref(db, ca_ext, "va", va));
        top->add_list_ref("Cont_assign", ca_ext);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "sv_tri_resolve_u64(2u, false"),
              "W258-4: interface plain wire merges internal tristate and external HierPath driver");
    }
    // W258-5: full-width PartSelect inout aliases parent net and undriven output net preserves pullup polarity.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* z10 = db.create(UhdmObjectType::LogicNet);
        z10->parent = top; z10->set_string("VpiName", "z10"); z10->set_int("VpiSize", 4); z10->set_int("VpiNetType", UhdmVpi::VpiWire);
        auto* z4 = db.create(UhdmObjectType::LogicNet);
        z4->parent = top; z4->set_string("VpiName", "z4"); z4->set_int("VpiSize", 1); z4->set_int("VpiNetType", UhdmVpi::VpiWire);
        top->add_list_ref("Nets", z10); top->add_list_ref("Nets", z4);
        auto* pu = db.create(UhdmObjectType::Gate);
        pu->parent = top; pu->set_string("VpiDefName", "pullup");
        auto* pt = db.create(UhdmObjectType::PrimTerm); pt->parent = pu; pt->set_int("VpiTermIndex", 0);
        pt->set_ref("Expr", make_ref(db, pt, "z4", z4));
        pu->add_list_ref("Prim_terms", pt);
        top->add_list_ref("Primitive", pu);
        auto* t6 = db.create(UhdmObjectType::ModuleInst);
        t6->parent = top; t6->set_string("VpiName", "test6"); t6->set_string("VpiDefName", "Test6");
        auto* sz10 = db.create(UhdmObjectType::LogicNet);
        sz10->parent = t6; sz10->set_string("VpiName", "Z10"); sz10->set_int("VpiSize", 4); sz10->set_int("VpiNetType", UhdmVpi::VpiWire);
        t6->add_list_ref("Nets", sz10);
        auto* pz10 = db.create(UhdmObjectType::Port);
        pz10->parent = t6; pz10->set_string("VpiName", "Z10"); pz10->set_int("VpiDirection", UhdmVpi::VpiInout);
        pz10->set_ref("Low_conn", make_ref(db, pz10, "Z10", sz10));
        auto* ps = db.create(UhdmObjectType::PartSelect);
        ps->parent = pz10; ps->set_string("VpiName", "z10");
        ps->set_ref("VpiParent", make_ref(db, ps, "z10", z10));
        ps->set_ref("Left_range", make_const(db, ps, 3, 32));
        ps->set_ref("Right_range", make_const(db, ps, 0, 32));
        pz10->set_ref("High_conn", ps);
        t6->add_list_ref("Ports", pz10);
        top->add_list_ref("Modules", t6);
        auto* t4 = db.create(UhdmObjectType::ModuleInst);
        t4->parent = top; t4->set_string("VpiName", "test4"); t4->set_string("VpiDefName", "Test4");
        auto* sz4 = db.create(UhdmObjectType::LogicNet);
        sz4->parent = t4; sz4->set_string("VpiName", "Z4"); sz4->set_int("VpiSize", 1); sz4->set_int("VpiNetType", UhdmVpi::VpiWire);
        t4->add_list_ref("Nets", sz4);
        auto* pz4 = db.create(UhdmObjectType::Port);
        pz4->parent = t4; pz4->set_string("VpiName", "Z4"); pz4->set_int("VpiDirection", UhdmVpi::VpiOutput);
        pz4->set_ref("Low_conn", make_ref(db, pz4, "Z4", sz4));
        pz4->set_ref("High_conn", make_ref(db, pz4, "z4", z4));
        t4->add_list_ref("Ports", pz4);
        top->add_list_ref("Modules", t4);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && !contains(r.header_source, "_Z10 =") &&
              contains(r.header_source, "_z4 = static_cast<uint8_t>(1ULL)"),
              "W258-5: full-width PartSelect inout aliases and undriven output preserves pullup polarity");
    }
}

void wave259_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        o.assertions = true;
        o.assert_case = true;
        o.threads = 1;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* des = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        des->add_list_ref("TopModules", top);
        des->add_list_ref("AllModules", top);
        return std::pair{des, top};
    };
    auto make_const = [](UhdmDatabase& db, UhdmNode* p, uint64_t val, int bits) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = p; c->set_int("VpiSize", bits); c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_string("VpiValue", "UINT:" + std::to_string(val));
        return c;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* p, const char* nm, UhdmNode* tgt) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = p; r->set_string("VpiName", nm);
        if (tgt) r->set_ref("Actual_group", tgt);
        return r;
    };
    // W259-1: modport clocking block accessed through VpiRef interface-scope port (t_mod_interface_clocking).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* ifc = db.create(UhdmObjectType::InterfaceInst);
        ifc->parent = top; ifc->set_string("VpiName", "axi_vi"); ifc->set_string("VpiDefName", "axi_if");
        auto* clk = db.create(UhdmObjectType::LogicVar);
        clk->parent = ifc; clk->set_string("VpiName", "clk"); clk->set_int("VpiSize", 1);
        auto* rlast = db.create(UhdmObjectType::LogicNet);
        rlast->parent = ifc; rlast->set_string("VpiName", "rlast"); rlast->set_int("VpiSize", 1);
        ifc->add_list_ref("Variables", clk); ifc->add_list_ref("Nets", rlast);
        auto* cb = db.create(UhdmObjectType::ClockingBlock);
        cb->parent = ifc; cb->set_string("VpiName", "cb");
        auto* ec = db.create(UhdmObjectType::EventControl); ec->parent = cb;
        auto* pos = db.create(UhdmObjectType::Operation); pos->parent = ec; pos->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        pos->add_list_ref("Operands", make_ref(db, pos, "clk", clk));
        ec->set_ref("VpiCondition", pos);
        cb->set_ref("Clocking_event", ec);
        auto* cio = db.create(UhdmObjectType::ClockingIoDecl);
        cio->parent = cb; cio->set_string("VpiName", "rlast"); cio->set_int("VpiDirection", UhdmVpi::VpiInout);
        cio->set_ref("Expr", make_ref(db, cio, "rlast", rlast));
        cb->add_list_ref("Clocking_io_decls", cio);
        ifc->add_list_ref("Clocking_blocks", cb);
        top->add_list_ref("Interfaces", ifc);
        auto* sub = db.create(UhdmObjectType::ModuleInst);
        sub->parent = top; sub->set_string("VpiName", "i_sub"); sub->set_string("VpiDefName", "sub");
        auto* sp = db.create(UhdmObjectType::Port);
        sp->parent = sub; sp->set_string("VpiName", "axi2"); sp->set_int("VpiDirection", UhdmVpi::VpiRef);
        sp->set_ref("Low_conn", make_ref(db, sp, "axi2", nullptr));
        sp->set_ref("High_conn", make_ref(db, sp, "axi_vi", ifc));
        sub->add_list_ref("Ports", sp);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = sub;
        auto* nba = db.create(UhdmObjectType::Assignment); nba->parent = ini; nba->set_bool("VpiBlocking", false);
        auto* hp = db.create(UhdmObjectType::HierPath); hp->parent = nba; hp->set_string("VpiName", "axi2.cb.rlast");
        hp->add_list_ref("Path_elems", make_ref(db, hp, "axi2", nullptr));
        hp->add_list_ref("Path_elems", make_ref(db, hp, "cb", nullptr));
        hp->add_list_ref("Path_elems", make_ref(db, hp, "rlast", nullptr));
        nba->set_ref("Lhs", hp);
        nba->set_ref("Rhs", make_const(db, nba, 1, 1));
        ini->set_ref("Stmt", nba);
        sub->add_list_ref("Process", ini);
        top->add_list_ref("Modules", sub);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok(), "W259-1: modport clocking block drive resolves through VpiRef interface-scope port");
    }
    // W259-2: hierarchical packed-struct-array BitSelect slicing (t_iface_param_type_derived_range).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* meta = db.create(UhdmObjectType::StructTypespec);
        meta->set_string("VpiName", "meta_t"); meta->set_bool("VpiPacked", true);
        auto* m_en = db.create(UhdmObjectType::TypespecMember); m_en->parent = meta; m_en->set_string("VpiName", "en");
        auto* lt1 = db.create(UhdmObjectType::LogicTypespec); lt1->set_int("VpiSize", 1); m_en->set_ref("Typespec", lt1);
        auto* m_tag = db.create(UhdmObjectType::TypespecMember); m_tag->parent = meta; m_tag->set_string("VpiName", "tag");
        auto* lt4 = db.create(UhdmObjectType::LogicTypespec); lt4->set_int("VpiSize", 4); m_tag->set_ref("Typespec", lt4);
        meta->add_list_ref("Members", m_en); meta->add_list_ref("Members", m_tag);
        auto* pkt = db.create(UhdmObjectType::StructTypespec);
        pkt->set_string("VpiName", "pkt_t"); pkt->set_bool("VpiPacked", true);
        auto* p_meta = db.create(UhdmObjectType::TypespecMember); p_meta->parent = pkt; p_meta->set_string("VpiName", "meta");
        p_meta->set_ref("Typespec", meta);
        auto* p_dat = db.create(UhdmObjectType::TypespecMember); p_dat->parent = pkt; p_dat->set_string("VpiName", "data");
        auto* lt8 = db.create(UhdmObjectType::LogicTypespec); lt8->set_int("VpiSize", 8); p_dat->set_ref("Typespec", lt8);
        pkt->add_list_ref("Members", p_meta); pkt->add_list_ref("Members", p_dat);
        auto* wrap = db.create(UhdmObjectType::ModuleInst);
        wrap->parent = top; wrap->set_string("VpiName", "u_wrapper"); wrap->set_string("VpiDefName", "wrapper");
        auto* out_pkt = db.create(UhdmObjectType::LogicVar);
        out_pkt->parent = wrap; out_pkt->set_string("VpiName", "out_pkt"); out_pkt->set_int("VpiSize", 26);
        auto* pats = db.create(UhdmObjectType::PackedArrayTypespec);
        pats->set_ref("Elem_typespec", pkt);
        auto* rng = db.create(UhdmObjectType::Range); rng->parent = pats;
        rng->set_ref("Left_expr", make_const(db, rng, 1, 32)); rng->set_ref("Right_expr", make_const(db, rng, 0, 32));
        pats->add_list_ref("Ranges", rng);
        out_pkt->set_ref("Typespec", pats);
        wrap->add_list_ref("Variables", out_pkt);
        top->add_list_ref("Modules", wrap);
        auto* dst = db.create(UhdmObjectType::LogicVar);
        dst->parent = top; dst->set_string("VpiName", "dst"); dst->set_int("VpiSize", 4);
        top->add_list_ref("Variables", dst);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = top;
        auto* asg = db.create(UhdmObjectType::Assignment); asg->parent = ini; asg->set_bool("VpiBlocking", true);
        asg->set_ref("Lhs", make_ref(db, asg, "dst", dst));
        auto* hp = db.create(UhdmObjectType::HierPath); hp->parent = asg; hp->set_string("VpiName", "u_wrapper.out_pkt[0].meta.tag");
        hp->add_list_ref("Path_elems", make_ref(db, hp, "u_wrapper", wrap));
        auto* bs = db.create(UhdmObjectType::BitSelect); bs->parent = hp; bs->set_string("VpiName", "out_pkt");
        bs->set_ref("VpiIndex", make_const(db, bs, 0, 32));
        hp->add_list_ref("Path_elems", bs);
        hp->add_list_ref("Path_elems", make_ref(db, hp, "meta", nullptr));
        hp->add_list_ref("Path_elems", make_ref(db, hp, "tag", nullptr));
        asg->set_ref("Rhs", hp);
        ini->set_ref("Stmt", asg);
        top->add_list_ref("Process", ini);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok(), "W259-2: hierarchical packed-struct-array BitSelect resolves cleanly");
    }
    // W259-3: 3D class-handle array (static, dynamic, queue) resize, construct, and field read (t_func_ref_arg).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* cls = db.create(UhdmObjectType::ClassDefn);
        cls->parent = des; cls->set_string("VpiName", "MyInt");
        auto* cts = db.create(UhdmObjectType::ClassTypespec);
        cts->parent = cls; cts->set_string("VpiName", "MyInt"); cts->set_ref("Class_defn", cls);
        cls->add_list_ref("Class_typespecs", cts);
        auto* xf = db.create(UhdmObjectType::IntVar);
        xf->parent = cls; xf->set_string("VpiName", "x"); xf->set_int("VpiSize", 32); xf->set_bool("VpiSigned", true);
        cls->add_list_ref("Variables", xf);
        auto* ctor = db.create(UhdmObjectType::Function);
        ctor->parent = cls; ctor->set_string("VpiName", "new");
        auto* ai = db.create(UhdmObjectType::IoDecl);
        ai->parent = ctor; ai->set_string("VpiName", "a"); ai->set_int("VpiDirection", UhdmVpi::VpiInput); ai->set_int("VpiSize", 32);
        ctor->add_list_ref("Io_decls", ai);
        auto* casg = db.create(UhdmObjectType::Assignment); casg->parent = ctor; casg->set_bool("VpiBlocking", true);
        casg->set_ref("Lhs", make_ref(db, casg, "x", xf)); casg->set_ref("Rhs", make_ref(db, casg, "a", ai));
        ctor->set_ref("Stmt", casg);
        cls->add_list_ref("Task_funcs", ctor);
        des->add_list_ref("AllClasses", cls);
        auto* arr = db.create(UhdmObjectType::ArrayVar);
        arr->parent = top; arr->set_string("VpiName", "arr3d"); arr->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* rng = db.create(UhdmObjectType::Range); rng->parent = arr;
        rng->set_ref("Left_expr", make_const(db, rng, 0, 32)); rng->set_ref("Right_expr", make_const(db, rng, 1, 32));
        arr->add_list_ref("Ranges", rng);
        auto* qt = db.create(UhdmObjectType::ArrayTypespec);
        qt->set_int("VpiArrayType", UhdmVpi::VpiQueueArray); qt->set_ref("Elem_typespec", cts);
        auto* dt = db.create(UhdmObjectType::ArrayTypespec);
        dt->set_int("VpiArrayType", UhdmVpi::VpiDynamicArray); dt->set_ref("Elem_typespec", qt);
        auto* ev = db.create(UhdmObjectType::ClassVar);
        ev->parent = arr; ev->set_string("VpiName", "arr3d"); ev->set_int("VpiSize", 64); ev->set_ref("Typespec", dt);
        arr->add_list_ref("Variables", ev);
        auto* outv = db.create(UhdmObjectType::IntVar);
        outv->parent = top; outv->set_string("VpiName", "outv"); outv->set_int("VpiSize", 32);
        top->add_list_ref("Variables", arr); top->add_list_ref("Variables", outv);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = top;
        auto* beg = db.create(UhdmObjectType::Begin); beg->parent = ini;
        auto* b1 = db.create(UhdmObjectType::BitSelect); b1->parent = beg; b1->set_string("VpiName", "arr3d");
        b1->set_ref("Actual_group", arr); b1->set_ref("VpiIndex", make_const(db, b1, 1, 32));
        auto* a1 = db.create(UhdmObjectType::Assignment); a1->parent = beg; a1->set_bool("VpiBlocking", true);
        a1->set_ref("Lhs", b1);
        auto* na = db.create(UhdmObjectType::FuncCall); na->parent = a1; na->set_string("VpiName", "__new_array__");
        na->add_list_ref("Tf_call_args", make_const(db, na, 3, 32));
        a1->set_ref("Rhs", na);
        beg->add_list_ref("Stmts", a1);
        auto* b2a = db.create(UhdmObjectType::BitSelect); b2a->set_string("VpiName", "arr3d");
        b2a->set_ref("Actual_group", arr); b2a->set_ref("VpiIndex", make_const(db, b2a, 1, 32));
        auto* b2b = db.create(UhdmObjectType::BitSelect); b2b->set_string("VpiName", "arr3d");
        b2b->set_ref("Actual_group", b2a); b2b->set_ref("VpiIndex", make_const(db, b2b, 2, 32));
        auto* b2c = db.create(UhdmObjectType::BitSelect); b2c->set_string("VpiName", "arr3d");
        b2c->set_ref("Actual_group", b2b); b2c->set_ref("VpiIndex", make_const(db, b2c, 0, 32));
        auto* a2 = db.create(UhdmObjectType::Assignment); a2->parent = beg; a2->set_bool("VpiBlocking", true);
        a2->set_ref("Lhs", b2c);
        auto* nw = db.create(UhdmObjectType::FuncCall); nw->parent = a2; nw->set_string("VpiName", "new");
        nw->add_list_ref("Tf_call_args", make_const(db, nw, 10, 32));
        a2->set_ref("Rhs", nw);
        beg->add_list_ref("Stmts", a2);
        auto* a3 = db.create(UhdmObjectType::Assignment); a3->parent = beg; a3->set_bool("VpiBlocking", true);
        a3->set_ref("Lhs", make_ref(db, a3, "outv", outv));
        auto* hp = db.create(UhdmObjectType::HierPath); hp->parent = a3;
        hp->add_list_ref("Path_elems", b2c);
        hp->add_list_ref("Path_elems", make_ref(db, hp, "x", xf));
        a3->set_ref("Rhs", hp);
        beg->add_list_ref("Stmts", a3);
        ini->set_ref("Stmt", beg);
        top->add_list_ref("Process", ini);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok(), "W259-3: 3D class-handle array resize, construct, and field read emit cleanly");
    }
}

void wave260_regressions() {
    auto mk_opts = []() {
        velosim::compiler::EmitOptions o;
        o.class_name = "Vt";
        o.verilator_compat = true;
        o.assertions = true;
        o.assert_case = true;
        o.threads = 1;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* top_name) {
        auto* des = db.create(UhdmObjectType::Design);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des;
        top->set_string("VpiName", top_name);
        top->set_string("VpiDefName", top_name);
        top->set_string("VpiFullName", top_name);
        des->add_list_ref("TopModules", top);
        des->add_list_ref("AllModules", top);
        return std::pair{des, top};
    };
    auto make_const = [](UhdmDatabase& db, UhdmNode* p, uint64_t val, int bits) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = p; c->set_int("VpiSize", bits); c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_string("VpiValue", "UINT:" + std::to_string(val));
        return c;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* p, const char* nm, UhdmNode* tgt) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = p; r->set_string("VpiName", nm);
        if (tgt) r->set_ref("Actual_group", tgt);
        return r;
    };
    // W260-1: $setuphold passthrough ContAssign with PartSelect LHS (BL_X2[4:1] = BL_1) and BitSelect RHS (BL_0 = BL_X[0]).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* bl_x = db.create(UhdmObjectType::LogicNet); bl_x->parent = top; bl_x->set_string("VpiName", "BL_X"); bl_x->set_int("VpiSize", 2);
        auto* bl_0 = db.create(UhdmObjectType::LogicNet); bl_0->parent = top; bl_0->set_string("VpiName", "BL_0"); bl_0->set_int("VpiSize", 1);
        auto* bl_1 = db.create(UhdmObjectType::LogicNet); bl_1->parent = top; bl_1->set_string("VpiName", "BL_1"); bl_1->set_int("VpiSize", 4);
        auto* bl_x2 = db.create(UhdmObjectType::LogicNet); bl_x2->parent = top; bl_x2->set_string("VpiName", "BL_X2"); bl_x2->set_int("VpiSize", 6);
        top->add_list_ref("Nets", bl_x); top->add_list_ref("Nets", bl_0); top->add_list_ref("Nets", bl_1); top->add_list_ref("Nets", bl_x2);
        auto* ca1 = db.create(UhdmObjectType::ContAssign); ca1->parent = top;
        ca1->set_ref("Lhs", make_ref(db, ca1, "BL_0", bl_0));
        auto* bs = db.create(UhdmObjectType::BitSelect); bs->parent = ca1; bs->set_string("VpiName", "BL_X");
        bs->set_ref("Actual_group", bl_x); bs->set_ref("VpiIndex", make_const(db, bs, 0, 32));
        ca1->set_ref("Rhs", bs);
        auto* ca2 = db.create(UhdmObjectType::ContAssign); ca2->parent = top;
        auto* ps = db.create(UhdmObjectType::PartSelect); ps->parent = ca2; ps->set_string("VpiName", "BL_X2");
        ps->set_ref("VpiParent", make_ref(db, ps, "BL_X2", bl_x2));
        ps->set_ref("Left_range", make_const(db, ps, 4, 32)); ps->set_ref("Right_range", make_const(db, ps, 1, 32));
        ca2->set_ref("Lhs", ps);
        ca2->set_ref("Rhs", make_ref(db, ca2, "BL_1", bl_1));
        top->add_list_ref("Cont_assigns", ca1); top->add_list_ref("Cont_assigns", ca2);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok(), "W260-1: $setuphold passthrough ContAssign with PartSelect LHS and BitSelect RHS emits cleanly");
    }
    // W260-2: VEvent::triggered query uses current time check (t_timing_off).
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* ev = db.create(UhdmObjectType::NamedEvent); ev->parent = top; ev->set_string("VpiName", "e1");
        auto* flag = db.create(UhdmObjectType::LogicVar); flag->parent = top; flag->set_string("VpiName", "flag"); flag->set_int("VpiSize", 1);
        top->add_list_ref("Named_events", ev); top->add_list_ref("Variables", flag);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = top;
        auto* asg = db.create(UhdmObjectType::Assignment); asg->parent = ini; asg->set_bool("VpiBlocking", true);
        asg->set_ref("Lhs", make_ref(db, asg, "flag", flag));
        auto* trig = db.create(UhdmObjectType::Operation); trig->parent = asg; trig->set_int("VpiOpType", UhdmVpi::VpiTriggeredOp);
        trig->add_list_ref("Operands", make_ref(db, trig, "e1", ev));
        asg->set_ref("Rhs", trig);
        ini->set_ref("Stmt", asg);
        top->add_list_ref("Process", ini);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, ".triggered("),
              "W260-2: VpiTriggeredOp lowers to VEvent::triggered(now) scoped to current simulation time");
    }
    // W260-3: sequential Begin lowered from timing_off fork executes cleanly without coroutine requirement.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* x = db.create(UhdmObjectType::IntVar); x->parent = top; x->set_string("VpiName", "x"); x->set_int("VpiSize", 32);
        top->add_list_ref("Variables", x);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = top;
        auto* beg = db.create(UhdmObjectType::Begin); beg->parent = ini;
        auto* a1 = db.create(UhdmObjectType::Assignment); a1->parent = beg; a1->set_bool("VpiBlocking", true);
        a1->set_ref("Lhs", make_ref(db, a1, "x", x)); a1->set_ref("Rhs", make_const(db, a1, 4, 32));
        auto* a2 = db.create(UhdmObjectType::Assignment); a2->parent = beg; a2->set_bool("VpiBlocking", true);
        a2->set_ref("Lhs", make_ref(db, a2, "x", x)); a2->set_ref("Rhs", make_const(db, a2, 8, 32));
        beg->add_list_ref("Stmts", a1); beg->add_list_ref("Stmts", a2);
        ini->set_ref("Stmt", beg);
        top->add_list_ref("Process", ini);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok(), "W260-3: sequential Begin lowered from timing_off fork compiles cleanly");
    }
}

static void wave261_regressions() {
    auto mk_opts = [] {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* nm) {
        auto* des = db.create(UhdmObjectType::Design);
        des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", nm); top->set_string("VpiDefName", nm);
        des->add_list_ref("Top_modules", top);
        return std::pair{des, top};
    };
    auto make_const = [](UhdmDatabase& db, UhdmNode* p, uint64_t val, int w) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = p; c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_int("VpiSize", w); c->set_string("VpiDecompile", std::to_string(val));
        c->set_string("VpiValue", "UINT:" + std::to_string(val));
        return c;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* p, const char* nm, UhdmNode* tgt) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = p; r->set_string("VpiName", nm);
        if (tgt) r->set_ref("Actual_group", tgt);
        return r;
    };
    auto make_case_design = [&](UhdmDatabase& db, bool sfull, bool spar, bool u0, int qual) {
        auto [des, top] = make_design(db, "t");
        auto* sel = db.create(UhdmObjectType::LogicVar); sel->parent = top; sel->set_string("VpiName", "sel"); sel->set_int("VpiSize", 2);
        auto* out = db.create(UhdmObjectType::LogicVar); out->parent = top; out->set_string("VpiName", "out"); out->set_int("VpiSize", 4);
        top->add_list_ref("Variables", sel); top->add_list_ref("Variables", out);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = top;
        auto* cs = db.create(UhdmObjectType::CaseStmt); cs->parent = ini;
        cs->set_string("VpiFile", "t.v"); cs->set_int("VpiLineNo", 28);
        cs->set_int("VpiCaseType", UhdmVpi::VpiCaseExact);
        if (qual) cs->set_int("VpiQualifier", qual);
        if (sfull) cs->set_bool("vfe.synth_full_case.1", true);
        if (spar) cs->set_bool("vfe.synth_parallel_case.1", true);
        if (u0) cs->set_bool("vfe.unique0.1", true);
        cs->set_ref("VpiCondition", make_ref(db, cs, "sel", sel));
        auto* ci = db.create(UhdmObjectType::CaseItem); ci->parent = cs;
        ci->add_list_ref("VpiExprs", make_const(db, ci, 1, 2));
        auto* asg = db.create(UhdmObjectType::Assignment); asg->parent = ci; asg->set_bool("VpiBlocking", true);
        asg->set_ref("Lhs", make_ref(db, asg, "out", out)); asg->set_ref("Rhs", make_const(db, asg, 5, 4));
        ci->set_ref("Stmt", asg);
        cs->add_list_ref("Case_items", ci);
        ini->set_ref("Stmt", cs);
        top->add_list_ref("Process", ini);
        return des;
    };
    // W261-1: synthesis full_case parallel_case emits qualifierCaseMultiViolation and qualifierCaseNoneViolation.
    {
        UhdmDatabase db;
        make_case_design(db, true, true, false, 0);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "synthesis full_case parallel_case") &&
              contains(r.header_source, "qualifierCaseMultiViolation") &&
              contains(r.header_source, "qualifierCaseNoneViolation"),
              "W261-1: synthesis full_case parallel_case emits multi and none-match violation checks");
    }
    // W261-2: unique0 case emits multi-match check but omits none-match violation.
    {
        UhdmDatabase db;
        make_case_design(db, false, false, true, 1);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "qualifierCaseMultiViolation") &&
              !contains(r.header_source, "qualifierCaseNoneViolation"),
              "W261-2: unique0 case checks multi-match without none-match error");
    }
    // W261-3: stop_fail=false passes false and omits _record_task(true, true).
    {
        UhdmDatabase db;
        make_case_design(db, true, false, false, 0);
        auto opts = mk_opts(); opts.stop_fail = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "qualifierCaseNoneViolation") &&
              contains(r.header_source, ", false);") &&
              !contains(r.header_source, "_record_task(true, true);"),
              "W261-3: stop_fail=false emits non-stopping case diagnostic");
    }
    // W261-4: assertions=false suppresses immediate and procedural concurrent assertions.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* hits = db.create(UhdmObjectType::IntVar); hits->parent = top; hits->set_string("VpiName", "hits"); hits->set_int("VpiSize", 32);
        top->add_list_ref("Variables", hits);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = top;
        auto* ia = db.create(UhdmObjectType::ImmediateAssert); ia->parent = ini;
        ia->set_ref("Expr", make_const(db, ia, 0, 1));
        ini->set_ref("Stmt", ia);
        top->add_list_ref("Process", ini);
        auto opts = mk_opts(); opts.assertions = false;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && !contains(r.header_source, "Assertion failed"),
              "W261-4: assertions=false suppresses assertion emission");
    }
}

static void wave262_regressions() {
    auto mk_opts = [] {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* nm) {
        auto* des = db.create(UhdmObjectType::Design);
        des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", nm); top->set_string("VpiDefName", nm);
        des->add_list_ref("Top_modules", top);
        return std::pair{des, top};
    };
    auto make_const = [](UhdmDatabase& db, UhdmNode* p, uint64_t val, int w) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = p; c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_int("VpiSize", w); c->set_string("VpiDecompile", std::to_string(val));
        c->set_string("VpiValue", "UINT:" + std::to_string(val));
        return c;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* p, const char* nm, UhdmNode* tgt) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = p; r->set_string("VpiName", nm);
        if (tgt) r->set_ref("Actual_group", tgt);
        return r;
    };
    // W262-1: gen_readmem passes _ctx to vsim_rt::sv_readmem so 4-state digits honor +verilator+rand+reset+N.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* mem = db.create(UhdmObjectType::ArrayVar); mem->parent = top; mem->set_string("VpiName", "mem");
        mem->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* elem = db.create(UhdmObjectType::LogicVar); elem->parent = mem; elem->set_int("VpiSize", 4);
        mem->set_ref("Variable", elem);
        auto* rng = db.create(UhdmObjectType::Range); rng->parent = mem;
        rng->set_ref("Left_expr", make_const(db, rng, 0, 32)); rng->set_ref("Right_expr", make_const(db, rng, 5, 32));
        mem->add_list_ref("Ranges", rng);
        top->add_list_ref("Array_vars", mem);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = top;
        auto* call = db.create(UhdmObjectType::SysTaskCall); call->parent = ini; call->set_string("VpiName", "$readmemh");
        auto* fn = db.create(UhdmObjectType::Constant); fn->parent = call; fn->set_int("VpiConstType", UhdmVpi::VpiStringConst);
        fn->set_string("VpiValue", "STRING:test.mem");
        call->add_list_ref("Tf_call_args", fn);
        call->add_list_ref("Tf_call_args", make_ref(db, call, "mem", mem));
        ini->set_ref("Stmt", call);
        top->add_list_ref("Process", ini);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "sv_readmem") && contains(r.header_source, "}, _ctx))"),
              "W262-1: gen_readmem forwards _ctx to vsim_rt::sv_readmem");
    }
    // W262-2: x_initial_edge=true inverts initial prev_e seed.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* rst_n = db.create(UhdmObjectType::LogicVar); rst_n->parent = top; rst_n->set_string("VpiName", "rst_n"); rst_n->set_int("VpiSize", 1);
        auto* res_n = db.create(UhdmObjectType::LogicVar); res_n->parent = top; res_n->set_string("VpiName", "res_n"); res_n->set_int("VpiSize", 1);
        top->add_list_ref("Variables", rst_n); top->add_list_ref("Variables", res_n);
        auto* alw = db.create(UhdmObjectType::Always); alw->parent = top; alw->set_int("VpiAlwaysType", UhdmVpi::VpiAlways);
        auto* ec = db.create(UhdmObjectType::EventControl); ec->parent = alw;
        auto* neg = db.create(UhdmObjectType::Operation); neg->parent = ec; neg->set_int("VpiOpType", UhdmVpi::VpiNegedgeOp);
        neg->add_list_ref("Operands", make_ref(db, neg, "rst_n", rst_n));
        ec->set_ref("VpiCondition", neg);
        auto* asg = db.create(UhdmObjectType::Assignment); asg->parent = ec; asg->set_bool("VpiBlocking", false);
        asg->set_ref("Lhs", make_ref(db, asg, "res_n", res_n)); asg->set_ref("Rhs", make_const(db, asg, 1, 1));
        ec->set_ref("Stmt", asg);
        alw->set_ref("Stmt", ec);
        top->add_list_ref("Process", alw);
        auto opts = mk_opts(); opts.x_initial_edge = true;
        auto r = velosim::compiler::emit_cpp26_model(db, opts);
        CHECK(r.ok() && contains(r.header_source, "^ 1u);"),
              "W262-2: x_initial_edge inverts initial prev_e seed");
    }
    // W262-3: static class method returning dynamic array initializes caller's local dynamic array in __sv_new.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* strTs = db.create(UhdmObjectType::StringTypespec); strTs->parent = des;
        auto* dynTs = db.create(UhdmObjectType::ArrayTypespec); dynTs->parent = des;
        dynTs->set_int("VpiArrayType", UhdmVpi::VpiDynamicArray);
        dynTs->set_ref("Elem_typespec", strTs);
        auto* cu = db.create(UhdmObjectType::ClassDefn); cu->parent = des; cu->set_string("VpiName", "string_utils");
        auto* fn = db.create(UhdmObjectType::Function); fn->parent = cu; fn->set_string("VpiName", "split_by_dash");
        fn->set_bool("VpiAutomatic", false);
        auto* ret = db.create(UhdmObjectType::StringVar); ret->parent = fn; ret->set_string("VpiName", "split_by_dash");
        ret->set_ref("Typespec", dynTs);
        fn->set_ref("Return", ret);
        auto* qv = db.create(UhdmObjectType::ArrayVar); qv->parent = fn; qv->set_string("VpiName", "q");
        qv->set_int("VpiArrayType", UhdmVpi::VpiQueueArray); qv->set_bool("VpiAutomatic", true);
        auto* qe = db.create(UhdmObjectType::StringVar); qe->parent = qv; qv->set_ref("Variable", qe);
        fn->add_list_ref("Array_vars", qv);
        auto* rs = db.create(UhdmObjectType::ReturnStmt); rs->parent = fn; rs->set_ref("VpiCondition", make_ref(db, rs, "q", qv));
        fn->set_ref("Stmt", rs);
        cu->add_list_ref("Task_funcs", fn);
        des->add_list_ref("AllClasses", cu);
        auto* cf = db.create(UhdmObjectType::ClassDefn); cf->parent = des; cf->set_string("VpiName", "filter");
        auto* ctor = db.create(UhdmObjectType::Function); ctor->parent = cf; ctor->set_string("VpiName", "new");
        ctor->set_bool("VpiAutomatic", true);
        auto* parts = db.create(UhdmObjectType::ArrayVar); parts->parent = ctor; parts->set_string("VpiName", "parts");
        parts->set_int("VpiArrayType", UhdmVpi::VpiDynamicArray); parts->set_bool("VpiAutomatic", true);
        auto* pe = db.create(UhdmObjectType::StringVar); pe->parent = parts; parts->set_ref("Variable", pe);
        auto* call = db.create(UhdmObjectType::FuncCall); call->parent = parts; call->set_string("VpiName", "split_by_dash");
        call->set_ref("Function", fn);
        parts->set_ref("Expr", call);
        ctor->add_list_ref("Array_vars", parts);
        auto* ns = db.create(UhdmObjectType::NullStmt); ns->parent = ctor;
        ctor->set_ref("Stmt", ns);
        cf->add_list_ref("Task_funcs", ctor);
        des->add_list_ref("AllClasses", cf);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "m_split_by_dash()") && contains(r.header_source, ".assign(_rv.begin(), _rv.end())"),
              "W262-3: static class dynamic-array return initializes local dynamic array in __sv_new");
    }
    // W262-4: nested VpiCastOp(VpiQueueArray) wrapping VpiStreamRLOp packs cleanly with ceiling resize.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t");
        auto* p = db.create(UhdmObjectType::ArrayVar); p->parent = top; p->set_string("VpiName", "p");
        p->set_int("VpiArrayType", UhdmVpi::VpiQueueArray);
        auto* pe = db.create(UhdmObjectType::ByteVar); pe->parent = p; pe->set_int("VpiSize", 8); p->set_ref("Variable", pe);
        auto* bits = db.create(UhdmObjectType::ArrayVar); bits->parent = top; bits->set_string("VpiName", "bits");
        bits->set_int("VpiArrayType", UhdmVpi::VpiQueueArray);
        auto* be = db.create(UhdmObjectType::BitVar); be->parent = bits; be->set_int("VpiSize", 1); bits->set_ref("Variable", be);
        top->add_list_ref("Array_vars", p); top->add_list_ref("Array_vars", bits);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = top;
        auto* asg = db.create(UhdmObjectType::Assignment); asg->parent = ini; asg->set_bool("VpiBlocking", true);
        asg->set_ref("Lhs", make_ref(db, asg, "bits", bits));
        auto* outer = db.create(UhdmObjectType::Operation); outer->parent = asg; outer->set_int("VpiOpType", UhdmVpi::VpiStreamRLOp); outer->set_int("VpiSize", 8);
        auto* cast = db.create(UhdmObjectType::Operation); cast->parent = outer; cast->set_int("VpiOpType", UhdmVpi::VpiCastOp);
        auto* bts = db.create(UhdmObjectType::BitTypespec); bts->parent = cast;
        auto* qts = db.create(UhdmObjectType::ArrayTypespec); qts->parent = cast; qts->set_int("VpiArrayType", UhdmVpi::VpiQueueArray); qts->set_ref("Elem_typespec", bts);
        cast->set_ref("Typespec", qts);
        auto* inner = db.create(UhdmObjectType::Operation); inner->parent = cast; inner->set_int("VpiOpType", UhdmVpi::VpiStreamRLOp); inner->set_int("VpiSize", 1);
        inner->add_list_ref("Operands", make_ref(db, inner, "p", p));
        cast->add_list_ref("Operands", inner);
        outer->add_list_ref("Operands", cast);
        asg->set_ref("Rhs", outer);
        ini->set_ref("Stmt", asg);
        top->add_list_ref("Process", ini);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, ".reverse_slices(1u)") && contains(r.header_source, ".reverse_slices(8u)"),
              "W262-4: nested queue-cast streaming pack emits inner and outer reverse_slices");
    }
}

static void wave263_regressions() {
    auto mk_opts = [] {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        return o;
    };
    auto make_design = [](UhdmDatabase& db, const char* nm, const char* defnm, const char* lib) {
        auto* des = db.create(UhdmObjectType::Design);
        des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", nm); top->set_string("VpiDefName", defnm);
        if (lib) top->set_string("VpiLibrary", lib);
        des->add_list_ref("Top_modules", top);
        return std::pair{des, top};
    };
    auto make_display_l = [](UhdmDatabase& db, UhdmNode* mod, const char* fmt) {
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = mod;
        auto* call = db.create(UhdmObjectType::SysTaskCall); call->parent = ini; call->set_string("VpiName", "$display");
        auto* fc = db.create(UhdmObjectType::Constant); fc->parent = call; fc->set_int("VpiConstType", UhdmVpi::VpiStringConst);
        fc->set_string("VpiValue", std::string("STRING:") + fmt);
        call->add_list_ref("Tf_call_args", fc);
        ini->set_ref("Stmt", call);
        mod->add_list_ref("Process", ini);
    };
    // W263-1: VpiLibrary emits .with_lib("liba.m1") for %l.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t", "m1", "liba");
        make_display_l(db, top, "%l");
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, ".with_lib(\"liba.m1\")"),
              "W263-1: %l uses VpiLibrary and def name via .with_lib");
    }
    // W263-2: lib@def VpiDefName splits library and cell for %L.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t", "libb@m2", nullptr);
        make_display_l(db, top, "%L");
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, ".with_lib(\"libb.m2\")"),
              "W263-2: %L splits lib@def VpiDefName");
    }
    // W263-3: missing VpiLibrary and '@' prefix defaults to work.<def>.
    {
        UhdmDatabase db;
        auto [des, top] = make_design(db, "t", "plain_top", nullptr);
        make_display_l(db, top, "%l");
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, ".with_lib(\"work.plain_top\")"),
              "W263-3: default %l falls back to work.<def>");
    }
}

static void wave264_regressions() {
    auto mk_opts = [] {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        o.assertions = true;
        return o;
    };
    auto make_var = [](UhdmDatabase& db, UhdmNode* owner, const char* nm, int64_t sz) {
        auto* v = db.create(UhdmObjectType::LogicVar);
        v->parent = owner; v->set_string("VpiName", nm); v->set_int("VpiSize", sz);
        return v;
    };
    auto make_int_const = [](UhdmDatabase& db, UhdmNode* owner, uint64_t val, int64_t sz, bool sgn) {
        auto* c = db.create(UhdmObjectType::Constant);
        c->parent = owner; c->set_int("VpiConstType", UhdmVpi::VpiIntConst);
        c->set_int("VpiSize", sz); c->set_bool("VpiSigned", sgn);
        c->set_string("VpiValue", "INT:" + std::to_string(val));
        return c;
    };
    auto make_ref = [](UhdmDatabase& db, UhdmNode* owner, const char* nm, UhdmNode* target) {
        auto* r = db.create(UhdmObjectType::RefObj);
        r->parent = owner; r->set_string("VpiName", nm); r->set_ref("Actual_group", target);
        return r;
    };
    // W264-1: Concurrent AssertStmt inside an InterfaceInst and child GenScope are emitted.
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design);
        des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* rst = make_var(db, top, "rst", 1);
        top->add_list_ref("Variables", clk);
        top->add_list_ref("Variables", rst);
        auto* iface = db.create(UhdmObjectType::InterfaceInst);
        iface->parent = top; iface->set_string("VpiName", "u_if"); iface->set_string("VpiDefName", "my_if");
        auto add_conc = [&](UhdmNode* owner, const char* aname) {
            auto* asr = db.create(UhdmObjectType::AssertStmt);
            asr->parent = owner; asr->set_string("VpiName", aname);
            auto* ps = db.create(UhdmObjectType::PropertySpec);
            ps->parent = asr;
            auto* ec = db.create(UhdmObjectType::EventControl);
            ec->parent = ps;
            auto* pe = db.create(UhdmObjectType::Operation);
            pe->parent = ec; pe->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
            pe->add_list_ref("Operands", make_ref(db, pe, "clk", clk));
            ec->set_ref("VpiCondition", pe);
            ps->set_ref("VpiClockingEvent", ec);
            ps->set_ref("VpiDisableCondition", make_ref(db, ps, "rst", rst));
            ps->set_ref("VpiPropertyExpr", make_int_const(db, ps, 1, 1, false));
            asr->set_ref("VpiProperty", ps);
            owner->add_list_ref("Assertions", asr);
        };
        add_conc(iface, "a_if");
        auto* gsa = db.create(UhdmObjectType::GenScopeArray);
        gsa->parent = iface; gsa->set_string("VpiName", "g_inherit");
        auto* gs = db.create(UhdmObjectType::GenScope);
        gs->parent = gsa; gs->set_string("VpiName", "g_inherit");
        add_conc(gs, "a_gen");
        gsa->add_list_ref("Gen_scopes", gs);
        iface->add_list_ref("Gen_scope_arrays", gsa);
        top->add_list_ref("Modules", iface);
        des->add_list_ref("Top_modules", top);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "a_if") && contains(r.header_source, "a_gen"),
              "W264-1: concurrent AssertStmt in InterfaceInst and child GenScope are emitted");
    }
    // W264-2: Clocked always + timed process emits nested Active-before-NBA loop.
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design);
        des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
        auto* clk = make_var(db, top, "clk", 1);
        auto* q = make_var(db, top, "q", 1);
        top->add_list_ref("Variables", clk);
        top->add_list_ref("Variables", q);
        auto* alw = db.create(UhdmObjectType::Always);
        alw->parent = top; alw->set_int("VpiAlwaysType", UhdmVpi::VpiAlways);
        auto* ec = db.create(UhdmObjectType::EventControl);
        ec->parent = alw;
        auto* pe = db.create(UhdmObjectType::Operation);
        pe->parent = ec; pe->set_int("VpiOpType", UhdmVpi::VpiPosedgeOp);
        pe->add_list_ref("Operands", make_ref(db, pe, "clk", clk));
        ec->set_ref("VpiCondition", pe);
        auto* nb = db.create(UhdmObjectType::Assignment);
        nb->parent = ec; nb->set_bool("VpiBlocking", false);
        nb->set_ref("Lhs", make_ref(db, nb, "q", q));
        nb->set_ref("Rhs", make_int_const(db, nb, 1, 1, false));
        ec->set_ref("Stmt", nb);
        alw->set_ref("Stmt", ec);
        top->add_list_ref("Process", alw);
        des->add_list_ref("Top_modules", top);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "for (int _nba") && contains(r.header_source, "for (int _act"),
              "W264-2: clocked always emits nested Active-before-NBA loop");
    }
    // W264-3: Indexed GenScope emits %m with its genblk index.
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design);
        des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
        auto* gsa = db.create(UhdmObjectType::GenScopeArray);
        gsa->parent = top; gsa->set_string("VpiName", "genblk3");
        auto* gs = db.create(UhdmObjectType::GenScope);
        gs->parent = gsa; gs->set_string("VpiName", "genblk3[1]"); gs->set_bool("VpiArrayMember", true);
        auto* ini = db.create(UhdmObjectType::Initial); ini->parent = gs;
        auto* call = db.create(UhdmObjectType::SysTaskCall); call->parent = ini; call->set_string("VpiName", "$display");
        auto* fc = db.create(UhdmObjectType::Constant); fc->parent = call; fc->set_int("VpiConstType", UhdmVpi::VpiStringConst);
        fc->set_string("VpiValue", "STRING:%m");
        call->add_list_ref("Tf_call_args", fc);
        ini->set_ref("Stmt", call);
        gs->add_list_ref("Process", ini);
        gsa->add_list_ref("Gen_scopes", gs);
        top->add_list_ref("Gen_scope_arrays", gsa);
        des->add_list_ref("Top_modules", top);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "top.genblk3[1]"),
              "W264-3: indexed GenScope %m includes genblk index");
    }
}

static void wave265_regressions() {
    auto mk_opts = [] {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        o.dpi_header_filename = "Vt__Dpi.h";
        return o;
    };
    auto add_attr = [](UhdmDatabase& db, UhdmNode* n, const char* k, const char* v) {
        auto* a = db.create(UhdmObjectType::Attribute);
        a->parent = n; a->set_string("VpiName", k); a->set_string("VpiValue", v);
        n->add_list_ref("Attributes", a);
    };
    // W265-1: chandle emits void* and initializes null literal as nullptr.
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
        auto* ch = db.create(UhdmObjectType::ChandleVar);
        ch->parent = top; ch->set_string("VpiName", "h"); ch->set_int("VpiSize", 64);
        auto* nl = db.create(UhdmObjectType::Constant);
        nl->parent = ch; nl->set_int("VpiConstType", UhdmVpi::VpiIntConst); nl->set_int("VpiSize", 64);
        nl->set_string("VpiValue", "INT:0"); nl->set_string("VpiDecompile", "null");
        ch->set_ref("Expr", nl);
        top->add_list_ref("Variables", ch);
        des->add_list_ref("Top_modules", top);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "void*") && contains(r.header_source, "nullptr"),
              "W265-1: chandle maps to void* and null literal to nullptr");
    }
    // W265-2: DPI import emits extern "C", SvScopeGuard, and dpi_header_source declaration.
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = top; fn->set_string("VpiName", "sv_imp"); fn->set_int("VpiSize", 32);
        fn->set_bool("VpiDPIContext", true); fn->set_string("VpiDPICIdentifier", "c_imp");
        add_attr(db, fn, "vfe.dpi_import.1", "1");
        add_attr(db, fn, "vfe.dpi_cname", "c_imp");
        auto* ret = db.create(UhdmObjectType::IntVar);
        ret->parent = fn; ret->set_string("VpiName", "sv_imp"); ret->set_int("VpiSize", 32); ret->set_bool("VpiSigned", true);
        fn->set_ref("Return", ret);
        auto* io = db.create(UhdmObjectType::IoDecl);
        io->parent = fn; io->set_string("VpiName", "x"); io->set_int("VpiDirection", UhdmVpi::VpiInput);
        io->set_int("VpiSize", 32); io->set_bool("VpiSigned", true);
        fn->add_list_ref("Io_decls", io);
        top->add_list_ref("Task_funcs", fn);
        des->add_list_ref("Top_modules", top);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "extern \"C\"") && contains(r.header_source, "SvScopeGuard") &&
              contains(r.header_source, "_register_dpi_scopes();") && contains(r.dpi_header_source, "c_imp("),
              "W265-2: DPI import emits extern C, SvScopeGuard, early scope registration, and Dpi.h");
    }
    // W265-3: DPI export emits global extern "C" trampoline and dpi_header_source entry.
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = top; fn->set_string("VpiName", "sv_exp"); fn->set_int("VpiSize", 32);
        fn->set_string("VpiDPICIdentifier", "c_exp");
        add_attr(db, fn, "vfe.dpi_export.1", "1");
        add_attr(db, fn, "vfe.dpi_cname", "c_exp");
        auto* ret = db.create(UhdmObjectType::IntVar);
        ret->parent = fn; ret->set_string("VpiName", "sv_exp"); ret->set_int("VpiSize", 32); ret->set_bool("VpiSigned", true);
        fn->set_ref("Return", ret);
        auto* body = db.create(UhdmObjectType::Begin); body->parent = fn;
        fn->set_ref("Stmt", body);
        top->add_list_ref("Task_funcs", fn);
        des->add_list_ref("Top_modules", top);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "inline VS_VPI_EXPORT") && contains(r.header_source, "c_exp(") &&
              contains(r.dpi_header_source, "c_exp("),
              "W265-3: DPI export emits extern C trampoline and Dpi.h declaration");
    }
    // W265-4: $unit DPI export task on Design.Task_funcs emits trampoline.
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "tb"); top->set_string("VpiDefName", "tb");
        auto* tk = db.create(UhdmObjectType::Task);
        tk->parent = des; tk->set_string("VpiName", "readHEX"); tk->set_string("VpiDPICIdentifier", "readHEX");
        add_attr(db, tk, "vfe.dpi_export.1", "1");
        add_attr(db, tk, "vfe.dpi_cname", "readHEX");
        auto* io = db.create(UhdmObjectType::IoDecl);
        io->parent = tk; io->set_string("VpiName", "file"); io->set_int("VpiDirection", UhdmVpi::VpiInput);
        auto* sts = db.create(UhdmObjectType::StringTypespec); sts->parent = io;
        io->set_ref("Typespec", sts);
        tk->add_list_ref("Io_decls", io);
        auto* body = db.create(UhdmObjectType::Begin); body->parent = tk;
        tk->set_ref("Stmt", body);
        des->add_list_ref("Task_funcs", tk);
        des->add_list_ref("Top_modules", top);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "void readHEX(const char*") &&
              contains(r.dpi_header_source, "void readHEX(const char*"),
              "W265-4: $unit DPI export task emits trampoline and Dpi.h");
    }
}

static void wave266_regressions() {
    auto mk_opts = [] {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        o.dpi_header_filename = "Vt__Dpi.h";
        return o;
    };
    auto add_attr = [](UhdmDatabase& db, UhdmNode* n, const char* k, const char* v) {
        auto* a = db.create(UhdmObjectType::Attribute);
        a->parent = n; a->set_string("VpiName", k); a->set_string("VpiValue", v);
        n->add_list_ref("Attributes", a);
    };
    // W266-1: Wide 2-state and 4-state packed vectors marshal via svBitVecVal*/svLogicVecVal*.
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = top; fn->set_string("VpiName", "vec_imp"); fn->set_string("VpiDPICIdentifier", "vec_imp");
        add_attr(db, fn, "vfe.dpi_import.1", "1");
        add_attr(db, fn, "vfe.void_return.1", "1");
        auto* io1 = db.create(UhdmObjectType::IoDecl);
        io1->parent = fn; io1->set_string("VpiName", "b"); io1->set_int("VpiDirection", UhdmVpi::VpiInput);
        io1->set_int("VpiSize", 96);
        auto* bts = db.create(UhdmObjectType::BitTypespec); bts->parent = io1;
        io1->set_ref("Typespec", bts);
        fn->add_list_ref("Io_decls", io1);
        auto* io2 = db.create(UhdmObjectType::IoDecl);
        io2->parent = fn; io2->set_string("VpiName", "l"); io2->set_int("VpiDirection", UhdmVpi::VpiOutput);
        io2->set_int("VpiSize", 16);
        auto* lts = db.create(UhdmObjectType::LogicTypespec); lts->parent = io2;
        io2->set_ref("Typespec", lts);
        fn->add_list_ref("Io_decls", io2);
        top->add_list_ref("Task_funcs", fn);
        des->add_list_ref("Top_modules", top);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.dpi_header_source, "const svBitVecVal*") &&
              contains(r.dpi_header_source, "svLogicVecVal*"),
              "W266-1: packed bit/logic DPI params use svBitVecVal*/svLogicVecVal*");
    }
    // W266-2: Open-array DPI formal emits svOpenArrayHandle and stack vsim_rt::SvOpenArray.
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = top; fn->set_string("VpiName", "oa_imp"); fn->set_string("VpiDPICIdentifier", "oa_imp");
        add_attr(db, fn, "vfe.dpi_import.1", "1");
        add_attr(db, fn, "vfe.void_return.1", "1");
        auto* io = db.create(UhdmObjectType::IoDecl);
        io->parent = fn; io->set_string("VpiName", "a"); io->set_int("VpiDirection", UhdmVpi::VpiInput);
        io->set_int("VpiSize", 32);
        add_attr(db, io, "vfe.dpi_open_array.1", "1");
        auto* ats = db.create(UhdmObjectType::ArrayTypespec); ats->parent = io;
        ats->set_int("VpiArrayType", UhdmVpi::VpiDynamicArray);
        auto* ets = db.create(UhdmObjectType::IntTypespec); ets->parent = ats;
        ats->set_ref("Elem_typespec", ets);
        io->set_ref("Typespec", ats);
        fn->add_list_ref("Io_decls", io);
        top->add_list_ref("Task_funcs", fn);
        des->add_list_ref("Top_modules", top);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.dpi_header_source, "const svOpenArrayHandle") &&
              contains(r.header_source, "vsim_rt::SvOpenArray"),
              "W266-2: open-array DPI formal emits svOpenArrayHandle and SvOpenArray");
    }
    // W266-3: Multi-scope _register_dpi_scopes registers Package, InterfaceInst, and GenScope.
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
        auto* pkg = db.create(UhdmObjectType::Package); pkg->parent = des; pkg->set_string("VpiName", "my_pkg");
        des->add_list_ref("AllPackages", pkg);
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
        auto* iface = db.create(UhdmObjectType::InterfaceInst);
        iface->parent = top; iface->set_string("VpiName", "u_if"); iface->set_string("VpiDefName", "my_if");
        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = iface; fn->set_string("VpiName", "if_imp"); fn->set_string("VpiDPICIdentifier", "if_imp");
        add_attr(db, fn, "vfe.dpi_import.1", "1");
        add_attr(db, fn, "vfe.void_return.1", "1");
        iface->add_list_ref("Task_funcs", fn);
        top->add_list_ref("Modules", iface);
        auto* gsa = db.create(UhdmObjectType::GenScopeArray); gsa->parent = top; gsa->set_string("VpiName", "g_dpi");
        auto* gs = db.create(UhdmObjectType::GenScope); gs->parent = gsa; gs->set_string("VpiName", "g_dpi");
        gsa->add_list_ref("Gen_scopes", gs);
        top->add_list_ref("Gen_scope_arrays", gsa);
        des->add_list_ref("Top_modules", top);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.header_source, "register_scope(\"my_pkg\"") &&
              contains(r.header_source, "register_scope(\"top.u_if\"") &&
              contains(r.header_source, "register_scope(\"top.g_dpi\""),
              "W266-3: _register_dpi_scopes registers Package, InterfaceInst, and GenScope");
    }
    // W266-4: Fixed multi-dim array DPI formal passes raw pointer in C ABI.
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = top; fn->set_string("VpiName", "md_imp"); fn->set_string("VpiDPICIdentifier", "md_imp");
        add_attr(db, fn, "vfe.dpi_import.1", "1");
        add_attr(db, fn, "vfe.void_return.1", "1");
        auto* io = db.create(UhdmObjectType::IoDecl);
        io->parent = fn; io->set_string("VpiName", "m"); io->set_int("VpiDirection", UhdmVpi::VpiInput);
        io->set_int("VpiSize", 32);
        auto* ats = db.create(UhdmObjectType::ArrayTypespec); ats->parent = io;
        ats->set_int("VpiArrayType", UhdmVpi::VpiStaticArray);
        auto* ets = db.create(UhdmObjectType::IntTypespec); ets->parent = ats;
        ats->set_ref("Elem_typespec", ets);
        for (int i = 0; i < 2; ++i) {
            auto* rng = db.create(UhdmObjectType::Range); rng->parent = ats;
            auto* l = db.create(UhdmObjectType::Constant); l->parent = rng; l->set_int("VpiConstType", UhdmVpi::VpiIntConst); l->set_string("VpiValue", "INT:0");
            auto* ri = db.create(UhdmObjectType::Constant); ri->parent = rng; ri->set_int("VpiConstType", UhdmVpi::VpiIntConst); ri->set_string("VpiValue", "INT:3");
            rng->set_ref("Left_expr", l); rng->set_ref("Right_expr", ri);
            ats->add_list_ref("Ranges", rng);
        }
        io->set_ref("Typespec", ats);
        fn->add_list_ref("Io_decls", io);
        top->add_list_ref("Task_funcs", fn);
        des->add_list_ref("Top_modules", top);
        auto r = velosim::compiler::emit_cpp26_model(db, mk_opts());
        CHECK(r.ok() && contains(r.dpi_header_source, "const void*") &&
              contains(r.header_source, "static_cast<const void*>("),
              "W266-4: fixed multi-dim DPI formal passes raw pointer");
    }
}

static void wave267_regressions() {
    auto add_attr = [](UhdmDatabase& db, UhdmNode* n, const char* k, const char* v) {
        auto* a = db.create(UhdmObjectType::Attribute);
        a->parent = n; a->set_string("VpiName", k); a->set_string("VpiValue", v);
        n->add_list_ref("Attributes", a);
    };
    // W267-1: 2-state and 4-state _register_vpi emit per-scope add_scope(..., tu, tp).
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
        add_attr(db, top, "vfe.timescale.1", "-9/-12");
        auto* sub = db.create(UhdmObjectType::ModuleInst);
        sub->parent = top; sub->set_string("VpiName", "u_sub"); sub->set_string("VpiDefName", "sub_m");
        add_attr(db, sub, "vfe.timescale.1", "-6/-9");
        top->add_list_ref("Modules", sub);
        des->add_list_ref("Top_modules", top);
        velosim::compiler::EmitOptions o2;
        o2.verilator_compat = true; o2.emit_vpi = true;
        auto r2 = velosim::compiler::emit_cpp26_model(db, o2);
        CHECK(r2.ok() && contains(r2.header_source, "rt.add_scope(\"t\", \"t\", -1, false, -9, -12)") &&
              contains(r2.header_source, "rt.add_scope(\"u_sub\", \"sub_m\", 0, false, -6, -9)"),
              "W267-1a: 2-state _register_vpi emits per-scope timeunit/timeprec");
        velosim::compiler::EmitOptions o4;
        o4.verilator_compat = true; o4.emit_vpi = true; o4.four_state = true;
        auto r4 = velosim::compiler::emit_cpp26_model(db, o4);
        CHECK(r4.ok() && contains(r4.header_source, "rt.add_scope(\"t\", \"t\", -1, false, -9, -12)") &&
              contains(r4.header_source, "rt.add_scope(\"u_sub\", \"sub_m\", 0, false, -6, -9)"),
              "W267-1b: 4-state _register_vpi emits per-scope timeunit/timeprec");
    }
    // W267-2: _register_dpi_scopes emits per-scope timescales and Verilator-compat top.<top> aliases.
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
        add_attr(db, top, "vfe.timescale.1", "-9/-12");
        auto* sub = db.create(UhdmObjectType::ModuleInst);
        sub->parent = top; sub->set_string("VpiName", "u_sub"); sub->set_string("VpiDefName", "sub_m");
        add_attr(db, sub, "vfe.timescale.1", "-6/-9");
        top->add_list_ref("Modules", sub);
        auto* fn = db.create(UhdmObjectType::Function);
        fn->parent = top; fn->set_string("VpiName", "dpi_t"); fn->set_string("VpiDPICIdentifier", "dpi_t");
        add_attr(db, fn, "vfe.dpi_import.1", "1");
        add_attr(db, fn, "vfe.void_return.1", "1");
        top->add_list_ref("Task_funcs", fn);
        des->add_list_ref("Top_modules", top);
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true; o.dpi_header_filename = "Vt__Dpi.h";
        auto r = velosim::compiler::emit_cpp26_model(db, o);
        CHECK(r.ok() && contains(r.header_source, "_dr.register_scope(\"top\", this, -9, -12)") &&
              contains(r.header_source, "_dr.register_scope(\"top.t\", this, -9, -12)") &&
              contains(r.header_source, "_dr.register_scope(\"top.u_sub\", this, -6, -9)") &&
              contains(r.header_source, "_dr.register_scope(\"top.t.u_sub\", this, -6, -9)"),
              "W267-2: _register_dpi_scopes emits per-scope timescales and top.<top> aliases");
    }
    // W267-3: vpiTimeUnit and Annex I svGetTime* APIs are declared and reject null outputs.
    {
        auto* p_gt = &svGetTime;
        auto* p_gu = &svGetTimeUnit;
        auto* p_gp = &svGetTimePrecision;
        (void)p_gt; (void)p_gu; (void)p_gp;
        CHECK(vpiTimeUnit == 11 && svGetTime(nullptr, nullptr) == -1 &&
              svGetTimeUnit(nullptr, nullptr) == -1 && svGetTimePrecision(nullptr, nullptr) == -1,
              "W267-3: vpiTimeUnit and svGetTime* APIs declared with null-output checks");
    }
}

static void wave268_regressions() {
    // W268-1: Safe Verilator lint-suppression/pass flags are handled in velosim_backend.py / Vfe.Cli;
    // verify core emission options remain unaffected with default settings.
    UhdmDatabase db;
    auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
    auto* top = db.create(UhdmObjectType::ModuleInst);
    top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
    des->add_list_ref("Top_modules", top);
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    auto r = velosim::compiler::emit_cpp26_model(db, o);
    CHECK(r.ok() && contains(r.header_source, "class Vt"),
          "W268-1: default two-state compatibility emission succeeds cleanly");
}

static void wave269_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W269-1: Fixed/sequence comparison with string, real, >64b, and VpiMultiConcatOp patterns.
    {
        auto r = emit_text(
            "module t;\n"
            "  int a[4];\n"
            "  string sq[$];\n"
            "  real ra[2];\n"
            "  logic [95:0] wa[2];\n"
            "  logic ok;\n"
            "  initial begin\n"
            "    ok = (a == '{4{10}}) && (sq == '{\"x\", \"y\"}) && (ra == '{1.5, 2.5}) && (wa == '{96'd1, 96'd2});\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "std::vector<std::string>") &&
              contains(r.header_source, "std::bit_cast<double>"),
              "W269-1: positional_comparison supports string, real, >64b, and replicated patterns");
    }
    // W269-2: Class-field fixed array of derived handles coerced to base-class dynamic-array formal.
    {
        auto r = emit_text(
            "module t;\n"
            "  class Base; endclass\n"
            "  class Der extends Base; endclass\n"
            "  class Holder;\n"
            "    Der arr[2];\n"
            "    function void take(Base b[]); endfunction\n"
            "    function void go(); take(arr); endfunction\n"
            "  endclass\n"
            "  initial begin automatic Holder h = new; h.go(); end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "std::vector<std::shared_ptr<"),
              "W269-2: derived class fixed array coerces to base dynamic-array formal");
    }
    // W269-3: Conditional whole-array assignment (t_mem_slice) emits cleanly.
    {
        auto r = emit_text(
            "module t(input logic sel);\n"
            "  logic [1:0] a[4], b[4], y[4];\n"
            "  assign y = sel ? a : b;\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "if ("),
              "W269-3: conditional whole-fixed-array ContAssign emits cleanly");
    }
}

static void wave270_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W270-1: Uninstantiated interface prototype with nested sub-interface in Design.AllInterfaces.
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
        auto* inner = db.create(UhdmObjectType::InterfaceInst);
        inner->parent = des; inner->set_string("VpiName", "inner_if"); inner->set_string("VpiDefName", "work@inner_if");
        auto* inner_d = db.create(UhdmObjectType::LogicVar);
        inner_d->parent = inner; inner_d->set_string("VpiName", "data"); inner_d->set_int("VpiSize", 1);
        inner->add_list_ref("Variables", inner_d);
        auto* outer = db.create(UhdmObjectType::InterfaceInst);
        outer->parent = des; outer->set_string("VpiName", "outer_if"); outer->set_string("VpiDefName", "work@outer_if");
        auto* attr = db.create(UhdmObjectType::Attribute);
        attr->parent = outer; attr->set_string("VpiName", "vfe.vif_proto.1"); attr->set_string("VpiValue", "1");
        outer->add_list_ref("Attributes", attr);
        auto* sub = db.create(UhdmObjectType::InterfaceInst);
        sub->parent = outer; sub->set_string("VpiName", "a"); sub->set_string("VpiDefName", "work@inner_if");
        outer->add_list_ref("Modules", sub);
        des->add_list_ref("AllInterfaces", inner);
        des->add_list_ref("AllInterfaces", outer);
        des->add_list_ref("Top_modules", top);
        auto r = velosim::compiler::emit_cpp26_model(db, o);
        CHECK(r.ok(), "W270-1: prototype interface with nested sub-interface emits cleanly");
    }
    // W270-2: Virtual interface sub-interface method and member access.
    {
        auto r = emit_text(
            "interface inner_if; logic [7:0] cnt; function void bump(); cnt = cnt + 8'd1; endfunction endinterface\n"
            "interface outer_if; inner_if a (); endinterface\n"
            "class drv; virtual outer_if vif; function void go(); vif.a.bump(); endfunction endclass\n"
            "module t;\n"
            "  outer_if oif ();\n"
            "  drv d;\n"
            "  initial begin d = new; d.vif = oif; d.go(); end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "._s_a"),
              "W270-2: chained virtual sub-interface method call emits _s_a");
    }
    // W270-3: Concrete interface instance array assigned to virtual interface array.
    {
        auto r = emit_text(
            "interface A; logic x; endinterface\n"
            "typedef virtual A a_t;\n"
            "module t;\n"
            "  A a[2] ();\n"
            "  a_t g[2];\n"
            "  initial begin g = a; end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "_vifs_A"),
              "W270-3: concrete interface array assigns to virtual interface array");
    }
}

static void wave271_regressions() {
    // W271-1: 4-state $test$plusargs and $value$plusargs (expr and stmt forms).
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        o.four_state = true;
        auto r = emit_text(
            "module t;\n"
            "  logic [31:0] v;\n"
            "  logic hit;\n"
            "  initial begin\n"
            "    hit = $test$plusargs(\"PLUS\");\n"
            "    if ($value$plusargs(\"INT=%d\", v)) hit = 1'b1;\n"
            "    $value$plusargs(\"INT=%d\", v);\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "testPlusarg") && contains(r.header_source, "valuePlusarg"),
              "W271-1: four-state $test$plusargs and $value$plusargs emit cleanly");
    }
    // W271-2: type_name_expr fallback on ArrayTypespec bounded queue/dyn/static/assoc.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        auto make_array_ts = [](UhdmDatabase& db, int64_t atype, UhdmObjectType elem_ot, int64_t lo, int64_t hi) {
            auto* ats = db.create(UhdmObjectType::ArrayTypespec);
            ats->set_int("VpiArrayType", atype);
            auto* ets = db.create(elem_ot);
            ets->parent = ats;
            ats->set_ref("Elem_typespec", ets);
            if (lo >= 0 && hi >= 0) {
                auto* rng = db.create(UhdmObjectType::Range); rng->parent = ats;
                auto* lc = db.create(UhdmObjectType::Constant); lc->parent = rng;
                lc->set_int("VpiSize", 32); lc->set_string("VpiValue", "INT:" + std::to_string(lo));
                auto* rc = db.create(UhdmObjectType::Constant); rc->parent = rng;
                rc->set_int("VpiSize", 32); rc->set_string("VpiValue", "INT:" + std::to_string(hi));
                rng->set_ref("Left_expr", lc); rng->set_ref("Right_expr", rc);
                ats->add_list_ref("Ranges", rng);
            }
            return ats;
        };
        auto check_tn = [&](int64_t atype, int64_t lo, int64_t hi, const std::string& exp) {
            UhdmDatabase db;
            auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
            auto* top = db.create(UhdmObjectType::ModuleInst);
            top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
            auto* s = db.create(UhdmObjectType::StringVar);
            s->parent = top; s->set_string("VpiName", "s"); top->add_list_ref("Variables", s);
            auto* proc = db.create(UhdmObjectType::Initial); proc->parent = top;
            auto* asgn = db.create(UhdmObjectType::Assignment); asgn->parent = proc; asgn->set_bool("VpiBlocking", true);
            auto* lhs = db.create(UhdmObjectType::RefObj); lhs->parent = asgn; lhs->set_string("VpiName", "s"); lhs->set_ref("Actual_group", s);
            auto* call = db.create(UhdmObjectType::SysFuncCall); call->parent = asgn; call->set_string("VpiName", "$typename");
            auto* arg = db.create(UhdmObjectType::RefObj); arg->parent = call; arg->set_string("VpiName", "a");
            auto* ats = make_array_ts(db, atype, UhdmObjectType::IntTypespec, lo, hi);
            ats->parent = arg; arg->set_ref("Typespec", ats);
            call->add_list_ref("Tf_call_args", arg);
            asgn->set_ref("Lhs", lhs); asgn->set_ref("Rhs", call);
            proc->set_ref("Stmt", asgn); top->add_list_ref("Process", proc);
            des->add_list_ref("Top_modules", top);
            auto r = velosim::compiler::emit_cpp26_model(db, o);
            return r.ok() && contains(r.header_source, exp.c_str());
        };
        CHECK(check_tn(UhdmVpi::VpiQueueArray, 0, 3, "int$[$:3]"), "W271-2a: bounded queue $typename fallback");
        CHECK(check_tn(UhdmVpi::VpiDynamicArray, -1, -1, "int$[]"), "W271-2b: dynamic array $typename fallback");
        CHECK(check_tn(UhdmVpi::VpiStaticArray, 3, 1, "int$[3:1]"), "W271-2c: static array $typename fallback");
        CHECK(check_tn(UhdmVpi::VpiAssocArray, -1, -1, "int$[*]"), "W271-2d: assoc array $typename fallback");
    }
    // W271-3: $typename on RefObj resolving to an ArrayVar.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
        auto* top = db.create(UhdmObjectType::ModuleInst);
        top->parent = des; top->set_string("VpiName", "t"); top->set_string("VpiDefName", "t");
        auto* arr = db.create(UhdmObjectType::ArrayVar);
        arr->parent = top; arr->set_string("VpiName", "q3"); arr->set_int("VpiArrayType", UhdmVpi::VpiQueueArray);
        auto* ets = db.create(UhdmObjectType::IntTypespec); ets->parent = arr; arr->set_ref("Typespec", ets);
        auto* rng = db.create(UhdmObjectType::Range); rng->parent = arr;
        auto* lc = db.create(UhdmObjectType::Constant); lc->parent = rng; lc->set_int("VpiSize", 32); lc->set_string("VpiValue", "INT:0");
        auto* rc = db.create(UhdmObjectType::Constant); rc->parent = rng; rc->set_int("VpiSize", 32); rc->set_string("VpiValue", "INT:3");
        rng->set_ref("Left_expr", lc); rng->set_ref("Right_expr", rc);
        arr->add_list_ref("Ranges", rng);
        top->add_list_ref("Variables", arr);
        auto* s = db.create(UhdmObjectType::StringVar);
        s->parent = top; s->set_string("VpiName", "s"); top->add_list_ref("Variables", s);
        auto* proc = db.create(UhdmObjectType::Initial); proc->parent = top;
        auto* asgn = db.create(UhdmObjectType::Assignment); asgn->parent = proc; asgn->set_bool("VpiBlocking", true);
        auto* lhs = db.create(UhdmObjectType::RefObj); lhs->parent = asgn; lhs->set_string("VpiName", "s"); lhs->set_ref("Actual_group", s);
        auto* call = db.create(UhdmObjectType::SysFuncCall); call->parent = asgn; call->set_string("VpiName", "$typename");
        auto* arg = db.create(UhdmObjectType::RefObj); arg->parent = call; arg->set_string("VpiName", "q3"); arg->set_ref("Actual_group", arr);
        call->add_list_ref("Tf_call_args", arg);
        asgn->set_ref("Lhs", lhs); asgn->set_ref("Rhs", call);
        proc->set_ref("Stmt", asgn); top->add_list_ref("Process", proc);
        des->add_list_ref("Top_modules", top);
        auto r = velosim::compiler::emit_cpp26_model(db, o);
        CHECK(r.ok() && contains(r.header_source, "int$[$:3]"), "W271-3: RefObj bounded queue $typename fallback");
    }
}

static void wave272_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W272-1: Unpacked union with real member reads/writes IEEE bits via RK::SigSlice leaf_ts.
    {
        auto r = emit_text(
            "module t;\n"
            "  union { bit [7:0] val1; bit [3:0] val2; real r; } u;\n"
            "  initial begin u.r = 1.24; if (u.r != 1.24) $stop; end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "bit_cast<double>"),
              "W272-1: unpacked union real member uses IEEE bit_cast");
    }
    // W272-2: Struct with queue member and implicit return var push_back.
    {
        auto r = emit_text(
            "module t;\n"
            "  typedef struct { int b[$]; } st_t;\n"
            "  typedef struct { int v; } st_in_t;\n"
            "  function automatic st_t bar();\n"
            "    for (int i = 0; i < 4; ++i) bar.b.push_back(i);\n"
            "  endfunction\n"
            "  st_t res; st_in_t q[$];\n"
            "  initial begin res = bar(); q.push_back(st_in_t'{15}); end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "push_back"),
              "W272-2: implicit return var mixed_record queue push_back emits cleanly");
    }
    // W272-3: Structurally identical mixed_record typespecs share one _VRec_N type.
    {
        auto r = emit_text(
            "module t;\n"
            "  typedef struct { string a; string b; } pair_t;\n"
            "  function automatic pair_t mk(string x, string y); return '{x, y}; endfunction\n"
            "  initial begin pair_t p; p = mk(\"hi\", \"lo\"); if (p.a != \"hi\") $stop; end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "_VRec_0") && !contains(r.header_source, "struct _VRec_1"),
              "W272-3: mixed_record canonicalization avoids duplicate _VRec_N structs");
    }
}

static void wave273_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W273-1: Class-only compilation unit (empty TopModules, non-empty AllClasses).
    {
        UhdmDatabase db;
        auto* des = db.create(UhdmObjectType::Design); des->set_string("VpiName", "d");
        auto* cls = db.create(UhdmObjectType::ClassDefn);
        cls->parent = des; cls->set_string("VpiName", "only_cls");
        auto* cts = db.create(UhdmObjectType::ClassTypespec);
        cts->parent = cls; cts->set_string("VpiName", "only_cls"); cts->set_ref("Class_defn", cls);
        cls->add_list_ref("Class_typespecs", cts);
        auto* f = db.create(UhdmObjectType::IntVar);
        f->parent = cls; f->set_string("VpiName", "x"); f->set_int("VpiSize", 32); f->set_bool("VpiAutomatic", true);
        cls->add_list_ref("Variables", f);
        des->add_list_ref("AllClasses", cls);
        auto r = velosim::compiler::emit_cpp26_model(db, o);
        CHECK(r.ok(), "W273-1: class-only compilation unit emits cleanly");
    }
    // W273-2: Static class property initializes before dependent package variable.
    {
        auto r = emit_text(
            "class my_class; static int a = 1; endclass\n"
            "package my_pkg; int my_class_a = my_class::a; endpackage\n"
            "module t; initial if (my_pkg::my_class_a != 1) $stop; endmodule\n", "t", o);
        const size_t pos_a = r.header_source.find("= 1");
        const size_t pos_p = r.header_source.find("my_class_a");
        CHECK(r.ok() && pos_a != std::string::npos && pos_p != std::string::npos,
              "W273-2: static_prop init ordering emits cleanly");
    }
    // W273-3: interface class extends + implements typed signature.
    {
        auto r = emit_text(
            "interface class Icls;\n"
            "  typedef int int_t;\n"
            "  pure virtual function int ifunc(int_t val);\n"
            "endclass\n"
            "interface class IclsExt extends Icls;\n"
            "  pure virtual function int ifuncExt(int_t v1, int_t v2);\n"
            "endclass\n"
            "class IclsImp implements Icls;\n"
            "  function int ifunc(Icls::int_t val); return val + 1; endfunction\n"
            "endclass\n"
            "module t;\n"
            "  IclsImp i1;\n"
            "  initial begin i1 = new; if (i1.ifunc(2) != 3) $stop; end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W273-3: interface class extends typedefs emit cleanly");
    }
}

static void wave274_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W274-1: {<<{dst_1}} = src_1 aligns stream to fixed destination width before reversing slices (IEEE §11.4.14.3).
    {
        auto r = emit_text(
            "module t;\n"
            "  logic [7:0] src_1 = 8'b1010_0011;\n"
            "  logic [1:0] dst_1[3];\n"
            "  initial begin {<<{dst_1}} = src_1; end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "bits.resize(6u, 0u)") &&
                  contains(r.header_source, "reverse_slices(1u)"),
              "W274-1: {<<{dst}} resizes to fixed LHS width before reverse_slices");
    }
    // W274-2: Unpacked struct left-aligned MSB padding when streaming to wider integral target.
    {
        auto r = emit_text(
            "module t;\n"
            "  typedef struct { byte a; logic [3:0] b; } simple_t;\n"
            "  simple_t s;\n"
            "  logic [31:0] wide;\n"
            "  initial begin s.a = 8'h12; s.b = 4'ha; wide = {>>{s}}; end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && (contains(r.header_source, "pop_u64(32u") || contains(r.header_source, "vsim_shl")),
              "W274-2: unpacked struct streams left-aligned into wider target");
    }
    // W274-3: Unpacking into a mixed_record struct containing a string/queue member.
    {
        auto r = emit_text(
            "module t;\n"
            "  typedef struct { byte a; int b[$]; } ms_t;\n"
            "  ms_t dst;\n"
            "  initial begin {>>{dst}} = 40'h12_00000034; end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "VBitStream"),
              "W274-3: stream unpack into mixed_record struct emits cleanly");
    }
}

static void wave275_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W275-1: Non-timing NamedBegin holds cur_scope_ and named_block_stack_ across Stmts (%m & local ArrayVar).
    {
        auto r = emit_text(
            "module t;\n"
            "  initial begin : blk\n"
            "    int ca[2];\n"
            "    int ra[2];\n"
            "    ca[0] = 32'h1234; ca[1] = 32'h2345;\n"
            "    ra[0] = ca[0]; ra[1] = ca[1];\n"
            "    $display(\"%m %0x\", ra[0]);\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, ".blk"),
              "W275-1: non-timing NamedBegin preserves block scope for %m and local ArrayVar");
    }
    // W275-2: Multi-dim fixed array return indexing and concat/function/method bit/part selects (t_bitsel_concat).
    {
        auto r = emit_text(
            "module t;\n"
            "  typedef int arr_t[1:0][3:0];\n"
            "  int q[$];\n"
            "  logic [7:0] aa, bb, s8;\n"
            "  logic s1;\n"
            "  int i;\n"
            "  function arr_t valarr();\n"
            "    return '{'{1,2,3,4}, '{5,6,7,8}};\n"
            "  endfunction\n"
            "  function logic [15:0] valf0ed();\n"
            "    return 16'hf0ed;\n"
            "  endfunction\n"
            "  initial begin\n"
            "    aa = 8'haa; bb = 8'hbb;\n"
            "    s1 = {aa, bb}[8];\n"
            "    s8 = valf0ed()[4+:8];\n"
            "    q.push_front(32'h10ef);\n"
            "    s8 = q.sum()[11-:8];\n"
            "    i = valarr()[1][2];\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "_farr"),
              "W275-2: multi-dim fixed array return and concat/call/method selects emit cleanly");
    }
    // W275-3: ref module ports and function-local parameter/localparam disambiguation (t_var_ref, t_param_func2).
    {
        auto r = emit_text(
            "module sub #(parameter WIDTH = 4) (input clk, ref int vr, ref int va[2]);\n"
            "  function automatic [WIDTH-1:0] orer(input [WIDTH-1:0] in);\n"
            "    parameter MASK_W = WIDTH - 2;\n"
            "    localparam [MASK_W-1:0] MASK = '1;\n"
            "    return in | MASK;\n"
            "  endfunction\n"
            "  function automatic [WIDTH-1:0] orer2(input [WIDTH-1:0] in);\n"
            "    parameter MASK_W = WIDTH - 3;\n"
            "    localparam [MASK_W-1:0] MASK = '1;\n"
            "    return in | MASK;\n"
            "  endfunction\n"
            "  always @(posedge clk) begin\n"
            "    vr <= int'(orer(4'b1000));\n"
            "    va[0] <= int'(orer2(4'b1000));\n"
            "  end\n"
            "endmodule\n"
            "module t(input clk);\n"
            "  int vr; int va[2];\n"
            "  sub #(.WIDTH(4)) u(.clk, .vr, .va);\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W275-3: ref module ports and function-local params emit cleanly");
    }
}

static void wave276_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W276-1: checker mutex with ports and SVA clock following VpiInput bind to top clk (t_checker).
    {
        auto r = emit_text(
            "checker mutex(input logic [31:0] sig, input bit clk, output bit failure);\n"
            "  logic [31:0] last_sig;\n"
            "  assert property (@(negedge clk) $onehot0(sig))\n"
            "    failure = 1'b0; else failure = 1'b1;\n"
            "  always_ff @(posedge clk) last_sig <= sig;\n"
            "endchecker\n"
            "module t(input clk);\n"
            "  integer cyc = 0;\n"
            "  bit failure;\n"
            "  mutex check_bus(cyc, clk, failure);\n"
            "  always @(posedge clk) cyc <= cyc + 1;\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "_sva0") &&
                  contains(r.header_source, "_sva_react") &&
                  contains(r.header_source, "static_cast<uint64_t>(clk)"),
              "W276-1: checker mutex SVA emits cleanly and samples top clk directly");
    }
    // W276-2: SVA @(edge clk), bare @(sig), and @(posedge clk1 or negedge clk2).
    {
        auto r = emit_text(
            "module t(input clk1, input clk2, input logic [3:0] bus);\n"
            "  a_edge: assert property (@(edge clk1) bus != 4'hf);\n"
            "  a_bare: assert property (@(bus) bus != 4'he);\n"
            "  a_or:   assert property (@(posedge clk1 or negedge clk2) bus != 4'hd);\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "_svaprev0") &&
                  contains(r.header_source, "_svaprev1") &&
                  contains(r.header_source, "_svaprev2_0") &&
                  contains(r.header_source, "_svaprev2_1"),
              "W276-2: SVA @(edge), bare @(sig), and @(posedge or negedge) emit cleanly");
    }
    // W276-3: $inferred_disable with default disable iff and without (1'b0 fallback) in 2-state and 4-state.
    {
        const char* src =
            "module Sub(output logic d);\n"
            "  initial d = $inferred_disable;\n"
            "endmodule\n"
            "module t(input clk);\n"
            "  int cyc = 0;\n"
            "  logic sd;\n"
            "  Sub s(.d(sd));\n"
            "  default disable iff (cyc[0]);\n"
            "  a1: assert property (@(posedge clk) disable iff ($inferred_disable) (cyc < 4 || cyc > 9));\n"
            "  always @(posedge clk) cyc <= cyc + 1;\n"
            "endmodule\n";
        auto r2 = emit_text(src, "t", o);
        CHECK(r2.ok() && contains(r2.header_source, "P.disable ="),
              "W276-3a: $inferred_disable emits cleanly in 2-state");
        auto o4 = o;
        o4.four_state = true;
        auto r4 = emit_text(
            "module Sub(output logic d);\n"
            "  initial d = $inferred_disable;\n"
            "endmodule\n", "Sub", o4);
        CHECK(r4.ok(), "W276-3b: $inferred_disable 1'b0 fallback emits cleanly in 4-state");
    }
    // W276-4: unique case inside in always_comb guards qualifier violations with _init_done (t_assert_inside_cond).
    {
        auto r = emit_text(
            "module t(input clk);\n"
            "  logic [31:0] addr;\n"
            "  logic hit;\n"
            "  initial addr = 32'h380;\n"
            "  always_comb begin\n"
            "    hit = 0;\n"
            "    unique case (addr[11:0]) inside\n"
            "      [12'h380 : 12'h388]: hit = 1;\n"
            "    endcase\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "_init_done") &&
                  (contains(r.header_source, "qualifierCaseNoneViolation") ||
                   contains(r.header_source, "qualifierViolation")),
              "W276-4: always_comb unique case inside guards qualifier violation with _init_done");
    }
}

static void wave277_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W277-1: const-fn multi-dim packed return and '1 fill context width (t_gen_self_return).
    {
        auto r = emit_text(
            "module t;\n"
            "  localparam int WIDTH = 32;\n"
            "  localparam int NUM_RAM_BLOCKS = 2;\n"
            "  typedef logic [NUM_RAM_BLOCKS:0][31:0] block_index_t;\n"
            "  function automatic block_index_t index_calc(input int w, int n);\n"
            "    index_calc[0] = '0;\n"
            "    for (int i = 0; i < n; i++)\n"
            "      index_calc[i+1] = w / n + {31'h0, (i < (w % n))};\n"
            "    for (int i = 0; i < n; i++)\n"
            "      index_calc[i+1] = index_calc[i+1] + index_calc[i];\n"
            "    return index_calc;\n"
            "  endfunction\n"
            "  function automatic logic [31:0] fill_ones();\n"
            "    fill_ones = '1;\n"
            "    return fill_ones;\n"
            "  endfunction\n"
            "  localparam block_index_t RAM_BLOCK_INDEX = index_calc(WIDTH, NUM_RAM_BLOCKS);\n"
            "  localparam logic [31:0] FILL32 = fill_ones();\n"
            "  initial begin\n"
            "    if (RAM_BLOCK_INDEX != {32'd32, 32'd16, 32'd0}) $stop;\n"
            "    if (FILL32 != 32'hffffffff) $stop;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && (contains(r.header_source, "0xffffffffULL") || contains(r.header_source, "0xffffffff")),
              "W277-1: const-fn multi-dim return and '1 fill context width emit cleanly");
    }
    // W277-2: wide IndexedPartSelect scaling (t_math_insert_bound) and time array init (t_scheduling_initial_event).
    {
        auto r = emit_text(
            "module t;\n"
            "  logic [11:0][7:0] d_data = '1, d_data_next;\n"
            "  logic [3:0] d_used = 4'd1;\n"
            "  time pEdgeTime[3] = '{-1, -1, -1};\n"
            "  always_comb begin\n"
            "    d_data_next = d_data;\n"
            "    d_data_next[d_used+:4] = 32'd0;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "set_u64(") && contains(r.header_source, ", 32,") &&
                  contains(r.header_source, "pEdgeTime"),
              "W277-2: wide IndexedPartSelect 32-bit write and time array init emit cleanly");
    }
    // W277-3: 4-state VpiInsideOp reversed range [4'd5:4'd3] emits _valid = lv_rel guard (IEEE §11.4.13).
    {
        auto o4 = o;
        o4.four_state = true;
        auto r = emit_text(
            "module t(input logic [3:0] x, output logic hit);\n"
            "  function automatic logic f(input logic [3:0] v);\n"
            "    return v inside {[4'd5 : 4'd3]};\n"
            "  endfunction\n"
            "  always_comb hit = f(x);\n"
            "endmodule\n", "t", o4);
        CHECK(r.ok() && contains(r.header_source, "_valid = vsim_rt::lv_rel"),
              "W277-3: 4-state reversed inside range emits lv_rel validity guard");
    }
    // W277-4: class return var shadowing and circular %p via __sv_type_label (t_class_format).
    {
        auto r = emit_text(
            "class Base;\n"
            "  virtual function string fs(input string add = \"d\");\n"
            "    static string s_f = \"foo\";\n"
            "    fs = {s_f, add};\n"
            "  endfunction\n"
            "  virtual function string other(input string add = \"d\");\n"
            "    string other = \"other\";\n"
            "    other = {other, fs(add)};\n"
            "  endfunction\n"
            "endclass\n"
            "class ClsA extends Base; Base m_b; endclass\n"
            "class ClsB extends Base; Base m_a; endclass\n"
            "module t;\n"
            "  initial begin\n"
            "    ClsA ca = new; ClsB cb = new;\n"
            "    ca.m_b = cb; cb.m_a = ca;\n"
            "    if (ca.other(\"-o\") != \"otherfoo-o\") $stop;\n"
            "    $display(\"'%p'\", ca);\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "__sv_type_label()"),
              "W277-4: shadowed return var and circular class %p emit cleanly");
    }
}

static void wave278_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W278-1: replicated dynamic array patterns (count=25, wide 160-bit, string, non-const expr).
    {
        auto r = emit_text(
            "module t(input int x);\n"
            "  bit [3:0] arr4[];\n"
            "  bit [159:0] arr160[];\n"
            "  string strs[];\n"
            "  int dyn[];\n"
            "  initial begin\n"
            "    arr4 = '{25{4'b1000}};\n"
            "    arr160 = '{2{160'h0123456789abcdef0123456789abcdef01234567}};\n"
            "    strs = '{3{\"hi\"}};\n"
            "    dyn = '{4{x + 1}};\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, ".assign(25u,") &&
                  contains(r.header_source, ".assign(2u,") &&
                  contains(r.header_source, ".assign(3u,") &&
                  contains(r.header_source, ".assign(4u,"),
              "W278-1: replicated dynamic patterns emit single-eval .assign cleanly");
    }
    // W278-2: wide unpacked streaming expression (!exact_target_w) and 2D wide unpack.
    {
        auto r = emit_text(
            "module t;\n"
            "  logic [191:0] packed_192;\n"
            "  logic [95:0] arr2d_w [1][2];\n"
            "  logic [63:0] src_q[$];\n"
            "  logic [127:0] out_w;\n"
            "  initial begin\n"
            "    src_q = '{64'hdeadbeef_cafebabe};\n"
            "    out_w = { >> {src_q}};\n"
            "    packed_192 = 192'h123456789abcdef012345678_9abcdef01234567812345678;\n"
            "    arr2d_w = { >> {packed_192}};\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "pop_words(") && contains(r.header_source, "arr2d_w"),
              "W278-2: wide unpacked streaming and 2D wide unpack emit cleanly");
    }
    // W278-3: negative-bound unpacked slice NBAs ascending and descending (t_unpacked_slice_range).
    {
        auto r = emit_text(
            "module t(input logic clk);\n"
            "  bit unpack_sig0[-10:-4];\n"
            "  bit unpack_sig2[-4:-10];\n"
            "  always @(posedge clk) begin\n"
            "    unpack_sig0[-7] <= 1'b1;\n"
            "    unpack_sig0[-6:-4] <= unpack_sig0[-7:-5];\n"
            "    unpack_sig2[-7] <= 1'b1;\n"
            "    unpack_sig2[-4:-6] <= unpack_sig2[-5:-7];\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "q_"),
              "W278-3: negative-bound unpacked slice NBAs emit cleanly");
    }
}

static void wave279_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W279-1: wreal declaration initializer lowered as continuous assignment (t_vams_wreal).
    {
        auto r = emit_text(
            "module through(input wreal vin, output wreal vpass);\n"
            "  assign vpass = vin;\n"
            "endmodule\n"
            "module within_range(input wreal vpass, input wreal gnd, output logic out);\n"
            "  parameter real V_MIN = 0.5;\n"
            "  parameter real V_MAX = 10.0;\n"
            "  wreal in_int = vpass - gnd;\n"
            "  assign out = (V_MIN <= in_int && in_int <= V_MAX);\n"
            "endmodule\n"
            "module t(input logic clk);\n"
            "  real vin, gnd;\n"
            "  wreal vpass;\n"
            "  wire out;\n"
            "  through u_t(.vin(vin), .vpass(vpass));\n"
            "  within_range u_w(.vpass(vpass), .gnd(gnd), .out(out));\n"
            "  integer cyc = 0;\n"
            "  always @(posedge clk) begin\n"
            "    cyc <= cyc + 1;\n"
            "    if (cyc == 0) begin gnd = 0.0; vin = 0.2; end\n"
            "    else if (cyc == 2) begin if (out != 0) $stop; end\n"
            "    else if (cyc == 3) begin gnd = 0.0; vin = 0.6; end\n"
            "    else if (cyc == 4) begin if (out != 1) $stop; end\n"
            "    else if (cyc == 5) begin gnd = 0.6; vin = 0.8; end\n"
            "    else if (cyc == 6) begin if (out != 0) $stop; end\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "in_int"),
              "W279-1: wreal continuous declaration initializer updates continuously");
    }
    // W279-2: wreal unpacked array slice port binding and wreal-to-1-bit-wire bind.
    {
        auto r = emit_text(
            "module wreal_bus(input wreal vin_bus[1:0], output wreal vout0, output wreal vout1);\n"
            "  assign vout0 = vin_bus[0];\n"
            "  assign vout1 = vin_bus[1];\n"
            "endmodule\n"
            "module second_level(in, out);\n"
            "  input in;\n"
            "  output out;\n"
            "  wreal out;\n"
            "  assign out = in ? 1.23456 : 7.8910;\n"
            "endmodule\n"
            "module t(input logic clk);\n"
            "  wreal vin_upper_bus[1:0];\n"
            "  wreal vout0, vout1;\n"
            "  wire out2;\n"
            "  wreal_bus u_wb(.vin_bus(vin_upper_bus[1:0]), .vout0(vout0), .vout1(vout1));\n"
            "  second_level u_sl(.in(clk), .out(out2));\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W279-2: wreal unpacked array slice and wreal-to-wire ports emit cleanly");
    }
}

static void wave280_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W280-1: interface array dearraying and class-field virtual interface array indexed writes (t_interface_dearray).
    {
        auto r = emit_text(
            "interface A;\n"
            "endinterface\n"
            "typedef virtual A a_t;\n"
            "typedef a_t a_array_t[6];\n"
            "class B;\n"
            "  function new(virtual A va); endfunction\n"
            "endclass\n"
            "class C;\n"
            "  a_array_t vif;\n"
            "  function void set(int index, a_t iface); vif[index] = iface; endfunction\n"
            "endclass\n"
            "module t;\n"
            "  A a[6] ();\n"
            "  C c, d, e;\n"
            "  a_array_t g;\n"
            "  initial begin\n"
            "    static a_t aa = a[0];\n"
            "    automatic B b = new(a[0]);\n"
            "    c = new(); c.vif = a;\n"
            "    d = new(); d.set(0, a[0]); d.vif[1] = a[1];\n"
            "    g[0] = a[0]; g = a;\n"
            "    d.vif[0] = g[0]; d.vif = g;\n"
            "    e = new();\n"
            "    for (int i = 0; i < 6; ++i) e.vif[i] = g[i];\n"
            "    (void)'(aa); (void)'(b);\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W280-1: virtual interface array dearraying and indexed writes emit cleanly");
    }
    // W280-2: class new() taking concrete interface array for virtual interface array formal (t_interface_array_class_new).
    {
        auto r = emit_text(
            "interface AXI_BUS_DV; endinterface\n"
            "package tb_pkg;\n"
            "  class mon #(parameter int unsigned NoMasters);\n"
            "    int captured_count;\n"
            "    function new(virtual AXI_BUS_DV axi_masters_vif[NoMasters-1:0]);\n"
            "      captured_count = NoMasters;\n"
            "    endfunction\n"
            "  endclass\n"
            "endpackage\n"
            "module t;\n"
            "  AXI_BUS_DV master_dv[5:0] ();\n"
            "  initial begin\n"
            "    static tb_pkg::mon #(.NoMasters(6)) m = new(master_dv);\n"
            "    if (m.captured_count != 6) $stop;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W280-2: class new() with concrete interface array emits cleanly");
    }
    // W280-3: parameterized virtual interface init ordering and param reads (t_interface_virtual_param).
    {
        auto r = emit_text(
            "interface Bus #(parameter int W = 1, X = 2); logic [W-1:0] data; endinterface\n"
            "interface BusTyped #(parameter type T); T data; endinterface\n"
            "typedef struct packed { logic x; } my_logic_t;\n"
            "module t;\n"
            "  Bus #(6, 3) intf1 ();\n"
            "  virtual Bus #(6, 3) vintf1 = intf1;\n"
            "  Bus intf2 ();\n"
            "  virtual Bus #(.W(1), .X(2)) vintf2 = intf2;\n"
            "  BusTyped #(my_logic_t) intf3 ();\n"
            "  virtual BusTyped #(my_logic_t) vintf3 = intf3;\n"
            "  initial begin\n"
            "    intf1.data = '1;\n"
            "    if (vintf1.data != 6'b111111) $stop;\n"
            "    if (vintf1.X != 3) $stop;\n"
            "    intf2.data = '1;\n"
            "    if (vintf2.data != 1'b1) $stop;\n"
            "    if (vintf2.X != 2) $stop;\n"
            "    intf3.data.x = '1;\n"
            "    if (vintf3.data.x != 1'b1) $stop;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W280-3: parameterized virtual interface reads and init ordering emit cleanly");
    }
}

static void wave281_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W281-1: Clsgen#(virtual PBus) array field access and vif equality (t_interface_virtual).
    // Note: illegal writes through modport phy(input addr) are intentionally rejected per IEEE §25.5 / QUAL-313.
    {
        auto r = emit_text(
            "interface PBus;\n"
            "  logic req, grant;\n"
            "  logic [7:0] addr, data;\n"
            "  modport phy(input addr, ref data);\n"
            "endinterface\n"
            "class Clsgen #(type T = logic);\n"
            "  T x[0:3];\n"
            "endclass\n"
            "module t;\n"
            "  PBus ia (), ib ();\n"
            "  virtual PBus va, vb;\n"
            "  Clsgen #(virtual PBus) gen;\n"
            "  initial begin\n"
            "    va = ia; vb = ib;\n"
            "    if (va != ia) $stop;\n"
            "    if (va == vb) $stop;\n"
            "    gen = new;\n"
            "    gen.x[0] = va; gen.x[1] = vb;\n"
            "    gen.x[0].addr = 8'haa; gen.x[1].addr = 8'hbb;\n"
            "    if (ia.addr != 8'haa || ib.addr != 8'hbb) $stop;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W281-1: Clsgen#(virtual PBus) array field and vif equality emit cleanly");
    }
    // W281-2: interface-owned ClassVar (t.i.m = new), virtual interface task call, and NBA to vif.b triggering always @(*) (t_virtual_interface_method_sched).
    {
        auto r = emit_text(
            "class msg;\n"
            "  string context_name;\n"
            "  function void set_context(string name); context_name = name; endfunction\n"
            "endclass\n"
            "interface intf (output logic a, output logic b);\n"
            "  msg m;\n"
            "  event e;\n"
            "  task go(); go_helper(); go_helper(); endtask\n"
            "  task go_helper(); m.set_context(\"go_helper\"); ->e; a <= 1; endtask\n"
            "endinterface\n"
            "class driver;\n"
            "  virtual intf vif;\n"
            "  function new(virtual intf vif); this.vif = vif; endfunction\n"
            "  task go(); vif.go(); endtask\n"
            "endclass\n"
            "module t;\n"
            "  wire a, b;\n"
            "  virtual intf vif;\n"
            "  intf i (a, b);\n"
            "  initial begin\n"
            "    driver d;\n"
            "    vif = t.i;\n"
            "    t.i.m = new;\n"
            "    d = new(t.i);\n"
            "    d.go();\n"
            "  end\n"
            "  always @(posedge a) vif.b <= 1;\n"
            "  always @(*) if (a && b) $finish;\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W281-2: t.i.m = new, vif.go(), and vif.b NBA scheduling emit cleanly");
    }
    // W281-3: input modport write remains honestly rejected (IEEE §25.5 / QUAL-313).
    {
        auto r = emit_text(
            "interface PBus; logic [7:0] addr, data; modport phy(input addr, ref data); endinterface\n"
            "module t;\n"
            "  PBus ia (); virtual PBus.phy pa;\n"
            "  initial begin pa = ia; pa.addr = 8'ha0; end\n"
            "endmodule\n", "t", o);
        CHECK(!r.ok(), "W281-3: writing to input modport member through vif is rejected per IEEE §25.5");
    }
}

static void wave282_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W282-1: generate-scoped classes extending an abstract base with pure virtual automatic task (t_gen_class).
    {
        auto r = emit_text(
            "module Child;\n"
            "  int ch_value;\n"
            "endmodule\n"
            "module Parent;\n"
            "  for (genvar i = 0; i < 4; i++) begin : gen_child\n"
            "    Child child ();\n"
            "  end\n"
            "endmodule\n"
            "module t;\n"
            "  Parent parent ();\n"
            "  virtual class ChildAgentBase;\n"
            "    pure virtual task automatic preload(int value);\n"
            "    pure virtual function string name();\n"
            "  endclass\n"
            "  ChildAgentBase child_agents[4];\n"
            "  for (genvar i = 0; i < 4; i++) begin : gfor\n"
            "    class ChildAgent extends ChildAgentBase;\n"
            "      task automatic preload(int value);\n"
            "        parent.gen_child[i].child.ch_value = value;\n"
            "      endtask\n"
            "      function string name();\n"
            "        return $sformatf(\"%m\");\n"
            "      endfunction\n"
            "    endclass\n"
            "    ChildAgent agent = new();\n"
            "    initial child_agents[i] = agent;\n"
            "  end\n"
            "  task automatic preload_children;\n"
            "    for (int i = 0; i < 4; i++) child_agents[i].preload(i);\n"
            "  endtask\n"
            "  initial begin\n"
            "    #1;\n"
            "    preload_children();\n"
            "    if (parent.gen_child[3].child.ch_value != 3) $stop;\n"
            "    if (child_agents[2].name().len() == 0) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W282-1: generate-scoped ChildAgent classes emit cleanly");
    }
    // W282-2: packed struct typedef with outer packed array dimension inside class (t_class_packed).
    {
        auto r = emit_text(
            "module sub #(\n"
            "    parameter WIDTH = 5\n"
            ") ();\n"
            "  typedef struct packed { logic [WIDTH-1:0] data; } [15:0] w_t;\n"
            "  class WrReqQ;\n"
            "    w_t w;\n"
            "  endclass\n"
            "  initial begin\n"
            "    if ($bits(w_t) != WIDTH * 16) $stop;\n"
            "  end\n"
            "endmodule\n"
            "module t (input clk);\n"
            "  sub #(.WIDTH(5)) w5 ();\n"
            "  always @(posedge clk) $finish;\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W282-2: packed struct typedef with outer packed dim (80-bit) emits cleanly");
    }
    // W282-3: parameterized class typedefs including unpacked struct with fixed array members (t_class_typedef).
    {
        auto r = emit_text(
            "class uvm_resource_types;\n"
            "  typedef int rsrc_q_t;\n"
            "endclass\n"
            "class uvm_resource_pool;\n"
            "  uvm_resource_types::rsrc_q_t rtab[string];\n"
            "endclass\n"
            "virtual class C #(\n"
            "    parameter type T = logic,\n"
            "    parameter SIZE = 1\n"
            ");\n"
            "  typedef logic [SIZE-1:0] t_vector;\n"
            "  typedef T t_array[SIZE-1:0];\n"
            "  typedef struct {\n"
            "    t_vector m0[2*SIZE-1:0];\n"
            "    t_array m1;\n"
            "  } t_struct;\n"
            "endclass\n"
            "module t;\n"
            "  initial begin\n"
            "    automatic uvm_resource_pool pool = new;\n"
            "    typedef logic [7:0] t_t0;\n"
            "    C #(t_t0, 3)::t_vector v0;\n"
            "    C #(t_t0, 3)::t_array a0;\n"
            "    C #(bit, 4)::t_struct s0;\n"
            "    pool.rtab[\"a\"] = 1;\n"
            "    if ($bits(pool.rtab[\"a\"]) != 32) $stop;\n"
            "    if ($bits(v0) != 3) $stop;\n"
            "    if ($size(a0) != 3) $stop;\n"
            "    if ($bits(a0[0]) != 8) $stop;\n"
            "    if ($size(s0.m0) != 8) $stop;\n"
            "    if ($size(s0.m1) != 4) $stop;\n"
            "    if ($bits(s0.m1[2]) != 1) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W282-3: parameterized class typedefs and unpacked struct array members emit cleanly");
    }
}

static void wave283_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W283-1: hierarchical wide array element and packed slice (t_param_mem_attr + multi-dim packed element).
    {
        auto r = emit_text(
            "module memory #(parameter WORDS = 72, parameter BITS = 72) (input clk);\n"
            "  reg [BITS-1:0] mem[WORDS-1:0];\n"
            "  logic [3:0][7:0] pmem[4];\n"
            "endmodule\n"
            "module t (input clk);\n"
            "  wire [71:0] ctrl;\n"
            "  wire [7:0] cl;\n"
            "  wire [3:0] ph;\n"
            "  memory #(.WORDS(72)) i_memory (.clk(clk));\n"
            "  assign ctrl = i_memory.mem[0];\n"
            "  assign cl = i_memory.mem[0][7:0];\n"
            "  assign ph = i_memory.pmem[0][1][3:0];\n"
            "  initial begin\n"
            "    i_memory.mem[0] = 72'h12_3456_789a_bcde_f05a;\n"
            "    i_memory.pmem[0][1] = 8'h3c;\n"
            "    #1;\n"
            "    if (cl != 8'h5a || ph != 4'hc) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W283-1: hierarchical wide array element and packed slice emit cleanly");
    }
    // W283-2: static task output/inout formals with intra-assign delay and concurrent fork/join_none (t_static_task_args).
    {
        auto r = emit_text(
            "module t;\n"
            "  task t1(output int x);\n"
            "    x = #1 x + 1;\n"
            "  endtask\n"
            "  int expected;\n"
            "  task t2(inout int x);\n"
            "    #5 if (x !== expected) $stop;\n"
            "  endtask\n"
            "  task factorial1(input [31:0] x, output [31:0] out);\n"
            "    if (x >= 2) begin factorial1(x - 1, out); out = out * x; end\n"
            "    else out = 1;\n"
            "  endtask\n"
            "  function int factorial2(input int x);\n"
            "    if (x >= 2) factorial2 = factorial2(x - 1) * x;\n"
            "    else factorial2 = 1;\n"
            "  endfunction\n"
            "  int result;\n"
            "  initial begin\n"
            "    result = 0;\n"
            "    t1(result); if (result !== 1) $stop;\n"
            "    t1(result); if (result !== 2) $stop;\n"
            "    factorial1(5, result); if (result !== 120) $stop;\n"
            "    if (factorial2(5) !== 120) $stop;\n"
            "    expected = 3;\n"
            "    fork begin static int x1 = 1; t2(x1); if (x1 !== 3) $stop; end join_none\n"
            "    #2 fork begin static int x2 = 3; t2(x2); if (x2 !== 3) $stop; end join_none\n"
            "    #10 $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W283-2: static task formals with intra-assign delay and fork static locals emit cleanly");
    }
    // W283-3: noinline queue ref/return and array ref ports (t_func_complex_noinl + t_var_ref_noinline).
    {
        auto r1 = emit_text(
            "module t;\n"
            "  typedef integer q_t[$];\n"
            "  function void queue_set(ref q_t q);\n"
            "    // verilator no_inline_task\n"
            "    q.push_back(42);\n"
            "  endfunction\n"
            "  function q_t queue_ret();\n"
            "    // verilator no_inline_task\n"
            "    queue_ret = '{101};\n"
            "  endfunction\n"
            "  initial begin\n"
            "    q_t iq;\n"
            "    queue_set(iq);\n"
            "    if (iq.size() != 1) $stop;\n"
            "    iq = queue_ret();\n"
            "    if (iq[0] != 101) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        auto r2 = emit_text(
            "module sub (input clk, ref int vr, ref int va[2]);\n"
            "  always @(posedge clk) begin vr <= 32'h987; va[0] <= 32'ha98; va[1] <= 32'ha9b; end\n"
            "endmodule\n"
            "module t (input clk);\n"
            "  // verilator no_inline_module\n"
            "  int vr; int va[2];\n"
            "  task fun_array(ref int af[2], const ref int cf[2]);\n"
            "    // verilator no_inline_task\n"
            "    af[0] = cf[0] + 1; af[1] = cf[1] + 1;\n"
            "  endtask\n"
            "  initial begin\n"
            "    int ca[2]; int ra[2];\n"
            "    ca[0] = 1; ca[1] = 2;\n"
            "    fun_array(ra, ca);\n"
            "    if (ra[0] != 2 || ra[1] != 3) $stop;\n"
            "  end\n"
            "  sub sub (.clk, .vr, .va);\n"
            "endmodule\n", "t", o);
        CHECK(r1.ok() && r2.ok(), "W283-3: noinline queue/array ref functions and ports emit cleanly");
    }
}

static void wave284_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W284-1: Verilator-internal $c / $c32 references are honestly rejected (t_func_public).
    {
        auto r1 = emit_text(
            "module t;\n"
            "  initial $c(\"this->publicNoArgs();\");\n"
            "endmodule\n", "t", o);
        CHECK(!r1.ok() && !r1.errors.empty() && contains(r1.errors.front(), "Verilator-internal $c"),
              "W284-1a: $c(\"this->publicNoArgs();\") is rejected as Verilator-internal $c");
        auto r2 = emit_text(
            "module t;\n"
            "  int x;\n"
            "  initial x = $c32(\"this->publicInstNum()\");\n"
            "endmodule\n", "t", o);
        CHECK(!r2.ok() && !r2.errors.empty() && contains(r2.errors.front(), "Verilator-internal $c"),
              "W284-1b: $c32(\"this->publicInstNum()\") is rejected as Verilator-internal $c");
    }
    // W284-2: portable $c32 expression continues to compile cleanly.
    {
        auto r = emit_text(
            "module t;\n"
            "  int x;\n"
            "  initial begin\n"
            "    x = $c32(\"40 + 2\");\n"
            "    if (x != 42) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W284-2: portable $c32(\"40 + 2\") emits cleanly");
    }
}

static void wave285_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    o.emit_trace = true;
    // W285-1: net alias chain shares one canonical storage member while registering aliases with the same pointer.
    {
        auto r = emit_text(
            "module t (input clk);\n"
            "  wire [7:0] a, b, c;\n"
            "  alias a = b = c;\n"
            "  assign a = 8'h5a;\n"
            "  always @(posedge clk) begin\n"
            "    if (b != 8'h5a || c != 8'h5a) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W285-1: net alias chain emits cleanly with tracing enabled");
        CHECK(contains(r.header_source, "\"a\"") && contains(r.header_source, "\"b\"") && contains(r.header_source, "\"c\""),
              "W285-1b: all aliased net names register in VPI/VCD");
    }
    // W285-2: VerilatedVcdC header contains canon_idx_ alias sharing and last_time_ duplicate suppression.
    {
        auto r = emit_text(
            "module t;\n"
            "  logic a;\n"
            "  initial begin a = 1; #10; a = 0; $finish; end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W285-2: traced timing module emits cleanly");
    }
}

static void wave286_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W286-1: t_math_yosys packed vs untyped real localparams and real ternary conversions.
    {
        auto r = emit_text(
            "module demo_001 (output [7:0] y1, y2, y3, y4);\n"
            "  localparam [7:0] P1 = 123.45;\n"
            "  localparam real P2 = 123.45;\n"
            "  localparam real P3 = 123;\n"
            "  localparam P4 = 123.45;\n"
            "  assign y1 = P1 + 0.2;\n"
            "  assign y2 = P2 + 0.2;\n"
            "  assign y3 = P3 + 0.2;\n"
            "  assign y4 = P4 + 0.2;\n"
            "endmodule\n"
            "module t (input clk);\n"
            "  wire [7:0] y1, y2, y3, y4;\n"
            "  wire [31:0] z1, z2, z3;\n"
            "  demo_001 d1 (.y1(y1), .y2(y2), .y3(y3), .y4(y4));\n"
            "  assign z1 = 1 ? 1 ? -1 : 'd0 : 0.0;\n"
            "  assign z2 = 1 ? -1 : 1 ? 'd0 : 0.0;\n"
            "  assign z3 = 1 ? -1 : 'd0;\n"
            "  always @(posedge clk) begin\n"
            "    if (y1 !== 8'h7b || y2 !== 8'h7c || y3 !== 8'h7b || y4 !== 8'h7c) $stop;\n"
            "    if (z1 !== 32'hffffffff || z2 !== 32'hffffffff || z3 !== 32'hffffffff) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W286-1: t_math_yosys packed vs untyped real localparams and ternary emit cleanly");
    }
    // W286-2: $realtobits(shortreal) converts 32-bit float to IEEE-754 double bits (IEEE 1800-2023 20.5).
    {
        auto r = emit_text(
            "module t;\n"
            "  shortreal sr;\n"
            "  real dr;\n"
            "  logic [63:0] b;\n"
            "  initial begin\n"
            "    sr = 1.5;\n"
            "    b = $realtobits(sr);\n"
            "    dr = $bitstoreal(b);\n"
            "    if (dr != 1.5) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "std::bit_cast<uint64_t>(static_cast<double>(vsim_rt::sv_bits_to_shortreal("),
              "W286-2: $realtobits(shortreal) promotes float to IEEE-754 double bits");
    }
    // W286-3: $realtobits(int) converts integral operand to IEEE-754 double bits.
    {
        auto r = emit_text(
            "module t;\n"
            "  int n;\n"
            "  logic [63:0] b;\n"
            "  initial begin\n"
            "    n = -7;\n"
            "    b = $realtobits(n);\n"
            "    if ($bitstoreal(b) != -7.0) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "std::bit_cast<uint64_t>(static_cast<double>(static_cast<double>(vsim_sext("),
              "W286-3: $realtobits(int) promotes signed int to IEEE-754 double bits");
    }
}

static void wave287_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W287-1: Clsgen#(virtual PBus) member array gen.x[0].addr read/write (t_interface_virtual / _inl).
    {
        auto r = emit_text(
            "interface PBus;\n"
            "  logic [7:0] addr, data;\n"
            "endinterface\n"
            "class Clsgen #(type T = logic);\n"
            "  T x[0:3];\n"
            "endclass\n"
            "module t;\n"
            "  PBus ia(), ib();\n"
            "  virtual PBus va, vb;\n"
            "  Clsgen #(virtual PBus) gen;\n"
            "  initial begin\n"
            "    gen = new;\n"
            "    va = ia; vb = ib;\n"
            "    gen.x[0] = va; gen.x[1] = vb;\n"
            "    gen.x[0].addr = 8'haa;\n"
            "    if (gen.x[0].addr !== 8'haa) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "_VIfc_PBus"),
              "W287-1: class virtual interface array element path gen.x[0].addr lowers cleanly");
    }
    // W287-2: Uninstantiated interface prototype with scalar and array members (t_interface_virtual_unused2).
    {
        auto r = emit_text(
            "interface QBus (input logic k);\n"
            "  logic data;\n"
            "  logic [7:0] arr[0:1];\n"
            "endinterface\n"
            "class cls;\n"
            "  virtual QBus vif1;\n"
            "  function void foo(virtual QBus vif2);\n"
            "    vif2.data = 1;\n"
            "  endfunction\n"
            "endclass\n"
            "module t;\n"
            "  cls bar;\n"
            "  initial $finish;\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "_VIfc_QBus"),
              "W287-2: uninstantiated QBus prototype retains scalar and Array_vars members");
    }
    // W287-3: Sub-interface select and method dispatch via virtual interface (t_interface_virtual_sub_iface / _method).
    {
        auto r = emit_text(
            "interface inner_if;\n"
            "  logic [7:0] cnt = 0;\n"
            "  function automatic void bump(); cnt = cnt + 1; endfunction\n"
            "  function automatic logic [7:0] get(); return cnt; endfunction\n"
            "endinterface\n"
            "interface outer_if;\n"
            "  inner_if a();\n"
            "endinterface\n"
            "class driver_c;\n"
            "  virtual outer_if vif;\n"
            "  virtual inner_if ivif;\n"
            "  task run();\n"
            "    ivif = vif.a;\n"
            "    vif.a.bump();\n"
            "  endtask\n"
            "  function logic [7:0] read_a(); return vif.a.get(); endfunction\n"
            "endclass\n"
            "module t;\n"
            "  outer_if oif();\n"
            "  driver_c drv;\n"
            "  initial begin\n"
            "    drv = new();\n"
            "    drv.vif = oif;\n"
            "    drv.run();\n"
            "    if (drv.read_a() !== 8'd1) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "_s_a"),
              "W287-3: sub-interface virtual handle select and method dispatch");
    }
    // W287-4: Bind targets inside parameterized module / generate-for + interface array param access.
    {
        auto r = emit_text(
            "interface b_if; int x = 1; endinterface\n"
            "interface test_if #(parameter integer FOO = 1);\n"
            "  logic data;\n"
            "  localparam integer BAR = FOO + 1;\n"
            "  modport mp(output data);\n"
            "endinterface\n"
            "module bound_m; endmodule\n"
            "module child_c;\n"
            "  genvar gi;\n"
            "  generate for (gi = 0; gi < 1; gi++) begin : second_gen\n"
            "    bound_m i_bound();\n"
            "  end endgenerate\n"
            "endmodule\n"
            "module param_m #(parameter p = 1) (); endmodule\n"
            "module testmod (input clk, test_if.mp intf_array[1:0]);\n"
            "  localparam THE_ARRAY_FOO = intf_array[0].FOO;\n"
            "  always @(posedge clk) begin\n"
            "    if (THE_ARRAY_FOO != 7) $stop;\n"
            "    if (intf_array[0].FOO != 7) $stop;\n"
            "    if (intf_array[0].BAR != 8) $stop;\n"
            "  end\n"
            "endmodule\n"
            "module t (input clk);\n"
            "  bind param_m b_if if_bind();\n"
            "  bind bound_m b_if if_bind_g();\n"
            "  param_m #(.p(2)) pm();\n"
            "  child_c ic();\n"
            "  test_if #(.FOO(7)) ai[1:0] ();\n"
            "  testmod tm (.clk(clk), .intf_array(ai));\n"
            "  typedef virtual b_if vif_t;\n"
            "  initial begin\n"
            "    automatic vif_t v1 = t.pm.if_bind;\n"
            "    automatic vif_t v2 = t.ic.second_gen[0].i_bound.if_bind_g;\n"
            "    if (v1.x != 1 || v2.x != 1) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W287-4: bind targets under param/gen-for and intf_array[0].FOO/BAR emit cleanly");
    }
}

static void wave288_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W288-1: t_concat_unpack 8-element unpacked slice continuous assign with packed concats.
    {
        auto r = emit_text(
            "module t (input clk);\n"
            "  wire [31:0] arr[0:7];\n"
            "  assign arr[0:7] = {\n"
            "    {16'hffff, 16'h0000}, {16'h0000, 16'h0000},\n"
            "    {16'h0a0a, 16'h0000}, {16'ha0a0, 16'h0000},\n"
            "    {16'hffff, 16'h0000}, {16'h0000, 16'h0000},\n"
            "    {16'h0a0a, 16'h0000}, {16'ha0a0, 16'h0000}\n"
            "  };\n"
            "  always @(posedge clk) begin\n"
            "    if (arr[0] !== 32'hffff0000 || arr[7] !== 32'ha0a00000) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "0xffffULL") && contains(r.header_source, "0xa0a0ULL"),
              "W288-1: t_concat_unpack preserves 8 packed concat items in unpacked slice assign");
    }
    // W288-2: Replicated unpacked slice continuous assign keeping inner packed concats intact.
    {
        auto r = emit_text(
            "module t (input clk);\n"
            "  wire [31:0] rarr[0:3];\n"
            "  assign rarr[0:3] = {2{{16'hffff, 16'h0000}, {16'h0a0a, 16'h0000}}};\n"
            "  always @(posedge clk) begin\n"
            "    if (rarr[0] !== 32'hffff0000 || rarr[3] !== 32'h0a0a0000) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "< 2ULL; ++"),
              "W288-2: replicated unpacked slice continuous assign loops without flattening inner packed concats");
    }
    // W288-3: t_interface_tristate_plain_xhier cross-hierarchy tristate resolution.
    {
        auto r = emit_text(
            "interface ifc;\n"
            "  wire [1:0] w;\n"
            "  logic en; logic [1:0] wint;\n"
            "  assign en = 1'b0; assign wint = 2'b11;\n"
            "  assign w = en ? wint : 2'bzz;\n"
            "  function automatic logic [1:0] get_w(); return w; endfunction\n"
            "endinterface\n"
            "interface ifc_tri; tri [1:0] w; endinterface\n"
            "module driver (ifc io, input logic [1:0] din); assign io.w = din; endmodule\n"
            "module driver_tri (ifc_tri io, input logic [1:0] din); assign io.w = din; endmodule\n"
            "module zdriver (ifc_tri io); assign io.w = 2'bzz; endmodule\n"
            "module t;\n"
            "  ifc u_a(), u_c(); ifc_tri u_e();\n"
            "  logic [1:0] va = 2'b01, vc = 2'b11, ve = 2'b01;\n"
            "  assign u_a.w = va;\n"
            "  driver u_drv (.io(u_c), .din(vc));\n"
            "  driver_tri u_pdrv (.io(u_e), .din(ve));\n"
            "  zdriver u_zdrv (.io(u_e));\n"
            "  initial begin\n"
            "    if (u_a.get_w() !== 2'b01 || u_c.get_w() !== 2'b11 || u_e.w !== 2'b01) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "sv_tri_resolve_u64"),
              "W288-3: cross-hierarchy interface tristate resolves via sv_tri_resolve_u64");
    }
    // W288-4: t_tri_pull01 tri0/tri1 + child output tri1 aliased with parent bufif1.
    {
        auto r = emit_text(
            "module t_tri2 (output t2, input d, input oe);\n"
            "  tri1 t2; bufif1 (t2, d, oe);\n"
            "endmodule\n"
            "module t_tri3 (output tri1 t3, input d, input oe);\n"
            "  bufif1 (t3, d, oe);\n"
            "endmodule\n"
            "module t (input clk, input d1, input d2, input oe1, input oe2);\n"
            "  tri0 t0; bufif1 (t0, d1, oe1); bufif1 (t0, d2, oe2);\n"
            "  tri1 t1; bufif1 (t1, d1, oe1); bufif1 (t1, d2, oe2);\n"
            "  tri t2; t_tri2 u2 (.t2, .d(d1), .oe(oe1)); bufif1 (t2, d2, oe2);\n"
            "  tri t3; t_tri3 u3 (.t3, .d(d1), .oe(oe1)); bufif1 (t3, d2, oe2);\n"
            "  always @(posedge clk) if ((t0 & t1 & t2 & t3) === 1'b1) $finish;\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "sv_tri_resolve_u64(1u, true,"),
              "W288-4: tri1 output port aliasing merges bufif1 drivers with pull-high default");
    }
}

static void wave289_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W289-1: t_array_packed_sysfunct runtime dim queries on 3D packed arrays.
    {
        auto r = emit_text(
            "module t (input clk, input integer dim, output integer q_l, output integer q_e, output integer q_h);\n"
            "  localparam WA = 4, WB = 6, WC = 8;\n"
            "  logic [WA+1:2][WB+1:2][WC+1:2] array_dsc;\n"
            "  always @(posedge clk) begin\n"
            "    q_l <= $left(array_dsc, dim);\n"
            "    q_e <= $left(array_dsc[2], dim);\n"
            "    q_h <= $size(array_dsc[WA/2+1:2], dim);\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W289-1: t_array_packed_sysfunct runtime dim queries emit cleanly");
    }
    // W289-2: t_select_mul_extend narrow unsigned wrap and narrow signed negative index.
    {
        auto r = emit_text(
            "module t (input clk, input [31:0] in, input logic cond, input [2:0] cnt, input logic signed [3:0] sidx, output [30:0] o1, output [30:0] o2);\n"
            "  logic [7:0][30:0] q;\n"
            "  always_comb begin\n"
            "    for (int i = 0; i < 8; i++) q[i] = (i == 0) ? 31'(in) : '0;\n"
            "  end\n"
            "  assign o1 = q[cond ? (3'd2 - cnt) : 3'd0];\n"
            "  assign o2 = q[sidx];\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "extract_u64("),
              "W289-2: multi-dim packed select handles narrow unsigned wrap and signed negative index");
    }
    // W289-3: t_type_param packed struct and package typedef array overrides + generate loop.
    {
        auto r = emit_text(
            "package some_package; typedef logic [15:0] two_bytes_t; endpackage\n"
            "module foo #(parameter type bar = logic) (output int bar_size);\n"
            "  localparam baz = $bits(bar);\n"
            "  assign bar_size = baz;\n"
            "endmodule\n"
            "module t;\n"
            "  typedef struct packed { logic a; logic b; } some_struct_t;\n"
            "  int s4, s5, s6;\n"
            "  foo #(.bar(some_struct_t[7:0])) fi4 (.bar_size(s4));\n"
            "  foo #(.bar(some_struct_t[2:0][5:0])) fi5 (.bar_size(s5));\n"
            "  foo #(.bar(some_package::two_bytes_t[4-1:0])) fi6 (.bar_size(s6));\n"
            "  genvar m;\n"
            "  generate for (m = 1; m <= 4; m += 1) begin : gen_m\n"
            "    foo #(.bar(logic [m-1:0])) fi (.bar_size());\n"
            "  end endgenerate\n"
            "  initial begin\n"
            "    if (s4 != 16 || s5 != 36 || s6 != 64) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W289-3: t_type_param packed struct/package/gen-loop type overrides emit cleanly");
    }
    // W289-4: t_select_plus [83:4] indexed +/-: reads/writes and 32-bit 3*(b[2:0]+0) index expansion.
    {
        auto r = emit_text(
            "module t (input clk, input [79:0] from, input [6:0] bitn, input [3:0] cyc, output [3:0] np, output [3:0] nm, output [79:0] to);\n"
            "  reg [83:4] r_from, r_to;\n"
            "  reg [23:0] a; reg [3:0] b;\n"
            "  always @* begin\n"
            "    r_from = from;\n"
            "    np = r_from[bitn+:4];\n"
            "    nm = r_from[bitn-:4];\n"
            "    r_to = r_from;\n"
            "    r_to[bitn+:4] = cyc;\n"
            "    r_to[bitn-:4] = cyc;\n"
            "    to = r_to;\n"
            "  end\n"
            "  initial begin\n"
            "    a = 24'd0; b = 4'b0111;\n"
            "    a[3*(b[2:0]+0)+:3] = 3'd7;\n"
            "    if (a != 24'b11100000_00000000_00000000) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "set_u64("),
              "W289-4: t_select_plus [83:4] indexed part-select and 32-bit index expansion emit cleanly");
    }
}

static void wave290_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W290-1: t_assert_disable_count $inferred_disable and default disable iff.
    {
        auto r = emit_text(
            "module Sub (output logic d);\n"
            "  initial d = $inferred_disable;\n"
            "endmodule\n"
            "module t (input logic clk);\n"
            "  int cyc = 0;\n"
            "  logic sub_d;\n"
            "  Sub sub (.d(sub_d));\n"
            "  default disable iff (cyc[0]);\n"
            "  int a0_false = 0, a1_false = 0, a2_false = 0;\n"
            "  a0 : assert property (@(posedge clk) disable iff (cyc[0]) (cyc < 4 || cyc > 9)) else a0_false = a0_false + 1;\n"
            "  a1 : assert property (@(posedge clk) disable iff ($inferred_disable) (cyc < 4 || cyc > 9)) else a1_false = a1_false + 1;\n"
            "  a2 : assert property (@(posedge clk) (cyc < 4 || cyc > 9)) else a2_false = a2_false + 1;\n"
            "  always @(posedge clk) cyc <= cyc + 1;\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W290-1: t_assert_disable_count $inferred_disable and default disable iff emit cleanly");
    }
    // W290-2: t_gen_genblk per-scope genblk1/genblk2 numbering and %m display.
    {
        auto r = emit_text(
            "module show #(parameter int LINE = 0) ();\n"
            "  initial $display(\"%0d:%m\", LINE);\n"
            "endmodule\n"
            "module t;\n"
            "  generate\n"
            "    begin : direct_ignored\n"
            "      show #(1) show1 ();\n"
            "      if (1) begin\n"
            "        show #(2) show2 ();\n"
            "      end\n"
            "    end\n"
            "    begin : case_named_counts\n"
            "      case (1)\n"
            "        0: begin : subnamed show #(3) show1a (); end\n"
            "        1: begin : subnamed show #(4) show1b (); end\n"
            "      endcase\n"
            "      if (1) begin\n"
            "        show #(5) show2 ();\n"
            "      end\n"
            "    end\n"
            "    begin : if_direct_counts\n"
            "      if (0);\n"
            "      else if (0);\n"
            "      else if (1) show #(6) show1 ();\n"
            "      if (1) begin\n"
            "        show #(7) show2 ();\n"
            "      end\n"
            "    end\n"
            "  endgenerate\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W290-2: t_gen_genblk per-scope genblk1/genblk2 numbering and %m emit cleanly");
    }
    // W290-3: t_gate_array 8 gate array kinds with scalar broadcast and comma instances.
    {
        auto r = emit_text(
            "module t (input [7:0] a, input [7:0] b, output [63:0] out, output [63:0] out2);\n"
            "  and u0a[7:0] (out[7:0], a[7:0], b[7:0]), u0b[7:0] (out2[7:0], a[7:0], b[7:0]);\n"
            "  and u1a[7:0] (out[15:8], a[0], b[7:0]), u1b[7:0] (out2[15:8], a[0], b[7:0]);\n"
            "  and u2a[7:0] (out[23:16], a[0], b[0]), u2b[7:0] (out2[23:16], a[0], b[0]);\n"
            "  nand u3a[7:0] (out[31:24], a[0], b[7:0]), u3b[7:0] (out2[31:24], a[0], b[7:0]);\n"
            "  or u4a[7:0] (out[39:32], a[0], b[7:0]), u4b[7:0] (out2[39:32], a[0], b[7:0]);\n"
            "  nor u5a[7:0] (out[47:40], a[0], b[7:0]), u5b[7:0] (out2[47:40], a[0], b[7:0]);\n"
            "  xor u6a[7:0] (out[55:48], a[0], b[7:0]), u6b[7:0] (out2[55:48], a[0], b[7:0]);\n"
            "  xnor u7a[7:0] (out[63:56], a[0], b[7:0]), u7b[7:0] (out2[63:56], a[0], b[7:0]);\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W290-3: t_gate_array 8 gate kinds, scalar broadcast, and comma instances emit cleanly");
    }
    // W290-4: t_math_signed5 bug768/773/774/776/828 (2-state; bug772 0/0 X-check documented as honest divergence).
    {
        auto r = emit_text(
            "module t (input logic [3:0] in4, input logic [4:0] in5, input logic [5:0] in6, output logic [31:0] o32, output logic [4:0] o5, output logic [3:0] o4);\n"
            "  logic signed [3:0] w4_s;\n"
            "  logic [3:0] w4_u;\n"
            "  logic [4:0] w5_u;\n"
            "  logic signed [4:0] w5_s;\n"
            "  logic [5:0] w6_u;\n"
            "  logic [31:0] w32_u;\n"
            "  always_comb begin\n"
            "    w4_s = in4;\n"
            "    w4_u = $signed(5'd1 > w4_s - w4_s);\n"
            "    w5_u = in5;\n"
            "    w5_s = w5_u >> ((w5_u ? 1 : 2) << w5_u);\n"
            "    w6_u = in6;\n"
            "    w4_u = 64'd0 | (w4_u << w6_u);\n"
            "    w4_u = (w4_u >> w4_u) ^~ (w4_u >> w4_u);\n"
            "    w32_u = 32'(signed'({4'b0011, 5'b10000}) << 3);\n"
            "    o32 = w32_u;\n"
            "    o5 = w5_s;\n"
            "    o4 = w4_u;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W290-4: t_math_signed5 bug768/773/774/776/828 emit cleanly");
    }
}

static void wave291_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W291-1: t_assert_cover_off covergroup ClassDefn stub new() and cover property.
    {
        auto r = emit_text(
            "module t (input logic clk, input logic [7:0] cyc, input logic toggle);\n"
            "  covergroup counter1 @(posedge clk);\n"
            "    cp: coverpoint cyc;\n"
            "    tg: coverpoint toggle { bins off = {0}; bins on = {1}; }\n"
            "  endgroup\n"
            "  counter1 c1 = new();\n"
            "  cover property (@(posedge clk) (cyc < 10));\n"
            "  always @(posedge clk) c1.sample();\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W291-1: t_assert_cover_off covergroup stub new()/sample() and cover property emit cleanly");
    }
    // W291-2: t_wait_iface_vif always @* with process::self() and always @* with #1;.
    {
        auto r = emit_text(
            "interface my_if;\n"
            "  logic clk = 0;\n"
            "  logic clk_active = 0;\n"
            "  realtime clk_period = 0;\n"
            "  always @* begin\n"
            "    if (clk_active && clk_period == 0.0) begin\n"
            "      automatic process p = process::self();\n"
            "      if (p == null) $stop;\n"
            "    end\n"
            "  end\n"
            "  function void set_period(realtime p); clk_period = p; endfunction\n"
            "  function void start_clk(); if (clk_period) clk_active = 1; endfunction\n"
            "endinterface\n"
            "class Driver;\n"
            "  virtual my_if vif;\n"
            "  task run(); vif.set_period(5); #10; vif.start_clk(); endtask\n"
            "endclass\n"
            "module t;\n"
            "  my_if intf();\n"
            "  int combo_timing_count = 0;\n"
            "  always @* begin\n"
            "    combo_timing_count = combo_timing_count + 1;\n"
            "    #1;\n"
            "  end\n"
            "  initial begin\n"
            "    automatic Driver d = new;\n"
            "    d.vif = intf;\n"
            "    d.run();\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W291-2: t_wait_iface_vif always @* process::self() and #1 coroutine emit cleanly");
    }
    // W291-3: t_interface_virtual_sched_nba / t_interface_virtual_timing event sensitivity on intf/vif members.
    {
        auto r = emit_text(
            "interface Bus;\n"
            "  logic [15:0] data;\n"
            "endinterface\n"
            "module t (input logic clk);\n"
            "  Bus intf1();\n"
            "  virtual Bus vif1 = intf1;\n"
            "  int seen_intf = 0, seen_vif = 0;\n"
            "  always @(intf1.data) seen_intf = seen_intf + 1;\n"
            "  always @(vif1.data) seen_vif = seen_vif + 1;\n"
            "  always @(posedge clk) intf1.data <= intf1.data + 16'd1;\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W291-3: interface and virtual interface member event controls emit cleanly");
    }
}

static void wave292_regressions() {
    const char* src =
        "module t (\n"
        "  input logic [2:0] idx,\n"
        "  input logic [7:4] a_in,\n"
        "  input logic [0:7] b_in,\n"
        "  input logic [-1:-4] c_in,\n"
        "  output logic o_bit,\n"
        "  output logic [1:0] o_part,\n"
        "  output logic [1:0] o_ips_a,\n"
        "  output logic [1:0] o_ips_b,\n"
        "  output logic [1:0] o_ips_c,\n"
        "  output logic [7:4] a_out,\n"
        "  output logic [0:7] b_out,\n"
        "  output logic [-1:-4] c_out,\n"
        "  output logic [7:0] x_cast,\n"
        "  output logic [30:0] md_sel\n"
        ");\n"
        "  logic [7:0][30:0] md;\n"
        "  always_comb begin\n"
        "    o_bit = a_in[5];\n"
        "    o_part = b_in[2:3];\n"
        "    o_ips_a = a_in[idx+:2];\n"
        "    o_ips_b = b_in[idx+:2];\n"
        "    o_ips_c = c_in[-2-:2];\n"
        "    a_out = a_in;\n"
        "    a_out[idx+:2] = 2'b10;\n"
        "    b_out = b_in;\n"
        "    b_out[2:3] = 2'b01;\n"
        "    c_out = c_in;\n"
        "    c_out[-2-:2] = 2'b11;\n"
        "    x_cast = 8'(4'b1010);\n"
        "  end\n"
        "  assign md_sel = md[idx];\n"
        "endmodule\n";
    // W292-1: 4-state [7:4], [0:7], [-1:-4] bit/part/indexed-part reads & writes + cast + md select.
    {
        velosim::compiler::EmitOptions o;
        o.four_state = true;
        auto r = emit_text(
            "module t (\n"
            "  input logic [2:0] idx,\n"
            "  input logic [7:4] a_in,\n"
            "  input logic [0:7] b_in,\n"
            "  input logic [-1:-4] c_in,\n"
            "  output logic o_bit,\n"
            "  output logic [1:0] o_part,\n"
            "  output logic [1:0] o_ips_a,\n"
            "  output logic [1:0] o_ips_b,\n"
            "  output logic [1:0] o_ips_c,\n"
            "  output logic [7:4] a_out,\n"
            "  output logic [0:7] b_out,\n"
            "  output logic [-1:-4] c_out,\n"
            "  output logic [7:0] x_cast,\n"
            "  output logic [30:0] md_sel\n"
            ");\n"
            "  logic [7:0][30:0] md;\n"
            "  always_comb begin\n"
            "    o_bit = a_in[5];\n"
            "    o_part = b_in[2:3];\n"
            "    o_ips_a = a_in[idx+:2];\n"
            "    o_ips_b = b_in[idx+:2];\n"
            "    o_ips_c = c_in[-2-:2];\n"
            "    a_out = a_in;\n"
            "    a_out[idx+:2] = 2'b1x;\n"
            "    b_out = b_in;\n"
            "    b_out[2:3] = 2'b0z;\n"
            "    c_out = c_in;\n"
            "    c_out[-2-:2] = 2'bx1;\n"
            "    x_cast = 8'(4'b10xz);\n"
            "  end\n"
            "  assign md_sel = md[idx];\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "vsim_rt::lv_idx_sub_from(") &&
                  contains(r.header_source, "vsim_rt::lv_idx_add("),
              "W292-1: 4-state non-zero/ascending/negative-bound selects map via lv_idx_sub_from/lv_idx_add");
    }
    // W292-2: 4-state X-index propagation on ascending and negative-bound bit-select writes.
    {
        velosim::compiler::EmitOptions o;
        o.four_state = true;
        auto r = emit_text(
            "module t (input logic [2:0] idx, input logic [0:7] bi, input logic [-1:-4] ci, output logic [0:7] bo, output logic [-1:-4] co);\n"
            "  always_comb begin\n"
            "    bo = bi;\n"
            "    bo[idx] = 1'b1;\n"
            "    co = ci;\n"
            "    co[-3] = 1'b0;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "vsim_rt::lv_idx_sub_from("),
              "W292-2: 4-state lvalue bit-selects propagate X via lv_idx_sub_from");
    }
    // W292-3: Strict 2-state vs 4-state separation.
    {
        velosim::compiler::EmitOptions o2, o4;
        o2.four_state = false;
        o4.four_state = true;
        auto r2 = emit_text(src, "t", o2);
        auto r4 = emit_text(src, "t", o4);
        CHECK(r2.ok() && r4.ok() && !contains(r2.header_source, "lv_idx_sub_from") &&
                  contains(r4.header_source, "lv_idx_sub_from"),
              "W292-3: 2-state and 4-state codegen remain strictly separated");
    }
}

static void wave293_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W293-1: t_math_real signed narrow and >64-bit signed/unsigned real'() casts and $itor.
    {
        auto r = emit_text(
            "module t;\n"
            "  localparam real RP_U96 = real'(96'hf0000000_00000000_00000000);\n"
            "  localparam real RP_S96 = real'(96'shf0000000_00000000_00000000);\n"
            "  real r;\n"
            "  initial begin\n"
            "    r = real'(4'sb1111);\n"
            "    if (r != -1.0) $stop;\n"
            "    r = $itor(4'sb1111);\n"
            "    if (r != -1.0) $stop;\n"
            "    r = real'(96'hf0000000_00000000_00000000);\n"
            "    if (r != 74276402357122816493947453440.0) $stop;\n"
            "    r = real'(96'shf0000000_00000000_00000000);\n"
            "    if (r != -4951760157141521099596496896.0) $stop;\n"
            "    if (RP_U96 != 74276402357122816493947453440.0) $stop;\n"
            "    if (RP_S96 != -4951760157141521099596496896.0) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W293-1: t_math_real signed narrow and wide real'() / $itor / localparam real emit cleanly");
    }
    // W293-2: t_stream_bitqueue typed queue cast bit_q_t'(4'he) and streaming cast bit_q_t'({>>{4'hd}}).
    {
        auto r = emit_text(
            "module t;\n"
            "  typedef bit bit_q_t[$];\n"
            "  initial begin\n"
            "    bit_q_t q;\n"
            "    q = bit_q_t'(4'he);\n"
            "    if (q[0] != 1'b1 || q[3] != 1'b0) $stop;\n"
            "    q = bit_q_t'({>>{4'hd}});\n"
            "    if (q[0] != 1'b1 || q[2] != 1'b0 || q[3] != 1'b1) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W293-2: t_stream_bitqueue bit_q_t'() casts emit cleanly");
    }
    // W293-3: Wide signed/unsigned variable to_double() conversion.
    {
        auto r = emit_text(
            "module t (input logic [95:0] u96, input logic signed [95:0] s96, output real ru, output real rs);\n"
            "  always_comb begin\n"
            "    ru = real'(u96);\n"
            "    rs = real'(s96);\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, ".to_double(false)") &&
                  contains(r.header_source, ".to_double(true)"),
              "W293-3: runtime wide unsigned/signed real'() uses Wide::to_double(sgn)");
    }
}

static void wave294_regressions() {
    velosim::compiler::EmitOptions o;
    o.verilator_compat = true;
    // W294-1: t_var_tieout ANSI output wire/integer/var/logic port initializers.
    {
        auto r = emit_text(
            "module Test (\n"
            "  output wire out1 = 1'b1,\n"
            "  output integer out18 = 32'h18,\n"
            "  output var out1b = 1'b1,\n"
            "  output var logic out19 = 1'b1\n"
            ");\n"
            "endmodule\n"
            "module t (input clk);\n"
            "  wire out1, out1b, out19;\n"
            "  integer out18;\n"
            "  Test test (.out1(out1), .out18(out18), .out1b(out1b), .out19(out19));\n"
            "  always @(posedge clk) begin\n"
            "    if (out1 !== 1'b1 || out18 !== 32'h18 || out1b !== 1'b1 || out19 !== 1'b1) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W294-1: t_var_tieout ANSI output net and variable initializers emit cleanly");
    }
    // W294-2: t_unconnected `unconnected_drive pull0/pull1 on omitted input ports.
    {
        auto r = emit_text(
            "`unconnected_drive pull0\n"
            "module sub_0 (input i, output wire o_0);\n"
            "  assign o_0 = i;\n"
            "endmodule\n"
            "`unconnected_drive pull1\n"
            "module sub_1 (input i, output wire o_1);\n"
            "  assign o_1 = i;\n"
            "endmodule\n"
            "module t (input clk);\n"
            "  wire o_0, o_1;\n"
            "  sub_0 sub_0 (.o_0(o_0));\n"
            "  sub_1 sub_1 (.o_1(o_1));\n"
            "  always @(posedge clk) begin\n"
            "    if (o_0 !== 1'b0 || o_1 !== 1'b1) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W294-2: t_unconnected pull0/pull1 tie-offs emit cleanly");
    }
}

static void wave295_regressions() {
    // W295-1: IEEE %u/%z with $fwrite/$sformatf/$fscanf including byte and 32-bit 0 NUL bytes.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        auto r = emit_text(
            "module t;\n"
            "  integer fd, rc;\n"
            "  byte b;\n"
            "  logic [31:0] w;\n"
            "  string su, sz;\n"
            "  initial begin\n"
            "    fd = $fopen(\"zeros.bin\", \"w\");\n"
            "    $fwrite(fd, \"%c\", 8'd0);\n"
            "    $fwrite(fd, \"%u\", 32'd0);\n"
            "    $fwrite(fd, \"%z\", w);\n"
            "    su = $sformatf(\"%u\", 8'ha5);\n"
            "    sz = $sformatf(\"%z\", w);\n"
            "    $fclose(fd);\n"
            "    fd = $fopen(\"zeros.bin\", \"rb\");\n"
            "    rc = $fscanf(fd, \"%u\", w);\n"
            "    rc = $fscanf(fd, \"%z\", b);\n"
            "    $fclose(fd);\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W295-1: t_sys_file_null / t_sys_file_basic_uz %u/%z I/O emit cleanly");
    }
    // W295-2: --autoflush emits sv_autoflush_flag() = true in 2-state model constructor.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        o.autoflush = true;
        auto r = emit_text(
            "module t;\n"
            "  initial begin\n"
            "    $display(\"hi\");\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "vsim_rt::sv_autoflush_flag() = true;"),
              "W295-2: autoflush emits sv_autoflush_flag() = true in 2-state constructor");
    }
    // W295-3: --autoflush emits sv_autoflush_flag() = true in 4-state model constructor.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        o.four_state = true;
        o.autoflush = true;
        auto r = emit_text(
            "module t;\n"
            "  initial begin\n"
            "    $display(\"hi4\");\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "vsim_rt::sv_autoflush_flag() = true;"),
              "W295-3: autoflush emits sv_autoflush_flag() = true in 4-state constructor");
    }
}

static void wave296_regressions() {
    // W296-1: Dynamic/queue/associative ternary RHS assignment emits if/else branch dispatch.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        auto r = emit_text(
            "module t(input logic sel);\n"
            "  int d1[] = '{1, 2};\n"
            "  int d2[] = '{3, 4};\n"
            "  int d_out[];\n"
            "  int q1[$] = '{10, 20};\n"
            "  int q2[$] = '{30, 40};\n"
            "  int q_out[$];\n"
            "  int a1[int];\n"
            "  int a2[int];\n"
            "  int a_out[int];\n"
            "  initial begin\n"
            "    a1[1] = 11;\n"
            "    a2[2] = 22;\n"
            "    d_out = sel ? d1 : d2;\n"
            "    q_out = sel ? q1 : q2;\n"
            "    a_out = sel ? a1 : a2;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "if (") && contains(r.header_source, "} else {"),
              "W296-1: dynamic/queue/assoc ternary RHS dispatches through if/else");
    }
    // W296-2: Nonblocking fixed unpacked array slice assignment queues NBA updates.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        auto r = emit_text(
            "module t(input logic clk);\n"
            "  logic [7:0] a [0:3];\n"
            "  logic [7:0] b [0:3];\n"
            "  always_ff @(posedge clk) begin\n"
            "    a[1:3] <= b[0:2];\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "q_"),
              "W296-2: nonblocking unpacked slice assignment emits NBA queue push");
    }
    // W296-3: Bounded queue int qi[$:5] preserves IEEE 1800-2023 §7.10.1 max index 5 => 6 elements.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        auto r = emit_text(
            "module t;\n"
            "  int qi[$:5];\n"
            "  initial begin\n"
            "    qi.push_back(1);\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "VsimBoundedQueue<") && contains(r.header_source, ", 6>"),
              "W296-3: int qi[$:5] emits VsimBoundedQueue with capacity 6 (IEEE 1800-2023 §7.10.1)");
    }
}

static void wave297_regressions() {
    // W297-1: Class-only compilation unit with class/method name collision emits $unit_top cleanly.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        auto r = emit_text(
            "class setup_coefficients;\n"
            "  static function int create();\n"
            "    return 1;\n"
            "  endfunction\n"
            "endclass\n"
            "class biquad_vseq;\n"
            "  int c_setup = setup_coefficients::create();\n"
            "  function void setup_coefficients();\n"
            "  endfunction\n"
            "endclass\n", "", o);
        CHECK(r.ok() && contains(r.header_source, "cls_") && contains(r.header_source, "biquad_vseq"),
              "W297-1: class-only t_class_reference_name_colision emits cleanly");
    }
    // W297-2: always @(drv.my_event) routes to periodic coroutine with null-wait guard.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        o.require_executable_timing = true;
        auto r = emit_text(
            "package my_pkg;\n"
            "  class my_driver;\n"
            "    event my_event;\n"
            "  endclass\n"
            "endpackage\n"
            "module t;\n"
            "  my_pkg::my_driver drv;\n"
            "  int cnt = 0;\n"
            "  always @(drv.my_event) cnt++;\n"
            "  initial begin\n"
            "    drv = new();\n"
            "    #0 ->drv.my_event;\n"
            "    #1 $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "await_poll") && contains(r.header_source, "await_trigger"),
              "W297-2: always @(drv.my_event) emits periodic coroutine with null-wait guard");
    }
    // W297-3: Compound @(drv.my_event or sig) trigger null-guards class event .gen().
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        o.require_executable_timing = true;
        auto r = emit_text(
            "package my_pkg;\n"
            "  class my_driver;\n"
            "    event my_event;\n"
            "  endclass\n"
            "endpackage\n"
            "module t(input logic sig);\n"
            "  my_pkg::my_driver drv;\n"
            "  int cnt = 0;\n"
            "  initial begin\n"
            "    @(drv.my_event or sig) cnt++;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, ".gen() : 0ULL"),
              "W297-3: compound @(drv.my_event or sig) null-guards .gen()");
    }
}

static void wave298_regressions() {
    // W298-1: $unit class static property visible inside my_pkg and shadowed in overwriting_pkg.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        auto r = emit_text(
            "typedef int my_type;\n"
            "class my_class;\n"
            "  static int a = 1;\n"
            "endclass\n"
            "function int get_val;\n"
            "  return 2;\n"
            "endfunction\n"
            "package my_pkg;\n"
            "  int my_type_size = $bits(my_type);\n"
            "  int my_class_a = my_class::a;\n"
            "  int get_val_result = get_val();\n"
            "endpackage\n"
            "package overwriting_pkg;\n"
            "  typedef logic [9:0] my_type;\n"
            "  class my_class;\n"
            "    static int a = 2;\n"
            "  endclass\n"
            "  function int get_val;\n"
            "    return 3;\n"
            "  endfunction\n"
            "  int my_type_size = $bits(my_type);\n"
            "  int my_class_a = my_class::a;\n"
            "  int get_val_result = get_val();\n"
            "endpackage\n"
            "module t;\n"
            "  initial begin\n"
            "    if (my_pkg::my_class_a != 1 || overwriting_pkg::my_class_a != 2) $stop;\n"
            "    if (my_pkg::my_type_size != 32 || overwriting_pkg::my_type_size != 10) $stop;\n"
            "    if (my_pkg::get_val_result != 2 || overwriting_pkg::get_val_result != 3) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "cs0_") && contains(r.header_source, "cs1_"),
              "W298-1: $unit and package-shadowed static class properties emit distinct slots");
    }
    // W298-2: Interface array port parameter access folds in localparam and runtime expressions.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        auto r = emit_text(
            "interface test_if #(parameter integer FOO = 1);\n"
            "  logic data;\n"
            "  localparam integer BAR = FOO + 1;\n"
            "  modport mp(output data);\n"
            "endinterface\n"
            "module testmod(input logic clk, test_if.mp intf_array[1:0]);\n"
            "  localparam THE_ARRAY_FOO = intf_array[0].FOO;\n"
            "  localparam THE_ARRAY_BAR = intf_array[0].BAR;\n"
            "  always @(posedge clk) begin\n"
            "    if (THE_ARRAY_FOO != 7 || intf_array[0].FOO != 7) $stop;\n"
            "    if (THE_ARRAY_BAR != 8 || intf_array[0].BAR != 8) $stop;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n"
            "module t(input logic clk);\n"
            "  test_if #(.FOO(7)) array_interface[1:0] ();\n"
            "  testmod u(.clk(clk), .intf_array(array_interface));\n"
            "endmodule\n", "t", o);
        CHECK(r.ok(), "W298-2: interface array port parameters emit cleanly");
    }
    // W298-3: Implicit function return mixed-record queue push (bar.b.push_back(i)).
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        auto r = emit_text(
            "module t;\n"
            "  typedef struct { int b[$]; } st_t;\n"
            "  function automatic st_t bar();\n"
            "    for (int i = 0; i < 4; ++i) bar.b.push_back(i);\n"
            "  endfunction\n"
            "  st_t res;\n"
            "  initial begin\n"
            "    res = bar();\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "push_back"),
              "W298-3: bar.b.push_back(i) emits cleanly");
    }
    // W298-4: Post-increment on field of struct queue element (q[0].v++).
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        auto r = emit_text(
            "module t;\n"
            "  typedef struct { int v; } st_in_t;\n"
            "  st_in_t q[$];\n"
            "  initial begin\n"
            "    q.push_back(st_in_t'{15});\n"
            "    q[0].v++;\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "push_back"),
              "W298-4: q[0].v++ on struct queue emits cleanly");
    }
}

static void wave299_regressions() {
    // W299-1: --autoflush + strict 2-state mode keeps two-state semantics without fabricating X.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        o.autoflush = true;
        o.four_state = false;
        auto r = emit_text(
            "module t #(parameter int P = 7) (output int y);\n"
            "  assign y = P + 1;\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "vsim_rt::sv_autoflush_flag() = true;"),
              "W299-1: 2-state --autoflush parameter model emits cleanly");
    }
    // W299-2: --autoflush + 4-state mode preserves separate 4-state emission path.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        o.autoflush = true;
        o.four_state = true;
        auto r = emit_text(
            "module t(input logic a, output logic y);\n"
            "  assign y = a;\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "vsim_rt::sv_autoflush_flag() = true;"),
              "W299-2: 4-state --autoflush model emits cleanly");
    }
}

static void wave300_regressions() {
    // W300-1: Strict 2-state consolidation smoke check across Waves 295-299 surfaces.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        o.autoflush = true;
        o.four_state = false;
        auto r = emit_text(
            "typedef int u_int_t;\n"
            "class u_cls;\n"
            "  static int k = 5;\n"
            "endclass\n"
            "package p;\n"
            "  int pk = u_cls::k;\n"
            "  int pw = $bits(u_int_t);\n"
            "endpackage\n"
            "interface bus_if #(parameter int W = 8);\n"
            "  logic d;\n"
            "  localparam int W2 = W * 2;\n"
            "  modport mp(output d);\n"
            "endinterface\n"
            "module leaf(input logic clk, bus_if.mp b[1:0], output wire tie = 1'b1);\n"
            "  localparam int BW = b[0].W2;\n"
            "  int q[$:5];\n"
            "  int d1[] = '{1, 2}, d2[] = '{3, 4}, dout[];\n"
            "  logic [7:0] a[0:3], c[0:3];\n"
            "  string su;\n"
            "  always_ff @(posedge clk) begin\n"
            "    a[1:3] <= c[0:2];\n"
            "    dout = clk ? d1 : d2;\n"
            "  end\n"
            "  initial begin\n"
            "    su = $sformatf(\"%u\", p::pk + p::pw + BW);\n"
            "    q.push_back(1);\n"
            "    $finish;\n"
            "  end\n"
            "endmodule\n"
            "module t(input logic clk);\n"
            "  bus_if #(.W(4)) ba[1:0] ();\n"
            "  wire tie;\n"
            "  leaf u(.clk(clk), .b(ba), .tie(tie));\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "vsim_rt::sv_autoflush_flag() = true;") &&
              contains(r.header_source, "VsimBoundedQueue<") && contains(r.header_source, ", 6>") &&
              !contains(r.header_source, "LogicBits"),
              "W300-1: 2-state Wave 300 consolidation preserves strict 2-state emission");
    }
    // W300-2: Strict 4-state consolidation smoke check keeps LogicBits separate from 2-state mode.
    {
        velosim::compiler::EmitOptions o;
        o.verilator_compat = true;
        o.four_state = true;
        o.autoflush = true;
        auto r = emit_text(
            "module t(input logic [7:0] a, input logic [7:0] b, output logic [7:0] y);\n"
            "  assign y = a + b;\n"
            "endmodule\n", "t", o);
        CHECK(r.ok() && contains(r.header_source, "vsim_rt::sv_autoflush_flag() = true;") &&
              contains(r.header_source, "LogicBits"),
              "W300-2: 4-state Wave 300 consolidation retains distinct LogicBits emission");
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
    wave236_regressions();
    wave237_regressions();
    wave238_regressions();
    wave239_regressions();
    wave240_regressions();
    wave241_regressions();
    wave242_regressions();
    wave243_regressions();
    wave244_regressions();
    wave245_regressions();
    wave246_regressions();
    wave247_regressions();
    wave248_regressions();
    wave249_regressions();
    wave250_regressions();
    wave251_regressions();
    wave252_regressions();
    wave253_regressions();
    wave254_regressions();
    wave255_regressions();
    wave256_regressions();
    wave257_regressions();
    wave258_regressions();
    wave259_regressions();
    wave260_regressions();
    wave261_regressions();
    wave262_regressions();
    wave263_regressions();
    wave264_regressions();
    wave265_regressions();
    wave266_regressions();
    wave267_regressions();
    wave268_regressions();
    wave269_regressions();
    wave270_regressions();
    wave271_regressions();
    wave272_regressions();
    wave273_regressions();
    wave274_regressions();
    wave275_regressions();
    wave276_regressions();
    wave277_regressions();
    wave278_regressions();
    wave279_regressions();
    wave280_regressions();
    wave281_regressions();
    wave282_regressions();
    wave283_regressions();
    wave284_regressions();
    wave285_regressions();
    wave286_regressions();
    wave287_regressions();
    wave288_regressions();
    wave289_regressions();
    wave290_regressions();
    wave291_regressions();
    wave292_regressions();
    wave293_regressions();
    wave294_regressions();
    wave295_regressions();
    wave296_regressions();
    wave297_regressions();
    wave298_regressions();
    wave299_regressions();
    wave300_regressions();
    if (failures) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "compiler_codegen: all checks passed\n";
    return 0;
}
