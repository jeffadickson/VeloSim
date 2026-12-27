#pragma once
// Files that a model or a tool of VeloSim reads and writes as a whole. Each step that can fail returns a Result of RailwayForge,
// so a caller can't miss a failure. Nothing here belongs into logic that runs every clock cycle.

#include "velosim_log.hpp"
#include "velosim_railway.hpp"

#include <fstream>
#include <iterator>
#include <string>

#ifndef VSIM_FILES
#define VSIM_FILES
namespace vsim_log {

// What went wrong, as it is printed. After an error the program can't go on, after a warning it can.
struct Failure {
    Level level;
    std::string text;
};
template <class T> using Result = vsim_railway::Result<T, Failure>;
using Done = vsim_railway::UnitResult<Failure>;
inline Done done() { return Done::ok(); }

// Reports a failure. False if the program can't go on.
[[nodiscard]] inline bool settle(const Done& result) {
    const Failure* failure = result.try_error();
    if (!failure) return true;
    message(failure->level, failure->text);
    return failure->level < Level::error;
}
inline void report(const Done& result) { static_cast<void>(settle(result)); }

// `failure` is what to say if the file can't be read.
[[nodiscard]] inline Result<std::string> read_file(const std::string& name, Failure failure) {
    std::ifstream in(name, std::ios::binary);
    if (!in) return Result<std::string>::err(std::move(failure));
    return Result<std::string>::ok(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// `failure` is what to say if the file can't be written, also if there is no room for all of it.
[[nodiscard]] inline Done write_file(const std::string& name, const std::string& text, Failure failure) {
    std::ofstream out(name, std::ios::binary);
    if (out) out.write(text.data(), static_cast<std::streamsize>(text.size())), out.close();
    return out ? done() : Done::err(std::move(failure));
}

}  // namespace vsim_log
#endif
