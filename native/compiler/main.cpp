// velosim_cc: direct C++26 RTL compiler. SystemVerilog -> (in-memory UHDM) -> fast 2-state C++ model header.
// Accepts the common Verilator command line (--cc --exe --build --vpi --trace --Mdir -f ...) so existing flows keep working.
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <cerrno>
#include <future>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include "vfe/syntax/all_syntax.g.hpp"
#include <vector>

#include "cpp_codegen.hpp"
#include "deep_stack.hpp"
#include "model_build.hpp"
#include "stats_report.hpp"
#include "velosim_log.hpp"
#include "vfe/diagnostics/diagnostics.hpp"
#include "vfe/numeric/time.hpp"
#include "vfe/parsing/lexer_facts.hpp"
#include "vfe/syntax/syntax_tree.hpp"
#include "vfe/text/source_manager.hpp"
#include "vfe/uhdm/elaborator.hpp"

using namespace vfe::parsing;
using namespace vfe::syntax;
using namespace vfe::text;
using namespace vfe::uhdm;

#include "lowering_profile.hpp"

namespace {

using vsim_log::Level;
using vsim_log::say;

// Runtime header (native/compiler/velosim_verilated.hpp) embedded at configure time.
const unsigned char kRuntimeHpp[] = {
#include "velosim_verilated_data.inc"
    0x00};
const unsigned char kSimdHpp[] = {
#include "velosim_simd_data.inc"
    0x00};
const unsigned char kLogHpp[] = {
#include "velosim_log_data.inc"
    0x00};
const unsigned char kFilesHpp[] = {
#include "velosim_files_data.inc"
    0x00};
const unsigned char kRailwayHpp[] = {
#include "velosim_railway_data.inc"
    0x00};
const unsigned char kLvHpp[] = {
#include "velosim_lv_data.inc"
    0x00};
const unsigned char kSolverHpp[] = {
#include "velosim_solver_data.inc"
    0x00};
const unsigned char kVpiDeclsH[] = {
#include "velosim_vpi_decls_data.inc"
    0x00};
const unsigned char kSvdpiH[] = {
#include "svdpi_data.inc"
    0x00};
const unsigned char kVpiObjectsHpp[] = {
#include "velosim_vpi_objects_data.inc"
    0x00};
const unsigned char kStbMainCpp[] = {
#include "velosim_stb_main_data.inc"
    0x00};

namespace fs = std::filesystem;

// Decimal exponents in seconds. The frontend orders units in steps of 10^-3.
int exponent(vfe::numeric::TimeScaleValue value) {
    using Magnitude = vfe::numeric::TimeScaleMagnitude;
    const int digits = value.magnitude == Magnitude::Hundred ? 2 : value.magnitude == Magnitude::Ten ? 1 : 0;
    return digits - 3 * static_cast<int>(value.unit);
}

std::optional<vfe::numeric::TimeScale> parse_timescale(std::string_view spec) {
    using namespace vfe::numeric;
    auto field = [](std::string_view token) -> std::optional<TimeScaleValue> {
        for (unsigned factor : {100u, 10u, 1u}) {
            const auto prefix = std::to_string(factor);
            if (!token.starts_with(prefix)) continue;
            auto unit = parse_time_unit(token.substr(prefix.size()));
            if (unit) return TimeScaleValue{*unit, *parse_time_magnitude(factor)};
        }
        return std::nullopt;
    };
    const auto slash = spec.find('/');
    if (slash == std::string_view::npos) return std::nullopt;
    const auto base = field(spec.substr(0, slash));
    const auto precision = field(spec.substr(slash + 1));
    if (!base || !precision || exponent(*precision) > exponent(*base)) return std::nullopt;
    return TimeScale{*base, *precision};
}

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
    say(Level::info) << "Usage: velosim_cc [options] <file.sv>... [main.cpp...]\n"
                 "  -y <dir> | -v <file> | +libext+.v+.sv   Search libraries for missing modules\n"
                 "  --top <module> | --top-module <module>   Top module\n"
                 "  -I <dir> | +incdir+<dir>  -D <m[=v]> | +define+<m[=v]>  -U <m>\n"
                 "  -G <NAME=VAL> | -P<NAME=VAL> | -pvalue+<NAME=VAL>   Override a top-level integer parameter\n"
                 "  -f <file> | -F <file>     Read arguments from a file list\n"
                 "  --out <dir> | --Mdir <dir>  Output directory (Mdir enables Verilator-compatible output)\n"
                 "  -o <file>                 Header path (or executable path with --exe/--build)\n"
                 "  --class-name <n> | --prefix <n>   Model class name (default V<top>)\n"
                 "  --cc --exe --build        Verilator-style flow: write V<top>.h, then compile the given C++ sources\n"
                 "  --main | --binary        Generate a self-driven host or build it in --Mdir (default obj_dir)\n"
                 "  --vpi --public --trace --trace-fst\n"
                 "  --verilator-compat        Verilator identity and two-state 1ps/1ps fallback\n"
                 "  --sharptestbench          Also build the SharpTestBench native-host driver (implies --cc --exe --build --vpi, product \"Verilator (VeloSim)\")\n"
                 "  --version | -V\n"
                 "  --4state | --four-state    IEEE 1800 four-state (0/1/X/Z) model (slower; two-state is the default)\n"
                 "  --single-unit  --std <ver> | --language <ver>  --threads <N>  --print-stats\n"
                 "  --stats                   Write <class>__stats.txt beside the model (Verilator-compatible output)\n"
                 "  --print-lowering          Emit syntax and UHDM counts on stderr for qualification\n"
                 "  -CFLAGS <s> -LDFLAGS <s> -O0..-O3 -j <N>   (build step)\n"
                 "  --single-file             Compile the model as one file, for profiling (default: several at once)\n"
                 "  --cpu <native|portable|name>  Instructions the built model may use (default: VELOSIM_CPU, else native).\n"
                 "                            portable runs on any CPU of this kind; a name such as x86-64-v3 or apple-m1 goes to the C++ compiler\n"
                 "  --timing (default) runs delays and waits; --no-timing rejects them. Delays in loops, conditions and tasks need\n"
                 "                            the runtime files, so an option such as --cc or --verilator-compat, one thread and two states\n"
                 "  --calendar                Only delays whose order is known when the model is made; others are an error\n"
                 "  --timescale <unit/precision>  Two-state fallback for sources without a directive (default 1ns/1ps)\n"
                 "  --keep-unread             Generate logic whose result nothing reads, too\n"
                 "  -fno-inline               Emit two-state instance processes as non-inlined member calls\n"
                 "  --assert | --no-assert    Enable (default) or omit two-state assertions\n"
                 "  Verilator warning and x-assign options are accepted and ignored.\n";
}

