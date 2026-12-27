// See model_build.hpp.
#include "model_build.hpp"

#include "cpp_pieces.hpp"
#include "velosim_log.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <mutex>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <thread>

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <spawn.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace velosim::compiler {
namespace {

namespace fs = std::filesystem;
using Args = std::vector<std::string>;
using vsim_log::Level;
using vsim_log::say;

// What connects a model to LogForge, embedded at configure time. The command of the caller doesn't need to know about it.
const unsigned char kMessagesCpp[] = {
#include "velosim_messages_data.inc"
    0x00};
const unsigned char kLogHpp[] = {
#include "velosim_log_data.inc"
    0x00};
const unsigned char kLogForgeHpp[] = {
#include "logforge_data.inc"
    0x00};
template <size_t N> std::string embedded(const unsigned char (&bytes)[N]) { return {reinterpret_cast<const char*>(bytes), N - 1}; }

// One compiler per this many tokens of moved code. Every file costs the time to read the header again.
constexpr size_t kTokensPerFile = 60'000, kLargestFile = 250'000;
constexpr size_t kModelTokens = 1200, kRuntimeTokens = 200;
// A model with this many virtual functions contains a class library such as UVM.
constexpr size_t kClassLibrary = 500;
// There, larger functions of the model move too, because each part would compile all that its own functions reach.
constexpr size_t kLibraryTokens = 60;
// LLVM settings for generated code, which has far larger functions and blocks than people write. They are internal to LLVM
// and may be missing in another version, so each one is tried out before it is used.
// The instruction scheduler compares every load and store of a block with every other one until it has seen this many.
// With the default of 1000 that is a third of the compile time. The machine code is the same.
constexpr const char* kTuning = "-dag-maps-huge-region=50";
// The function that calls all clocked processes has thousands of branches in a large design. Copying blocks to skip some
// of them is half of its compile time. Smaller models keep that optimization.
constexpr const char* kHugeTuning = "-jump-threading-threshold=1";
constexpr size_t kHugeFunction = 1'000'000;
// The constructor of a large model clears every wide register in a loop of its own. LLVM's strength reduction looks at all
// loops of a function together, even where it changes nothing, which takes four minutes for 16,000 of them.
constexpr const char* kStartTuning = "-disable-lsr";
constexpr const char* kRuntime = "velosim_verilated.hpp";
// Raise this when the layout of the cache changes.
constexpr const char* kCacheVersion = "3";

[[noreturn]] void fail(const std::string& what) { throw std::runtime_error(what); }

std::string environment(const char* name) {
    const char* value = std::getenv(name);
    return value ? value : "";
}

unsigned long process_id() {
#if defined(_WIN32)
    return GetCurrentProcessId();
#else
    return static_cast<unsigned long>(getpid());
#endif
}

std::string read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) fail("cannot read " + path.string());
    std::ostringstream text;
    text << in.rdbuf();
    return std::move(text).str();
}

void write(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
    out.close();
    if (!out) fail("cannot write " + path.string());
}

