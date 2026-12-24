#pragma once

#include "velosim_gpu/ir.hpp"

#include <cstdint>
#include <vector>

namespace velosim::gpu {

// Canonical 64-bit maximal-length null-boundary Rule 90/150 LHCA constants
// (matching jeffadickson/random-verilog rtl/rng_ca90_150.sv).
inline constexpr uint64_t kCa90150RuleMask64 = 0x4797B2C957207246ULL;
inline constexpr uint32_t kCa90150RuleMaskLo = 0x57207246u;
inline constexpr uint32_t kCa90150RuleMaskHi = 0x4797B2C9u;
inline constexpr uint64_t kCa90150DefaultSeed = 0xCAFEBABEDEADBEEFULL;

inline uint64_t ca90_150_step64(uint64_t s) {
    return (s << 1) ^ (s >> 1) ^ (s & kCa90150RuleMask64);
}

inline void ca90_150_step_u32x2(uint32_t lo, uint32_t hi, uint32_t& out_lo, uint32_t& out_hi) {
    const uint32_t left_lo  = (lo << 1u);
    const uint32_t left_hi  = (hi << 1u) | (lo >> 31u);
    const uint32_t right_lo = (lo >> 1u) | ((hi & 1u) << 31u);
    const uint32_t right_hi = (hi >> 1u);
    out_lo = left_lo ^ right_lo ^ (lo & kCa90150RuleMaskLo);
    out_hi = left_hi ^ right_hi ^ (hi & kCa90150RuleMaskHi);
}

// Deterministic non-zero 64-bit seed per instance index.
inline uint64_t instance_seed64(uint32_t tid, uint64_t base_seed = kCa90150DefaultSeed) {
    uint64_t s = base_seed ^ (static_cast<uint64_t>(tid) * 0x9E3779B97F4A7C15ULL);
    return (s == 0ULL) ? 1ULL : s;
}

// Four-state 64-bit word (aval/bval encoding matching VeloSim:
//   0: a=0, b=0;  1: a=1, b=0;  x: a=1, b=1;  z: a=0, b=1).
struct Word4 {
    uint64_t a = 0;
    uint64_t b = 0;

    bool operator==(const Word4& o) const { return a == o.a && b == o.b; }
    bool operator!=(const Word4& o) const { return !(*this == o); }
};

struct SoaLayout {
    uint32_t num_instances = 0;
    uint32_t num_signals = 0;
    bool two_state = true;
    uint32_t u32_per_signal = 2; // 2 (aval lo/hi) for 2-state, 4 (aval lo/hi + bval lo/hi) for 4-state
    uint32_t total_u32_slots = 0;

    static SoaLayout build(const Design& d, uint32_t instances) {
        SoaLayout l;
        l.num_instances = instances;
        l.num_signals = static_cast<uint32_t>(d.signals.size());
        l.two_state = d.all_two_state;
        l.u32_per_signal = l.two_state ? 2u : 4u;
        l.total_u32_slots = l.num_signals * l.u32_per_signal;
        return l;
    }

    std::size_t total_u32_elements() const {
        return static_cast<std::size_t>(total_u32_slots) * static_cast<std::size_t>(num_instances);
    }

    std::size_t offset_aval_lo(std::size_t sig_id, uint32_t tid) const {
        return (sig_id * u32_per_signal + 0u) * num_instances + tid;
    }
    std::size_t offset_aval_hi(std::size_t sig_id, uint32_t tid) const {
        return (sig_id * u32_per_signal + 1u) * num_instances + tid;
    }
    std::size_t offset_bval_lo(std::size_t sig_id, uint32_t tid) const {
        return (sig_id * u32_per_signal + 2u) * num_instances + tid;
    }
    std::size_t offset_bval_hi(std::size_t sig_id, uint32_t tid) const {
        return (sig_id * u32_per_signal + 3u) * num_instances + tid;
    }
};

struct BatchConfig {
    uint32_t num_instances = 1024;
    uint32_t num_cycles = 64;
    bool drive_inputs_with_ca90_150 = false;
    uint64_t base_seed = kCa90150DefaultSeed;
};

// State at time zero: X for four-state signals, 0 for two-state, then the design's initialization.
std::vector<Word4> initial_state(const Design& d);

// Independent scalar oracle (evaluates a single instance for num_cycles).
void eval_scalar_cycles(const Design& d,
                        std::vector<Word4>& state,
                        uint32_t num_cycles,
                        bool drive_inputs_with_ca90_150,
                        uint64_t prng_seed);

// CPU SoA u32-limb batch engine (matches the exact buffer layout and u32-limb math of WGSL).
void eval_soa_batch_cpu(const Design& d,
                        const SoaLayout& layout,
                        std::vector<uint32_t>& soa_buf,
                        const BatchConfig& cfg);

// Helpers to pack/unpack Word4 state into/from the SoA u32 buffer.
void soa_write_word(const SoaLayout& layout, std::vector<uint32_t>& buf,
                    std::size_t sig_id, uint32_t tid, Word4 w);
Word4 soa_read_word(const SoaLayout& layout, const std::vector<uint32_t>& buf,
                    std::size_t sig_id, uint32_t tid);

} // namespace velosim::gpu
