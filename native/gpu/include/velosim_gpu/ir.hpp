#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace velosim::gpu {

// Bounded limits matching VeloSim's structural transport contract.
inline constexpr std::size_t kMaxIrBytes = 4u * 1024u * 1024u;
inline constexpr int kMaxIrDepth = 64;
inline constexpr int kMaxGpuWordWidth = 64;

struct Signal {
    std::string name;
    int width = 1;       // 1..64
    std::string direction; // "input", "output", "internal"
    bool two_state = false;
    bool is_signed = false;
    std::size_t id = 0;

    int limbs() const { return (width + 31) / 32; } // 1 or 2 u32 limbs
};

struct Expr {
    std::string kind;
    // ref
    std::string name;
    std::size_t signal_id = 0;
    // const
    std::string bits;
    uint64_t aval = 0;
    uint64_t bval = 0;
    int width = 1; // after loading: widened to the surrounding context where the operator allows it
    // partselect
    int left = 0;
    int right = 0;
    // bitselect / partselect target
    std::unique_ptr<Expr> value;
    std::unique_ptr<Expr> index;
    // operator args; names and meanings follow velosim.rtl.v1 ("and" is logical, "bitand" bitwise)
    std::vector<std::unique_ptr<Expr>> args;
};

struct Stmt {
    std::string kind; // "block", "nba", "blocking", "if"
    std::vector<std::unique_ptr<Stmt>> items;
    // nba / blocking
    std::string target_name;
    std::size_t target_id = 0;
    std::unique_ptr<Expr> value;
    // if
    std::unique_ptr<Expr> condition;
    std::unique_ptr<Stmt> then_branch;
    std::unique_ptr<Stmt> else_branch;
};

struct ContinuousAssign {
    std::string target_name;
    std::size_t target_id = 0;
    std::unique_ptr<Expr> value;
};

struct Design {
    std::string format;
    std::string clock_name;
    bool has_clock = false;
    std::size_t clock_id = 0;
    // True when no signal or expression can hold X or Z, so the two-state layout is exact.
    bool all_two_state = true;
    std::vector<Signal> signals;
    std::unordered_map<std::string, std::size_t> signal_map;
    std::vector<ContinuousAssign> continuous;
    std::unique_ptr<Stmt> initialization;
    std::unique_ptr<Stmt> body;

    const Signal* find_signal(const std::string& n) const {
        auto it = signal_map.find(n);
        return it == signal_map.end() ? nullptr : &signals[it->second];
    }
};

struct LoadResult {
    bool ok = false;
    std::string error;
    Design design;
};

// Parse and validate a velosim.rtl.v1 JSON document against the GPU-eligible subset.
LoadResult load_rtl_json(const std::string& json_text);
LoadResult load_rtl_file(const std::string& path);

// Build a canonical in-memory velosim.rtl.v1 Design for the 64-bit maximal-length
// Rule 90/150 Cellular Automaton (matching jeffadickson/random-verilog rng_ca90_150.sv).
Design make_builtin_ca90_150_design();

// Compute bit mask for width 1..64.
inline uint64_t width_mask64(int width) {
    if (width <= 0) return 0ULL;
    if (width >= 64) return ~0ULL;
    return (1ULL << width) - 1ULL;
}

inline uint32_t limb_mask32(int width, int limb_index) {
    int rem = width - limb_index * 32;
    if (rem <= 0) return 0u;
    if (rem >= 32) return 0xFFFFFFFFu;
    return (1u << rem) - 1u;
}

} // namespace velosim::gpu