struct Hash {
    uint64_t a = 14695981039346656037ULL, b = 0x9e3779b97f4a7c15ULL;
    void add(std::string_view text) {
        for (const char c : text) {
            a = (a ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
            b = (b + static_cast<unsigned char>(c)) * 0xff51afd7ed558ccdULL;
            b ^= b >> 32;
        }
        a = (a ^ 0x100 ^ text.size()) * 1099511628211ULL;  // Keeps "ab","c" apart from "a","bc".
        b ^= a;
    }
    std::string hex() const {
        char out[33];
        std::snprintf(out, sizeof out, "%016llx%016llx", static_cast<unsigned long long>(a), static_cast<unsigned long long>(b));
        return out;
    }
};

// Runs a program and waits for it. With `log`, its output goes to that file.
int run(const Args& args, const fs::path& log = {}) {
#if defined(_WIN32)
    std::string line;
    for (const std::string& arg : args) {
        if (!line.empty()) line += ' ';
        line += '"';
        size_t slashes = 0;
        for (const char c : arg) {
            if (c == '"') line.append(slashes + 1, '\\');
            slashes = c == '\\' ? slashes + 1 : 0;
            line += c;
        }
        line.append(slashes, '\\').append("\"");
    }
    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    STARTUPINFOA start{};
    start.cb = sizeof start;
    HANDLE file = INVALID_HANDLE_VALUE;
    if (!log.empty()) {
        file = CreateFileA(log.string().c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) return 127;
        start.dwFlags = STARTF_USESTDHANDLES;
        start.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        start.hStdOutput = start.hStdError = file;
    }
    PROCESS_INFORMATION process{};
    const BOOL ok = CreateProcessA(nullptr, line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &start, &process);
    DWORD status = 127;
    if (ok) {
        WaitForSingleObject(process.hProcess, INFINITE);
        GetExitCodeProcess(process.hProcess, &status);
        CloseHandle(process.hProcess);
        CloseHandle(process.hThread);
    }
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    return static_cast<int>(status);
#else
    std::vector<char*> argv;
    for (const std::string& arg : args) argv.push_back(const_cast<char*>(arg.c_str()));
    argv.push_back(nullptr);
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    if (!log.empty()) {
        posix_spawn_file_actions_addopen(&actions, 1, log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        posix_spawn_file_actions_adddup2(&actions, 1, 2);
    }
    pid_t pid = 0;
    const int error = posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    if (error) return 127;
    int status = 0;
    while (waitpid(pid, &status, 0) < 0)
        if (errno != EINTR) return 127;
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
#endif
}

struct Command {
    std::string compiler;
    Args flags;      // For every compiler call
    Args sources;    // C++ files
    Args rest;       // Objects, libraries, linker options: everything else, in order
    std::string output;
};

bool has_suffix(const std::string& name, std::initializer_list<const char*> list) {
    std::string end = fs::path(name).extension().string();
    std::transform(end.begin(), end.end(), end.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return std::any_of(list.begin(), list.end(), [&](const char* s) { return end == s; });
}

Command parse(const Args& args) {
    Command c;
    c.compiler = args.at(0);
    const std::string name = fs::path(c.compiler).filename().string();
    if (name.rfind("clang", 0) != 0 || name.rfind("clang-cl", 0) == 0) fail("the compiler isn't clang++");
    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        const auto value = [&] {
            if (i + 1 >= args.size()) fail("no value for " + a);
            return args[++i];
        };
        if (a == "-o") c.output = value();
        else if (a == "-c" || a == "-S" || a == "-E" || a == "-fsyntax-only" || a == "-x" || a == "-" || a[0] == '@' || a == "-MF" ||
                 a == "-MD" || a == "-MMD" || a.rfind("-ftime-trace", 0) == 0 || a.rfind("-save-temps", 0) == 0 || a == "-include-pch")
            fail("the command uses " + a);
        else if (a == "-I" || a == "-D" || a == "-U" || a == "-include" || a == "-isystem" || a == "-iquote" || a == "-target" ||
                 a == "-Xclang" || a == "-mllvm" || a == "-arch" || a == "-isysroot") {
            c.flags.push_back(a);
            c.flags.push_back(value());
        } else if (a == "-Xlinker" || a == "-L" || a == "-l" || a == "-framework" || a == "-T" || a == "-u" || a == "-z") {
            c.rest.push_back(a);
            c.rest.push_back(value());
        } else if (a[0] != '-') {
            if (has_suffix(a, {".cpp", ".cc", ".cxx"})) c.sources.push_back(a);
            else if (has_suffix(a, {".c", ".s", ".hpp", ".h"})) fail("the command compiles " + a);
            else c.rest.push_back(a);
        } else if (a.rfind("-l", 0) == 0 || a.rfind("-L", 0) == 0 || a.rfind("-Wl,", 0) == 0 || a == "-shared" || a == "-rdynamic" ||
                   a.rfind("-static", 0) == 0) {
            c.rest.push_back(a);
        } else {
            c.flags.push_back(a);
        }
    }
    if (c.output.empty() || c.sources.empty()) fail("the command doesn't build a program from sources");
    return c;
}

bool contains_word(const std::string& text, const std::string& word) {
    const auto part = [](char ch) { return std::isalnum(static_cast<unsigned char>(ch)) || ch == '_'; };
    for (size_t at = text.find(word); at != text.npos; at = text.find(word, at + 1))
        if ((at == 0 || !part(text[at - 1])) && (at + word.size() == text.size() || !part(text[at + word.size()]))) return true;
    return false;
}

// The include folders of a command, in search order.
std::vector<fs::path> include_folders(const Args& flags) {
    std::vector<fs::path> out;
    for (size_t i = 0; i < flags.size(); ++i) {
        if (flags[i] == "-I" || flags[i] == "-iquote" || flags[i] == "-isystem") out.emplace_back(flags[++i]);
        else if (flags[i].rfind("-I", 0) == 0) out.emplace_back(flags[i].substr(2));
    }
    return out;
}

fs::path cache_root() {
    if (const std::string set = environment("VELOSIM_CACHE"); !set.empty()) return set;
#if defined(_WIN32)
    if (const std::string local = environment("LOCALAPPDATA"); !local.empty()) return fs::path(local) / "velosim" / "cache";
#else
    if (const std::string cache = environment("XDG_CACHE_HOME"); !cache.empty()) return fs::path(cache) / "velosim";
    if (const std::string home = environment("HOME"); !home.empty()) return fs::path(home) / ".cache" / "velosim";
#endif
    fail("no folder for the cache, set VELOSIM_CACHE");
}

class Build {
public:
    Build(const Args& args, const BuildOptions& options) : command(parse(args)), opt(options) {
        jobs = opt.jobs ? opt.jobs : static_cast<unsigned>(std::strtoul(environment("VELOSIM_JOBS").c_str(), nullptr, 10));
        if (!jobs) jobs = std::max(1u, std::thread::hardware_concurrency());
    }

    // Runs the command as it is, only with the object that connects the model to LogForge.
    int run_undivided(Args args) {
        folder = cache_root();
        fs::create_directories(folder);
        if (const fs::path object = messages_object(); !object.empty()) args.push_back(object.string());
        return run(args);
    }

    int run_all() {
        divide();
        messages = std::async(std::launch::async, [this] { return messages_object(); });
        prepare_runtime();
        plan();
        compile();
        return link();
    }

private:
    struct Job {
        std::string name;
        Args args;          // Without "-o <object>"
        fs::path object;
        size_t size = 0;    // Large ones start first.
        fs::path publish;   // Not empty: the object belongs to the cache and goes there when it is complete.
        std::string key;    // Not empty: the object can be kept for the next build with the same key.
    };

    Command command;
    BuildOptions opt;
    unsigned jobs = 1;
    fs::path model, folder, cache;
    fs::path pch;  // The precompiled header for files that use the model
    std::string header, prefix;  // The divided model header, and its includes of the runtime
    std::vector<MovedFunction> moved;
    bool class_library = false;
    Args tuning, huge_tuning, start_tuning;  // kTuning, kHugeTuning and kStartTuning, if this compiler knows them
    std::vector<Job> work;
    std::vector<fs::path> objects;
    std::string runtime_key;
    std::future<fs::path> messages;
    std::mutex printing;

    void report(const std::string& what, std::chrono::steady_clock::time_point since) {
        if (!opt.times) return;
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - since).count();
        char time[32];
        std::snprintf(time, sizeof time, "%7.2f s  ", s);
        const std::lock_guard lock(printing);
        say(Level::info) << "velosim_build: " << time << what << "\n";
    }

    void divide() {
        const auto start = std::chrono::steady_clock::now();
        model = fs::absolute(opt.model).lexically_normal();
        std::string source = read(model);
        PieceOptions pieces;
        size_t virtuals = 0;
        for (size_t at = source.find("\n  virtual "); at != source.npos; at = source.find("\n  virtual ", at + 1)) ++virtuals;
        class_library = virtuals >= kClassLibrary;
        // Every part needs the same templates of the library, so together they take twice the time of one file.
        if (class_library && jobs < 3) fail("a class library takes longer in parts with fewer than 3 jobs");
        // Without optimization nothing is inlined, so no function needs to stay in the header.
        const auto level = std::find_if(command.flags.rbegin(), command.flags.rend(), [](const std::string& f) { return f.rfind("-O", 0) == 0; });
        const bool optimized = level != command.flags.rend() && *level != "-O0";
        pieces.min_tokens = !class_library ? kModelTokens : optimized ? kLibraryTokens : 1;
        pieces.min_nested_tokens = class_library ? 1 : kModelTokens;
        pieces.plain_constructor_class = 200'000;
        pieces.line_file = model.generic_string();
        if (std::none_of(command.flags.begin(), command.flags.end(),
                         [](const std::string& f) { return f.find("VELOSIM_CHECK_SETTLE") != f.npos; }))
            drop_blocks(source, "VELOSIM_CHECK_SETTLE");
        Pieces divided = divide_header(source, pieces);
        if (!divided.error.empty()) fail(divided.error);
        header = std::move(divided.header);
        moved = std::move(divided.moved);
        // The runtime headers that the model includes are compiled ahead.
        std::istringstream lines(source.substr(0, std::min<size_t>(source.size(), 8192)));
        for (std::string line; std::getline(lines, line);) {
            if (line.rfind("struct", 0) == 0 || line.rfind("namespace", 0) == 0) break;
            if (line.rfind("#include \"velosim_", 0) == 0) prefix += line + "\n";
        }
        if (prefix.find(kRuntime) == prefix.npos) fail("the model doesn't use the runtime");
        folder = model.parent_path() / (model.stem().string() + ".pieces");
        fs::create_directories(folder);
        report("divide the model: " + std::to_string(moved.size()) + " functions moved", start);
    }

    fs::path find_header(const std::string& name) const {
        std::error_code ec;
        if (fs::is_regular_file(model.parent_path() / name, ec)) return model.parent_path() / name;
        for (const fs::path& dir : include_folders(command.flags))
            if (fs::is_regular_file(dir / name, ec)) return dir / name;
        return {};
    }

    // The runtime as a precompiled header without its large functions, and objects with those functions. They depend
    // only on the runtime and the compiler, so every model shares them.
    void prepare_runtime() {
        const auto start = std::chrono::steady_clock::now();
        std::vector<std::pair<std::string, std::string>> headers;
        std::vector<std::string> wanted;
        const auto want = [&](const std::string& text) {
            std::istringstream lines(text);
            for (std::string line; std::getline(lines, line);) {
                const size_t open = line.find("#include \"");
                if (open == line.npos || line.find_first_not_of(" \t") != open) continue;
                const std::string name = line.substr(open + 10, line.find('"', open + 10) - open - 10);
                if (std::find(wanted.begin(), wanted.end(), name) == wanted.end()) wanted.push_back(name);
            }
        };
        want(prefix);
        for (size_t i = 0; i < wanted.size(); ++i) {
            const fs::path path = find_header(wanted[i]);
            if (path.empty()) continue;  // Behind a condition that is off. If not, the compiler says so.
            headers.emplace_back(wanted[i], read(path));
            want(headers.back().second);
        }
        // Definitions that the runtime never mentions, such as the host's settings, don't matter to it.
        Args flags;
        for (size_t i = 0; i < command.flags.size(); ++i) {
            const std::string& f = command.flags[i];
            if (f == "-I" || f == "-iquote") { ++i; continue; }
            if (f.rfind("-I", 0) == 0) continue;
            if (f.rfind("-D", 0) == 0 || f.rfind("-U", 0) == 0) {
                const std::string text = f.size() > 2 ? f.substr(2) : command.flags[++i];
                const std::string name = text.substr(0, text.find_first_of("=("));
                if (name.empty()) fail("empty definition");
                if (name[0] != '_' && std::none_of(headers.begin(), headers.end(), [&](const auto& h) { return contains_word(h.second, name); })) continue;
                flags.push_back(f.substr(0, 2) + text);
                continue;
            }
            flags.push_back(f);
        }
        const fs::path root = cache_root();
        fs::create_directories(root);
        Hash hash;
        hash.add(kCacheVersion);
        hash.add(kTuning);
        hash.add(kHugeTuning);
        hash.add(kStartTuning);
        hash.add(prefix);
        for (const auto& [name, text] : headers) { hash.add(name); hash.add(text); }
        for (const std::string& f : flags) hash.add(f);
        hash.add(compiler_identity(root, flags));
        runtime_key = hash.hex();
        cache = root / runtime_key;
        fs::create_directories(cache);

        PieceOptions pieces;
        pieces.min_tokens = kRuntimeTokens;
        pieces.namespace_functions = true;
        std::vector<MovedFunction> functions;
        for (auto& [name, text] : headers) {
            if (name == kRuntime) {
                Pieces divided = divide_header(text, pieces);
                if (!divided.error.empty()) fail("runtime: " + divided.error);
                text = std::move(divided.header);
                functions = std::move(divided.moved);
            }
            place(cache / name, text);
        }
        place(cache / "runtime.hpp", "#pragma once\n" + prefix);
        const auto groups = balance(functions, 2);
        for (size_t g = 0; g < groups.size(); ++g) {
            std::string text;
            for (const size_t i : groups[g]) text += functions[i].text;
            place(cache / ("runtime" + std::to_string(g) + ".cpp"), text);
        }
        pch = cache / "runtime.pch";
        Args base{command.compiler};
        base.insert(base.end(), flags.begin(), flags.end());
        base.push_back("-I" + cache.string());
        tuning = known_tuning(base, "tuning", {kTuning});
        huge_tuning = known_tuning(base, "huge", {kHugeTuning});
        start_tuning = known_tuning(base, "start", {kStartTuning});
        if (!fs::exists(pch)) {
            forget_old(root);
            const fs::path part = temporary(pch);
            Args args = base;
            // Without time stamps, so that a copy of the same header made later still fits.
            precompile(args, cache / "runtime.hpp", part);
            const fs::path log = folder / "runtime.log";
            if (run(args, log) != 0) fail("the runtime header can't be precompiled, see " + log.string());
            publish(part, pch);
            report("precompile the runtime (once per compiler and options)", start);
        } else {
            std::error_code ignored;
            fs::last_write_time(cache / "runtime.hpp", fs::file_time_type::clock::now(), ignored);  // In use
        }
        for (size_t g = 0; g < groups.size(); ++g) {
            const std::string name = "runtime" + std::to_string(g);
            const fs::path object = cache / (name + ".o");
            objects.push_back(object);
            if (fs::exists(object)) continue;
            Job job;
            job.name = name + ".cpp (once per compiler and options)";
            job.args = base;
            job.args.insert(job.args.end(), {"-include-pch", pch.string(), "-c", (cache / (name + ".cpp")).string()});
            job.object = temporary(object);
            job.publish = object;
            job.size = kTokensPerFile;
            work.push_back(std::move(job));
        }
    }

    // velosim_messages.cpp as an object, compiled once per compiler and options. Empty if it can't be compiled. Then
    // messages look the same, but don't go through LogForge.
    fs::path messages_object() {
        try {
            const auto start = std::chrono::steady_clock::now();
            Args flags;
            for (size_t i = 0; i < command.flags.size(); ++i) {
                const std::string& f = command.flags[i];
                if (f == "-I" || f == "-iquote" || f == "-isystem" || f == "-include" || f == "-D" || f == "-U") { ++i; continue; }
                if (f.rfind("-I", 0) == 0 || f.rfind("-D", 0) == 0 || f.rfind("-U", 0) == 0 || f.rfind("-O", 0) == 0 || f.rfind("-W", 0) == 0 ||
                    f == "-fno-exceptions" || f == "-fno-rtti") continue;
                flags.push_back(f);
            }
            if (std::none_of(flags.begin(), flags.end(), [](const std::string& f) { return f.rfind("-std=", 0) == 0; })) flags.push_back("-std=c++26");
            flags.insert(flags.end(), {"-O1", "-w"});
            const std::vector<std::pair<const char*, std::string>> sources{
                {"velosim_messages.cpp", embedded(kMessagesCpp)}, {"velosim_log.hpp", embedded(kLogHpp)}, {"logforge.hpp", embedded(kLogForgeHpp)}};
            const fs::path root = cache_root();
            fs::create_directories(root);
            Hash hash;
            hash.add(kCacheVersion);
            for (const auto& [name, text] : sources) hash.add(text);
            for (const std::string& f : flags) hash.add(f);
            hash.add(compiler_identity(root, flags, "messages.log"));
            const fs::path own = root / hash.hex(), object = own / "messages.o";
            std::error_code ignored;
            if (fs::exists(object)) {
                fs::last_write_time(object, fs::file_time_type::clock::now(), ignored);  // In use
                return object;
            }
            fs::create_directories(own);
            for (const auto& [name, text] : sources) place(own / name, text);
            const fs::path part = temporary(object);
            Args args{command.compiler};
            args.insert(args.end(), flags.begin(), flags.end());
            args.insert(args.end(), {"-c", (own / "velosim_messages.cpp").string(), "-o", part.string()});
            if (run(args, own / "messages.log") != 0) fail("see " + (own / "messages.log").string());
            publish(part, object);
            report("compile the connection to LogForge (once per compiler and options)", start);
            return object;
        } catch (const std::exception& e) {
            say(Level::warning) << "velosim_build: the model's messages don't go through LogForge, " << e.what() << "\n";
            return {};
        }
    }

    // Tries every setting once per compiler, on an empty file.
    Args known_tuning(const Args& base, const std::string& name, std::initializer_list<const char*> settings) {
        const fs::path list = cache / (name + ".txt");
        if (!fs::exists(list)) {
            std::string known;
            for (const char* setting : settings) {
                const fs::path object = temporary(cache / "tuning.o");
                Args args = base;
                args.insert(args.end(), {"-mllvm", setting, "-c", (cache.parent_path() / "empty.cpp").string(), "-o", object.string()});
                if (run(args, folder / "tuning.log") == 0) known += std::string(setting) + "\n";
                std::error_code ignored;
                fs::remove(object, ignored);
            }
            place(list, known);
        }
        Args out;
        std::istringstream lines(read(list));
        for (std::string line; std::getline(lines, line);) out.insert(out.end(), {"-mllvm", line});
        return out;
    }

    // Adds the arguments that precompile a header. The templates it uses are expanded there once, not in every file.
    static void precompile(Args& args, const fs::path& from, const fs::path& to) {
        args.insert(args.end(), {"-fpch-instantiate-templates", "-Xclang", "-fno-pch-timestamp", "-x", "c++-header", from.string(),
                                 "-o", to.string()});
    }

    // What the compiler is and which processor it compiles for, also with -march=native.
    std::string compiler_identity(const fs::path& root, const Args& flags, const char* log_name = "compiler.log") {
        const fs::path empty = root / "empty.cpp";
        place(empty, "");
        Args args{command.compiler};
        args.insert(args.end(), flags.begin(), flags.end());
        args.insert(args.end(), {"-###", "-c", empty.string(), "-o", "empty.o"});
        const fs::path log = folder / log_name;
        if (run(args, log) != 0) fail("the compiler doesn't answer, see " + log.string());
        std::string text = read(log);
        for (const std::string option : {"-fdebug-compilation-dir=", "-fcoverage-compilation-dir="})
            for (size_t at = text.find(option); at != text.npos; at = text.find(option, at))
                text.erase(at, text.find('"', at) - at);
        return text;
    }

    static fs::path temporary(const fs::path& path) {
        static std::atomic<unsigned> count{0};
        return path.string() + "." + std::to_string(process_id()) + "-" + std::to_string(count++) + ".tmp";
    }

    // Makes a complete file visible under its name. Another build may have been first, and then its file stays.
    static void publish(const fs::path& part, const fs::path& path) {
        std::error_code ec;
        fs::create_hard_link(part, path, ec);
        if (ec && !fs::exists(path)) fs::rename(part, path);
        fs::remove(part, ec);
    }
    static void place(const fs::path& path, const std::string& text) {
        if (fs::exists(path)) return;
        const fs::path part = temporary(path);
        write(part, text);
        publish(part, path);
    }

    // Removes runtimes that no build has used for two weeks.
    static void forget_old(const fs::path& root) {
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(root, ec)) {
            const std::string name = entry.path().filename().string();
            if (name.size() != 32 || name.find_first_not_of("0123456789abcdef") != name.npos) continue;
            auto used = fs::last_write_time(entry.path() / "runtime.hpp", ec);
            if (ec) used = fs::last_write_time(entry.path() / "messages.o", ec);
            if (!ec && fs::file_time_type::clock::now() - used > std::chrono::hours(14 * 24)) fs::remove_all(entry.path(), ec);
        }
    }

