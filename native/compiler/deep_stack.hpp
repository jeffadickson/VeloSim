// Runs work on a thread with a large stack.
//
// The code generator follows statements and expressions by recursion. The front end limits how deep a design can nest, but
// a design at that limit needs more stack than a program starts with: 8 MB on Linux and macOS, 1 MB on Windows. Running out
// ends the program without a message.
#pragma once
#include <functional>

namespace velosim::compiler {

/// Runs `work` to its end and passes on what it throws. Work that is already on a deep stack stays on its thread. The stack
/// is reserved address space, and only the part that gets used takes memory.
void on_deep_stack(const std::function<void()>& work);

} // namespace velosim::compiler
