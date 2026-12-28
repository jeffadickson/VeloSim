// Reads the text form of LLVM IR (what `clang++ -S -emit-llvm` writes), as far as models of VeloSim use it.
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace velosim::gpu::ir {

struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};

/// Memory of one instance as the GPU sees it. A pointer is a byte address in 32 bits; in memory it takes 8 bytes, as on the
/// processor. Constants are shared by all instances and have addresses of their own.
inline constexpr uint32_t kFirstGlobal = 144;            // The words below hold the state of the instance: see interpret.hpp
inline constexpr uint32_t kConstantBase = 0x80000000u;
inline constexpr uint32_t kFunctionBase = 0xF0000000u;   // Address of function number n: kFunctionBase + 16 * n

struct Type {
    enum class Kind { Void, Int, Ptr, Float, Double, Array, Struct, Vector, Other };
    Kind kind = Kind::Void;
    unsigned bits = 0;                                    // Int
    uint64_t count = 0;                                   // Array, Vector
    bool packed = false;                                  // Struct
    std::vector<const Type*> parts{};                     // Array, Vector: the element. Struct: the members

    bool scalar() const { return kind == Kind::Int || kind == Kind::Ptr || kind == Kind::Float || kind == Kind::Double; }
    /// Width of a scalar as the GPU holds it.
    unsigned width() const { return kind == Kind::Int ? bits : kind == Kind::Double ? 64 : 32; }
    unsigned limbs() const { return (width() + 31) / 32; }
};

uint64_t size_of(const Type& t);                          // With the padding at its end
uint64_t align_of(const Type& t);
uint64_t offset_of(const Type& structure, size_t member);
/// The scalars that a value of this type consists of, in order.
void flatten(const Type& t, std::vector<const Type*>& out);

/// An operand: a local value, or a constant whose scalars are known. No limbs stands for undefined.
struct Value {
    const Type* type = nullptr;
    int local = -1;
    unsigned align = 0;                                   // Of an argument that is a pointer, if known
    std::vector<std::vector<uint32_t>> scalars{};
};

struct Inst {
    std::string op;
    int result = -1;
    const Type* type = nullptr;                           // Of the result. For a store, of what is stored
    std::vector<Value> args;
    std::vector<int> blocks;                              // Targets, or where the values of a phi come from
    std::string name;                                     // Predicate, called function or operation of atomicrmw
    std::vector<uint64_t> indexes;                        // extractvalue, insertvalue, shufflevector (~0: undefined)
    const Type* element = nullptr;                        // getelementptr: the source type. alloca: the allocated type
    unsigned align = 0;
    uint32_t frame = 0;                                   // alloca: offset in the frame of the function
};

struct Block {
    std::string label;
    std::vector<Inst> insts{};
};

struct Function {
    std::string name;
    const Type* result = nullptr;
    std::vector<int> params;
    std::vector<Block> blocks;
    std::vector<const Type*> locals;                      // Types of all local values
    std::unordered_map<std::string, int> local_ids;
    uint32_t frame = 0;                                   // Bytes of its alloca instructions
};

struct Global {
    std::string name;
    const Type* type = nullptr;
    bool constant = false;
    uint32_t address = 0;
    std::string initial{};                                // Text, empty for external ones
};

struct Module {
    std::vector<Global> globals;
    std::unordered_map<std::string, size_t> global_ids;
    std::vector<Function> functions;
    std::unordered_map<std::string, size_t> function_ids; // Defined ones
    std::vector<std::string> function_names;              // All, in the order of their addresses
    std::unordered_map<std::string, uint32_t> function_addresses;
    std::vector<std::string> constructors;                // @llvm.global_ctors
    std::vector<uint8_t> memory;                          // First content of the variables of one instance, from address 0
    std::vector<uint8_t> constants;                       // From kConstantBase

    std::map<std::string, const Type*> named_types;
    std::vector<std::unique_ptr<Type>> types;

    /// Whether a function only prints a message. That has no use on the GPU, so it does nothing there.
    static bool only_prints(const std::string& name) { return name.starts_with("@_ZN8vsim_log") || name.starts_with("@_ZNK16VerilatedContext18qualifierViolation") || name.find("CaseMultiViolation") != std::string::npos || name.find("CaseNoneViolation") != std::string::npos; }
    /// A defined function that has something to do.
    const Function* find(const std::string& name) const {
        if (only_prints(name)) return nullptr;
        const auto it = function_ids.find(name);
        return it == function_ids.end() ? nullptr : &functions[it->second];
    }
};

Module parse(const std::string& text);

} // namespace velosim::gpu::ir