    void plan() {
        const std::string name = model.filename().string();
        write(folder / name, "#pragma once\n#define VELOSIM_MODEL_PIECES\n#include \"runtime.hpp\"\n#line 1 \"" + model.generic_string() + "\"\n" + header);
        size_t tokens = 0;
        for (const MovedFunction& f : moved) tokens += f.tokens;
        // Several files per processor, so that one long file at the end doesn't leave the others idle. Huge models get
        // more, because the memory of a compiler grows with its file.
        auto groups = class_library ? in_order(moved, std::min<size_t>(tokens / kTokensPerFile + 1, jobs))
                                    : balance(moved, std::max(std::min<size_t>(tokens / kTokensPerFile + 1, size_t{jobs} * 3),
                                                              tokens / kLargestFile));
        // Constructors that aren't optimized get a file of their own, because its settings would slow other code down.
        std::vector<size_t> plain;
        for (size_t i = 0; i < moved.size(); ++i)
            if (moved[i].plain) plain.push_back(i);
        if (!plain.empty()) {
            for (auto& g : groups) std::erase_if(g, [&](size_t i) { return moved[i].plain; });
            std::erase_if(groups, [](const auto& g) { return g.empty(); });
            groups.push_back(plain);
        }
        fs::path last;
        Args base{command.compiler};
        base.push_back("-I" + folder.string());
        base.push_back("-I" + cache.string());
        base.insert(base.end(), command.flags.begin(), command.flags.end());
        if (groups.size() > 2 && !precompile_model(base, name)) fail("the model header can't be precompiled");
        const Args ahead{"-include-pch", pch.string()};
        Hash common;
        for (const std::string& a : base) common.add(a);
        for (const Args* list : {&tuning, &huge_tuning, &start_tuning})
            for (const std::string& a : *list) common.add(a);
        common.add(runtime_key);
        common.add(header);
        if (!moved.empty())
            for (size_t g = 0; g < groups.size(); ++g) {
                std::string text = "#include \"" + name + "\"\n";
                size_t size = 0;
                bool huge = false;
                for (const size_t i : groups[g]) {
                    text += moved[i].text;
                    size += moved[i].tokens;
                    huge |= moved[i].tokens >= kHugeFunction;
                }
                const std::string file = "piece" + std::to_string(g);
                Hash key = common;
                key.add(text);
                Job job;
                job.name = file + ".cpp, " + std::to_string(size) + " tokens";
                job.object = folder / (file + ".o");
                job.size = size;
                job.key = key.hex();
                const bool start = moved[groups[g].front()].plain;
                // This one takes long for its size, so it starts first. Its copies of inline functions are slower than
                // those of other files, and the linker takes the first copy.
                if (start) job.size += kLargestFile, last = job.object;
                else objects.push_back(job.object);
                std::error_code ec;
                const fs::path mark = folder / (file + ".key");
                if (fs::exists(job.object, ec) && fs::exists(mark, ec) && read(mark) == job.key) continue;
                fs::remove(mark, ec);
                write(folder / (file + ".cpp"), text);
                job.args = base;
                job.args.insert(job.args.end(), ahead.begin(), ahead.end());
                job.args.insert(job.args.end(), tuning.begin(), tuning.end());
                if (huge) job.args.insert(job.args.end(), huge_tuning.begin(), huge_tuning.end());
                if (start) job.args.insert(job.args.end(), start_tuning.begin(), start_tuning.end());
                job.args.insert(job.args.end(), {"-c", (folder / (file + ".cpp")).string()});
                work.push_back(std::move(job));
            }
        for (size_t i = 0; i < command.sources.size(); ++i) {
            const std::string& source = command.sources[i];
            const std::string text = read(source);
            // C++ code of the design that doesn't know the runtime is compiled as it is.
            const bool uses = text.find("verilated") != text.npos || text.find("velosim") != text.npos ||
                              text.find(model.filename().string()) != text.npos;
            Job job;
            job.name = fs::path(source).filename().string();
            job.object = folder / ("host" + std::to_string(i) + ".o");
            job.size = kTokensPerFile / 2;
            job.args = base;
            if (uses) job.args.insert(job.args.end(), ahead.begin(), ahead.end());
            // A source beside the model finds the undivided header first. That one has an include guard.
            std::error_code ec;
            if (uses && fs::equivalent(fs::absolute(source).parent_path(), model.parent_path(), ec))
                job.args.insert(job.args.end(), {"-include", (folder / name).string()});
            job.args.insert(job.args.end(), {"-c", source});
            objects.push_back(job.object);
            work.push_back(std::move(job));
        }
        if (!last.empty()) objects.push_back(last);
    }