// The C++ compiler option for the --cpu setting, with a leading space, or nothing when the setting has no equivalent.
std::optional<std::string> cpu_option(const std::string& cpu, bool is_cl) {
    if (cpu == "portable") return "";
#if defined(__aarch64__) || defined(_M_ARM64)
    // Here -march= takes only architectures, such as armv8.4-a, and -mcpu= the names of processors. Cl has no equivalent of native.
    if (is_cl) return cpu == "native" ? std::optional<std::string>("") : std::nullopt;
    const std::string option = cpu.rfind("armv", 0) == 0 ? " -march=" : " -mcpu=";
#else
    if (cpu == "native") return is_cl ? " /arch:AVX2" : " -march=native";
    const std::string option = " -march=";
#endif
    // The name becomes part of a shell command.
    if (cpu.empty() || !std::isalnum(static_cast<unsigned char>(cpu[0])) ||
        !std::all_of(cpu.begin(), cpu.end(), [](unsigned char c) { return std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '+'; }))
        return std::nullopt;
    if (!is_cl) return option + cpu;
    if (cpu == "x86-64" || cpu == "x86-64-v2") return "";
    if (cpu == "x86-64-v3") return " /arch:AVX2";
    if (cpu == "x86-64-v4") return " /arch:AVX512";
    return std::nullopt;
}

// ---- argument expansion (-f / -F file lists) ----
std::vector<std::string> split_args(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto first = line.find_first_not_of(" \t");
        if (first == std::string::npos || line[first] == '#') continue;
        const auto cm = line.find("//");
        if (cm != std::string::npos) line.erase(cm);
        std::string cur;
        bool in_q = false, have = false;
        for (char c : line) {
            if (c == '"') { in_q = !in_q; have = true; continue; }
            if (!in_q && (c == ' ' || c == '\t')) {
                if (have) { out.push_back(cur); cur.clear(); have = false; }
                continue;
            }
            cur += c;
            have = true;
        }
        if (have) out.push_back(cur);
    }
    return out;
}

bool expand_args(const std::vector<std::string>& in, std::vector<std::string>& out, int depth = 0) {
    if (depth > 16) { say(Level::error) << "error: file list nesting too deep\n"; return false; }
    for (size_t i = 0; i < in.size(); ++i) {
        const std::string& a = in[i];
        if (a == "-f" || a == "-F") {
            if (i + 1 >= in.size()) { say(Level::error) << "error: " << a << " requires a file\n"; return false; }
            const fs::path p = in[++i];
            std::ifstream f(p, std::ios::binary);
            if (!f) { say(Level::error) << "error: cannot read file list " << p.string() << "\n"; return false; }
            std::stringstream ss;
            ss << f.rdbuf();
            std::vector<std::string> sub = split_args(ss.str());
            if (a == "-F") {
                const fs::path base = p.has_parent_path() ? p.parent_path() : fs::path(".");
                bool want_path = false;
                for (auto& s : sub) {
                    if (s.empty()) continue;
                    if (s[0] == '-' || s[0] == '+') {
                        want_path = (s == "-I" || s == "-y" || s == "-v");
                        if (s.rfind("+incdir+", 0) == 0) { s = "+incdir+" + (base / s.substr(8)).string(); want_path = false; }
                        else if (s.rfind("-I", 0) == 0 && s.size() > 2) { s = "-I" + (base / s.substr(2)).string(); }
                        continue;
                    }
                    const bool is_file = want_path || s.find('.') != std::string::npos;
                    want_path = false;
                    if (is_file && !fs::path(s).is_absolute()) s = (base / s).string();
                }
            }
            std::vector<std::string> flat;
            if (!expand_args(sub, flat, depth + 1)) return false;
            out.insert(out.end(), flat.begin(), flat.end());
        } else {
            out.push_back(a);
        }
    }
    return true;
}

