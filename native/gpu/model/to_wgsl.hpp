// Writes a WGSL compute shader that runs a function of an LLVM module on every instance.
#pragma once

#include "interpret.hpp"

namespace velosim::gpu::ir {

struct Shader {
    std::string source;
    size_t functions = 0;
    /// Characters of the shader if every call is replaced by the function. GPUs have no calls, so this is what a driver works on.
    uint64_t inlined = 0;
    uint32_t stack = 0;     // Bytes of stack that it needs at most
    bool allocates = false; // Whether it needs a heap
    /// What the numbers in kStopDetailWord mean, for Stop::Unsupported, Stop::Unreachable and Stop::TooDeep.
    std::vector<std::string> details;
    std::vector<uint8_t> constants; // What binding 2 holds
};

/// The function takes (instance, first, count, seed), all 32-bit numbers, and returns nothing.
///
/// Bindings of group 0: 0 the uniform {instances, first, count, seed}, 1 the memory of all instances (word w of instance i
/// is at w * instances + i), 2 the constants.
///
/// `start` is the memory that the instances start from: pointers to functions in it tell what a call through a pointer can reach.
/// `registers` are the words of the memory that the shader keeps in registers during a call. If an address that isn't known in advance leads
/// to one of them, the instance stops with Stop::Register.
/// Functions that call themselves are written `copies` times; an instance that goes deeper stops with Stop::TooDeep.
Shader to_wgsl(const Module& m, const std::string& function, const Memory& start, int copies = 2, std::vector<uint32_t> registers = {}, unsigned workgroup_size = 64);

} // namespace velosim::gpu::ir