    // With many files it pays to read the class only once.
    bool precompile_model(const Args& base, const std::string& name) {
        const auto start = std::chrono::steady_clock::now();
        const fs::path out = folder / "model.pch";
        Args args = base;
        args.insert(args.end(), {"-include-pch", pch.string()});
        precompile(args, folder / name, out);
        if (run(args, folder / "model.log") != 0) return false;
        pch = out;
        report("precompile the model's class", start);
        return true;
    }

    void compile() {
        std::stable_sort(work.begin(), work.end(), [](const Job& a, const Job& b) { return a.size > b.size; });
        std::atomic<size_t> next{0};
        std::atomic<bool> failed{false};
        std::string first_failure;
        std::vector<fs::path> logs(work.size());
        const auto worker = [&] {
            for (;;) {
                const size_t i = next++;
                if (i >= work.size() || failed) return;
                Job& job = work[i];
                const auto start = std::chrono::steady_clock::now();
                logs[i] = folder / (std::to_string(i) + ".log");
                Args args = job.args;
                args.insert(args.end(), {"-o", job.object.string()});
                bool ok = run(args, logs[i]) == 0;
                try {
                    if (ok && !job.publish.empty()) publish(job.object, job.publish);
                    if (ok && !job.key.empty()) write(fs::path(job.object).replace_extension(".key"), job.key);
                } catch (const std::exception&) {
                    ok = false;
                }
                if (!ok && !failed.exchange(true)) first_failure = job.name + ", see " + logs[i].string();
                report(job.name, start);
            }
        };
        std::vector<std::thread> threads;
        for (size_t t = 1; t < std::min<size_t>(jobs, work.size()); ++t) threads.emplace_back(worker);
        worker();
        for (std::thread& t : threads) t.join();
        if (failed) fail("can't compile " + first_failure);
        for (const fs::path& log : logs) say(Level::warning) << read(log);  // Warnings
    }