bool ends_with_any(const std::string& s, std::initializer_list<const char*> exts) {
    std::string l = s;
    std::transform(l.begin(), l.end(), l.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (const char* e : exts) {
        const std::string_view ev(e);
        if (l.size() >= ev.size() && l.compare(l.size() - ev.size(), ev.size(), ev) == 0) return true;
    }
    return false;
}

std::string find_in_path(const std::string& name) {
    const char* p = std::getenv("PATH");
    if (!p) return {};
#if defined(_WIN32)
    const char sep = ';';
    const std::vector<std::string> exts = {".exe", ".cmd", ".bat", ""};
#else
    const char sep = ':';
    const std::vector<std::string> exts = {""};
#endif
    std::string path = p;
    size_t pos = 0;
    while (pos <= path.size()) {
        size_t e = path.find(sep, pos);
        if (e == std::string::npos) e = path.size();
        const std::string dir = path.substr(pos, e - pos);
        if (!dir.empty())
            for (const auto& x : exts) {
                std::error_code ec;
                const fs::path cand = fs::path(dir) / (name + x);
                if (fs::is_regular_file(cand, ec)) return cand.string();
            }
        pos = e + 1;
    }
    return {};
}

std::string find_cxx() {
    if (const char* e = std::getenv("VELOSIM_CXX"); e && *e) return e;
    for (const char* n : {"clang++", "g++", "c++"}) {
        auto r = find_in_path(n);
        if (!r.empty()) return r;
    }
#if defined(_WIN32)
    const char* llvm = "C:\\Program Files\\LLVM\\bin\\clang++.exe";
    std::error_code ec;
    if (fs::exists(llvm, ec)) return llvm;
    auto cl = find_in_path("cl");
    if (!cl.empty()) return cl;
#endif
    return {};
}

// Adds an include guard. The compile step uses a second copy of the header, and sources beside this one find both.
std::string guarded(const std::string& header, const std::string& cls) {
    const std::string once = "#pragma once\n";
    const auto at = header.find(once);
    if (at == header.npos) return header;
    const std::string name = "VELOSIM_MODEL_" + cls;
    return header.substr(0, at + once.size()) + "#ifndef " + name + "\n#define " + name + "\n" + header.substr(at + once.size()) + "\n#endif\n";
}

// Splits options as a shell does. Nothing if they need a real shell.
std::optional<std::vector<std::string>> split_words(const std::string& text) {
#if defined(_WIN32)
    const std::string_view quotes = "\"", special = "%^&|<>";
#else
    const std::string_view quotes = "\"'", special = "$`\\&|;<>()*?[]{}~#\n";
#endif
    std::vector<std::string> out;
    std::string word;
    char quoted = 0;
    bool started = false;
    for (const char c : text) {
        if (quoted ? c == quoted : quotes.find(c) != quotes.npos) {
            quoted = quoted ? 0 : c;
            started = true;
        } else if (quoted != '\'' && special.find(c) != special.npos) {
            return std::nullopt;
        } else if (!quoted && (c == ' ' || c == '\t')) {
            if (started) out.push_back(std::move(word));
            word.clear();
            started = false;
        } else {
            word += c;
            started = true;
        }
    }
    if (quoted) return std::nullopt;
    if (started) out.push_back(std::move(word));
    return out;
}

std::string quote(const std::string& s) { return "\"" + s + "\""; }

void write_text(const fs::path& p, const std::string& text) {
    std::ofstream os(p, std::ios::binary | std::ios::trunc);
    if (!os) throw std::runtime_error("cannot write " + p.string());
    os << text;
    os.close();
    if (!os) throw std::runtime_error("incomplete write " + p.string());
}

// Reserve a fresh sibling directory on the destination filesystem. A
// successful subprocess exit alone cannot establish a fresh executable.
struct BuildOutput {
    fs::path directory, file;

    bool reserve(const fs::path& destination) {
        const auto name = destination.filename();
        if (name.empty() || name == "." || name == "..") return false;
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        for (unsigned attempt = 0; attempt < 16; ++attempt) {
            const auto candidate = destination.parent_path() /
                (".velosim-" + std::to_string(stamp) + "-" + std::to_string(attempt));
            std::error_code ec;
            if (fs::create_directory(candidate, ec)) {
                directory = candidate;
                file = directory / name;
                return true;
            }
            if (ec) break;
        }
        return false;
    }
    ~BuildOutput() {
        if (directory.empty()) return;
        std::error_code ignored;
        // Windows linkers also leave an import library beside the executable.
        fs::remove_all(directory, ignored);
    }
};

// Index declarations with VFE's preprocessed syntax, never by scanning raw
// HDL. Explicit -v files may contain unrelated modules and arbitrary names.
using Names = std::unordered_set<std::string>;
Names library_names(const SyntaxTree& tree) {
    Names names;
    if (tree.root().kind != SyntaxKind::CompilationUnit) return names;
    for (auto* member : static_cast<const CompilationUnitSyntax&>(tree.root()).members) {
        if (member->kind == SyntaxKind::ModuleDeclaration || member->kind == SyntaxKind::InterfaceDeclaration ||
            member->kind == SyntaxKind::ProgramDeclaration || member->kind == SyntaxKind::PackageDeclaration) {
            const auto* decl = static_cast<const ModuleDeclarationSyntax*>(member);
            names.emplace(decl->header->name.value_text());
        }
    }
    return names;
}

struct LibraryDeck {
    struct Entry { bool directory; fs::path path; };
    std::vector<Entry> entries;
    std::vector<std::string> extensions;

    bool add_extensions(std::string_view list) {
        for (;;) {
            const auto end = list.find('+');
            const auto ext = list.substr(0, end);
            if (ext.size() < 2 || ext.front() != '.' || ext.find_first_of("/\\:") != ext.npos) return false;
            extensions.emplace_back(ext);
            if (end == list.npos) return true;
            list.remove_prefix(end + 1);
        }
    }

    // Only expand missing instance types reported by the actual elaborator.
    // This respects generate choices and parameter overrides. A changed VFE
    // diagnostic fails closed, since we always keep the final error list.
    bool resolve(std::vector<SyntaxTree>& trees, const ParseOptions& options,
                 const std::vector<std::string>& incs, ElaborationOptions eo, ElaborationResult& result) {
        if (entries.empty()) return true;
        if (extensions.empty()) extensions = {".v", ".sv"};
        struct Unit { SyntaxTree tree; Names names; };
        std::unordered_map<std::string, Unit> units;
        auto read = [&](const fs::path& path) -> Unit* {
            const auto key = path.lexically_normal().string();
            if (auto it = units.find(key); it != units.end()) return &it->second;
            auto sm = std::make_shared<SourceManager>();
            for (const auto& d : incs) sm->add_user_directory(d);
            auto tree = SyntaxTree::from_file(path.string(), sm, options);
            if (!tree) { say(Level::error) << "error: cannot read library " << path << "\n"; return nullptr; }
            if (!tree->diagnostics().empty()) say(Level::error) << tree->format_diagnostics();
            if (tree->diagnostics().has_errors()) return nullptr;
            auto names = library_names(*tree);
            return &units.emplace(key, Unit{std::move(*tree), std::move(names)}).first->second;
        };
        for (const auto& e : entries) if (!e.directory && !read(e.path)) return false;
        if (result.ok()) return true;
        // Freeze the original unique root before loading any library. Never
        // guess between multiple user roots, or promote an unused helper.
        if (eo.top_module.empty()) {
            const auto designs = result.database.designs();
            if (designs.empty()) return true;
            const auto roots = designs.front()->get_field_list("TopModules");
            if (roots.size() != 1) return true;
            eo.top_module = roots.front()->name();
        }
        Names known;
        for (const auto& tree : trees) known.merge(library_names(tree));
        while (!result.ok()) {
            const auto before = trees.size();
            const std::string prefix = "unknown module '";
            for (const auto& error : result.errors) {
                if (!error.starts_with(prefix) || !error.ends_with("'")) continue;
                const auto name = error.substr(prefix.size(), error.size() - prefix.size() - 1);
                if (name.empty() || known.contains(name) || name.find_first_not_of(
                    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_$") != name.npos) continue;
                for (const auto& entry : entries) {
                    auto path = entry.path;
                    if (entry.directory) {
                        std::error_code ec;
                        for (const auto& ext : extensions) {
                            auto candidate = entry.path / (name + ext);
                            if (fs::is_regular_file(candidate, ec)) { path = candidate; break; }
                        }
                        if (path == entry.path) continue;
                    }
                    auto* unit = read(path);
                    if (!unit) return false;
                    if (!unit->names.contains(name)) {
                        if (!entry.directory) continue;
                        say(Level::error) << "error: library " << path << " does not define " << name << "\n";
                        return false;
                    }
                    for (const auto& def : unit->names) {
                        if (!known.insert(def).second) {
                            say(Level::error) << "error: duplicate library definition " << def << " in " << path << "\n";
                            return false;
                        }
                    }
                    trees.push_back(std::move(unit->tree));
                    break;
                }
            }
            if (trees.size() == before) break;
            // Appending trees can invalidate every old pointer.
            std::vector<const SyntaxTree*> ptrs;
            for (const auto& tree : trees) ptrs.push_back(&tree);
            result = UhdmElaborator::elaborate(ptrs, eo);
        }
        return true;
    }
};

int run(int argc, char** argv) {
    std::vector<std::string> raw;
    for (int i = 1; i < argc; ++i) raw.emplace_back(argv[i]);
    std::vector<std::string> args;
    if (!expand_args(raw, args)) return 2;

    LibraryDeck libraries;
    std::vector<std::string> hdl_files, cpp_files, incs, defs, undefs;
    std::unordered_map<std::string, int64_t> params;
    std::string top, out_dir, out_opt, class_name, cflags, ldflags, mdir;
    bool profile_lowering = false;
    bool single_unit = false, stb = false, four_state = false, stats = false, stats_file = false, cc = false, exe = false, build = false, vpi = false, trace = false, vcompat_flag = false;
    bool allow_delays = true;
    bool calendar = false; // Only delays that the generator can put in order
    bool inline_processes = true;
    bool keep_unread = false;
    bool generated_main = false;
    bool assertions = true;
    bool autoflush = false;
    bool reference_time = false;
    std::optional<vfe::numeric::TimeScale> fallback_scale;
    uint32_t threads = 1;
    int opt_level = 2;
    const char* cpu_env = std::getenv("VELOSIM_CPU");
    velosim::compiler::BuildOptions build_options;
    std::string cpu = cpu_env && *cpu_env ? cpu_env : "native";
    LanguageVersion lang = LanguageVersion::V1800_2017;
    auto need = [&](size_t& i, const char* opt) -> std::string {
        if (++i >= args.size()) {
            say(Level::error) << "error: " << opt << " requires an argument\n";
            std::exit(2);
        }
        return args[i];
    };
    auto set_threads = [&](const std::string& v) { threads = static_cast<uint32_t>(std::max(1, std::atoi(v.c_str()))); };
    auto add_define = [&](const std::string& d) { defs.push_back(d); };
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        auto val_of = [&](const char* prefix) { return a.substr(std::string_view(prefix).size()); };
        if (a == "-h" || a == "--help") { usage(); return 0; }
        else if (a == "--version" || a == "-V") { std::cout << "VeloSim velosim_cc 1.0 (Verilator-compatible)\n"; return 0; }
        else if (a == "--sharptestbench" || a == "--stb-main") { stb = true; cc = exe = build = vpi = vcompat_flag = true; }
        else if (a == "--top" || a == "--top-module") top = need(i, a.c_str());
        else if (a.rfind("--top=", 0) == 0) top = val_of("--top=");
        else if (a.rfind("--top-module=", 0) == 0) top = val_of("--top-module=");
        else if (a == "-I") incs.push_back(need(i, "-I"));
        else if (a.rfind("+incdir+", 0) == 0) {
            std::string rest = a.substr(8);
            size_t p = 0;
            while (p <= rest.size()) { size_t e = rest.find('+', p); if (e == std::string::npos) e = rest.size(); if (e > p) incs.push_back(rest.substr(p, e - p)); p = e + 1; }
        }
        else if (a.rfind("-I", 0) == 0) incs.push_back(a.substr(2));
        else if (a.rfind("+define+", 0) == 0) {
            std::string rest = a.substr(8);
            size_t p = 0;
            while (p <= rest.size()) { size_t e = rest.find('+', p); if (e == std::string::npos) e = rest.size(); if (e > p) add_define(rest.substr(p, e - p)); p = e + 1; }
        }
        else if (a == "-D") add_define(need(i, "-D"));
        else if (a.rfind("-D", 0) == 0) add_define(a.substr(2));
        else if (a == "-U") undefs.push_back(need(i, "-U"));
        else if (a.rfind("-U", 0) == 0) undefs.push_back(a.substr(2));
        else if (a == "-G" || a == "--param" || a == "-P" || a == "-pvalue") {
            if (!parse_param(need(i, a.c_str()), params)) { say(Level::error) << "error: expected NAME=VAL\n"; return 2; }
        } else if (a.rfind("--param=", 0) == 0) {
            if (!parse_param(val_of("--param="), params)) { say(Level::error) << "error: expected NAME=VAL\n"; return 2; }
        } else if (a.rfind("-pvalue+", 0) == 0) {
            if (!parse_param(val_of("-pvalue+"), params)) { say(Level::error) << "error: expected NAME=VAL\n"; return 2; }
        } else if (a.rfind("-G", 0) == 0 || a.rfind("-P", 0) == 0) {
            if (!parse_param(a.substr(2), params)) { say(Level::error) << "error: expected NAME=VAL\n"; return 2; }
        }
        else if (a == "--out") out_dir = need(i, "--out");
        else if (a.rfind("--out=", 0) == 0) out_dir = val_of("--out=");
        else if (a == "--Mdir") mdir = need(i, "--Mdir");
        else if (a.rfind("--Mdir=", 0) == 0) mdir = val_of("--Mdir=");
        else if (a == "-o" || a == "--header") out_opt = need(i, "-o");
        else if (a == "--class-name" || a == "--prefix") class_name = need(i, a.c_str());
        else if (a.rfind("--prefix=", 0) == 0) class_name = val_of("--prefix=");
        else if (a == "--single-unit") single_unit = true;
        else if (a == "--no-skip-identical" || a == "--skip-identical") {}
        else if (a == "--print-stats") stats = true;
        else if (a == "--stats") stats_file = true;
        else if (a == "--print-lowering") profile_lowering = true;
        else if (a == "--threads") set_threads(need(i, "--threads"));
        else if (a.rfind("--threads=", 0) == 0) set_threads(val_of("--threads="));
        else if (a == "--cc") cc = true;
        else if (a == "--main" || a == "--binary") {
            generated_main = cc = true;
            if (a == "--binary") exe = build = true;
        }
        else if (a == "--exe") exe = true;
        else if (a == "--build") build = true;
        else if (a == "--vpi") vpi = true;
        else if (a == "--public" || a == "--public-flat-rw" || a == "--public-flat" || a == "--sv") {}
        else if (a == "--trace" || a == "--trace-vcd") trace = true;
        else if (a == "--trace-fst") trace = true;
        else if (a == "--verilator-compat") vcompat_flag = reference_time = true;
        else if (a == "--4state" || a == "--four-state") four_state = true;
        else if (a == "-CFLAGS" || a == "--CFLAGS") cflags += " " + need(i, a.c_str());
        else if (a == "-LDFLAGS" || a == "--LDFLAGS") ldflags += " " + need(i, a.c_str());
        else if (a == "-LDLIBS" || a == "--LDLIBS") ldflags += " " + need(i, a.c_str());
        else if (a == "-j" || a == "--build-jobs") build_options.jobs = static_cast<unsigned>(std::strtoul(need(i, a.c_str()).c_str(), nullptr, 10));
        else if (a == "--single-file") build_options.single_file = true;
        else if (a == "--cpu") cpu = need(i, "--cpu");
        else if (a.rfind("--cpu=", 0) == 0) cpu = val_of("--cpu=");
        else if (a == "-O0" || a == "-O1" || a == "-O2" || a == "-O3") opt_level = a[2] - '0';
        else if (a == "--std" || a == "--language") {
            const std::string v = need(i, a.c_str());
            auto lv = LexerFacts::parse_language_version(v);
            if (lv) lang = *lv;
            else if (a == "--std") { say(Level::error) << "error: unsupported --std\n"; return 2; }
        }
        else if (a == "--timescale" || a.starts_with("--timescale=")) {
            fallback_scale = parse_timescale(a == "--timescale" ? need(i, "--timescale") : val_of("--timescale="));
            if (!fallback_scale) {
                say(Level::error) << "error: invalid --timescale, expected unit/precision such as 1ns/1ps\n";
                return 2;
            }
        }
        else if (a == "--timescale-override" || a.starts_with("--timescale-override=")) {
            say(Level::error) << "VSIM_UNSUPPORTED " << a << " use a source timescale directive\n";
            return 2;
        }
        else if (a == "--x-assign" || a == "--x-initial" || a == "--x-initial-edge" ||
                 a == "--max-num-width" || a == "--converge-limit" || a == "--unroll-count" || a == "--unroll-stmts" ||
                 a == "--exe-name" || a == "--error-limit" || a == "--output-split" || a == "--output-split-cfuncs") need(i, a.c_str());
        else if (a == "-y" || a == "-v") libraries.entries.push_back({a == "-y", need(i, a.c_str())});
        else if (a.starts_with("+libext+")) {
            if (!libraries.add_extensions(a.substr(8))) {
                say(Level::error) << "error: invalid library extension " << a << "\n";
                return 2;
            }
        }
        // Lookup always rescans. Specify timing checks are not modeled.
        else if (a == "+librescan" || a == "+notimingchecks") {}
        else if (a == "--keep-unread") keep_unread = true;
        else if (a == "-fno-inline" || a == "--fno-inline") inline_processes = false;
        else if (a == "--timing" || a == "--no-timing") allow_delays = a == "--timing";
        else if (a == "--calendar") calendar = true;
        else if (a == "--assert" || a == "--no-assert") assertions = a == "--assert";
        else if (a == "--autoflush") autoflush = true;
        else if (a == "--coverage" ||
                 a == "--no-std" || a == "--lint-only" || a == "--no-skip") {}
        else if (a.size() > 1 && a[0] == '-' && (a[1] == 'W' || a.rfind("--W", 0) == 0)) {}
        else if (a.size() > 1 && a[0] == '-') { say(Level::warning) << "velosim_cc: ignoring unsupported option " << a << "\n"; }
        else if (ends_with_any(a, {".cpp", ".cc", ".cxx", ".c"})) cpp_files.push_back(a);
        else if (ends_with_any(a, {".sv", ".v", ".svh", ".vh", ".vlib"})) hdl_files.push_back(a);
        else if (ends_with_any(a, {".vlt", ".h", ".hpp"})) {}
        else hdl_files.push_back(a);
    }
    if (hdl_files.empty()) {
        usage();
        return 2;
    }
    const bool compat = cc || exe || build || vpi || trace || vcompat_flag || four_state || !mdir.empty();
    if (!mdir.empty()) out_dir = mdir;
    if (generated_main && stb) {
        say(Level::error) << "error: generated main conflicts with SharpTestBench main\n";
        return 2;
    }
    if (generated_main && out_dir.empty()) out_dir = "obj_dir";
    std::string header_out, exe_out;
    if (!out_opt.empty()) {
        if (exe || build) exe_out = out_opt;
        else header_out = out_opt;
    }

    using clk = std::chrono::steady_clock;
    auto ms = [](clk::time_point a, clk::time_point b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
    auto t0 = clk::now();

    ParseOptions options = ParseOptions::with_language_version(lang);
    options.preprocessor.predefines = defs;
    options.preprocessor.undefines = undefs;
    std::vector<SyntaxTree> trees;
    bool errors = false;
    const std::vector<std::string>& files = hdl_files;
    if (single_unit && files.size() > 1) {
        auto sm = std::make_shared<SourceManager>();
        for (const auto& d : incs) sm->add_user_directory(d);
        std::vector<SourceBuffer> bufs;
        for (const auto& f : files) {
            auto b = sm->read_source(f);
            if (!b) { say(Level::error) << "error: " << f << ": could not read file\n"; return 1; }
            bufs.push_back(*b);
        }
        SyntaxTree t = SyntaxTree::from_buffers(bufs, sm, options);
        if (!t.diagnostics().empty()) say(Level::error) << t.format_diagnostics();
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
                    // A new thread has little stack, on macOS 512 KB.
                    Parsed parsed;
                    velosim::compiler::on_deep_stack([&] { parsed.tree = SyntaxTree::from_file(files[k], sm, options); });
                    return parsed;
                }));
            }
            for (size_t k = 0; k < jobs.size(); ++k) done[base + k] = jobs[k].get();
        }
        for (size_t k = 0; k < files.size(); ++k) {
            auto& t = done[k].tree;
            if (!t) { say(Level::error) << "error: " << files[k] << ": could not read file\n"; return 1; }
            if (!t->diagnostics().empty()) say(Level::error) << t->format_diagnostics();
            errors = errors || t->diagnostics().has_errors();
            trees.push_back(std::move(*t));
        }
    }
    if (profile_lowering) lowering_profile::syntax(trees,errors);
    if (errors) return 1;
    auto t1 = clk::now();

    std::vector<const SyntaxTree*> ptrs;
    for (const auto& t : trees) ptrs.push_back(&t);
    ElaborationOptions eo;
    eo.top_module = top;
    eo.param_overrides = params;
    eo.checked_multidim_indices = true;
    auto elab = UhdmElaborator::elaborate(ptrs, eo);
    if (!libraries.resolve(trees, options, incs, eo, elab)) return 1;
    for (const auto& e : elab.errors) say(Level::error) << "elaboration error: " << e << "\n";
    if (!elab.ok()) return 1;
    if (profile_lowering) lowering_profile::graph(elab.database);
    // The native model represents one root. Silently emitting TopModules[0]
    // can run a different testbench and discard another root's assertions.
    if (top.empty()) {
        const auto designs = elab.database.designs();
        if (!designs.empty()) {
            const auto roots = designs.front()->get_field_list("TopModules");
            if (roots.size() > 1) {
                say report(Level::error);
                report << "VSIM_AMBIGUOUS_TOP: specify --top to choose one of";
                for (const auto* root : roots) report << " " << root->name();
                report << "\n";
                return 1;
            }
        }
    }
    auto t2 = clk::now();

    velosim::compiler::EmitOptions eopt;
    eopt.class_name = class_name.empty() && !top.empty() ? "V" + top : class_name;
    eopt.threads = threads;
    eopt.verilator_compat = compat;
    eopt.enable_coroutines = compat && !calendar;
    eopt.emit_vpi = vpi;
    eopt.four_state = four_state;
    eopt.require_executable_timing = true;
    eopt.allow_delays = allow_delays;
    eopt.inline_processes = inline_processes;
    eopt.keep_unread = keep_unread;
    eopt.assertions = assertions;
    if (!assertions && four_state) {
        say(Level::error) << "VSIM_UNSUPPORTED --no-assert with four-state emission\n";
        return 2;
    }
    // The parser records the preprocessor default separately from explicit
    // module declarations. Do not guess a conversion across conflicting units.
    if (four_state && fallback_scale) {
        say(Level::error) << "VSIM_UNSUPPORTED --timescale with four-state emission\n";
        return 2;
    }
    // Selecting an API or the STB product identity alone does not change
    // the simulation clock. Only explicit compatibility requests do so.
    if (reference_time && !four_state && !fallback_scale)
        fallback_scale = parse_timescale("1ps/1ps");
    const auto effective_scale = [&](const auto& tree) {
        const auto& declared = tree.metadata().default_time_scale;
        return declared ? declared : fallback_scale;
    };
    for (const auto& tree : trees) {
        const auto scale = effective_scale(tree);
        if (scale != effective_scale(trees.front())) eopt.uniform_timescale = false;
        if (scale) {
            eopt.time_unit_exponent = exponent(scale->base);
            eopt.time_precision_exponent = exponent(scale->precision);
        }
    }
    eopt.emit_trace = trace;
    eopt.autoflush = autoflush;
    if (generated_main) eopt.scope_root.clear();
    if (vcompat_flag) eopt.vpi_product = "Verilator (VeloSim)";
    auto r = velosim::compiler::emit_cpp26_model(elab.database, eopt);
    for (const auto& e : r.errors) say(Level::error) << "codegen error: " << e << "\n";
    if (!r.ok()) {
        if ((!compat || threads != 1) && !four_state && !calendar) {
            eopt.verilator_compat = eopt.enable_coroutines = true;
            eopt.threads = 1;
            if (velosim::compiler::emit_cpp26_model(elab.database, eopt).ok())
                say(Level::error) << "velosim_cc: note: this design works with " << (compat ? "" : "--verilator-compat") << (!compat && threads != 1 ? " and " : "")
                                  << (threads != 1 ? "--threads 1" : "") << "\n";
        }
        return 1;
    }
    auto t3 = clk::now();

    std::string result_path;
    std::string include_dir;
    if (stb) {
        // The SharpTestBench driver is compiled together with the model; it expects the Verilator-style "Vtop" class.
        if (r.class_name != "Vtop") say(Level::info) << "velosim_cc: note: --sharptestbench expects --prefix Vtop (class is " << r.class_name << ")\n";
    }
    say(Level::warning) << velosim::compiler::loop_warnings(r);
    try {
        if (compat) {
            fs::path dir = out_dir.empty() ? fs::path(".") : fs::path(out_dir);
            if (!header_out.empty()) dir = fs::path(header_out).has_parent_path() ? fs::path(header_out).parent_path() : fs::path(".");
            fs::create_directories(dir);
            include_dir = dir.string();
            const std::string cls = r.class_name;
            write_text(dir / (cls + ".h"), guarded(r.header_source, cls));
            if (stats_file) write_text(dir / (cls + "__stats.txt"), velosim::compiler::stats_report(r));
            write_text(dir / (cls + ".hpp"), "#pragma once\n#include \"" + cls + ".h\"\n");
            write_text(dir / "velosim_log.hpp", std::string(reinterpret_cast<const char*>(kLogHpp), sizeof(kLogHpp) - 1));
            write_text(dir / "velosim_files.hpp", std::string(reinterpret_cast<const char*>(kFilesHpp), sizeof(kFilesHpp) - 1));
            write_text(dir / "velosim_railway.hpp", std::string(reinterpret_cast<const char*>(kRailwayHpp), sizeof(kRailwayHpp) - 1));
            write_text(dir / "velosim_verilated.hpp", std::string(reinterpret_cast<const char*>(kRuntimeHpp), sizeof(kRuntimeHpp) - 1));
            write_text(dir / "velosim_simd.hpp", std::string(reinterpret_cast<const char*>(kSimdHpp), sizeof(kSimdHpp) - 1)); // Included by the runtime header.
            if (four_state) write_text(dir / "velosim_lv.hpp", std::string(reinterpret_cast<const char*>(kLvHpp), sizeof(kLvHpp) - 1));
            if (r.header_source.find("#include \"velosim_solver.hpp\"") != std::string::npos)
                write_text(dir / "velosim_solver.hpp", std::string(reinterpret_cast<const char*>(kSolverHpp), sizeof(kSolverHpp) - 1));
            write_text(dir / "velosim_vpi_decls.h", std::string(reinterpret_cast<const char*>(kVpiDeclsH), sizeof(kVpiDeclsH) - 1));
            write_text(dir / "velosim_vpi_objects.hpp", std::string(reinterpret_cast<const char*>(kVpiObjectsHpp), sizeof(kVpiObjectsHpp) - 1));
            write_text(dir / "svdpi.h", std::string(reinterpret_cast<const char*>(kSvdpiH), sizeof(kSvdpiH) - 1)); // Included by the runtime header.
            for (const char* shim : {"verilated.h", "verilated_vpi.h", "verilated_vcd_c.h", "verilated_fst_c.h", "verilated_threads.h"})
                write_text(dir / shim, "#pragma once\n#include \"velosim_verilated.hpp\"\n");
            // vpi_user.h / sv_vpi_user.h are declaration-only, like a real simulator install, so a separate host library can include them.
            for (const char* shim : {"vpi_user.h", "sv_vpi_user.h"})
                write_text(dir / shim, "#pragma once\n#include \"velosim_vpi_decls.h\"\n");
            if (generated_main) {
                // No artificial clocks. Advance only to a deadline published
                // by the model and always finalize after normal termination.
                const auto path = dir / (cls + "__main.cpp");
                write_text(path, "#include \"" + cls + ".h\"\n"
                    "int main(int argc, char** argv) {\n"
                    "  VerilatedContext context;\n"
                    "  context.commandArgs(argc, argv);\n"
                    "  " + cls + " model(&context, \"\");\n"
                    + (trace ? "  VerilatedVcdC trace;\n  model.trace(&trace);\n" : "") +
                    "  for (;;) {\n"
                    "    if (!context.gotFinish()) model.eval();\n"
                    + (trace ?
                    "    if (const char* path = context.dumpPath()) {\n"
                    "      if (!trace.isOpen()) trace.open(path);\n"
                    "      if (!trace.isOpen()) { vsim_log::error(\"%s: %s\\n\", path, std::strerror(errno)); context.recordError(); break; }\n"
                    "      trace.dump(context.time());\n"
                    "    }\n" : "") +
                    "    if (context.gotFinish() || !model.eventsPending()) break;\n"
                    "    const auto next = model.nextTimeSlot();\n"
                    "    if (next <= context.time()) { vsim_log::message(vsim_log::Level::error, \"VSIM_INVALID_DEADLINE\\n\"); return 2; }\n"
                    "    context.time(next);\n"
                    "  }\n"
                    "  model.final();\n"
                    + (trace ? "  if (!trace.closeChecked()) { vsim_log::message(vsim_log::Level::error, \"VSIM_TRACE_WRITE_FAILED\\n\"); context.recordError(); }\n" : "") +
                    "  return (model._aborted || context.gotError()) ? 1 : 0;\n"
                    "}\n");
                cpp_files.push_back(path.string());
            }
            if (stb) {
                write_text(dir / "velosim_stb_main.cpp", std::string(reinterpret_cast<const char*>(kStbMainCpp), sizeof(kStbMainCpp) - 1));
                cpp_files.push_back((dir / "velosim_stb_main.cpp").string());
            }
            result_path = (dir / (cls + ".h")).string();
        } else {
            fs::path path = header_out.empty() ? fs::path(out_dir.empty() ? "." : out_dir) / (r.class_name + ".hpp") : fs::path(header_out);
            if (path.has_parent_path()) fs::create_directories(path.parent_path());
            write_text(path, r.header_source);
            result_path = path.string();
        }
    } catch (const std::exception& e) {
        say(Level::error) << "error: " << e.what() << "\n";
        return 1;
    }
    auto t4 = clk::now();
    if (stats) {
        const auto& s = r.stats;
        say(Level::info) << "velosim_cc: parse " << ms(t0, t1) << " ms, elaborate " << ms(t1, t2) << " ms, codegen " << ms(t2, t3) << " ms, write "
                  << ms(t3, t4) << " ms\n"
                  << "  class=" << r.class_name << " modules=" << s.modules << " ports=" << s.ports << " signals=" << s.signals
                  << " arrays=" << s.arrays << " functions=" << s.functions << " cont_assigns=" << s.cont_assigns
                  << " comb_procs=" << s.comb_procs << " seq_procs=" << s.seq_procs << " bindings=" << s.bindings
                  << " static_items=" << s.static_items << " wide_signals=" << s.wide_signals << " partitions=" << s.partitions
                  << " worker_threads=" << s.worker_threads << " comb_cyclic=" << (s.comb_cyclic ? "yes" : "no") << "\n";
    }

    if (exe || build) {
        if (cpp_files.empty()) {
            say(Level::error) << "error: --exe/--build requires at least one C++ source (your main)\n";
            return 2;
        }
        const std::string cxx = find_cxx();
        if (cxx.empty()) {
            say(Level::error) << "error: no C++ compiler found (set VELOSIM_CXX or put clang++/g++/cl on PATH)\n";
            return 1;
        }
#if defined(_WIN32)
        const std::string exe_ext = ".exe";
#else
        const std::string exe_ext;
#endif
        if (exe_out.empty()) exe_out = (fs::path(include_dir) / (r.class_name + exe_ext)).string();
        BuildOutput staged;
        if (!staged.reserve(exe_out)) {
            say(Level::error) << "VSIM_BUILD_OUTPUT cannot stage executable for " << exe_out << "\n";
            return 1;
        }
        const bool is_cl = [&] { std::string l = fs::path(cxx).stem().string(); std::transform(l.begin(), l.end(), l.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); }); return l == "cl"; }();
        const auto cpu_flag = cpu_option(cpu, is_cl);
        if (!cpu_flag) {
            say(Level::error) << "error: unsupported --cpu '" << cpu << "' (use native, portable or a CPU name the C++ compiler knows)\n";
            return 2;
        }
        std::string cmd = quote(cxx);
        if (is_cl) {
            cmd += " /nologo /std:c++latest /O" + std::string(opt_level == 0 ? "d" : "2") + " /EHsc" + *cpu_flag + " /w";
            if (trace) cmd += " /DVM_TRACE=1";
            cmd += " /I" + quote(include_dir);
            for (const auto& s : cpp_files) cmd += " " + quote(s);
            cmd += " /Fe:" + quote(staged.file.string()) + " /Fo:" + quote(include_dir + "/");
            cmd += cflags + ldflags;
        } else {
            cmd += " -std=c++26 -O" + std::to_string(opt_level) + *cpu_flag + " -w";
            if (trace) cmd += " -DVM_TRACE=1";
#if !defined(_WIN32)
            cmd += " -pthread";
#endif
            cmd += " -I" + quote(include_dir);
            for (const auto& s : cpp_files) cmd += " " + quote(s);
            cmd += " -o " + quote(staged.file.string()) + cflags + ldflags;
        }
        say(Level::info) << "velosim_cc: building " << exe_out << "\n";
