#pragma once
// A test that runs one model many times, each instance with random inputs of its own. The same source is compiled for the GPU
// (velosim-gpu-model takes its LLVM IR) and for the processor, whose results must be the same bit by bit. The generator writes
// `Ports` in front of it (--gpu-test).

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <new>

#ifdef VELOSIM_ON_GPU
// What std::map needs from the library, which isn't there on the GPU. The trees are small, so they are left out of balance.
namespace std {
_GLIBCXX_BEGIN_NAMESPACE_VERSION
void _Rb_tree_insert_and_rebalance(const bool left, _Rb_tree_node_base* node, _Rb_tree_node_base* parent, _Rb_tree_node_base& head) noexcept {
    node->_M_parent = parent;
    node->_M_left = node->_M_right = nullptr;
    node->_M_color = _S_black;
    if (left) {
        parent->_M_left = node; // Also the first node, when the parent is the head
        if (parent == &head) head._M_parent = head._M_right = node;
        else if (parent == head._M_left) head._M_left = node;
    } else {
        parent->_M_right = node;
        if (parent == head._M_right) head._M_right = node;
    }
}
_Rb_tree_node_base* _Rb_tree_increment(_Rb_tree_node_base* n) noexcept {
    if (n->_M_right) {
        for (n = n->_M_right; n->_M_left;) n = n->_M_left;
        return n;
    }
    _Rb_tree_node_base* up = n->_M_parent;
    while (n == up->_M_right) { n = up; up = up->_M_parent; }
    return n->_M_right == up ? n : up; // From the last node: the head
}
const _Rb_tree_node_base* _Rb_tree_increment(const _Rb_tree_node_base* n) noexcept { return _Rb_tree_increment(const_cast<_Rb_tree_node_base*>(n)); }
_Rb_tree_node_base* _Rb_tree_decrement(_Rb_tree_node_base* n) noexcept {
    if (n->_M_color == _S_red) return n->_M_right; // Only the head is red
    if (n->_M_left) {
        for (n = n->_M_left; n->_M_right;) n = n->_M_right;
        return n;
    }
    _Rb_tree_node_base* up = n->_M_parent;
    while (n == up->_M_left) { n = up; up = up->_M_parent; }
    return up;
}
const _Rb_tree_node_base* _Rb_tree_decrement(const _Rb_tree_node_base* n) noexcept { return _Rb_tree_decrement(const_cast<_Rb_tree_node_base*>(n)); }
_Rb_tree_node_base* _Rb_tree_rebalance_for_erase(_Rb_tree_node_base* const node, _Rb_tree_node_base& head) noexcept {
    if (head._M_left == node) head._M_left = _Rb_tree_increment(node);
    if (head._M_right == node) head._M_right = node == head._M_parent && !node->_M_left ? &head : _Rb_tree_decrement(node);
    const auto replace = [&](_Rb_tree_node_base* old, _Rb_tree_node_base* by) {
        _Rb_tree_node_base* const up = old->_M_parent;
        if (old == head._M_parent) head._M_parent = by;
        else (old == up->_M_left ? up->_M_left : up->_M_right) = by;
        if (by) by->_M_parent = up;
    };
    if (!node->_M_left) replace(node, node->_M_right);
    else if (!node->_M_right) replace(node, node->_M_left);
    else {
        _Rb_tree_node_base* next = node->_M_right;
        while (next->_M_left) next = next->_M_left;
        if (next != node->_M_right) {
            replace(next, next->_M_right);
            next->_M_right = node->_M_right;
            next->_M_right->_M_parent = next;
        }
        replace(node, next);
        next->_M_left = node->_M_left;
        next->_M_left->_M_parent = next;
    }
    return node;
}
_GLIBCXX_END_NAMESPACE_VERSION
} // namespace std
#endif

namespace vsim_gpu {

inline uint32_t mix(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    return x ^ (x >> 16);
}

struct Any {
    template <class T> bool operator()(const T& v) const {
        if constexpr (requires { v.w; }) { for (const auto w : v.w) if (w) return true; return false; }
        else return v != 0;
    }
};
struct Seed {
    uint32_t value;
    template <unsigned Bits, class T> void give(T& v) const {
        if constexpr (requires { v.w; }) { v = T{}; v.w[0] = value; }
        else v = static_cast<T>(Bits < 32 ? value & ((1u << (Bits % 32)) - 1) : value);
    }
};

// The inputs of one cycle. They follow from the seed and the cycle alone, so a run can be split and repeated anywhere.
class Random {
public:
    Random(uint32_t seed, uint32_t cycle) : state_(mix(seed * 0x9e3779b9u + 0x7f4a7c15u) ^ mix(cycle + 0x3c6ef372u)) {}
    template <unsigned Bits, class T> void bits(T& v) {
        const uint32_t kind = Bits > 3 ? next() >> 28 : 15; // Extreme values and small ones are more likely than chance makes them
        const auto word = [&]() -> uint32_t { return kind == 0 ? 0 : kind == 1 ? ~0u : next(); };
        if constexpr (requires { v.w; }) {
            for (unsigned i = 0; i < (Bits + 63) / 64; ++i) {
                const uint64_t low = kind == 2 && i ? 0 : word() & (kind == 2 ? 7u : ~0u), high = kind == 2 ? 0 : word();
                v.w[i] = low | high << 32;
            }
            if constexpr (Bits % 64 != 0) v.w[Bits / 64] &= (uint64_t{1} << (Bits % 64)) - 1;
        } else if constexpr (Bits > 32) {
            const uint64_t low = word() & (kind == 2 ? 7u : ~0u), high = kind == 2 ? 0 : word();
            v = static_cast<T>((low | high << 32) & (~uint64_t{0} >> (64 - Bits)));
        } else v = static_cast<T>(word() & (kind == 2 ? 7u : ~0u) & (~0u >> (32 - Bits)));
    }

private:
    uint32_t next() { return mix(state_ += 0x9e3779b9u); }
    uint32_t state_;
};

struct Hash {
    uint32_t a, b;
    void word(uint32_t v) {
        a = (a ^ v) * 0x01000193u;
        b = (b + v) * 0x85ebca6bu;
        b ^= b >> 13;
    }
    template <class T> void add(const T& v) {
        if constexpr (requires { v.w; }) for (const auto w : v.w) { word(static_cast<uint32_t>(w)); word(static_cast<uint32_t>(static_cast<uint64_t>(w) >> 32)); }
        else {
            word(static_cast<uint32_t>(v));
            if constexpr (sizeof(T) > 4) word(static_cast<uint32_t>(static_cast<uint64_t>(v) >> 32));
        }
    }
};

} // namespace vsim_gpu

