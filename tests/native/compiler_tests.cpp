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

velosim::compiler::EmitResult emit_text(const std::string& text, const std::string& top) {
    auto sm = std::make_shared<SourceManager>();
    auto buf = sm->assign_text_with_name("test.sv", text);
    SyntaxTree tree = SyntaxTree::from_buffer(buf, sm, ParseOptions::with_language_version(vfe::parsing::LanguageVersion::V1800_2017));
    ElaborationOptions eo;
    eo.top_module = top;
    auto elab = UhdmElaborator::elaborate(tree, eo);
    velosim::compiler::EmitResult r;
    if (!elab.ok()) {
        r.errors = elab.errors;
        return r;
    }
    return velosim::compiler::emit_cpp26_model(elab.database);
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

void rejects_wide() {
    auto r = emit_text("module w(input logic [127:0] a, output logic [127:0] y); assign y = a; endmodule\n", "w");
    CHECK(!r.ok(), "wide signals are rejected with an error");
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

int main() {
    counter();
    signed_fir();
    functions_arrays();
    hierarchy();
    rejects_wide();
    png_axi_if_present();
    if (failures) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "compiler_codegen: all checks passed\n";
    return 0;
}
