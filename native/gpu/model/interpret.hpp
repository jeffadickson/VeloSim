// Runs functions of a module on the processor: the constructor of a model, to get the state that every instance on the GPU starts
// from, and whole tests, to check the shader.
#pragma once

#include "llvm_ir.hpp"

#include <span>

namespace velosim::gpu::ir {

/// Why an instance stopped. The shader and the interpreter use the same numbers.
enum class Stop : uint32_t {
    Running = 0,
    Thrown = 1,         // $finish, $stop, $fatal and errors that end a simulation
    Unsupported = 2,    // An instruction or a function that the GPU doesn't have
    Unreachable = 3,
    NoMemory = 4,       // The heap or the stack of the instance is full
    BadAddress = 5,
    TooDeep = 6,        // A function that calls itself, more often than the shader has copies of it
    Register = 7,       // An address that isn't known in advance leads to a word that is kept in a register
};

/// Fixed words at the start of an instance's memory.
enum Word : uint32_t { kStopWord = 0, kStopDetailWord = 1, kHeapWord = 2, kHeapEndWord = 3, kFreeWords = 4 };

/// Allocated memory has 16 bytes in front that keep its class. Classes 0 to 15 are 16 to 256 bytes, the ones behind powers of two.
/// Free pieces of a class are a list that starts in word kFreeWords + class.
inline constexpr uint32_t kSizeClasses = 28;

struct Memory {
    std::vector<uint8_t> bytes; // One instance, from address 0
    uint32_t stack = 0;         // Where the stack starts
};
/// The variables of the module with a heap and a stack behind them.
Memory make_memory(const Module& m, uint32_t heap_bytes, uint32_t stack_bytes);

/// Gives it a stack of another size, and leaves out what is free in the heap if nothing will be allocated any more.
void resize(Memory& memory, uint32_t stack_bytes, bool keep_heap);

/// How often each word of the memory was read or written: by instructions that name its address, and by others.
struct Profile { std::vector<uint32_t> named, reached; };

/// Calls a function whose arguments are 32-bit numbers. Returns why it stopped, and writes that into the memory.
Stop interpret(const Module& m, Memory& memory, const std::string& function, std::span<const uint32_t> arguments, std::string* why = nullptr, Profile* profile = nullptr);

/// Whether a memset, memcpy or memmove is short and its addresses are known, so that the shader can name each word.
bool names_words(const Inst& in, bool set);

/// Functions of the C and C++ runtime that both have.
enum class Known { No, New, Delete, Copy, Move, Fill, Compare, Length, Zero, One, Nothing, Throw, Text };
Known known_function(const std::string& name);

} // namespace velosim::gpu::ir
