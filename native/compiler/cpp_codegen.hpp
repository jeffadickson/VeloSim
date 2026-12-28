// Direct C++26 RTL compiler back end: elaborated UHDM (in memory) -> fast 2-state C++ model header.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "coverage.hpp"
#include "vfe/uhdm/uhdm_graph.hpp"

namespace velosim::compiler {

/// A declaration that source text makes visible to VPI (a Verilator metacomment), found by its position.
struct VpiMark {
    enum class Kind : unsigned { FlatRw, FlatRd, Forceable, Module };
    Kind kind = Kind::FlatRw;
    std::string file;
    uint32_t line = 0, column = 0;
    std::string name;
};
/// The same from a control file: every declaration that matches both patterns (`*` and `?`).
struct VpiRule {
    VpiMark::Kind kind = VpiMark::Kind::FlatRw;
    std::string module, name;
};

/// How ports appear on a SystemC module (Verilator's --pins-* options).
struct SystemCPins {
    uint32_t bv = 65;        // narrowest vector that is an sc_bv
    bool uint = false;       // 2 to 64 bits: sc_uint
    bool uint_bool = false;  // 1 bit: sc_uint<1> instead of bool
    bool biguint = false;    // 65 to 512 bits: sc_biguint
    bool uint8 = false;      // up to 16 bits: uint8_t or uint16_t instead of uint32_t
};

struct EmitOptions {
    /// C++ class name of the generated model. Defaults to "V" + top module name.
    std::string class_name;
    /// Worker threads for automatic independent-partition evaluation (1 = single-threaded).
    uint32_t threads = 1;
    /// Verilator-style model API (VerilatedContext constructor, contextp(), eventsPending(), nextTimeSlot()).
    bool verilator_compat = false;
    /// $size and the like of something whose shape the graph lacks is an error instead of 0.
    bool refuse_unknown_queries = false;
    /// Register scopes/signals/arrays with the VPI runtime (velosim_verilated.hpp).
    bool emit_vpi = false;
    /// Describe the visible scopes, types and storage to the VPI object model (velosim_vpi_objects.hpp). Hosts must
    /// compile with VELOSIM_VPI_OBJECTS. Time zero then runs in the first eval(), not in the constructor.
    bool vpi_objects = false;
    std::vector<VpiMark> vpi_marks;
    std::vector<VpiRule> vpi_rules;
    /// Everything, or everything in the first N module levels, is visible and writable.
    bool vpi_public_flat_rw = false;
    int vpi_public_depth = 0;
    bool vpi_public_params = false;
    /// Ignore vpi_marks (rules still apply).
    bool vpi_public_ignore = false;
    /// Give host code the hierarchical names of Verilator's root class (`rootp->t__DOT__x`), including the
    /// `__VforceEn` and `__VforceVal` controls of a forceable declaration. Requires vpi_objects.
    bool root_access = false;
    /// C++ text placed at file scope before the model.
    std::vector<std::string> header_blocks;
    /// Support VerilatedVcdC tracing (implies registration with the runtime).
    bool emit_trace = false;
    /// IEEE 1800 four-state (0/1/X/Z) simulation (slower than the default two-state model).
    bool four_state = false;
    /// Enable C++20 coroutine lowering for timed forks, wait/disable fork, and named block disable.
    bool enable_coroutines = false;
    /// Require an executable schedule. The CLI always enables this check.
    /// Legacy structural emission can still inspect models with delay nodes.
    bool require_executable_timing = false;
    /// Decimal seconds per source unit and host tick for one uniform design.
    int time_unit_exponent = -9;
    int time_precision_exponent = -12;
    bool uniform_timescale = true;
    bool timescale_override = false;
    bool allow_delays = true;
    /// Keep per-instance process boundaries in native two-state code.
    bool inline_processes = true;
    /// Above this many signals, a model inherits its plain signals from classes of its own. Tests lower it.
    size_t members_per_model = 60000;
    /// Characters of generated text that equal instances need together before they share one function (--share-code).
    /// Only tests lower it: small functions cost more time than the copies.
    size_t share_code = 512 * 1024;
    /// Compute a wire that is read once where it is read, without storing it (--no-fold-wires disables).
    bool fold_wires = true;
    /// From this much code of clocked processes on (without the largest one), a group of them runs only after something it reads
    /// has changed. The code of a smaller model stays in the processor's cache, where the tests cost more than they save.
    size_t skip_clocked_from = 128 * 1024;
    size_t clocked_group = 20000; // Code of such a group
    /// Make a model with the smallest groups of logic, which writes at its end what it saw run together (velosim_groups.hpp).
    bool learn_groups = false;
    /// The text of such a file. Logic that ran together then shares a test. Only speed depends on it.
    std::string groups;
    /// Groups of made-up activity, also in small models: for tests. Odd numbers give small groups, even ones large groups.
    uint32_t random_groups = 0;
    bool keep_unread = false; // Generate logic whose result nothing reads, too
    /// Explicit compile-time assertion selection. Enabled by default.
    bool assertions = true;
    /// Enable runtime unique/unique0/priority case checks (--no-assert-case disables).
    bool assert_case = true;
    /// Halt simulation on $stop / assertion violations (--no-stop-fail continues).
    bool stop_fail = true;
    /// 2-state X-assignment/initial mode (0 = 0/fast, 1 = 1, 2 = unique).
    int x_assign_mode = 0;
    int x_initial_mode = 0;
    /// Fire initial edge triggers on startup (--x-initial-edge).
    bool x_initial_edge = false;
    /// Product string reported by vpi_get_vlog_info().
    std::string vpi_product = "VeloSim";
    /// Optional portable basename prefix for separately inspectable SV class definitions.
    /// The caller must write each source beside the header or on the include path.
    std::string class_source_prefix;
    /// Optional include basename for executable, untimed initial blocks.
    /// The caller must put the returned fragment on the include path.
    std::string initial_source_filename;
    /// Optional basename for generated DPI-C header (e.g. "Vt__Dpi.h").
    std::string dpi_header_filename;
    /// Let the host save the model to a file and restore it (VerilatedSave, VerilatedRestore). Models that hold
    /// suspended processes or class objects are refused, as in Verilator.
    bool savable = false;
    /// Let the host write the value of everything the model stores to a VCD file, save_state(path), to compare it with
    /// another simulator. The logic stays as it is without this, so wires that the model doesn't store are missing.
    bool state_file = false;
    /// Flush stdout and file descriptors on every $display/$write/$fwrite (--autoflush).
    bool autoflush = false;
    /// Bring combinational logic up to date before an initial process reads its outputs
    /// (--settle-reads). IEEE 1800-2023 4.7 lets a simulator interleave processes there.
    bool settle_reads = false;
    /// Read `disable iff` conditions before the nonblocking updates of a clock tick, as Verilator does
    /// (--early-disable-iff). IEEE 1800-2023 16.12 reads their current values in the Observed region.
    bool early_disable = false;
    /// Name of the model above the top module in %m and violation messages.
    /// Hosts that name the model "top" print "top.t"; a model that owns its
    /// main (--binary) is unnamed, as in Verilator, and prints "t".
    std::string scope_root = "top";
    /// Coverage points to count (two-state models with the VerilatedContext interface).
    CoverageOptions coverage;
    /// Class name of a SystemC module to generate around the model. Empty for none.
    std::string systemc_name;
    SystemCPins systemc_pins;
    /// Write a test program that runs many instances with random inputs, on a GPU or on the processor (velosim_gpu_test.hpp).
    /// The model then has only the version of its logic that goes by the clocks: a GPU runs many instances in step, and they
    /// rarely have the same things to skip.
    bool gpu_test = false;
    /// Its clocks, resets ("~" in front: active low), inputs that keep the seed, outputs that report a failure, and one that counts checks.
    /// Clocks and resets are found by their usual names if none are given.
    std::vector<std::string> gpu_clocks, gpu_resets, gpu_seeds, gpu_fails, gpu_counts, gpu_keeps;
};

/// Combinational logic that feeds itself, so that one pass over it may not be enough.
struct SettleLoop {
    size_t statements = 0;
    size_t characters = 0; // of generated code
    bool divided = false;  // Only the parts whose inputs changed run again, instead of all of it.
    /// The signals that are read before they are made, those with the most readers first.
    std::vector<std::string> signals;
    std::string location;  // File and line of its first statement
};

struct EmitStats {
    size_t modules = 0;
    size_t ports = 0;
    size_t signals = 0;
    size_t arrays = 0;
    size_t functions = 0;
    size_t cont_assigns = 0;
    size_t comb_procs = 0;
    size_t seq_procs = 0;
    size_t bindings = 0;
    size_t static_items = 0;
    bool comb_cyclic = false;
    size_t wide_signals = 0;
    size_t partitions = 1;
    size_t worker_threads = 1;
    /// The counts below are filled in for two-state models only.
    bool analyzed = false;
    size_t past_variables = 0;  // stored samples that $past reads
    size_t proven_cases = 0;    // unique/priority checks proven to hold and removed
    size_t zero_delays = 0;     // delays known to be #0
    size_t const_delays = 0;    // delays known to be a nonzero constant
    size_t variable_delays = 0; // delays computed at run time
    std::vector<SettleLoop> loops; // the largest first
    bool two_versions = false; // The model can also run all settled logic, and does so where that is faster
    size_t groups_pieces = 0, groups_known = 0; // With learned groups: pieces of logic, and those that the file knows
    std::string groups_unused;                  // Why the groups are the usual ones although there was a file
};

struct EmitResult {
    std::string header_source;
    std::string class_name;
    EmitStats stats;
    std::vector<std::string> errors;
    /// Compiled include fragments referenced from inside the model definition.
    struct ClassSource { std::string filename, source; };
    std::vector<ClassSource> class_sources;
    /// Empty for delayed models and models without initial processes.
    std::string initial_source;
    /// Generated IEEE 1800 DPI-C header declarations when DPI is present or requested.
    std::string dpi_header_source;
    /// Header with the SystemC module, when requested. It includes "<class_name>.h" and velosim_systemc.hpp.
    std::string systemc_source;
    /// The test program for a GPU, when requested. It includes "<class_name>.h" and velosim_gpu_test.hpp.
    std::string gpu_test_source;
    bool ok() const noexcept { return errors.empty(); }
};

/// Emits a standalone, Verilator-API-compatible (public port members, eval(), final()) 2-state C++ model.
EmitResult emit_cpp26_model(const vfe::uhdm::UhdmDatabase& db, const EmitOptions& opts = {});

} // namespace velosim::compiler
