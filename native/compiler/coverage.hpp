// Coverage points of an elaborated design: what to count, and where.
//
// The planner walks the graph once and answers questions that the C++ back end asks while it generates each
// statement, condition and signal. It does not generate code itself, apart from numbering the points.
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include "vfe/uhdm/uhdm_graph.hpp"

namespace velosim::compiler {

struct CoverageOptions {
    bool line = false;       ///< Executed blocks, and the arms of if and ?:.
    bool toggle = false;     ///< Bits of ports and signals, in both directions.
    bool user = false;       ///< Cover properties and statements.
    bool expr = false;       ///< Operand values that decide each one-bit logical expression.
    bool fsm = false;        ///< States and transitions of recognized state machines.
    bool underscore = false; ///< Toggle coverage of names that start with an underscore.
    bool trace = false;      ///< Publish the counters of line, expression and cover points to the tracer.
    bool keep_modules = false; ///< Report state machines under their own module rather than the merged design.
    uint32_t expr_max = 32;   ///< Give up on an expression that needs more points than this.
    uint32_t max_width = 256; ///< Skip toggle coverage of signals with more bits than this.
    /// Files of Verilator configuration directives (.vlt) with coverage rules.
    std::vector<std::string> rules;
    bool any() const { return line || toggle || user || expr || fsm; }
};

/// Reads the coverage option at `args[i]` and moves `i` past it. Returns false, leaving `i` alone, for anything else.
bool parse_coverage_option(std::span<const char* const> args, size_t& i, CoverageOptions& options);

/// One operand value that an expression point waits for.
struct CoverageTerm {
    const vfe::uhdm::UhdmNode* expr = nullptr;
    int bit = -1; ///< Test this bit of the operand instead of its whole value.
    bool value = false;
};

/// Counts `point` when control reaches it and every term holds.
struct CoverageHit {
    int point = 0;
    std::vector<CoverageTerm> when;
};

/// Counts points by the outcome of a condition, each time it is evaluated.
struct CoverageChoice {
    std::vector<int> yes, no;
    bool empty() const { return yes.empty() && no.empty(); }
};

struct CoverageStatement {
    std::vector<CoverageHit> before, after;
    bool empty() const { return before.empty() && after.empty(); }
};

/// Signal bits in point order. Each has a rising point and then a falling one.
struct CoverageToggle {
    const vfe::uhdm::UhdmNode* variable = nullptr;
    int point = 0;
    struct Bit { uint32_t element, bit; };
    std::vector<Bit> bits;
};

/// Bits of a constant, 64 to a word, lowest first.
using CoverageValue = std::vector<uint64_t>;

/// A state variable. Each clock event compares its value before the event with the one after.
struct CoverageMachine {
    static constexpr int kReset = -1, kDefault = -2;
    struct State {
        CoverageValue value;
        int point; ///< Counts entries from any other state.
    };
    struct Arc {
        int source; ///< Index of a state, or `kReset` while the reset is on, or `kDefault` for values that are no state.
        int target;
        int point;
    };
    const vfe::uhdm::UhdmNode* variable = nullptr;
    const vfe::uhdm::UhdmNode* reset = nullptr;
    bool reset_low = false;
    std::vector<State> states;
    std::vector<Arc> arcs;
};

struct CoveragePlan {
    struct Point {
        std::string key;
        std::string hier;
        std::string trace; ///< Name of the traced counter, if there is one.
        const vfe::uhdm::UhdmNode* scope = nullptr;
    };
    using Node = vfe::uhdm::UhdmNode;
    std::vector<Point> points;
    std::unordered_map<const Node*, CoverageStatement> statements; ///< Also continuous assignments.
    std::unordered_map<const Node*, CoverageChoice> choices;       ///< Keyed by the condition.
    std::unordered_map<const Node*, int> captures;                 ///< Calls whose result a later term needs.
    std::unordered_map<const Node*, int> covers;                   ///< Cover properties and statements.
    std::vector<int> startup;                                      ///< Initializers of variables that always exist.
    std::unordered_map<const Node*, std::vector<int>> constructed; ///< What each new object of a class runs implicitly.
    std::vector<CoverageToggle> toggles;
    std::vector<CoverageMachine> machines;
    std::unordered_map<const Node*, std::vector<int>> clocked; ///< Machines by the first statement of the process that updates them.
    std::vector<std::string> errors;
};

/// Type facts that the back end already knows. `enter` selects the scope that later names are looked up in.
struct CoverageTypes {
    std::function<void(vfe::uhdm::UhdmNode*)> enter;
    std::function<uint32_t(vfe::uhdm::UhdmNode*)> width;
    std::function<bool(vfe::uhdm::UhdmNode*)> is_signed;
    std::function<bool(vfe::uhdm::UhdmNode*)> is_real;
    /// The value of a constant without unknown bits, converted to a width.
    std::function<std::optional<CoverageValue>(vfe::uhdm::UhdmNode*, uint32_t)> constant;
};

/// `scope_root` is the name printed above the top module, or empty.
CoveragePlan plan_coverage(const vfe::uhdm::UhdmDatabase& db, const CoverageOptions& options,
                           const std::string& scope_root, const CoverageTypes& types);

} // namespace velosim::compiler