// What the test found, for the last complete cycle:
// 0, 1 a hash of all outputs after every cycle; 2 complete cycles; 3 the number of the first cycle after which a port named with
// --gpu-fail was set, counted from 1, or 0; 4 the port named with --gpu-count; 5, 6 the ports named with --gpu-keep; 7 set if the simulation ended by itself.
extern "C" {
uint32_t gpu_result[8];
alignas(64) unsigned char gpu_context[sizeof(VerilatedContext)];
alignas(64) unsigned char gpu_model[sizeof(Ports::Model)];

void gpu_start() { new (gpu_model) Ports::Model(new (gpu_context) VerilatedContext); }

void gpu_run(uint32_t instance, uint32_t first, uint32_t count, uint32_t seed) {
    Ports::Model& m = *std::launder(reinterpret_cast<Ports::Model*>(gpu_model));
    VerilatedContext& context = *std::launder(reinterpret_cast<VerilatedContext*>(gpu_context));
    vsim_gpu::Hash hash{gpu_result[0], gpu_result[1]};
    // Runs to a time, with everything that happens on the way.
    const auto until = [&](uint64_t time) {
        while (m.eventsPending() && m.nextTimeSlot() < time) {
            context.time(m.nextTimeSlot());
            m.eval();
            if (context.gotFinish() || context.gotError() || m._aborted) return;
        }
        context.time(time);
    };
    for (uint32_t cycle = first; cycle < first + count; ++cycle) {
        if (gpu_result[7]) return;
        const uint64_t start = uint64_t{cycle} * 20;
        until(start + 1);
        vsim_gpu::Random random(seed + instance, cycle);
        Ports::seed(m, vsim_gpu::Seed{seed + instance});
        Ports::reset(m, cycle < 4);
        Ports::drive(m, random);
        m.eval();
        until(start + 5);
        Ports::clock(m, 0, true);
        m.eval();
        // Every other clock has half the speed and never moves together with another.
        for (unsigned n = 1; n < Ports::clocks; ++n) {
            until(start + 5 + n);
            Ports::clock(m, n, cycle & 1);
            m.eval();
        }
        until(start + 13);
        Ports::sample(m, hash);
        const uint32_t checks = Ports::count(m), kept[2] = {Ports::keep(m, 0), Ports::keep(m, 1)};
        const bool failed = Ports::failed(m, vsim_gpu::Any{});
        Ports::clock(m, 0, false);
        m.eval();
        if (context.gotFinish() || context.gotError() || m._aborted) {
            gpu_result[7] = 1;
            return;
        }
        gpu_result[0] = hash.a;
        gpu_result[1] = hash.b;
        gpu_result[2] = cycle + 1;
        gpu_result[4] = checks;
        gpu_result[5] = kept[0];
        gpu_result[6] = kept[1];
        if (failed && !gpu_result[3]) gpu_result[3] = cycle + 1;
    }
}
}

#ifndef VELOSIM_ON_GPU
// The same on the processor: instances, cycles, first seed and a file. Writes what velosim-gpu-model writes with --results.
int main(int argc, char** argv) {
    const auto number = [&](int i, uint32_t other) { return argc > i ? static_cast<uint32_t>(std::strtoul(argv[i], nullptr, 10)) : other; };
    const uint32_t instances = number(1, 1024), cycles = number(2, 1000), seed = number(3, 1);
    std::FILE* const out = argc > 4 ? std::fopen(argv[4], "w") : stdout;
    if (!out) {
        std::fprintf(stderr, "can't write %s\n", argv[4]);
        return 2;
    }
    for (uint32_t i = 0; i < instances; ++i) {
        std::memset(gpu_result, 0, sizeof gpu_result);
        gpu_start();
        try {
            gpu_run(i, 0, cycles, seed);
        } catch (...) {
            gpu_result[7] = 1;
        }
        std::fprintf(out, "%u %u", seed + i, gpu_result[7]);
        for (int w = 0; w < 7; ++w) std::fprintf(out, " %x", gpu_result[w]);
        std::fprintf(out, "\n");
        std::destroy_at(std::launder(reinterpret_cast<Ports::Model*>(gpu_model)));
        std::destroy_at(std::launder(reinterpret_cast<VerilatedContext*>(gpu_context)));
    }
    return out == stdout || !std::fclose(out) ? 0 : 2;
}
#endif
