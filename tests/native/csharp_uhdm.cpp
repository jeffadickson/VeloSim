// Qualification adapter for externally produced packed VFE graphs.
// No source parser or elaborator fallback is linked into the call path.
#include "cpp_codegen.hpp"
#include "deep_stack.hpp"
#include "generator_cache.hpp"
#include "stats_report.hpp"
#include "velosim_log.hpp"
#include "vfe/uhdm/uhdm_graph.hpp"
#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using vsim_log::Level;
using vsim_log::say;

namespace {

std::optional<int> parse_time_token(std::string_view token) {
    int mag_exp = -1;
    std::string_view unit;
    if (token.starts_with("100")) { mag_exp = 2; unit = token.substr(3); }
    else if (token.starts_with("10")) { mag_exp = 1; unit = token.substr(2); }
    else if (token.starts_with("1")) { mag_exp = 0; unit = token.substr(1); }
    else return std::nullopt;
    int unit_exp = 0;
    if (unit == "s") unit_exp = 0;
    else if (unit == "ms") unit_exp = -3;
    else if (unit == "us") unit_exp = -6;
    else if (unit == "ns") unit_exp = -9;
    else if (unit == "ps") unit_exp = -12;
    else if (unit == "fs") unit_exp = -15;
    else return std::nullopt;
    return unit_exp + mag_exp;
}

bool parse_timescale_arg(std::string_view spec, int& unit_exp, int& prec_exp) {
    const auto slash = spec.find('/');
    if (slash == std::string_view::npos) return false;
    auto u = parse_time_token(spec.substr(0, slash));
    auto p = parse_time_token(spec.substr(slash + 1));
    if (!u || !p || *p > *u) return false;
    unit_exp = *u;
    prec_exp = *p;
    return true;
}

int usage() {
    say(Level::info) << "usage: velosim_csharp_uhdm graph.uhdm fresh-output.h "
                 "[--no-inline prefix existing-class-dir] [--public-flat-rw] [--four-state] "
                 "[--split-initial basename existing-dir] [--trace] [--no-timing] [--timescale spec] "
                 "[--timescale-override spec] [--no-assert-case] [--no-fold-wires] [--skip-clocked] [--share-code characters] [--learn-groups] [--groups file] [--random-groups number] [--x-assign mode] [--x-initial mode] [--autoflush] [--settle-reads] [--early-disable-iff] [--self-driven] "
                 "[--gpu-test file] [--gpu-clock names] [--gpu-reset names] [--gpu-seed names] [--gpu-fail names] [--gpu-count name] [--gpu-keep names] [--systemc class file] [--pins-bv width] [--pins-sc-uint] [--pins-sc-uint-bool] [--pins-sc-biguint] [--pins-uint8] "
                 "[--vpi product] [--metacomments file] [--vpi-rules file] [--public-depth levels] [--public-params] [--public-ignore] "
                 "[--savable] [--save-state] [--root-access] [--model-name name] [--stats file] [--make-json file] "
                 "[--coverage-{line,toggle,user,expr,fsm,underscore}] [--trace-coverage] [--coverage-keep-modules] "
                 "[--coverage-expr-max n] [--coverage-max-width n] [--coverage-rules file.vlt]\n";
    return 2;
}

std::string unescape(std::string_view s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 == s.size()) { o += s[i]; continue; }
        const char c = s[++i];
        o += c == 't' ? '\t' : c == 'n' ? '\n' : c == 'r' ? '\r' : c;
    }
    return o;
}

std::optional<velosim::compiler::VpiMark::Kind> mark_kind(std::string_view s) {
    using Kind = velosim::compiler::VpiMark::Kind;
    if (s == "flat_rw") return Kind::FlatRw;
    if (s == "flat_rd") return Kind::FlatRd;
    if (s == "forceable") return Kind::Forceable;
    if (s == "module") return Kind::Module;
    return std::nullopt;
}

