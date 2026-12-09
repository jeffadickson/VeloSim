// velosim_cc: direct C++26 RTL compiler. SystemVerilog -> (in-memory UHDM) -> fast 2-state C++ model header.
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <future>
#include <thread>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "cpp_codegen.hpp"
#include "vfe/diagnostics/diagnostics.hpp"
#include "vfe/parsing/lexer_facts.hpp"
#include "vfe/syntax/syntax_tree.hpp"
#include "vfe/text/source_manager.hpp"
#include "vfe/uhdm/elaborator.hpp"

using namespace vfe::parsing;
using namespace vfe::syntax;
using namespace vfe::text;
using namespace vfe::uhdm;

namespace {

bool parse_param(std::string_view spec, std::unordered_map<std::string, int64_t>& out) {
    auto eq = spec.find('=');
    if (eq == std::string_view::npos || eq == 0 || eq + 1 >= spec.size()) return false;
    try {
        out[std::string(spec.substr(0, eq))] = std::stoll(std::string(spec.substr(eq + 1)), nullptr, 0);
    } catch (...) {
        return false;
    }
    return true;
}

void usage() {
    std::cerr << "Usage: velosim_cc [options] <file.sv>...\n"
                 "  --top <module>        Top module\n"
                 "  -I <dir> -D <m[=v]> -U <m>  Preprocessor options\n"
                 "  -G <NAME=VAL>         Override a top-level integer parameter\n"
                 "  --out <dir>           Write <dir>/<Class>.hpp\n"
                 "  -o <file.hpp>         Write the header to an exact path\n"
                 "  --class-name <name>   Model class name (default V<top>)\n"
                 "  --single-unit         Compile all inputs as one compilation unit\n"
                 "  --std <ver>           1364-2005 | 1800-2017 | 1800-2023\n"
                 "  --no-skip-identical   Accepted for CLI parity (velosim_cc never caches)\n"
                 "  --threads <N>         Worker threads for independent partitions (default 1)\n"
                 "  --print-stats         Print timing and design statistics\n";
}

} // namespace