#if defined(_WIN32)
        cmd = "\"" + cmd + "\"";
#endif
        const auto more = split_words(*cpu_flag + cflags + ldflags);
        int rc = 0;
        if (is_cl || !more) {
            rc = std::system(cmd.c_str());
        } else {
            std::vector<std::string> args{cxx, "-std=c++26", "-O" + std::to_string(opt_level), "-w"};
            if (trace) args.push_back("-DVM_TRACE=1");
#if !defined(_WIN32)
            args.push_back("-pthread");
#endif
            args.push_back("-I" + include_dir);
            args.insert(args.end(), cpp_files.begin(), cpp_files.end());
            args.insert(args.end(), {"-o", staged.file.string()});
            args.insert(args.end(), more->begin(), more->end());
            build_options.model = result_path;
            rc = velosim::compiler::build_model(args, build_options);
        }
        if (rc != 0) { say(Level::error) << "error: C++ build failed (exit " << rc << "). Models are C++26: use Clang 19 or GCC 14, or newer\n"; return 1; }
        std::error_code ec;
        if (!fs::is_regular_file(fs::symlink_status(staged.file, ec)) || ec ||
            fs::file_size(staged.file, ec) == 0 || ec) {
            say(Level::error) << "VSIM_BUILD_OUTPUT no fresh executable for " << exe_out << "\n";
            return 1;
        }
        fs::rename(staged.file, exe_out, ec);
        if (ec) {
            say(Level::error) << "VSIM_BUILD_OUTPUT cannot publish " << exe_out << ": " << ec.message() << "\n";
            return 1;
        }
        std::cout << exe_out << "\n";
        return 0;
    }
    std::cout << result_path << "\n";
    return 0;
}

} // namespace

// The parser, the elaborator and the code generator are recursive.
int main(int argc, char** argv) {
    int code = 1;
    velosim::compiler::on_deep_stack([&] { code = run(argc, argv); });
    return code;
}