// One tab-separated record per line. Files differ only in their records.
//   metacomments (written by vfe-cs):  mark kind file line column name | block kind text
//   rules (from a Verilator control file):  rule kind module name
bool read_vpi_records(const std::string& path, velosim::compiler::EmitOptions& opts) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    const auto number = [](const std::string& s, uint32_t& v) {
        const auto r = std::from_chars(s.data(), s.data() + s.size(), v);
        return r.ec == std::errc{} && r.ptr == s.data() + s.size();
    };
    for (std::string line; std::getline(in, line);) {
        std::vector<std::string> f;
        for (size_t at = 0;;) {
            const auto tab = line.find('\t', at);
            f.push_back(unescape(std::string_view(line).substr(at, tab == std::string::npos ? tab : tab - at)));
            if (tab == std::string::npos) break;
            at = tab + 1;
        }
        if (f[0] == "vfe-metacomments") {
            if (f.size() != 2 || f[1] != "1") return false;
        } else if (f[0] == "mark" && f.size() == 6) {
            const auto kind = mark_kind(f[1]);
            velosim::compiler::VpiMark m;
            if (!kind || !number(f[3], m.line) || !number(f[4], m.column)) return false;
            m.kind = *kind;
            m.file = f[2];
            m.name = f[5];
            opts.vpi_marks.push_back(std::move(m));
        } else if (f[0] == "block" && f.size() == 3) {
            if (f[1] == "header" || f[1] == "imp_header") opts.header_blocks.push_back(f[2]);
        } else if (f[0] == "rule" && f.size() == 4) {
            const auto kind = mark_kind(f[1]);
            if (!kind) return false;
            opts.vpi_rules.push_back({*kind, f[2], f[3]});
        } else return false;
    }
    return true;
}

// The front end turns time literals into numbers and notes the scales it used, "default" where the source declares none.
// Returns the reason if those numbers would be wrong with the scale that this command asks for.
std::string time_literal_conflict(const vfe::uhdm::UhdmNode* top, const velosim::compiler::EmitOptions& opts) {
    std::string scales;
    for (const auto* note : top->get_field_list("Attributes"))
        if (note && note->name() == "vfe.time_literals.1") scales = note->get_field_string("VpiValue");
    const auto wanted = std::to_string(opts.time_unit_exponent) + "/" + std::to_string(opts.time_precision_exponent);
    for (size_t at = 0; at < scales.size();) {
        const size_t end = std::min(scales.find(' ', at), scales.size());
        const auto scale = scales.substr(at, end - at);
        at = end + 1;
        const bool fallback = scale == "default";
        if ((fallback || opts.timescale_override) && (fallback ? "-12/-12" : scale) != wanted) {
            const std::string option = opts.timescale_override ? "--timescale-override" : "--timescale";
            return "VSIM_TIME_LITERAL_SCALE the design's time literals were converted with another scale; give vfe-cs the same " + option;
        }
    }
    return {};
}

// Never replace a file that an earlier request left behind.
bool write_new(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::noreplace);
    if (!out) {
        say(Level::error) << "VSIM_OUTPUT_REQUIRES_NEW_FILE " << path.string() << '\n';
        return false;
    }
    out << text;
    out.close();
    return static_cast<bool>(out);
}

