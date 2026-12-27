#pragma once
// How VeloSim's own programs and the models that they generate report something. The text goes to LogForge if the program
// is linked with velosim_messages.cpp, which velosim_build does for models. Without it the text goes straight to stderr, and
// looks the same. LogForge isn't included here, because its header brings the network functions of the system and their
// names (send, bind, s_addr) into every model, and takes a second to compile.

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <sstream>
#include <string>
#include <string_view>

#ifndef VSIM_LOG
#define VSIM_LOG
namespace vsim_log {

enum class Level : int { info = 2, warning = 3, error = 4, fatal = 5 };  // LogForge's numbers

struct Receiver {
    // Prints a message on stderr and records it. It has been printed when this returns.
    void (*message)(Level level, std::string_view text);
    // Records text that the design has printed. Null unless somebody asked for a log (VELOSIM_LOG).
    void (*printed)(std::string_view text, uint64_t time);
};
inline Receiver receiver{};

// Never inlined, so that logic which can report something stays as small as it was.
#if defined(__GNUC__) || defined(__clang__)
#define VSIM_LOG_RARE [[gnu::cold, gnu::noinline]]
#define VSIM_LOG_COLD [[gnu::cold, gnu::noinline, gnu::format(printf, 1, 2)]]
#define VSIM_LOG_CALL [[gnu::noinline]]
#else
#define VSIM_LOG_RARE
#define VSIM_LOG_COLD
#define VSIM_LOG_CALL
#endif

// `text` includes the end of the line.
VSIM_LOG_RARE inline void message(Level level, std::string_view text) {
    if (receiver.message) return receiver.message(level, text);
    std::fwrite(text.data(), 1, text.size(), stderr);
    std::fflush(stderr);
}

inline std::string format(const char* form, va_list args) {
    va_list again;
    va_copy(again, args);
    const int size = std::vsnprintf(nullptr, 0, form, again);
    va_end(again);
    std::string text(size > 0 ? static_cast<size_t>(size) : 0, '\0');
    if (size > 0) std::vsnprintf(text.data(), text.size() + 1, form, args);
    return text;
}

VSIM_LOG_COLD inline void warning(const char* form, ...) {
    va_list args;
    va_start(args, form);
    message(Level::warning, format(form, args));
    va_end(args);
}
VSIM_LOG_COLD inline void error(const char* form, ...) {
    va_list args;
    va_start(args, form);
    message(Level::error, format(form, args));
    va_end(args);
}

// What the design prints. It goes to stdout here and now, in order with what C++ code prints there.
VSIM_LOG_CALL inline void print(std::string_view text, uint64_t time = 0) {
    std::fwrite(text.data(), 1, text.size(), stdout);
    if (receiver.printed) [[unlikely]] receiver.printed(text, time);
}
VSIM_LOG_COLD inline void printf(const char* form, ...) {
    va_list args;
    va_start(args, form);
    print(format(form, args));
    va_end(args);
}
#undef VSIM_LOG_COLD
#undef VSIM_LOG_CALL
#undef VSIM_LOG_RARE

// One message made of several pieces: say(Level::error) << "can't read " << path << "\n";
class say {
public:
    explicit say(Level l) : level(l) {}
    say(const say&) = delete;
    say& operator=(const say&) = delete;
    ~say() {
        const std::string whole = std::move(text).str();
        if (!whole.empty()) message(level, whole);
    }
    template <typename T> say& operator<<(const T& value) {
        text << value;
        return *this;
    }

private:
    Level level;
    std::ostringstream text;
};

}  // namespace vsim_log
#endif