    int link() {
        const auto start = std::chrono::steady_clock::now();
        Args args{command.compiler};
        args.insert(args.end(), command.flags.begin(), command.flags.end());
        // Libraries stay behind everything that needs them.
        for (const fs::path& object : objects) args.push_back(object.string());
        if (const fs::path object = messages.get(); !object.empty()) args.push_back(object.string());
        args.insert(args.end(), command.rest.begin(), command.rest.end());
        args.insert(args.end(), {"-o", command.output});
        const fs::path log = folder / "link.log";
        if (run(args, log) != 0) fail("can't link, see " + log.string());
        say(Level::warning) << read(log);
        report("link", start);
        return 0;
    }
};

// Clang stops at 256 nested brackets, and generated code nests as deep as the design. The front end allows
// expressions of 8,192 levels. A level takes Clang about 10 KB of stack, so the usual 8 MB isn't enough for those. Where the
// stack can't grow, the limit makes Clang report the place instead of running out of stack.
std::string bracket_depth() {
    constexpr unsigned long long level = 11 << 10;
#if defined(_WIN32)
    unsigned long long bytes = 8ull << 20;  // Part of clang.exe, which has 10 MB
#else
    static constexpr unsigned long long enough = 128ull << 20;
    unsigned long long bytes = 8ull << 20;
    rlimit stack{};
    if (getrlimit(RLIMIT_STACK, &stack) == 0) {
        const auto size = [](rlim_t limit) { return limit == RLIM_INFINITY ? enough : std::min<unsigned long long>(+enough, limit); };
        bytes = size(stack.rlim_cur);
        // The compilers that this program starts inherit the limit.
        if (const auto most = size(stack.rlim_max); most > bytes) {
            stack.rlim_cur = static_cast<rlim_t>(most);
            if (setrlimit(RLIMIT_STACK, &stack) == 0) bytes = most;
        }
    }
#endif
    return "-fbracket-depth=" + std::to_string(std::max(256ull, bytes / level));
}