int run(int argc, char** argv) {
    using namespace vfe::uhdm;
    if (argc < 3) return usage();
    const velosim::compiler::GeneratorCache cache({argv + 1, argv + argc}, velosim::compiler::ObjectStore::of_user());
    if (const auto earlier = cache.find()) {
        for (const auto& [level, text] : earlier->messages) say(level) << text;
        return write_new(argv[2], earlier->model) ? 0 : 5;
    }
    velosim::compiler::GeneratorCache::Generated generated;
    const auto tell = [&](Level level, const std::string& text) {
        if (text.empty()) return;
        say(level) << text;
        generated.messages.emplace_back(level, text);
    };
    velosim::compiler::EmitOptions opts;
    opts.class_name = "Vt";
    opts.verilator_compat = true;
    opts.refuse_unknown_queries = true;
    opts.enable_coroutines = true;
    opts.require_executable_timing = true;
    opts.threads = 1;
    std::string split_dir;
    std::string startup_dir;
    bool seen_no_inline = false;
    bool seen_split_initial = false;
    bool seen_public_flat = false;
    bool seen_four_state = false;
    bool seen_trace = false;
    bool seen_no_timing = false;
    bool seen_timescale = false;
    bool seen_timescale_override = false;
    bool seen_no_assert_case = false;
    bool seen_x_assign = false;
    bool seen_x_initial = false;
    bool seen_dpi_hdr = false;
    std::string dpi_hdr_path;
    std::string stats_path, json_path, systemc_path, gpu_path;
    int ts_unit = -9, ts_prec = -12;
    int tso_unit = -9, tso_prec = -12;
    for (int i = 3; i < argc; ) {
        const std::string_view arg = argv[i];
        if (arg == "--dpi-hdr") {
            if (seen_dpi_hdr || i + 1 >= argc || !argv[i + 1][0]) return usage();
            seen_dpi_hdr = true;
            dpi_hdr_path = argv[i + 1];
            opts.dpi_header_filename = std::filesystem::path(dpi_hdr_path).filename().string();
            i += 2;
        } else if (arg == "--stats" || arg == "--make-json") {
            auto& path = arg == "--stats" ? stats_path : json_path;
            if (!path.empty() || i + 1 >= argc || !argv[i + 1][0]) return usage();
            path = argv[i + 1];
            i += 2;
        } else if (arg == "--gpu-test") {
            if (opts.gpu_test || i + 1 >= argc || !argv[i + 1][0]) return usage();
            opts.gpu_test = true;
            gpu_path = argv[i + 1];
            i += 2;
        } else if (arg == "--gpu-clock" || arg == "--gpu-reset" || arg == "--gpu-seed" || arg == "--gpu-fail" || arg == "--gpu-count" || arg == "--gpu-keep") {
            if (i + 1 >= argc) return usage();
            auto& names = arg == "--gpu-clock" ? opts.gpu_clocks : arg == "--gpu-reset" ? opts.gpu_resets : arg == "--gpu-seed" ? opts.gpu_seeds : arg == "--gpu-fail" ? opts.gpu_fails : arg == "--gpu-count" ? opts.gpu_counts : opts.gpu_keeps;
            std::stringstream list(argv[i + 1]);
            for (std::string name; std::getline(list, name, ',');) if (!name.empty()) names.push_back(name);
            if (names.empty() || opts.gpu_keeps.size() > 2) return usage();
            i += 2;
        } else if (arg == "--systemc") {
            if (!systemc_path.empty() || i + 2 >= argc || !argv[i + 1][0] || !argv[i + 2][0] || argv[i + 1] == opts.class_name) return usage();
            opts.systemc_name = argv[i + 1];
            systemc_path = argv[i + 2];
            i += 3;
        } else if (arg == "--pins-bv") {
            // Verilator accepts 1 to 65; wider vectors have no C++ integer type.
            const std::string_view n = i + 1 < argc ? argv[i + 1] : "";
            const auto r = std::from_chars(n.data(), n.data() + n.size(), opts.systemc_pins.bv);
            if (n.empty() || r.ec != std::errc{} || r.ptr != n.data() + n.size() || opts.systemc_pins.bv < 1 || opts.systemc_pins.bv > 65) return usage();
            i += 2;
        } else if (arg == "--pins-sc-uint") {
            opts.systemc_pins.uint = true;
            if (!opts.systemc_pins.biguint) opts.systemc_pins.bv = 65;
            ++i;
        } else if (arg == "--pins-sc-uint-bool") {
            opts.systemc_pins.uint_bool = true;
            ++i;
        } else if (arg == "--pins-sc-biguint") {
            opts.systemc_pins.biguint = true;
            opts.systemc_pins.bv = 513;
            ++i;
        } else if (arg == "--pins-uint8") {
            opts.systemc_pins.uint8 = true;
            ++i;
        } else if (arg == "--no-inline") {
            if (seen_no_inline || seen_split_initial || i + 2 >= argc || !argv[i + 1][0] || !argv[i + 2][0]) return usage();
            seen_no_inline = true;
            opts.inline_processes = false;
            opts.class_source_prefix = argv[i + 1];
            split_dir = argv[i + 2];
            if (!std::filesystem::is_directory(split_dir)) return usage();
            i += 3;
        } else if (arg == "--split-initial") {
            if (seen_split_initial || seen_no_inline || i + 2 >= argc || !argv[i + 1][0] || !argv[i + 2][0]) return usage();
            seen_split_initial = true;
            opts.initial_source_filename = argv[i + 1];
            startup_dir = argv[i + 2];
            if (!std::filesystem::is_directory(startup_dir)) return usage();
            i += 3;
        } else if (arg == "--public-flat-rw") {
            if (seen_public_flat) return usage();
            seen_public_flat = true;
            opts.emit_vpi = true;
            ++i;
        } else if (arg == "--vpi") {
            if (opts.vpi_objects || i + 1 >= argc) return usage();
            opts.vpi_objects = true;
            opts.vpi_product = argv[i + 1];
            i += 2;
        } else if (arg == "--metacomments" || arg == "--vpi-rules") {
            if (i + 1 >= argc) return usage();
            if (!read_vpi_records(argv[i + 1], opts)) {
                say(Level::error) << "VSIM_INVALID_VPI_RECORDS " << argv[i + 1] << '\n';
                return 3;
            }
            i += 2;
        } else if (arg == "--public-depth") {
            const std::string_view n = i + 1 < argc ? argv[i + 1] : "";
            if (std::from_chars(n.data(), n.data() + n.size(), opts.vpi_public_depth).ptr != n.data() + n.size() || n.empty()) return usage();
            i += 2;
        } else if (arg == "--public-params") {
            opts.vpi_public_params = true;
            ++i;
        } else if (arg == "--savable") {
            opts.savable = true;
            ++i;
        } else if (arg == "--save-state") {
            opts.state_file = true;
            ++i;
        } else if (arg == "--root-access") {
            opts.root_access = true;
            ++i;
        } else if (arg == "--model-name") {
            // The host's name for the model starts every hierarchical name; it may be empty.
            if (i + 1 >= argc) return usage();
            opts.scope_root = argv[i + 1];
            i += 2;
        } else if (arg == "--public-ignore") {
            opts.vpi_public_ignore = true;
            ++i;
        } else if (arg == "--four-state") {
            if (seen_four_state) return usage();
            seen_four_state = true;
            opts.four_state = true;
            opts.enable_coroutines = false;
            ++i;
        } else if (arg == "--trace") {
            if (seen_trace) return usage();
            seen_trace = true;
            opts.emit_trace = true;
            ++i;
        } else if (arg == "--no-timing") {
            if (seen_no_timing) return usage();
            seen_no_timing = true;
            opts.allow_delays = false;
            opts.require_executable_timing = false;
            ++i;
        } else if (arg == "--timescale") {
            if (seen_timescale || i + 1 >= argc) return usage();
            seen_timescale = true;
            if (!parse_timescale_arg(argv[i + 1], ts_unit, ts_prec)) return usage();
            i += 2;
        } else if (arg == "--timescale-override") {
            if (seen_timescale_override || i + 1 >= argc) return usage();
            seen_timescale_override = true;
            opts.timescale_override = true;
            if (!parse_timescale_arg(argv[i + 1], tso_unit, tso_prec)) return usage();
            i += 2;
        } else if (arg == "--share-code") {
            const std::string_view value = i + 1 < argc ? argv[i + 1] : "";
            const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), opts.share_code);
            if (value.empty() || error != std::errc{} || end != value.data() + value.size()) return usage();
            i += 2;
        } else if (arg == "--no-fold-wires") {
            opts.fold_wires = false;
            ++i;
        } else if (arg == "--skip-clocked") { // Also in small models, in small groups: for tests
            opts.skip_clocked_from = 0;
            opts.clocked_group = 400;
            ++i;
        } else if (arg == "--learn-groups") {
            opts.learn_groups = true;
            ++i;
        } else if (arg == "--groups") { // A file that is missing or unusable only costs speed
            if (i + 1 >= argc) return usage();
            std::ifstream in(argv[i + 1], std::ios::binary);
            opts.groups.assign(std::istreambuf_iterator<char>(in), {});
            if (opts.groups.empty()) say(Level::warning) << "velosim: usual groups, because " << argv[i + 1] << " can't be read or is empty\n";  // Then nothing is kept.
            i += 2;
        } else if (arg == "--random-groups") { // For tests
            if (i + 1 >= argc) return usage();
            opts.random_groups = static_cast<uint32_t>(std::strtoul(argv[i + 1], nullptr, 10));
            i += 2;
        } else if (arg == "--no-assert-case") {
            if (seen_no_assert_case) return usage();
            seen_no_assert_case = true;
            opts.assert_case = false;
            ++i;
        } else if (arg == "--assert-case") {
            opts.assert_case = true;
            ++i;
        } else if (arg == "--no-assert") {
            opts.assertions = false;
            ++i;
        } else if (arg == "--no-stop-fail") {
            opts.stop_fail = false;
            ++i;
        } else if (arg == "--autoflush") {
            opts.autoflush = true;
            ++i;
        } else if (arg == "--settle-reads") {
            opts.settle_reads = true;
            ++i;
        } else if (arg == "--early-disable-iff") {
            opts.early_disable = true;
            ++i;
        } else if (arg == "--self-driven") {
            // A model that owns its main has no name above the top module.
            opts.scope_root.clear();
            ++i;
        } else if (arg == "--x-assign") {
            if (seen_x_assign || i + 1 >= argc) return usage();
            seen_x_assign = true;
            const std::string_view m = argv[i + 1];
            if (m == "0" || m == "fast") opts.x_assign_mode = 0;
            else if (m == "1") opts.x_assign_mode = 1;
            else if (m == "unique") opts.x_assign_mode = 2;
            else return usage();
            i += 2;
        } else if (arg == "--x-initial") {
            if (seen_x_initial || i + 1 >= argc) return usage();
            seen_x_initial = true;
            const std::string_view m = argv[i + 1];
            if (m == "0" || m == "fast") opts.x_initial_mode = 0;
            else if (m == "unique") opts.x_initial_mode = 1;
            else return usage();
            i += 2;
        } else if (arg == "--x-initial-edge") {
            opts.x_initial_edge = true;
            ++i;
        } else {
            size_t at = static_cast<size_t>(i);
            if (!velosim::compiler::parse_coverage_option({argv, static_cast<size_t>(argc)}, at, opts.coverage)) return usage();
            i = static_cast<int>(at);
        }
    }
    if ((opts.vpi_objects && opts.four_state) || (opts.root_access && !opts.vpi_objects) || (opts.savable && opts.four_state)) return usage();
    if (!systemc_path.empty() && opts.four_state) return usage();
    if (opts.gpu_test && (opts.four_state || opts.emit_vpi || opts.vpi_objects || opts.emit_trace)) return usage();
    if (opts.vpi_objects && opts.emit_vpi) {
        opts.emit_vpi = false; // The object model takes the place of the flat registry.
        opts.vpi_public_flat_rw = true;
    }
    if (seen_timescale_override) {
        opts.time_unit_exponent = tso_unit;
        opts.time_precision_exponent = tso_prec;
    } else if (seen_timescale) {
        opts.time_unit_exponent = ts_unit;
        opts.time_precision_exponent = ts_prec;
    } else if (!seen_four_state) {
        // Match Verilator compat / main.cpp reference_time default (1ps/1ps).
        opts.time_unit_exponent = -12;
        opts.time_precision_exponent = -12;
    }
    try {
        auto db = UhdmDatabase::load(std::string(argv[1]));
        if (db.designs().size() != 1 || !db.elaboration_errors().empty() ||
            !db.designs().front()->get_field_bool("VpiElaborated") ||
            (db.designs().front()->get_field_list("TopModules").empty() &&
             db.designs().front()->get_field_list("AllClasses").empty())) {
            say(Level::error) << "VSIM_INVALID_INPUT_GRAPH expected one elaborated design with at least one top and no errors\n";
            return 3;
        }
        if (const auto tops = db.designs().front()->get_field_list("TopModules"); !tops.empty())
            if (const auto conflict = time_literal_conflict(tops.front(), opts); !conflict.empty()) {
                if (seen_timescale || seen_timescale_override) {
                    say(Level::error) << conflict << '\n';
                    return 3;
                }
                // The caller asked for no scale, so follow the front end's.
                opts.time_unit_exponent = -12;
                opts.time_precision_exponent = -12;
            }
        tell(Level::info, "classes=" + std::to_string(db.get_factory(UhdmObjectType::ClassDefn).size()) +
                              " calls=" + std::to_string(db.get_factory(UhdmObjectType::MethodFuncCall).size()) +
                              " tasks=" + std::to_string(db.get_factory(UhdmObjectType::MethodTaskCall).size()) + "\n");
        auto model = velosim::compiler::emit_cpp26_model(db, opts);
        for (const auto& e : model.errors) say(Level::error) << e << '\n';
        if (!model.ok()) return 4;
        if (seen_dpi_hdr) {
            std::ofstream dpih(dpi_hdr_path, std::ios::binary | std::ios::noreplace);
            if (!dpih) {
                say(Level::error) << "VSIM_OUTPUT_REQUIRES_NEW_FILE " << dpi_hdr_path << '\n';
                return 5;
            }
            dpih << (model.dpi_header_source.empty() ? std::string("#pragma once\n#include \"svdpi.h\"\n") : model.dpi_header_source);
            dpih.close();
            if (!dpih) return 5;
        }
        // A previous model must never satisfy a new generation request.
        if (seen_split_initial && !model.initial_source.empty()) {
            if (std::filesystem::exists(argv[2])) return 5;
            auto path = std::filesystem::path(startup_dir) / opts.initial_source_filename;
            std::ofstream part(path, std::ios::binary | std::ios::noreplace);
            if (!part) {
                say(Level::error) << "VSIM_OUTPUT_REQUIRES_NEW_FILE " << path << '\n';
                return 5;
            }
            part << model.initial_source;
            part.close();
            if (!part) return 5;
        }
        if (seen_no_inline) {
            if (std::filesystem::exists(argv[2])) return 5;
            for (const auto& file : model.class_sources) {
                auto path = std::filesystem::path(split_dir) / file.filename;
                std::ofstream part(path, std::ios::binary | std::ios::noreplace);
                if (!part) {
                    say(Level::error) << "VSIM_OUTPUT_REQUIRES_NEW_FILE " << path << '\n';
                    return 5;
                }
                part << file.source;
                part.close();
                if (!part) return 5;
            }
        }
        tell(Level::warning, velosim::compiler::loop_warnings(model));
        if (const auto& stats = model.stats; stats.groups_pieces || !stats.groups_unused.empty()) {
            std::ostringstream report;
            report << "velosim: " << (stats.groups_unused.empty() ? "learned groups" : "usual groups, because " + stats.groups_unused);
            if (stats.groups_pieces) report << ", " << stats.groups_known << " of " << stats.groups_pieces << " pieces known";
            report << '\n';
            tell(stats.groups_unused.empty() ? Level::info : Level::warning, report.str());
        }
        if (!write_new(argv[2], model.header_source)) return 5;
        if (!systemc_path.empty() && !write_new(systemc_path, model.systemc_source)) return 5;
        if (!gpu_path.empty() && !write_new(gpu_path, model.gpu_test_source)) return 5;
        if (!stats_path.empty() && !write_new(stats_path, velosim::compiler::stats_report(model))) return 5;
        if (!json_path.empty()) {
            velosim::compiler::BuildFiles files{argv[2], {}};
            if (seen_split_initial && !model.initial_source.empty())
                files.fragments.push_back((std::filesystem::path(startup_dir) / opts.initial_source_filename).string());
            if (seen_no_inline)
                for (const auto& file : model.class_sources)
                    files.fragments.push_back((std::filesystem::path(split_dir) / file.filename).string());
            if (!write_new(json_path, velosim::compiler::build_json(model, opts, files))) return 5;
        }
        generated.model = std::move(model.header_source);
        cache.keep(generated);
        return 0;
    } catch (const std::exception& e) {
        say(Level::error) << e.what() << '\n';
        return 6;
    }
}

} // namespace

int main(int argc, char** argv) {
    int code = 1;
    velosim::compiler::on_deep_stack([&] { code = run(argc, argv); });
    return code;
}