int main(int argc, char** argv) {
    std::vector<std::string> files, incs, defs, undefs;
    std::unordered_map<std::string, int64_t> params;
    std::string top, out_dir, out_file, class_name;
    bool single_unit = false, stats = false;
    uint32_t threads = 1;
    LanguageVersion lang = LanguageVersion::V1800_2017;
    auto need = [&](int& i, const char* opt) -> const char* {
        if (++i >= argc) {
            std::cerr << "error: " << opt << " requires an argument\n";
            std::exit(2);
        }
        return argv[i];
    };
    for (int i = 1; i < argc; ++i) {
        std::string_view a(argv[i]);
        if (a == "-h" || a == "--help") {
            usage();
            return 0;
        } else if (a == "--top") top = need(i, "--top");
        else if (a.starts_with("--top=")) top = std::string(a.substr(6));
        else if (a == "-I") incs.emplace_back(need(i, "-I"));
        else if (a.starts_with("-I")) incs.emplace_back(a.substr(2));
        else if (a == "-D") defs.emplace_back(need(i, "-D"));
        else if (a.starts_with("-D")) defs.emplace_back(a.substr(2));
        else if (a == "-U") undefs.emplace_back(need(i, "-U"));
        else if (a.starts_with("-U")) undefs.emplace_back(a.substr(2));
        else if (a == "-G" || a == "--param") {
            if (!parse_param(need(i, "-G"), params)) { std::cerr << "error: expected NAME=VAL\n"; return 2; }
        } else if (a.starts_with("--param=")) {
            if (!parse_param(a.substr(8), params)) { std::cerr << "error: expected NAME=VAL\n"; return 2; }
        } else if (a.starts_with("-G")) {
            if (!parse_param(a.substr(2), params)) { std::cerr << "error: expected NAME=VAL\n"; return 2; }
        } else if (a == "--out") out_dir = need(i, "--out");
        else if (a.starts_with("--out=")) out_dir = std::string(a.substr(6));
        else if (a == "-o" || a == "--header") out_file = need(i, "-o");
        else if (a == "--class-name") class_name = need(i, "--class-name");
        else if (a == "--single-unit") single_unit = true;
        else if (a == "--no-skip-identical" || a == "--skip-identical") {}
        else if (a == "--print-stats") stats = true;
        else if (a == "--threads") threads = static_cast<uint32_t>(std::max(1, std::atoi(need(i, "--threads"))));
        else if (a.starts_with("--threads=")) threads = static_cast<uint32_t>(std::max(1, std::atoi(std::string(a.substr(10)).c_str())));
        else if (a == "--std") {
            auto v = LexerFacts::parse_language_version(need(i, "--std"));
            if (!v) { std::cerr << "error: unsupported --std\n"; return 2; }
            lang = *v;
        } else files.emplace_back(a);
    }
    if (files.empty()) {
        usage();
        return 2;
    }

    using clk = std::chrono::steady_clock;
    auto ms = [](clk::time_point a, clk::time_point b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
    auto t0 = clk::now();

    ParseOptions options = ParseOptions::with_language_version(lang);
    options.preprocessor.predefines = defs;
    options.preprocessor.undefines = undefs;
    std::vector<SyntaxTree> trees;
    bool errors = false;
    if (single_unit && files.size() > 1) {
        auto sm = std::make_shared<SourceManager>();
        for (const auto& d : incs) sm->add_user_directory(d);
        std::vector<SourceBuffer> bufs;
        for (const auto& f : files) {
            auto b = sm->read_source(f);
            if (!b) { std::cerr << "error: " << f << ": could not read file\n"; return 1; }
            bufs.push_back(*b);
        }
        SyntaxTree t = SyntaxTree::from_buffers(bufs, sm, options);
        if (!t.diagnostics().empty()) std::cerr << t.format_diagnostics();
        errors = errors || t.diagnostics().has_errors();
        trees.push_back(std::move(t));
    } else {
        // Parse independent files in parallel; keep deterministic file order.
        struct Parsed { std::optional<SyntaxTree> tree; };
        std::vector<std::future<Parsed>> jobs;
        const size_t maxjobs = std::max<size_t>(1, std::thread::hardware_concurrency());
        std::vector<Parsed> done(files.size());
        for (size_t base = 0; base < files.size(); base += maxjobs) {
            jobs.clear();
            for (size_t k = base; k < std::min(files.size(), base + maxjobs); ++k) {
                jobs.push_back(std::async(std::launch::async, [&, k]() {
                    auto sm = std::make_shared<SourceManager>();
                    for (const auto& d : incs) sm->add_user_directory(d);
                    return Parsed{SyntaxTree::from_file(files[k], sm, options)};
                }));
            }
            for (size_t k = 0; k < jobs.size(); ++k) done[base + k] = jobs[k].get();
        }
        for (size_t k = 0; k < files.size(); ++k) {
            auto& t = done[k].tree;
            if (!t) { std::cerr << "error: " << files[k] << ": could not read file\n"; return 1; }
            if (!t->diagnostics().empty()) std::cerr << t->format_diagnostics();
            errors = errors || t->diagnostics().has_errors();
            trees.push_back(std::move(*t));
        }
    }
    if (errors) return 1;
    auto t1 = clk::now();

    std::vector<const SyntaxTree*> ptrs;
    for (const auto& t : trees) ptrs.push_back(&t);
    ElaborationOptions eo;
    eo.top_module = top;
    eo.param_overrides = params;
    auto elab = UhdmElaborator::elaborate(ptrs, eo);
    for (const auto& e : elab.errors) std::cerr << "elaboration error: " << e << "\n";
    if (!elab.ok()) return 1;
    auto t2 = clk::now();

    velosim::compiler::EmitOptions eopt;
    eopt.class_name = class_name.empty() && !top.empty() ? "V" + top : class_name;
    eopt.threads = threads;
    auto r = velosim::compiler::emit_cpp26_model(elab.database, eopt);
    for (const auto& e : r.errors) std::cerr << "codegen error: " << e << "\n";
    if (!r.ok()) return 1;
    auto t3 = clk::now();

    std::filesystem::path path = out_file.empty() ? std::filesystem::path(out_dir.empty() ? "." : out_dir) / (r.class_name + ".hpp")
                                                  : std::filesystem::path(out_file);
    if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path());
    std::ofstream os(path, std::ios::binary | std::ios::trunc);
    if (!os) { std::cerr << "error: cannot write " << path.string() << "\n"; return 1; }
    os << r.header_source;
    os.close();
    auto t4 = clk::now();
    if (stats) {
        const auto& s = r.stats;
        std::cerr << "velosim_cc: parse " << ms(t0, t1) << " ms, elaborate " << ms(t1, t2) << " ms, codegen " << ms(t2, t3) << " ms, write "
                  << ms(t3, t4) << " ms\n"
                  << "  class=" << r.class_name << " modules=" << s.modules << " ports=" << s.ports << " signals=" << s.signals
                  << " arrays=" << s.arrays << " functions=" << s.functions << " cont_assigns=" << s.cont_assigns
                  << " comb_procs=" << s.comb_procs << " seq_procs=" << s.seq_procs << " bindings=" << s.bindings
                  << " static_items=" << s.static_items << " wide_signals=" << s.wide_signals << " partitions=" << s.partitions
                  << " worker_threads=" << s.worker_threads << " comb_cyclic=" << (s.comb_cyclic ? "yes" : "no") << "\n";
    }
    std::cout << path.string() << "\n";
    return 0;
}