bool is_clang(const std::string& compiler) {
#if defined(__APPLE__)
    if (fs::path(compiler).filename() == "c++") return true;
#endif
    return fs::path(compiler).filename().string().find("clang") != std::string::npos;
}

} // namespace

int build_model(const std::vector<std::string>& command, const BuildOptions& options) {
    if (command.empty()) return 2;
    std::vector<std::string> args = command;
    if (is_clang(args[0]) && std::none_of(args.begin(), args.end(), [](const std::string& a) { return a.rfind("-fbracket-depth", 0) == 0; }))
        args.insert(args.begin() + 1, bracket_depth());
    BuildOptions opt = options;
    if (const std::string v = environment("VELOSIM_SINGLE_FILE"); !v.empty() && v != "0") opt.single_file = true;
    if (const std::string v = environment("VELOSIM_BUILD_TIMES"); !v.empty() && v != "0") opt.times = true;
    if (!opt.single_file) {
        try {
            return Build(args, opt).run_all();
        } catch (const std::exception& e) {
            // The plain command is always right. It also gives the messages for a real mistake in the sources.
            say(Level::warning) << "velosim_build: building as one file, " << e.what() << "\n";
        }
    }
    std::optional<Build> build;
    try {
        build.emplace(args, opt);
    } catch (const std::exception&) {
        return run(args);  // The command does something else than building a program with Clang.
    }
    return build->run_undivided(args);
}

} // namespace velosim::compiler
