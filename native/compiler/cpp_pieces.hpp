// Moves large function bodies out of a generated model or a runtime header, so that several compilers can share them.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace velosim::compiler {

struct PieceOptions {
    /// Functions with fewer tokens stay in the header, where every caller can inline them.
    size_t min_tokens = 1200;
    /// The same for functions of classes inside another class. Virtual functions in the header are compiled again by
    /// every file that uses their class.
    size_t min_nested_tokens = 1200;
    /// Also move functions of namespaces. Otherwise only member functions move.
    bool namespace_functions = false;
    /// Constructors of classes with at least this many tokens always move and are compiled without optimization. They run
    /// once, and setting tens of thousands of members takes the optimizer from half a minute to over 20 minutes. 0: none.
    size_t plain_constructor_class = 0;
    /// When set, `#line` directives point compilers and profilers at this file, which must hold the original text.
    std::string line_file;
};

struct MovedFunction {
    std::string text;   // A complete definition with its namespaces and preprocessor conditions.
    size_t tokens = 0;  // Its size with small functions that it calls, as a guide to the compile time.
    bool plain = false; // A constructor that moved because of `plain_constructor_class`
};

struct Pieces {
    std::string header;  // The original text with declarations in place of the moved bodies.
    std::vector<MovedFunction> moved;
    std::string error;   // Not empty: the text has a form that can't be divided. Use it as it was.
};

/// Blanks the lines between `#ifdef name` and its `#endif`, for a build without `name`. Line numbers stay the same.
/// Leaves a block with an `#else` alone.
void drop_blocks(std::string& source, std::string_view name);

Pieces divide_header(std::string_view source, const PieceOptions& options);

/// Deals functions out to at most `count` groups of similar size. Neighbours stay in source order inside a group.
std::vector<std::vector<size_t>> balance(const std::vector<MovedFunction>& moved, size_t count);

/// The same with neighbors kept together, so that the functions of a class share its templates. The groups differ in size
/// by up to one function.
std::vector<std::vector<size_t>> in_order(const std::vector<MovedFunction>& moved, size_t count);

} // namespace velosim::compiler
