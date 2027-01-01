// Hunter tests VeloSim with random designs all the time, several at once, and writes down only new failures.
//
//     hunter --source VeloSim --out DIR --work DIR [--tools DIR] [--jobs 6] [--most N] [--count N] [--first SEED] [--begin SEED] [--nights] [--no-pause]
//
// Each design runs on VeloSim and Verilator and on one more kind of VeloSim model (see plan()). A difference is judged by
// Verilator without its optimizer and by Icarus, then shrunk by the generator program and judged again. Hardware that knows its right answers
// is compared with Arcilator too. Known faults and repeats are only counted. hunter.sh builds this program and sets VFE, READER, VERILATOR and
// CIRCT (without it no Arcilator) as Simulators.cs does.
//
// --begin is the first seed of a machine that has tested nothing yet, so that no two machines test the same designs. --nights: run at night too.
//
// DIR gets:
//     findings.md      the new failures, each with its seed and small example. Nothing else needs reading
//     hunter-log.md    every finding since the start in one line, with whose fault it was and what became of it, and Verilator's faults
//     log.tsv          the same lines, to be edited by hand
//     status.txt       the counts, twice a minute
//     status.json      the same for the status window (hunter.ps1), every two seconds
//     pause            while this file exists, everything stands still
//     gpu              while this file exists, designs also run on the GPU, see on_the_gpu(). G in the status window makes and removes it
//     new/SEED/        t.sv, small.sv and about.txt of each new failure. Move a folder to done/ when it is dealt with
//     pending/SEED/    failures that wait for the shrinker
//     incoming/NAME/   finds of other machines, which sync.sh brings. They go to new/ with the machine's name unless they are known here
//     log/             starts, stops, new failures and every difference that was not reported, with its seed and the reason.
//                      LogForge writes it and keeps at most 8 MB
//     known.txt        by hand: PARTNER, a tab, a regular expression for the small example, a tab, the reason
//     seen.txt         signatures of what was reported, so that repeats stay quiet
//
// While a timed run or the test of a pull request holds its lock, everything that Hunter started is suspended, and so it is while `pause` exists,
// here or in HUNTER_PAUSE, the folder of the Hunter that always runs, so that a trial copy stands still too. From 11:40 PM to 7:00 AM it doesn't
// run at all, so that all has ended when the timed runs begin at 11:50 PM. It ends with 75 when that pause begins, so that hunter.sh can fetch
// new sources after it.
#include <cmath>
#include <deque>
#include <fcntl.h>
#include <poll.h>
#include <sched.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>
#include <sys/wait.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#undef si_value   // signal.h defines it, and LogForge has a member of that name
#include <logforge.hpp>
#include <railwayforge/result.hpp>

namespace fs = std::filesystem;
using logforge::Log;
using std::string, std::vector;
using Clock = std::chrono::steady_clock;
using Args = vector<string>;

static std::atomic<bool> stopping{false};   // start nothing new. Designs that run are finished
static std::atomic<bool> asleep{false};     // all that was started is suspended, and nothing is started
static std::atomic<bool> giving_up{false};  // stop at once, without a result
static std::atomic<long> slept{0};          // seconds that it was asleep, which count for no time limit
struct GivenUp {};
static fs::path source, tools, out, work;
static string vfe, reader, verilator_program, cxx = "clang++-19", dotnet = "dotnet", slang, wavediff;   // the last two may be missing

static string env_or(const char* name, string other) { const char* v = getenv(name); return v && *v ? v : other; }
static string read(const fs::path& p) { std::ifstream f(p, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
static void write(const fs::path& p, std::string_view text) {   // whole or not at all, for readers on the Windows side
    const fs::path part = p.string() + ".part";
    { std::ofstream f(part, std::ios::binary); f << text; }
    std::error_code e;
    fs::rename(part, p, e);
    if (e) { std::ofstream f(p, std::ios::binary); f << text; fs::remove(part, e); }
}
// Moves a folder of the results. Windows refuses that for a moment while one of its programs, such as a virus scanner, has a file in it open.
static void move_folder(const fs::path& from, const fs::path& to) {
    std::error_code e;
    for (int i = 0; i < 20; ++i) {
        fs::rename(from, to, e);
        if (!e || !fs::exists(from)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    if (e) throw fs::filesystem_error("cannot move", from, to, e);
}
// What a folder holds, or as much of it as could be read. A directory_iterator throws when a folder goes away while it is read, as the folders of
// programs in /proc do all the time.
static vector<fs::directory_entry> entries(const fs::path& folder) {
    vector<fs::directory_entry> all;
    std::error_code e;
    for (fs::directory_iterator i(folder, e), end; !e && i != end; i.increment(e)) all.push_back(*i);
    return all;
}
static bool has(std::string_view text, std::string_view part) { return text.find(part) != text.npos; }

// ---------------------------------------------------------------- programs

struct Result { int code; string out, err; string text() const { return out + err; } };   // code: -signal, or -99 after a timeout
constexpr int TIMEOUT = -99, STOPPED = -98;

static string slurp(int fd) {
    struct stat s{};
    fstat(fd, &s);
    string text(size_t(s.st_size), '\0');
    size_t n = 0;
    while (n < text.size()) { const ssize_t k = pread(fd, text.data() + n, text.size() - n, off_t(n)); if (k <= 0) break; n += size_t(k); }
    text.resize(n);
    close(fd);
    return text;
}

// Suspends all that this program started. Returns how many still run: a program that starts others may have to be looked at again.
static int suspend_all() {
    int awake = 0;
    for (int pass = 0; pass < 20; ++pass) {
        std::unordered_map<pid_t, vector<std::pair<pid_t, char>>> children;
        std::error_code e;
        for (auto& p : entries("/proc")) {
            const pid_t pid = atoi(p.path().filename().c_str());
            if (pid <= 0) continue;
            std::ifstream f(p.path() / "stat");
            string l;
            std::getline(f, l);
            const size_t k = l.rfind(')');
            if (k != string::npos && k + 4 < l.size()) children[pid_t(atoi(l.c_str() + k + 4))].push_back({pid, l[k + 2]});
        }
        awake = 0;
        vector<pid_t> all{getpid()};
        for (size_t i = 0; i < all.size(); ++i)
            if (auto c = children.find(all[i]); c != children.end())
                for (auto [pid, state] : c->second) {
                    all.push_back(pid);
                    if (state != 'T' && state != 't' && state != 'Z' && state != 'X') ++awake, kill(pid, SIGSTOP);
                }
        if (!awake) return 0;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return awake;
}

// Signals a program and all that it started. Its process group isn't enough: ninja gives each of its compilers a group of its own.
static void signal_all(pid_t first, int number, bool itself = true) {
    std::unordered_map<pid_t, vector<pid_t>> children;
    std::error_code e;
    for (auto& p : entries("/proc")) {
        const pid_t pid = atoi(p.path().filename().c_str());
        if (pid <= 0) continue;
        std::ifstream f(p.path() / "stat");
        string l;
        std::getline(f, l);
        const size_t k = l.rfind(')');   // the name before it may hold anything
        if (k != string::npos && k + 4 < l.size()) children[pid_t(atoi(l.c_str() + k + 4))].push_back(pid);
    }
    vector<pid_t> all{first};
    for (size_t i = 0; i < all.size(); ++i) if (auto c = children.find(all[i]); c != children.end()) all.insert(all.end(), c->second.begin(), c->second.end());
    for (size_t i = itself ? 0 : 1; i < all.size(); ++i) kill(all[i], number);
    if (itself) kill(-first, number);
}

// leave: a reason to end it at once.
static Result sh(const Args& command, const fs::path& folder, int seconds, bool limited = true, const Args& extra = {}, bool may_stop = false, bool (*leave)() = nullptr) {
    while (asleep && !giving_up) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    if (giving_up) throw GivenUp{};
    const long slept_before = slept;
    vector<char*> argv, envp;
    for (auto& a : command) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);
    for (char** e = environ; *e; ++e) envp.push_back(*e);
    for (auto& a : extra) envp.push_back(const_cast<char*>(a.c_str()));
    envp.push_back(nullptr);
    const string where = folder.string();
    const int o = memfd_create("out", MFD_CLOEXEC), e = memfd_create("err", MFD_CLOEXEC);
    const pid_t pid = fork();
    if (pid < 0) { close(o); close(e); return {-1, "", "error: fork failed"}; }
    if (!pid) {   // only calls that are safe after a fork of a program with threads
        setpgid(0, 0);
        const int nothing = open("/dev/null", O_RDONLY);
        dup2(nothing, 0); dup2(o, 1); dup2(e, 2);
        const rlimit memory{4ull << 30, 4ull << 30}, file{256ull << 20, 256ull << 20}, core{0, 0};
        if (limited) { setrlimit(RLIMIT_AS, &memory); setrlimit(RLIMIT_FSIZE, &file); }
        setrlimit(RLIMIT_CORE, &core);
        if (chdir(where.c_str())) _exit(126);
        execvpe(argv[0], argv.data(), envp.data());
        _exit(127);
    }
    setpgid(pid, pid);
    const int fd = int(syscall(SYS_pidfd_open, pid, 0));
    const auto end = Clock::now() + std::chrono::seconds(seconds);
    int forced = 0;
    for (;;) {
        pollfd p{fd, POLLIN, 0};
        if (poll(&p, 1, 500) > 0) break;
        const long nap = slept - slept_before;
        if (giving_up || (may_stop && stopping)) forced = STOPPED;
        else if (!asleep && may_stop && nap > 60) forced = STOPPED;   // its own time limits went on meanwhile, so it starts again
        else if (leave && leave()) forced = STOPPED;
        else if (!asleep && Clock::now() > end + std::chrono::seconds(nap)) forced = TIMEOUT;
        if (forced) break;
    }
    if (forced) signal_all(pid, SIGKILL);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    if (!forced) kill(-pid, SIGKILL);   // what it may have left behind
    close(fd);
    const bool given_up = giving_up;
    Result r{forced ? forced : WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status), slurp(o), slurp(e)};
    if (forced == TIMEOUT) r.out = "TIMEOUT", r.err.clear();
    if (given_up) throw GivenUp{};
    return r;
}

// ---------------------------------------------------------------- comparing

// The lines to compare. Those with RP come from blocks that may run in any order at the same time.
static vector<std::string_view> lines(std::string_view text) {
    vector<std::string_view> all, any_order;
    const auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (!text.empty() && blank(text.front())) text.remove_prefix(1);
    while (!text.empty() && blank(text.back())) text.remove_suffix(1);
    while (!text.empty()) {
        const size_t n = std::min(text.find('\n'), text.size());
        auto l = text.substr(0, n);
        while (!l.empty() && blank(l.back())) l.remove_suffix(1);
        (has(l, "RP") ? any_order : all).push_back(l);
        text.remove_prefix(std::min(n + 1, text.size()));
    }
    std::sort(any_order.begin(), any_order.end());
    all.insert(all.end(), any_order.begin(), any_order.end());
    return all;
}

static vector<string> words(std::string_view l) { std::istringstream s{string(l)}; vector<string> w; for (string x; s >> x;) w.push_back(x); return w; }

// Where text x differs from text y first, or "" if it doesn't. Nearly all are the same byte for byte.
static string first_difference(const string& x, const string& y) {
    if (x.size() == y.size() && !memcmp(x.data(), y.data(), x.size())) return "";
    const auto p = lines(x), q = lines(y);
    for (size_t i = 0; i < std::min(p.size(), q.size()); ++i) {
        if (p[i] == q[i]) continue;
        const auto a = words(p[i]), b = words(q[i]);
        for (size_t k = 0; k < std::min(a.size(), b.size()); ++k)
            if (a[k] != b[k]) return ("line " + std::to_string(i) + " field " + std::to_string(k) + ": " + a[k] + " for " + b[k]).substr(0, 200);
        return "line " + std::to_string(i) + " has another length";
    }
    return p.size() != q.size() ? std::to_string(p.size()) + " lines for " + std::to_string(q.size()) : "";
}

static string brief(const string& text) {
    vector<string> found, all;
    std::istringstream s(text);
    for (string l; std::getline(s, l);) {
        all.push_back(l);
        if (!has(l, "classes=") && (has(l, "rror") || has(l, "UNSUPP") || has(l, "unres") || has(l, "line") || has(l, "signal"))) found.push_back(l);
    }
    if (found.empty()) found.assign(all.end() - ptrdiff_t(std::min<size_t>(2, all.size())), all.end());
    string r;
    for (size_t i = 0; i < std::min<size_t>(2, found.size()); ++i) r += (i ? " / " : "") + found[i];
    for (char& c : r) if (c == '\t' || c == '\r') c = ' ';
    return r.substr(0, 230);
}

static string without_comment(const string& design) { return design.starts_with("//") ? design.substr(std::min(design.find('\n'), design.size())) : design; }

// Text without its numbers, so that repeats look the same.
static string signature(std::string_view text) {
    string r;
    for (const char c : text) {
        if (isdigit(static_cast<unsigned char>(c))) { if (r.empty() || r.back() != '#') r += '#'; }
        else if (isspace(static_cast<unsigned char>(c))) { if (r.empty() || r.back() != ' ') r += ' '; }
        else r += c;
    }
    return r;
}

// ---------------------------------------------------------------- simulators

struct Model { string name; Args options, flags; const char* settle; };
// As Models in Simulators.cs: options of the generator and the C++ compiler, and the version of the settled logic to run.
static const vector<Model> MODELS = {
    {"trace", {"--trace"}, {"-O0", "-DVS_TRACE=1"}, "checked"}, {"save", {"--save-state"}, {"-O0"}, "plain"},
    {"nofold", {"--no-fold-wires"}, {"-O0"}, "checked"},        {"share", {"--share-code", "0"}, {"-O0"}, "checked"},
    {"check", {}, {"-O0", "-DVELOSIM_CHECK_SETTLE"}, "plain"},  {"vector", {}, {"-O3", "-march=native"}, "plain"},
    {"gcc", {}, {"-O3", "-march=native"}, "plain"},   // the same with g++: the two compilers have different faults
    {"groups", {"--random-groups", "1"}, {"-O0", "-DVELOSIM_CHECK_SETTLE"}, "checked"}, {"groups2", {"--random-groups", "2"}, {"-O0", "-DVELOSIM_CHECK_SETTLE"}, "checked"},
    {"four", {"--four-state"}, {"-O0"}, "checked"}};
static const Model BASE{"model", {}, {"-O0"}, "checked"};
static const Model& model(const string& name) { return *std::find_if(MODELS.begin(), MODELS.end(), [&](auto& m) { return m.name == name; }); }

static Args velosim_headers, vector_headers, verilator_parts;
static string gxx;   // a g++ that knows C++26, which models are written in: version 14 or newer. Empty if there is none
static string velosim_functions, verilator_functions;   // the C functions that designs import   // compiled once, at the start
static fs::path runtime() { return source / "native/compiler"; }
static Args operator+(Args a, const Args& b) { a.insert(a.end(), b.begin(), b.end()); return a; }

static void must(const Args& command, const fs::path& folder) {
    try { if (const auto r = sh(command, folder, 600); r.code) { fprintf(stderr, "%s failed:\n%s\n", command[0].c_str(), r.text().substr(0, 3000).c_str()); exit(1); } }
    catch (const GivenUp&) {}   // prepare() tells
}

static void prepare() {
    string root = sh({verilator_program, "--getenv", "VERILATOR_ROOT"}, work, 30).out;
    while (!root.empty() && isspace(static_cast<unsigned char>(root.back()))) root.pop_back();
    root += "/include";
    const fs::path f = work / "headers";
    fs::remove_all(f);
    fs::create_directories(f);
    const string include = "-I" + runtime().string();
    // Without -fpch-instantiate-templates clang makes the templates of the header anew for every model, which takes three seconds.
    const auto headers = [&](const string& name, const string& text, const Args& flags) -> Args {
        write(f / (name + ".h"), text);
        const string pch = f / (name + ".pch"), object = f / (name + ".o");
        must(Args{cxx, name == "verilator" ? "-std=c++20" : "-std=c++26", "-pthread", "-w"} + flags + Args{"-x", "c++-header", "-Xclang", "-fmodules-codegen", "-fpch-instantiate-templates", f / (name + ".h"), "-o", pch}, f);
        must(Args{cxx, "-pthread", "-w", flags[0], "-c", pch, "-o", object}, f);
        return {"-include-pch", pch, object};
    };
    for (const char* x : {"g++-16", "g++-15", "g++-14", "g++"})
        if (gxx.empty() && !sh({x, "-std=c++26", "-fsyntax-only", "-x", "c++", "/dev/null"}, f, 60).code) gxx = x;
    std::thread base([&] { velosim_headers = headers("velosim", "#include \"velosim_verilated.hpp\"\n", {"-O0", include}); });
    // Without a separate object, because the optimizer needs to see the bodies.
    write(f / "vector.h", "#include \"velosim_verilated.hpp\"\n");
    std::thread vector([&] { must({cxx, "-std=c++26", "-O3", "-march=native", "-pthread", "-w", include, "-x", "c++-header", "-fpch-instantiate-templates", f / "vector.h", "-o", f / "vector.pch"}, f); });
    vector_headers = {"-include-pch", f / "vector.pch"};

    Args flags{"-O0"};
    for (const char* x : {"COVERAGE", "SC", "TRACE", "TRACE_FST", "TRACE_VCD", "TRACE_SAIF"}) flags.push_back(string("-DVM_") + x + "=0");
    flags = flags + Args{"-DVM_TIMING=1", "-I" + root, "-I" + root + "/vltstd"};
    verilator_parts = flags + headers("verilator", "#include \"verilated.h\"\n#include \"verilated_timing.h\"\n", flags);
    std::vector<std::thread> parts;
    for (const char* x : {"verilated", "verilated_timing", "verilated_random", "verilated_threads", "verilated_dpi"}) {
        const string object = f / (string(x) + ".o");
        verilator_parts.push_back(object);
        parts.emplace_back([&, x, object] { must(Args{cxx, "-std=c++20", "-pthread", "-w"} + flags + Args{"-c", root + "/" + x + ".cpp", "-o", object}, f); });
    }
    // Each simulator has its own svdpi.h. Compiling this with every design would take longer than the design.
    velosim_functions = f / "velosim_functions.o", verilator_functions = f / "verilator_functions.o";
    must({cxx, "-std=c++26", "-O3", "-w", include, "-c", tools / "c_functions.cpp", "-o", velosim_functions}, f);
    must(Args{cxx, "-std=c++20", "-w"} + flags + Args{"-c", tools / "c_functions.cpp", "-o", verilator_functions}, f);
    base.join(), vector.join();
    for (auto& t : parts) t.join();
    if (giving_up) throw GivenUp{};
}

struct Failure { string kind, text; };   // kind: the class of failure, as in Simulators.cs
using Outcome = railwayforge::Result<string, Failure>;   // what a design printed, or why it did not get there
static Outcome ok(string text) { return Outcome::ok(std::move(text)); }
static Outcome fail(string kind, string text) { return Outcome::err(Failure{std::move(kind), std::move(text)}); }

static bool imports(const fs::path& folder) { return has(read(folder / "t.sv"), "\"DPI-C\""); }

static Outcome run_model(const fs::path& sub, const string& settle) {
    const Args env{"VELOSIM_SETTLE=" + settle};
    auto r = sh({"./model"}, sub, 30, true, env);
    if (r.code == TIMEOUT) r = sh({"./model"}, sub, 120, true, env);   // the PC may just be busy
    if (r.code == TIMEOUT) return fail("model hangs", "");
    if (r.code) return fail(r.code < 0 ? "model crashed" : "model failed", r.text().size() > 3000 ? r.text().substr(r.text().size() - 3000) : r.text());
    return ok(r.text());
}

static Outcome elaborate(const fs::path& folder) {
    const Args front = vfe.ends_with(".dll") ? Args{dotnet, vfe} : Args{vfe};
    const auto r = sh(front + Args{"--no-skip-identical", "--single-unit", "--uhdm", "s.uhdm", "--top-module", "t", "t.sv"}, folder, 120, false);
    if (!r.code) return ok("");
    return fail(r.code == TIMEOUT ? "front end hangs" : r.code < 0 || r.code > 100 || has(r.text(), "Unhandled") ? "front end crashed" : "front end refused", r.text());
}

static Outcome velosim(const fs::path& folder, const Model& m, bool outside_clock) {
    const fs::path sub = folder / m.name;
    fs::create_directories(sub);
    Args command{reader, "../s.uhdm", "Vt.h", "--settle-reads", "--no-assert-case"};
    if (!outside_clock) command.push_back("--self-driven");
    auto r = sh(command + m.options, sub, 120);
    if (r.code) return fail(r.code == TIMEOUT ? "generator hangs" : r.code < 0 || r.code > 100 ? "generator crashed" : "generator refused", r.text());
    Args defines{"-DVS_TIMING_LOOP=1", "-DVS_SIM_TIME=1100ULL", "-DVS_MULT=1ULL"};
    if (!outside_clock) defines.push_back("-DVS_SELF_DRIVEN=1");
    const bool names = m.name == "name-vpi";
    const bool drivers = m.name == "driver-vpi";
    const auto host = source / (names ? "tools/Hunter/name_host.cpp" :
                                drivers ? "tools/Hunter/driver_host.cpp" : "tools/M10Qualification/upstream_host.cpp");
    const bool gcc = m.name == "gcc";
    r = sh(Args{gcc ? gxx : cxx, "-std=c++26"} + m.flags + Args{"-pthread", "-w", "-I.", "-I" + runtime().string()} + (gcc || names || drivers ? Args{} : m.flags[0] == "-O0" ? velosim_headers : vector_headers) + defines +
           Args{host} + (imports(folder) ? Args{velosim_functions} : Args{}) + Args{"-fuse-ld=gold", "-o", "model"}, sub, 600);
    if (r.code) return fail(r.code == TIMEOUT ? "C++ takes too long" : "bad C++", r.text());
    return run_model(sub, m.settle);
}

// The output of another simulator, without its own messages and without the lines about constant functions, which Verilator gets wrong.
// Neither is a $fatal of a run that ended well: Verilator goes on with the other blocks of the time step in which $finish was called.
// The output of a design without what Verilator and Icarus add. The second line of their messages starts with many spaces, and so may
// a line of the design. A CONST line of theirs is their own fault with a constant.
static string plain_output(const string& text) {
    string r;
    std::istringstream s(text);
    bool message = false;
    for (string l; std::getline(s, l);) {
        message = l.starts_with("- ") || l.starts_with("-Info: ") || (l.starts_with("[") && has(l, "] %Fatal: ")) || l.starts_with("WARNING:") || has(l, "$finish called at") || l.starts_with("%Warning") || l.starts_with(" ... Tried: ") || (message && l.starts_with("         "));
        if (!message && !l.starts_with("CONST")) r += l + "\n";
    }
    return r;
}

static Outcome verilator(const fs::path& folder, const Args& options = {}) {
    const fs::path sub = folder / "verilator";
    fs::remove_all(sub);
    auto r = sh(Args{verilator_program, "--cc", "--main", "--exe", "--timing", "-Wno-fatal", "-Wno-lint", "-Wno-style", "--no-assert-case", "--prefix", "Vt",
                     "--top-module", "t", "--Mdir", "verilator", "--x-assign", "0", "--x-initial", "0"} + options + Args{"t.sv"}, folder, 120);
    if (r.code) return fail("Verilator refused", r.text());
    vector<string> parts;
    for (auto& p : entries(sub)) if (p.path().extension() == ".cpp" && p.path().filename() != "Vt__ALL.cpp") parts.push_back(p.path().filename());
    std::sort(parts.begin(), parts.end());
    string all;
    for (auto& p : parts) all += "#include \"" + p + "\"\n";
    write(sub / "all.cpp", all);
    r = sh(Args{cxx, "-std=c++20", "-pthread", "-w"} + verilator_parts + Args{"-I.", "all.cpp"} + (imports(folder) ? Args{verilator_functions} : Args{}) + Args{"-fuse-ld=gold", "-o", "model"}, sub, 300);
    if (r.code) return fail("Verilator's C++ is bad", r.text());
    r = sh({"verilator/model"}, folder, 60);
    if (has(r.text(), "Unable to communicate with SAT solver")) return fail("no constraint solver", "Verilator's model needs one. See VERILATOR_SOLVER in README.md");
    return r.code ? fail("Verilator's model failed", r.text()) : ok(plain_output(r.text()));
}


// Whether slang takes a design as legal: "legal", "illegal", or "not judged" if slang can't be run. Only a help to sort refusals.
static string by_slang(const fs::path& folder) {
    if (slang.empty()) return "not judged";
    const auto r = sh({"sh", "-c", "exec \"$0\" --single-unit --top t -Wnone --error-limit=0 - < t.sv", slang}, folder, 60, false);   // slang.exe can't open files of WSL
    if (!r.code) return "legal";
    bool any = false;
    std::istringstream s(r.text());
    for (string l; std::getline(s, l);) {
        if (!has(l, ": error: ")) continue;
        // slang is stricter than the standard with `<= #1` in a task, and with a unique case without a match in a constant function.
        if (!has(l, "cannot contain blocking timing controls") && !has(l, "case statement matched value")) return "illegal";
        any = true;
    }
    return any ? "legal" : "not judged";
}

// ---------------------------------------------------------------- judging

struct Plan { bool four; string partner; double size; bool plain = false, arcilator = false; };   // plain: a design that Icarus can read. arcilator: compare with it and not with Verilator
// One of five designs is working hardware that knows its right answers: a processor, a transform or a state machine (Hardware.cs).
static bool hardware(long seed) { return seed % 10 == 5 || seed % 10 == 8; }
static Plan plan(long seed) {
    static const char* const own[] = {"trace", "save", "check", "nofold", "groups", "groups2"};
    const long r = seed % 10;
    if (r == 0) return {true, "four", 0.3};
    if (r == 1) return {false, "share", 0.9};   // small designs rarely have equal instances
    if (r == 4 && seed / 10 % 3 == 0) return {false, gxx.empty() ? "vector" : "gcc", 0.3};
    if (r == 2 || (r == 9 && seed / 10 % 2)) return {false, "vector", 0.3};   // as users build models. It takes ten times as long as a quick build
    if (r == 3 || r == 7) return {false, "check", 0.3, true};
    if (hardware(seed)) return {false, seed % 40 == 8 ? "vector" : own[seed / 10 % 6], 0.3, true};   // Icarus can read these
    return {false, own[(seed / 20 + r) % 6], 0.3};
}
// Small examples of earlier failures: tools/Hunter/cases, and new/ and done/ of the output folder. Each is run once on every new
// VeloSim, and one design of ten is a variation of one, to find related faults.
static vector<fs::path> cases, projects;   // projects: testbenches of Jeff's other repositories, made by `generator own`. Too large to vary
static bool is_project(const fs::path& f) { return std::find(projects.begin(), projects.end(), f) != projects.end(); }
static void find_cases() {
    std::error_code e;
    for (auto& f : entries(tools / "../Hunter/cases")) if (f.path().extension() == ".sv") cases.push_back(f.path());
    for (const char* d : {"new", "done"})
        for (auto& f : entries(out / d)) {
            // An open failure that couldn't be shrunk is rerun whole, or nothing would ever close it.
            const fs::path small = f.path() / "small.sv", file = fs::exists(small) || d != string("new") ? small : f.path() / "t.sv";
            if (fs::exists(file) && fs::file_size(file) < 200'000) cases.push_back(file);
        }
    std::sort(cases.begin(), cases.end());
    for (auto& f : entries(work / "projects")) if (f.path().extension() == ".sv") projects.push_back(f.path());
    std::sort(projects.begin(), projects.end());
}
static bool in_folder(const fs::path& f) { return f.filename() == "small.sv" || f.filename() == "t.sv"; }   // of its own, as in new/ and done/
static string case_name(const fs::path& f) { return in_folder(f) ? f.parent_path().filename().string() : f.stem().string(); }
static fs::path right_output(fs::path f) { return f.replace_extension(".out"); }   // only for designs that Verilator gets wrong
static bool is_open(const fs::path& f) { return in_folder(f) && f.parent_path().parent_path().filename() == "new"; }
static const fs::path* varied(long seed) { return seed % 10 == 9 && !cases.empty() ? &cases[size_t(seed / 10) % cases.size()] : nullptr; }

// The C# program in tools/RandomDesigns/generator: the generator, the shrinker and the search for the guilty merge.
static Args csharp() { return {dotnet, tools / "generator/bin/Release/net11.0/generator.dll"}; }

// The generator program writes the design in words that go around the known faults of Icarus, so that only new ones show up.
static Outcome icarus(const fs::path& folder) {
    if (imports(folder)) return fail("Icarus has no C functions", "");
    const auto r = sh(csharp() + Args{"icarus", "."}, folder, 180);
    if (!r.code) return ok(plain_output(r.out));
    const size_t line = r.out.find('\n');
    return fail(r.out.starts_with("Icarus ") && line != r.out.npos ? r.out.substr(0, line) : "Icarus failed", r.text());
}

// The generator program replays each module of the testbench in Arcilator, with the inputs that VeloSim recorded. Its first line is the result.
static Outcome arcilator(const fs::path& folder) {
    const auto r = sh(csharp() + Args{"arcilator", "."}, folder, 400);
    const size_t line = r.out.find('\n');
    const string kind = r.out.substr(0, line), rest = line == r.out.npos ? "" : r.out.substr(line + 1);
    if (kind == "same") return ok("");
    if (kind == "different") return ok(rest.substr(0, rest.find('\n')));
    return fail(has(kind, "Arcilator") ? kind : "Arcilator failed", kind + " / " + rest);
}

static Args generator(long seed) {
    if (const auto* f = varied(seed)) return csharp() + Args{"vary", *f, std::to_string(seed)};
    // Every hundredth seed runs just the tables, even if an unrelated feature
    // would have prevented a mixed design from reaching its checks.
    if (seed % 100 == 6) return csharp() + Args{std::to_string(seed), "--with", "lookups"};
    // Seeds ending in 50 compare both state models, including class handles in records.
    if (seed % 100 == 50) return csharp() + Args{std::to_string(seed), "--with", "mixed-records"};
    // Dynamic arrays and queues use a two-state partner.
    if (seed % 100 == 56) return csharp() + Args{std::to_string(seed), "--with", "array-refs"};
    if (seed % 100 == 30) return csharp() + Args{std::to_string(seed), "--with", "drivers", "--four"};
    if (seed % 100 == 36) return csharp() + Args{std::to_string(seed), "--with", "drivers"};
    if (seed % 100 == 20) return csharp() + Args{std::to_string(seed), "--with", "system-functions", "--four"};
    if (seed % 100 == 16 || seed % 100 == 26) return csharp() + Args{std::to_string(seed), "--with", "system-functions"};
    if (seed % 100 == 60 || seed % 100 == 66) return csharp() + Args{std::to_string(seed), "--with", "names"};
    if (hardware(seed)) return csharp() + Args{std::to_string(seed), "--with", "hardware"};
    const Plan p = plan(seed);
    return csharp() + Args{std::to_string(seed), "--size", p.size == 0.9 ? "0.9" : "0.3"} + (p.four ? Args{"--four"} : p.plain ? Args{"--plain"} : Args{});
}

struct Finding { string group, partner, kind, detail; };   // group: VELOSIM, CHECK, VERILATOR or REFUSED, as in Runs.cs

static const bool with_arcilator = !env_or("CIRCT", "").empty();
// small: a shrunk example, which was made with Verilator without its optimizer.
static vector<Finding> judge(const fs::path& folder, const Plan& p, bool small = false) {
    static const std::set<string> certain{"front end crashed", "generator crashed", "bad C++", "model crashed", "model failed", "DIFFERENT"};
    vector<Finding> found;
    const auto add = [&](const string& partner, const string& kind, const string& text) {
        const bool refused = p.four && partner == "four" && !certain.contains(kind);
        found.push_back({certain.contains(kind) ? "VELOSIM" : refused ? "REFUSED" : "CHECK", partner, kind, brief(text)});
    };
    const auto design = read(folder / "t.sv");
    const bool lookups = design.starts_with("// lookup checks,");
    const bool names = design.starts_with("// expected NAMES ");
    const bool functions = design.starts_with("// expected SYSTEM ");
    const bool driver_four = design.starts_with("// expected DRIVERS4 ");
    const bool drivers = driver_four || design.starts_with("// expected DRIVERS ");
    const Model& primary = driver_four ? model("four") : BASE;
    const Outcome base = elaborate(folder).and_then([&](const string&) { return velosim(folder, primary, p.four || driver_four); });
    const bool works = base.is_ok();
    if (!works) add("velosim", base.error().kind, base.error().text);
    else {
        if (names || functions || drivers) {
            const auto expected = design.substr(0, design.find('\n')).substr(string("// expected ").size());
            if (const auto diff = first_difference(base.value(), expected); !diff.empty())
                return {{"VELOSIM", "velosim", drivers ? "driver check failed" : functions ? "system check failed" : "name check failed", diff}};
        }
        // These literals come from the generator. Report a wrong lookup even
        // when Verilator refuses the design or makes the very same mistake.
        if (const auto at = base.value().find("RULE lookup "); at != string::npos) {
            const auto line = base.value().substr(at);
            return {{"VELOSIM", "velosim", "lookup failed", line.substr(0, line.find('\n'))}};
        }
        if (lookups && !has(base.value(), "LOOKUPS_DONE"))
            return {{"VELOSIM", "velosim", "lookup failed", "missing LOOKUPS_DONE"}};
        // A model times two versions of its settled logic while it runs. Both must agree.
        const auto same = [&](const string& name, const Outcome& o) {
            if (o.is_err()) add(name, o.error().kind, o.error().text);
            else if (const auto d = first_difference(o.value(), base.value()); !d.empty()) add(name, "DIFFERENT", d);
            else return true;
            return false;
        };
        same("plain", run_model(folder / primary.name, "plain"));
        // Older saved designs have no host command channel.
        if (drivers && has(design, "`ifndef HUNTER_DRIVER_VPI")) {
            Model vpi{"driver-vpi", {"--public-flat-rw"}, {"-O0"}, "plain"};
            if (driver_four) {
                vpi.options.push_back("--four-state");
                vpi.flags.push_back("-DDRIVER_FOUR");
            }
            const auto replay = folder / "host";
            fs::create_directories(replay);
            write(replay / "t.sv", "`define HUNTER_DRIVER_VPI\n" + design);
            same(vpi.name, elaborate(replay).and_then([&](const string&) { return velosim(replay, vpi, true); }));
        }
        if (driver_four) return found;
        if (names) {
            const Model vpi{"name-vpi", {"--vpi", "VeloSim", "--public-flat-rw", "--trace"},
                            {"-O0", "-DVELOSIM_VPI_OBJECTS"}, "plain"};
            same(vpi.name, velosim(folder, vpi, false));
        }
        const Model& m = model(p.partner);
        if (same(m.name, velosim(folder, m, p.four)) && m.name == "share") same(m.name, run_model(folder / m.name, "plain"));
    }
    if (p.four || lookups || names || functions || drivers) return found;
    const auto ask_arcilator = [&](const string& more) {
        const Outcome o = arcilator(folder);
        if (o.is_err()) found.push_back({"REFUSED", "arcilator", o.error().kind, brief(o.error().text)});
        else if (o.value().empty()) found.push_back({"ARCILATOR", "arcilator", "agrees", ""});
        else found.push_back({"CHECK", "arcilator", "DIFFERENT", o.value() + more});
    };
    if (p.arcilator) {   // a cut design may break its own rules, and Verilator is not needed to compare its modules
        if (works) ask_arcilator("");
        return found;
    }
    if (fs::exists(folder / "right.txt")) {   // a design that Verilator gets wrong, with the output that the standard asks for
        if (works) if (const auto d = first_difference(base.value(), read(folder / "right.txt")); !d.empty()) found.push_back({"VELOSIM", "right output", "DIFFERENT", d});
        return found;
    }
    const Outcome other = verilator(folder);
    if (other.is_err()) {
        const bool both_fatal = !works && base.error().kind == "model failed" && other.error().kind == "Verilator's model failed";   // its own $fatal
        found.push_back({"REFUSED", "verilator", other.error().kind, brief(other.error().text)});
        const Outcome third = icarus(folder);   // proves something only if it runs
        if (!works) {
            if (found[0].group == "CHECK" && third.is_ok()) found[0].detail += " (Icarus runs it)";
            else if (found[0].group == "CHECK" || both_fatal) found[0].group = "REFUSED";   // neither accepts it
        } else if (third.is_ok()) {
            if (const auto d = first_difference(base.value(), third.value()); d.empty()) found.push_back({"ICARUS", "icarus", "agrees", ""});
            // The design checks itself. If only Icarus breaks one of its rules, such as the value of a net with several drivers, the fault is there.
            else if (has(third.value(), "RULE") && !has(base.value(), "RULE")) found.push_back({"REFUSED", "icarus", "Icarus breaks a rule", d});
            else if (has(third.value(), "x") || has(third.value(), "X")) found.push_back({"REFUSED", "icarus", "Icarus gives an x", d});
            else found.push_back({"CHECK", "icarus", "DIFFERENT", d + " (Verilator refuses it)"});
        } else found.push_back({"REFUSED", "icarus", third.error().kind, brief(third.error().text)});
        return found;
    }
    if (!works) return found;
    // Designs with random constraints check them, and print RULE for one that a draw broke.
    // If both print the same, then the rule of the design is wrong, as in some small examples.
    // Hardware was made with its right answers, so it must never print one.
    if (has(base.value(), "RULE") && read(folder / "t.sv").starts_with("// hardware ")) {
        const string line = base.value().substr(base.value().find("RULE"));
        found.push_back({has(other.value(), "RULE") ? "CHECK" : "VELOSIM", "verilator", "broke a constraint", line.substr(0, line.find('\n')) + (has(other.value(), "RULE") ? " (Verilator prints one too)" : "")});
        return found;
    }
    if (has(base.value(), "RULE") && base.value() == other.value()) return found;
    if (has(base.value(), "RULE")) {
        found.push_back({"VELOSIM", "verilator", "broke a constraint", first_difference(base.value(), other.value())});
        return found;
    }
    if (has(other.value(), "RULE")) {
        found.push_back({"VERILATOR", "verilator", "broke a constraint", first_difference(base.value(), other.value())});
        return found;
    }
    const string detail = first_difference(base.value(), other.value());
    if (detail.empty()) {
        if (small)
            if (const Outcome slow = verilator(folder, {"-O0"}); slow.is_ok())
                if (const auto d = first_difference(base.value(), slow.value()); !d.empty()) {
                    found.push_back({"VERILATOR", "verilator", "DIFFERENT", d + " (Verilator with its optimizer agrees with VeloSim)"});
                    return found;
                }
        // It takes little but hardware, and shares no code with the others.
        if (!small && with_arcilator && read(folder / "t.sv").starts_with("// hardware ")) ask_arcilator(" (Verilator agrees with VeloSim)");
        // Both may be wrong. An x is no difference, because the others have two states only.
        if (!p.plain) return found;
        const Outcome third = icarus(folder);
        if (third.is_err()) found.push_back({"REFUSED", "icarus", third.error().kind, brief(third.error().text)});
        else if (const auto d = first_difference(base.value(), third.value()); d.empty()) found.push_back({"ICARUS", "icarus", "agrees", ""});
        else if (has(third.value(), "RULE") && !has(base.value(), "RULE")) found.push_back({"REFUSED", "icarus", "Icarus breaks a rule", d});
        else if (has(third.value(), "x") || has(third.value(), "X")) found.push_back({"REFUSED", "icarus", "Icarus gives an x", d});
        else found.push_back({"CHECK", "icarus", "DIFFERENT", d + " (Verilator agrees with VeloSim)"});   // a new fault of Icarus, or both are wrong
        return found;
    }
    const Outcome slow = verilator(folder, {"-O0"});
    if (slow.is_ok() && first_difference(base.value(), slow.value()).empty()) {
        found.push_back({"VERILATOR", "verilator", "DIFFERENT", detail + " (Verilator without its optimizer agrees with VeloSim)"});
        return found;
    }
    const Outcome third = icarus(folder);
    if (third.is_ok() && first_difference(base.value(), third.value()).empty())
        found.push_back({"VERILATOR", "verilator", "DIFFERENT", detail + " (Icarus agrees with VeloSim)"});
    else if (third.is_ok() && first_difference(other.value(), third.value()).empty())
        found.push_back({"VELOSIM", "verilator", "DIFFERENT", detail + " (Icarus agrees with Verilator)"});
    else found.push_back({"CHECK", "verilator", "DIFFERENT", detail + " (" + (third.is_ok() ? "Icarus gives a third result" : third.error().kind) + ")"});
    return found;
}

// ---------------------------------------------------------------- books

static std::mutex books;
static std::atomic<int> processors{0};   // in use now, for the status
static std::atomic<long> unused{-1};   // seconds since the last key or mouse movement, or -1 if not known
static std::atomic<bool> making_room{false};   // asleep for the test of a pull request
static std::atomic<const char*> short_of{""};   // memory or disk, when that holds designs back
static std::map<string, long> counts;
static std::set<string> seen;
static std::set<long> running;
static long next_seed = 1'000'000'000;   // the nightly has the seeds below
static const auto begun = Clock::now();
static string commit, machine;   // machine: a name for this one, where there are several

static string now(const char* format = "%Y-%m-%d %H:%M") { const time_t t = time(nullptr); tm l{}; localtime_r(&t, &l); char b[64]; strftime(b, sizeof b, format, &l); return b; }
static void append(const fs::path& p, const string& line) { std::ofstream(p, std::ios::app) << line << "\n"; }
static void drop(long seed, const Finding& f, const string& why) {
    Log::info("not reported", {{"seed", int64_t(seed)}, {"group", f.group}, {"partner", f.partner}, {"kind", f.kind}, {"why", why}, {"detail", f.detail}});
}
static bool repeats(const string& s) {   // and remembers it
    std::lock_guard l(books);
    if (!seen.insert(s).second) return true;
    append(out / "seen.txt", s);
    return false;
}
static size_t folders(const char* name) { size_t n = 0; std::error_code e; for (auto& p : entries(out / name)) n += p.is_directory(); return n; }

// Who refuses a design and why, for this VeloSim. The keys in counts: "who: ...", "why: ...", and "eg: ..." with the last seed of a reason.
static string reason(const string& text) {   // without place, names and numbers
    string r, line = text.substr(0, text.find(" / "));
    if (const size_t at = text.find("VSIM_UNSUPPORTED t.sv:"); at != text.npos)   // says more than the line before it
        if (const size_t end = text.find(' ', at + 22); end != text.npos) line = text.substr(end + 1);
    if (const size_t at = line.find("t.sv:"); at != line.npos) {
        const size_t end = line.find(": ", at);
        if (end != line.npos) line = line.substr(end + 2);
    }
    bool quoted = false;
    for (const char c : signature(line)) { if (c == '\'') { if (!quoted) r += "'..'"; quoted = !quoted; } else if (!quoted) r += c == '"' || c == '\\' ? ' ' : c; }
    return r.substr(0, 110);
}
// How often VeloSim is wrong: for each version, and for each kind of code that the first line of a design names. The keys in counts:
// "designs of: ", "faults of: " and "new of: " a version, and "designs with: " and "faults with: " a kind.
static vector<string> kinds_of(const string& design) {
    vector<string> k;
    const string first = design.substr(0, design.find('\n'));
    if (first.starts_with("// expected DRIVERS")) return {"drivers"};
    if (first.starts_with("// expected SYSTEM ")) return {"system-functions"};
    if (first.starts_with("// expected NAMES ")) return {"names"};
    if (first.starts_with("// hardware ")) return {words(first)[3]};
    if (const size_t at = first.find(" with "); at != first.npos) k = words(first.substr(at + 6));
    return k;
}
static void count_design(const string& design) {   // while books is locked
    ++counts["designs of: " + commit];
    for (auto& k : kinds_of(design)) ++counts["designs with: " + k];
    if (++counts["with"] < 20'000) return;   // old designs count less and less, so that a fault that is gone is forgotten
    for (auto& [k, n] : counts) if (k == "with" || k.starts_with("designs with: ") || k.starts_with("faults with: ")) n /= 2;
}
static void count_fault(const string& design, const string& version, bool repeated) {   // while books is locked
    ++counts["faults of: " + version];
    if (!repeated) ++counts["new of: " + version];
    for (auto& k : kinds_of(design)) ++counts["faults with: " + k];
}
static string per_thousand(double faults, double designs) { char b[32]; snprintf(b, sizeof b, "%.1f", designs > 0 ? 1000 * faults / designs : 0); return b; }

static void count_refusal(long seed, const fs::path& folder, const vector<Finding>& found) {
    const Finding *ours = nullptr, *theirs = nullptr;
    for (auto& f : found) {
        if ((f.partner == "velosim" || f.partner == "four") && has(f.kind, "refused")) ours = &f;
        if (f.partner == "verilator" && f.group == "REFUSED") theirs = &f;
    }
    if (!ours && !theirs) return;
    const string law = by_slang(folder);
    const Finding& f = ours ? *ours : *theirs;
    const string who = ours && theirs ? "both" : theirs ? "only Verilator" : ours->partner == "four" ? "only the four-state model" : "only VeloSim";
    const string why = who + ", " + law + ": " + (f.kind == "Verilator refused" || has(f.kind, "refused") ? "" : f.kind + ", ") + reason(f.detail);
    Log::info("refused", {{"seed", int64_t(seed)}, {"who", who}, {"slang", law}, {"detail", f.detail}});
    std::lock_guard l(books);
    const long version = long(std::hash<string>{}(commit) >> 2);
    if (counts["refusals of"] != version) {
        std::erase_if(counts, [](auto& x) { return x.first.starts_with("who: ") || x.first.starts_with("why: ") || x.first.starts_with("eg: "); });
        counts["refusals of"] = version;
    }
    ++counts["who: " + who];
    ++counts["who: " + law];
    ++counts["why: " + why];
    counts["eg: " + why] = seed;
}
static long counted(const string& name) { const auto i = counts.find(name); return i == counts.end() ? 0 : i->second; }

// The versions that ran designs, the newest first.
static vector<string> versions() {
    vector<std::pair<string, string>> v;
    for (auto& [k, n] : counts) if (k.starts_with("designs of: ")) if (const size_t at = k.find(" of ", 12); at != k.npos) v.push_back({k.substr(at + 4), k.substr(12)});
    std::sort(v.rbegin(), v.rend());
    vector<string> r;
    for (auto& [when, name] : v) r.push_back(name);
    return r;
}

static void save_state() {
    std::lock_guard l(books);
    const long from = running.empty() ? next_seed : std::min(next_seed, *running.begin());
    string text = std::to_string(from) + "\n";
    for (auto& [k, n] : counts) text += k + "\t" + std::to_string(n) + "\n";
    write(work / "state.txt", text);
}
static void load_state() {
    std::ifstream f(work / "state.txt");
    string l;
    if (std::getline(f, l) && !l.empty()) next_seed = atol(l.c_str());
    while (std::getline(f, l)) if (const size_t t = l.find('\t'); t != l.npos) counts[l.substr(0, t)] = atol(l.c_str() + t + 1);
    std::ifstream s(out / "seen.txt");
    while (std::getline(s, l)) seen.insert(l);
}

static void status(const string& doing, long this_run) {
    const double minutes = std::chrono::duration<double>(Clock::now() - begun).count() / 60;
    std::ostringstream s;
    s << "Hunter: random designs for VeloSim, " << now() << "\n" << doing << "\nVeloSim " << commit << "\n\n";
    std::lock_guard l(books);
    char rate[32]; snprintf(rate, sizeof rate, "%.1f", minutes > 0 ? double(this_run) / minutes : 0);
    s << counts["designs"] << " designs so far, " << this_run << " since this start (" << rate << " a minute)\n"
      << counts["agree"] << " agree\n" << counts["REFUSED"] << " not accepted by Verilator or by the four-state model\n"
      << counts["VERILATOR"] << " differ because of a fault in Verilator\n" << counts["icarus agrees"] + counts["icarus differs"] << " compared with Icarus too: " << counts["icarus agrees"] << " agree, " << counts["icarus differs"] << " differ. It can't read "
      << counts["icarus refuses"] << " more\n" << counts["arcilator agrees"] + counts["arcilator differs"] << " compared with Arcilator too: " << counts["arcilator agrees"] << " agree, " << counts["arcilator differs"] << " differ. It can't run "
      << counts["arcilator refuses"] << " more\n" << counts["repeat"] << " repeats of a reported failure\n"
      << counts["reruns"] << " reruns of earlier failures, and " << counts["unsound variations"] << " variations of them left out as unsound\n"
      << counts["unsteady"] << " failed once but not when tried again, " << counts["illegal"] << " different but illegal\n"
      << folders("pending") << " waiting for the shrinker\n" << folders("new") << " new failures, in findings.md\n";
    s << "\nDesigns that VeloSim gets wrong, per thousand:\n";
    const auto known = versions();
    for (size_t i = 0; i < std::min<size_t>(6, known.size()); ++i) {
        const string& v = known[i];
        s << "  " << per_thousand(double(counted("faults of: " + v)), double(counted("designs of: " + v))) << " with VeloSim " << v << ": " << counted("faults of: " + v) << " of " << counted("designs of: " + v) << ", "
          << counted("new of: " + v) << " of them new\n";
    }
    vector<std::pair<double, string>> kinds;
    for (auto& [k, n] : counts) if (k.starts_with("faults with: ") && n && counted("designs with: " + k.substr(13))) kinds.push_back({double(n) / double(counted("designs with: " + k.substr(13))), k.substr(13)});
    std::sort(kinds.rbegin(), kinds.rend());
    if (!kinds.empty()) s << "The kinds of code with the most:\n";
    for (size_t i = 0; i < std::min<size_t>(8, kinds.size()); ++i)
        s << "  " << per_thousand(kinds[i].first, 1) << " with " << kinds[i].second << ": " << counted("faults with: " + kinds[i].second) << " of " << counted("designs with: " + kinds[i].second) << "\n";
    vector<std::pair<long, string>> why;
    for (auto& [k, n] : counts) if (k.starts_with("why: ")) why.push_back({n, k.substr(5)});
    std::sort(why.rbegin(), why.rend());
    s << "\nRefused since this VeloSim: " << counted("who: only Verilator") << " only by Verilator, " << counted("who: only the four-state model") << " only by the four-state model, "
      << counted("who: only VeloSim") << " only by VeloSim, " << counted("who: both") << " by both. slang takes " << counted("who: legal") << " as legal and " << counted("who: illegal") << " as illegal\n";
    for (size_t i = 0; i < std::min<size_t>(8, why.size()); ++i) s << "  " << why[i].first << " x " << why[i].second << " (seed " << counted("eg: " + why[i].second) << ")\n";
    write(out / "status.txt", s.str());
}

static string gpu_program;   // GPU: velosim-gpu-model, or "" if this machine has none
static std::atomic<const char*> gpu_doing{""};   // for the status window
static bool gpu_on() { return fs::exists(out / "gpu"); }

// The same for the status window. state: starting, running, pausing, waiting (for a timed run or the test of a pull request), paused, stopping or ended.
static void live_status(const string& state, long this_run, double rate) {
    string latest;
    fs::file_time_type newest{};
    std::error_code e;
    for (auto& p : entries(out / "new"))
        if (const auto t = p.last_write_time(e); !e && (latest.empty() || t > newest)) newest = t, latest = p.path().filename();
    std::lock_guard l(books);
    std::ostringstream s;
    const auto text = [&](const char* name, const string& value) { s << (s.tellp() > 0 ? ",\n" : "{\n") << '"' << name << "\": \"" << value << '"'; };   // none has quotes in it
    const auto number = [&](const char* name, double value) { s << ",\n\"" << name << "\": " << value; };
    s.precision(12);
    text("state", state), text("machine", machine), text("velosim", commit), text("latest", latest), text("short_of", short_of.load());
    number("processors", processors.load()), number("making_room", making_room), number("idle", double(unused));
    number("total", double(counts["designs"])), number("today", counts["day"] == atol(now("%Y%m%d").c_str()) ? double(counts["today"]) : 0), number("this_run", double(this_run));
    number("rate", std::round(rate * 10) / 10), number("agree", double(counts["agree"])), number("refused", double(counts["REFUSED"])), number("verilator", double(counts["VERILATOR"]));
    number("repeats", double(counts["repeat"])), number("unsteady", double(counts["unsteady"])), number("reruns", double(counts["reruns"]));
    number("refused_verilator", double(counted("who: only Verilator"))), number("refused_four", double(counted("who: only the four-state model")));
    number("refused_velosim", double(counted("who: only VeloSim"))), number("refused_both", double(counted("who: both"))), number("illegal", double(counted("who: illegal")));
    if (const auto v = versions(); !v.empty()) {
        number("faults", double(counted("faults of: " + v[0]))), number("faults_of", double(counted("designs of: " + v[0])));
        long f = 0, n = 0;
        for (size_t i = 1; i < v.size(); ++i) f += counted("faults of: " + v[i]), n += counted("designs of: " + v[i]);
        number("faults_before", double(f)), number("faults_before_of", double(n));
    }
    number("gpu", gpu_on()), number("gpu_designs", double(counts["gpu designs"])), number("gpu_wrong", double(counts["gpu wrong"])), number("gpu_unable", double(counts["gpu unable"])), text("gpu_doing", gpu_doing.load());
    number("icarus_agrees", double(counts["icarus agrees"])), number("icarus_differs", double(counts["icarus differs"]));
    number("arcilator_agrees", double(counts["arcilator agrees"])), number("arcilator_differs", double(counts["arcilator differs"]));
    number("pending", double(folders("pending"))), number("new", double(folders("new"))), number("done", double(folders("done")));
    s << "\n}\n";
    write(out / "status.json", s.str());
}

// ---------------------------------------------------------------- failures

struct About { long seed; Finding f; string version = commit; };
static string about_text(const About& a) {
    string c;
    for (auto& x : generator(a.seed)) c += (c.empty() ? "" : " ") + (has(x, "/generator.dll") ? "tools/RandomDesigns/generator/bin/Release/net11.0/generator.dll" : x);
    return std::to_string(a.seed) + "\n" + a.f.group + "\n" + a.f.partner + "\n" + a.f.kind + "\n" + a.f.detail + "\n" + c + "\n" + commit + "\n" + now() + "\n";
}
static std::optional<About> read_about(const fs::path& folder) {
    std::ifstream f(folder / "about.txt");
    About a{};
    string seed;
    if (!std::getline(f, seed) || !std::getline(f, a.f.group) || !std::getline(f, a.f.partner) || !std::getline(f, a.f.kind) || !std::getline(f, a.f.detail)) return {};
    a.seed = atol(seed.c_str());
    if (string again, v; std::getline(f, again) && std::getline(f, v) && has(v, " of ")) a.version = v;
    return a;
}

static void write_log_page();
static void write_findings() {
    static std::mutex alone;
    std::lock_guard l(alone);
    constexpr int SHOWN = 5, LINES = 60;   // of one kind, and of one example
    vector<fs::path> all;
    for (auto& p : entries(out / "new")) if (p.is_directory()) all.push_back(p.path());
    std::sort(all.begin(), all.end());
    std::map<string, int> kinds;
    string text;
    int shown = 0;
    for (auto& p : all) {
        const auto a = read_about(p);
        if (!a) continue;
        const int n = ++kinds[a->f.partner + ": " + a->f.kind];
        if (n == SHOWN + 1) text += "There are more of the kind \"" + a->f.partner + ": " + a->f.kind + "\" in new/.\n\n";
        if (n > SHOWN) continue;
        ++shown;
        text += "## " + (a->seed ? "Seed " + std::to_string(a->seed) : p.filename().string()) + ": " + a->f.group + ", " + a->f.partner + ", " + a->f.kind + "\n\n" + a->f.detail + "\n\n";
        if (const string first = read(p / "first.txt"); !first.empty()) text += first + "\n";
        if (const string since = read(p / "since.txt"); !since.empty()) text += since + "\n";
        std::ifstream f(p / "small.sv");
        if (!f) { text += "Not shrunk. The design is new/" + p.filename().string() + (a->f.partner == "gpu" ? "/gpu.sv, and command.txt shows how to repeat it.\n\n" : "/t.sv.\n\n"); continue; }
        text += "```systemverilog\n";
        int k = 0;
        for (string l; std::getline(f, l);) if (!l.empty() && ++k <= LINES) text += l + "\n";
        text += "```\n\n";
        if (k > LINES) text += std::to_string(k) + " lines in all, in new/" + p.filename().string() + "/small.sv.\n\n";
    }
    text = "# Hunter: new failures of VeloSim\n\n" + (shown ? "VELOSIM: VeloSim's fault. CHECK: not clear whose fault. When one is dealt with, move its folder from new/ to done/.\n\n" + text : "None.\n");
    if (text != read(out / "findings.md")) write(out / "findings.md", text);   // its time says when something was new
    write_log_page();
}

// The lasting log. log.tsv has a line for each finding: day, design, what went wrong, whose fault, state, and the change that ended it, with
// tabs between. It may be edited by hand. hunter-log.md is made from it, with the totals and the list of Verilator's faults.
static std::mutex log_book;
static vector<vector<string>> logged() {
    vector<vector<string>> rows;
    std::ifstream f(out / "log.tsv");
    for (string l; std::getline(f, l);) {
        if (l.ends_with('\r')) l.pop_back();
        if (l.empty()) continue;
        vector<string> row;
        std::istringstream s(l);
        for (string c; std::getline(s, c, '\t');) row.push_back(c);
        row.resize(6);
        rows.push_back(row);
    }
    return rows;
}
static string fault_name(const string& group) { return group == "VELOSIM" ? "VeloSim" : group == "VERILATOR" ? "Verilator" : "not known yet"; }
// Adds a finding, or changes the state of the open one with this name.
static void write_log(const string& name, const string& what, const string& whose, const string& state, const string& change) {
    std::lock_guard l(log_book);
    auto rows = logged();
    const auto at = std::find_if(rows.rbegin(), rows.rend(), [&](auto& r) { return r[1] == name && r[4] == "open"; });
    if (at != rows.rend()) {
        if (!what.empty()) return;
        (*at)[4] = state;
        if ((*at)[5].empty()) (*at)[5] = change;
    } else if (what.empty()) return;
    else rows.push_back({now("%Y-%m-%d"), name, what, whose, state, change});
    string text;
    for (auto& r : rows) for (int i = 0; i < 6; ++i) {
        string c = r[i];
        std::replace_if(c.begin(), c.end(), [](char x) { return x == '\t' || x == '\n' || x == '\r'; }, ' ');
        text += c + (i < 5 ? "\t" : "\n");
    }
    write(out / "log.tsv", text);
}
static void write_log_page() {
    std::lock_guard l(log_book);
    auto rows = logged();
    std::stable_sort(rows.begin(), rows.end(), [](auto& a, auto& b) { return a[0] < b[0]; });
    std::map<string, std::map<string, int>> totals;
    std::set<string> states;
    for (auto& r : rows) ++totals[r[3]][r[4]], states.insert(r[4]);
    string text = "# Hunter's log\n\nWhat the random designs found, newest first. Hunter adds new findings itself.\n\n| Whose fault | all |", line = "|---|---|";
    for (auto& s : states) text += " " + s + " |", line += "---|";
    text += "\n" + line + "\n";
    for (auto& [whose, n] : totals) {
        int all = 0;
        string cells;
        for (auto& s : states) { const auto k = n.find(s); cells += " " + std::to_string(k == n.end() ? 0 : k->second) + " |"; all += k == n.end() ? 0 : k->second; }
        text += "| " + whose + " | " + std::to_string(all) + " |" + cells + "\n";
    }
    text += "\n| Day | Design | What went wrong | Whose fault | State | Ended by |\n|---|---|---|---|---|---|\n";
    for (auto r = rows.rbegin(); r != rows.rend(); ++r) {
        for (auto& c : *r) {
            string cell;
            for (const char x : c) cell += x == '|' ? string("\\|") : string(1, x);
            text += "| " + cell + " ";
        }
        text += "|\n";
    }
    if (const string faults = read(source / "tools/Hunter/verilator/README.md"); !faults.empty()) text += "\n" + faults;
    if (text != read(out / "hunter-log.md")) write(out / "hunter-log.md", text);
}

// Forgets what a failure looked like once it is gone, so that the same one in another design is new and no repeat.
static void forget(const fs::path& folder) {
    const auto a = read_about(folder);
    if (!a) return;
    std::lock_guard l(books);
    seen.erase(a->f.partner + "|" + a->f.kind + "|" + signature(a->f.detail));
    seen.erase(a->f.partner + "|" + std::to_string(std::hash<string>{}(signature(without_comment(read(folder / "small.sv"))))));
    string text;
    for (auto& s : seen) text += s + "\n";
    write(out / "seen.txt", text);
}

// The first signals that go wrong in a small example, from recordings of both sides: WaveForge's `wavediff --first`. "" if that gives none.
static string first_wrong(const string& design, const string& partner, const fs::path& f) {
    const size_t at = design.rfind("\nmodule t;");
    const bool other = partner == "verilator", known = other || std::any_of(MODELS.begin(), MODELS.end(), [&](auto& m) { return m.name == partner; });
    if (wavediff.empty() || at == design.npos || !known) return "";
    fs::remove_all(f);
    fs::create_directories(f);
    write(f / "t.sv", string(design).insert(at + 10, " initial begin $dumpfile(\"dump.vcd\"); $dumpvars; end"));
    const auto recorded = [&](Model m, const char* name) {   // partly is enough: a model may have crashed
        m.name = name, m.options.push_back("--trace"), m.flags.push_back("-DVS_TRACE=1");
        (void)velosim(f, m, partner == "four");
        return fs::exists(f / name / "dump.vcd");
    };
    if (elaborate(f).is_err() || !recorded(BASE, "usual")) return "";
    if (other) {
        fs::create_directories(f / "other");
        if (sh(Args{verilator_program, "--cc", "--main", "--exe", "--timing", "--trace-vcd", "-Wno-fatal", "-Wno-lint", "-Wno-style", "--no-assert-case", "--prefix", "Vt", "--top-module", "t",
                    "--Mdir", "v", "--x-assign", "0", "--x-initial", "0", "-O0", "--build", "-j", "4", "-CFLAGS", "-O0", "t.sv"} + (imports(f) ? Args{verilator_functions} : Args{}), f, 600).code) return "";
        sh({"../v/Vt"}, f / "other", 60);
        if (!fs::exists(f / "other" / "dump.vcd")) return "";
    } else if (!recorded(model(partner), "other")) return "";
    const auto r = other ? sh({wavediff, "--first", "5", "usual/dump.vcd", "other/dump.vcd"}, f, 60) : sh({wavediff, "--first", "5", "other/dump.vcd", "usual/dump.vcd"}, f, 60);
    std::error_code e;
    fs::remove_all(f, e);
    if (r.code != 1) return "";
    string text = "The first wrong signals, " + (other ? string("VeloSim's value != Verilator's") : "the value with " + partner + " != the usual one") + ":\n\n```text\n";
    std::istringstream s(r.out);
    int n = 0;
    for (string l; std::getline(s, l);) if (++n != 2) text += (l.size() > 300 ? l.substr(0, 300) + " ..." : l) + "\n";   // line 2 only counts signals
    return text + "```\n";
}

// Shrinks one waiting failure, judges the small design again, and reports it unless it is known. False if none waits.
// Several of these run at once when many wait and nobody uses the PC. lane: which of them.
static bool shrink_one(int lane) {
    static std::mutex choice;
    static std::set<fs::path> taken;
    vector<fs::path> all;
    fs::path kept;
    {
        std::lock_guard l(choice);
        for (auto& p : entries(out / "pending")) if (p.is_directory() && p.path().extension() != ".part" && !taken.contains(p.path())) all.push_back(p.path());
        if (all.empty() || (lane && (processors <= 6 || all.size() < 2))) return false;
        kept = *std::min_element(all.begin(), all.end());
        taken.insert(kept);
    }
    struct Free { std::mutex& m; std::set<fs::path>& s; const fs::path& p; ~Free() { std::lock_guard l(m); s.erase(p); } } free_at_the_end{choice, taken, kept};
    const string own = std::to_string(lane);
    const fs::path folder = work / ("shrink" + own);
    auto a = read_about(kept);
    if (!a) { move_folder(kept, out / "done" / kept.filename()); return true; }
    const string design = read(kept / "t.sv"), version = a->version;
    fs::remove_all(folder);
    fs::create_directories(folder);
    fs::copy_file(kept / "t.sv", folder / "big.sv");
    // Against Verilator without its optimizer, because this difference is not from the optimizer and must not turn into one that is.
    const string partner = a->f.partner == "verilator" || a->f.partner == "velosim" ? "verilator-O0" : a->f.partner == "plain" ? "nofold" : a->f.partner;
    // A model whose C++ takes minutes is reported as it is, because every cut would take minutes too.
    // Cutting a table without recomputing its expected literals would invent failures.
    const bool keep_whole = a->f.kind == "C++ takes too long" || a->f.kind == "lookup failed" || design.starts_with("// expected NAMES ") || design.starts_with("// expected SYSTEM ") || design.starts_with("// expected DRIVERS");
    const auto r = keep_whole ? Result{} : sh(csharp() + Args{"shrink", "big.sv", "--against", partner, "--jobs", std::to_string(processors > 6 ? 8 : 4), "--limit", "1200"}, folder, 1800, false, {}, true);
    if (r.code == STOPPED) return true;   // it starts again after the pause
    Plan p = plan(a->seed);
    if (a->f.partner == "arcilator") p.arcilator = true;
    else if (a->f.partner != "name-vpi" && a->f.partner != "driver-vpi" && a->f.partner != "icarus" && a->f.partner != "verilator" && a->f.partner != "velosim" && a->f.partner != "plain") p.partner = a->f.partner;
    bool small = !r.code && fs::exists(folder / "big.min.sv");
    if (!small && !keep_whole) {   // a newer VeloSim may have fixed it while it waited
        const fs::path again = work / ("small" + own);
        fs::remove_all(again);
        fs::create_directories(again);
        fs::copy_file(kept / "t.sv", again / "t.sv");
        const auto found = judge(again, p, true);
        if (std::none_of(found.begin(), found.end(), [](auto& f) { return f.group == "VELOSIM" || f.group == "CHECK"; })) {
            Log::info("gone", {{"seed", int64_t(a->seed)}, {"partner", a->f.partner}, {"kind", a->f.kind}, {"velosim", commit}});
            forget(kept);
            move_folder(kept, out / "done" / kept.filename());
            return true;
        }
    }
    if (small) {
        const fs::path again = work / ("small" + own);
        fs::remove_all(again);
        fs::create_directories(again);
        fs::copy_file(folder / "big.min.sv", again / "t.sv");
        const auto found = judge(again, p, true);
        const auto match = std::find_if(found.begin(), found.end(), [&](auto& f) { return f.partner == a->f.partner && f.kind == a->f.kind; });
        if (match == found.end()) small = false;   // the small one shows something else, so it is no example
        else if (match->group == "VERILATOR") {
            { std::lock_guard l(books); ++counts["VERILATOR"]; }
            drop(a->seed, *match, "shrunk example");
            fs::create_directories(out / "dropped");
            fs::copy_file(again / "t.sv", out / "dropped" / (std::to_string(a->seed) + ".sv"), fs::copy_options::overwrite_existing);
            vector<fs::path> old;
            for (auto& d : entries(out / "dropped")) old.push_back(d.path());
            std::sort(old.begin(), old.end());
            for (size_t i = 0; i + 200 < old.size(); ++i) fs::remove(old[i]);   // the newest 200 are enough to check on
            fs::remove_all(kept);
            return true;
        }
        else a->f = *match;
    }
    if (small) {
        const string text = read(folder / "big.min.sv");
        string why;
        std::ifstream known(out / "known.txt");
        for (string l; std::getline(known, l) && why.empty();) {
            const size_t t = l.find('\t'), u = t == l.npos ? t : l.find('\t', t + 1);
            if (l.empty() || l[0] == '#' || u == l.npos || l.substr(0, t) != a->f.partner) continue;
            try { if (std::regex_search(text, std::regex(l.substr(t + 1, u - t - 1)))) why = "known: " + l.substr(u + 1); }
            catch (const std::regex_error&) { Log::error("known.txt has a bad expression", l); }
        }
        if (why.empty() && a->f.kind == "DIFFERENT" && repeats(a->f.partner + "|" + std::to_string(std::hash<string>{}(signature(without_comment(text)))))) why = "the same small example";
        if (!why.empty()) {
            { std::lock_guard l(books); ++counts["repeat"]; count_fault(design, version, true); }
            drop(a->seed, a->f, why);
            fs::remove_all(kept);
            return true;
        }
        write(kept / "small.sv", text);
        if (const string first = a->f.kind == "DIFFERENT" ? first_wrong(text, a->f.partner, work / ("wave" + own)) : ""; !first.empty()) write(kept / "first.txt", first);
        else if (const size_t at = r.out.rfind("first wrong: "); at != r.out.npos) write(kept / "first.txt", "First wrong, in modules by name: " + r.out.substr(at + 13, r.out.find('\n', at) - at - 13) + "\n");
    }
    write(kept / "about.txt", about_text(*a));
    { std::lock_guard l(books); count_fault(design, version, false); }
    move_folder(kept, out / "new" / kept.filename());
    Log::warn("new failure", {{"seed", int64_t(a->seed)}, {"group", a->f.group}, {"partner", a->f.partner}, {"kind", a->f.kind}, {"detail", a->f.detail}});
    write_log(kept.filename(), a->f.partner + ": " + a->f.kind + ", " + a->f.detail, fault_name(a->f.group), "open", "");
    write_findings();
    return true;
}

// Puts the finds of other machines with the new failures here, unless the same one was seen before. They were shrunk and judged there.
static void take_incoming() {
    bool any = false;
    for (auto& p : entries(out / "incoming")) {
        const string name = p.path().filename();
        if (!p.is_directory() || p.path().extension() == ".part") continue;
        const auto a = read_about(p.path());
        const string small = read(p.path() / "small.sv");
        std::error_code e;
        if (!a || fs::exists(out / "new" / name) || fs::exists(out / "done" / name)) { fs::remove_all(p.path(), e); continue; }
        const string key = a->f.kind != "DIFFERENT" ? a->f.kind + "|" + signature(a->f.detail) : small.empty() ? "" : std::to_string(std::hash<string>{}(signature(without_comment(small))));
        if (!key.empty() && repeats(a->f.partner + "|" + key)) {
            { std::lock_guard l(books); ++counts["repeat"]; }
            drop(a->seed, a->f, "found by another machine and known here: " + name);
            fs::remove_all(p.path(), e);
            continue;
        }
        move_folder(p.path(), out / "new" / name);
        Log::warn("new failure", {{"machine", name}, {"group", a->f.group}, {"partner", a->f.partner}, {"kind", a->f.kind}, {"detail", a->f.detail}});
        write_log(name, a->f.partner + ": " + a->f.kind + ", " + a->f.detail, fault_name(a->f.group), "open", "");
        any = true;
    }
    if (any) write_findings();
}

// Whether Verilator sees nothing in a variation that would make a difference prove nothing.
static bool sound(const fs::path& folder) {
    const auto r = sh({verilator_program, "--lint-only", "--timing", "-Wno-fatal", "-Wno-lint", "-Wno-style", "-Wwarn-PINMISSING", "-Wwarn-IMPLICIT", "-Wwarn-MULTIDRIVEN",
                       "-Wwarn-UNDRIVEN", "-Wwarn-SELRANGE", "--top-module", "t", "t.sv"}, folder, 60);
    return !r.code && !has(r.text(), "%Warning-");
}

static void only_the_design(const fs::path& folder) {   // for another try, because the generator overwrites nothing
    vector<fs::path> rest;
    for (auto& s : entries(folder)) if (s.path().filename() != "t.sv" && s.path().filename() != "right.txt") rest.push_back(s.path());
    for (auto& s : rest) fs::remove_all(s);
}

static const auto bad = [](const Finding& f) { return f.group == "VELOSIM" || f.group == "CHECK"; };

// Runs an earlier failure again. An open one that is gone is closed, and one that comes back is reported.
static void again(const fs::path& file) {
    const string name = case_name(file);
    const fs::path folder = work / "designs" / ("case-" + name);
    fs::remove_all(folder);
    fs::create_directories(folder);
    fs::copy_file(file, folder / "t.sv");
    if (const auto right = right_output(file); fs::exists(right)) fs::copy_file(right, folder / "right.txt");
    // An open difference from Arcilator or Icarus is gone only when that one agrees. Verilator agreed all along.
    const auto about = is_open(file) ? read_about(file.parent_path()) : std::nullopt;
    const bool by_arcilator = about && about->f.partner == "arcilator", by_icarus = about && about->f.partner == "icarus";
    if (by_arcilator && !with_arcilator) return (void)fs::remove_all(folder);
    vector<Finding> found;
    for (const char* partner : {"check", "vector"}) {   // -O3 too, because some faults only show there
        if (is_project(file) && partner == string("check")) continue;
        for (int tries = 0; tries < 2; ++tries) {   // a full disk or a busy PC is no finding
            only_the_design(folder);
            found = judge(folder, {false, partner, 0.3, by_icarus, by_arcilator});
            if (std::none_of(found.begin(), found.end(), bad)) break;
        }
        if (std::any_of(found.begin(), found.end(), bad)) break;
    }
    if (by_arcilator && std::any_of(found.begin(), found.end(), [](auto& f) { return f.group == "REFUSED"; })) return (void)fs::remove_all(folder);   // it says nothing
    if (by_icarus && std::none_of(found.begin(), found.end(), [](auto& f) { return bad(f) || (f.partner == "icarus" && f.kind == "agrees"); })) return (void)fs::remove_all(folder);
    const auto f = std::find_if(found.begin(), found.end(), bad);
    static std::mutex one_at_a_time;
    std::lock_guard l(one_at_a_time);
    std::error_code e;
    const string mark = "passed|" + name;
    { std::lock_guard b(books); ++counts["reruns"]; }
    if (f == found.end()) {
        repeats(mark);
        if (const fs::path open = out / "new" / ("again-" + name); fs::exists(open)) fs::rename(open, out / "done" / ("again-" + name), e);
        if (is_open(file)) {
            Log::info("fixed", {{"case", name}, {"velosim", commit}});
            write_log(name, "", "", "fixed", "gone with VeloSim " + commit);
            forget(file.parent_path());
            fs::rename(file.parent_path(), out / "done" / name, e);
        }
    } else if (is_open(file)) Log::info("still open", {{"case", name}, {"partner", f->partner}, {"kind", f->kind}, {"detail", f->detail}});
    else {
        bool passed;
        { std::lock_guard b(books); passed = seen.contains(mark); }
        Log::warn(passed ? "failed again" : "a case that never passed", {{"case", name}, {"partner", f->partner}, {"kind", f->kind}, {"detail", f->detail}});
        const fs::path to = out / "new" / ("again-" + name);
        if (passed && !fs::exists(to) && !name.starts_with("again-")) {
            fs::create_directories(to);
            if (!is_project(file)) fs::copy_file(file, to / "small.sv");
            fs::copy_file(file, to / "t.sv");
            write(to / "about.txt", about_text({0, {f->group, f->partner, f->kind, "Worked before, and fails again. " + f->detail}}));
        }
    }
    fs::remove_all(folder, e);
}

static void one(long seed) {
    const fs::path folder = work / "designs" / std::to_string(seed);
    fs::remove_all(folder);
    fs::create_directories(folder);
    const Plan p = plan(seed);
    const auto made = sh(generator(seed), folder, 120);
    vector<Finding> found;
    std::error_code gone;
    if (const auto* from = varied(seed); made.code && from && !fs::exists(*from)) return (void)fs::remove_all(folder, gone);   // its example was just closed
    if (made.code) found.push_back({"CHECK", "generator", "failed", brief(made.text())});
    else {
        write(folder / "t.sv", made.out);
        if (varied(seed) && !sound(folder)) {
            std::lock_guard l(books);
            ++counts["unsound variations"];
            std::error_code e;
            fs::remove_all(folder, e);
            return;
        }
        found = judge(folder, p);
        if (std::any_of(found.begin(), found.end(), bad)) {   // once more, so that a full disk or a busy PC is no finding
            only_the_design(folder);
            const auto again = judge(folder, p);
            for (auto& f : found) if (bad(f) && std::none_of(again.begin(), again.end(), [&](auto& g) { return g.partner == f.partner && g.kind == f.kind; })) {
                drop(seed, f, "not when tried again");
                f.group = "unsteady";
            }
        }
        count_refusal(seed, folder, found);
    }
    {
        std::lock_guard l(books);
        ++counts["designs"];
        count_design(made.code ? "" : made.out);
        if (const long day = atol(now("%Y%m%d").c_str()); counts["day"] != day) counts["day"] = day, counts["today"] = 0;
        ++counts["today"];
        counts["agree"] += std::all_of(found.begin(), found.end(), [](auto& f) { return (f.partner == "icarus" || f.partner == "arcilator") && f.kind != "DIFFERENT"; });
        std::set<string> groups;
        for (auto& f : found)
            if (f.partner == "icarus" || f.partner == "arcilator") ++counts[f.partner + (f.kind == "agrees" ? " agrees" : f.kind == "DIFFERENT" ? " differs" : " refuses")];
        for (auto& f : found) if (f.partner != "icarus" && f.partner != "arcilator" && (f.group == "VERILATOR" || f.group == "REFUSED" || f.group == "unsteady")) groups.insert(f.group);
        for (auto& g : groups) ++counts[g];
    }
    string law;   // what slang says of the design, asked only when something is wrong
    for (auto& f : found) {
        if (f.group == "VERILATOR") drop(seed, f, "judged");
        if (f.group != "VELOSIM" && f.group != "CHECK") continue;
        // Two simulators may do different things with an illegal design. A crash of VeloSim, or two of its models that disagree, still count.
        const bool other = f.kind == "DIFFERENT" && (f.partner == "verilator" || f.partner == "icarus" || f.partner == "arcilator");
        if (other && law.empty()) law = by_slang(folder);
        if (other && law == "illegal") {
            { std::lock_guard l(books); ++counts["illegal"]; }
            drop(seed, f, "slang says that the design is illegal");
            continue;
        }
        if (const auto* from = varied(seed); from && (is_open(*from) || !fs::exists(*from))) {
            { std::lock_guard l(books); ++counts["repeat"]; count_fault(made.out, commit, true); }
            drop(seed, f, "a variation of the open failure " + case_name(*from));
            continue;
        }
        if (const auto* from = varied(seed); from && f.partner == "verilator" && fs::exists(right_output(*from))) {
            { std::lock_guard l(books); ++counts["VERILATOR"]; }
            drop(seed, f, "a variation of a design that Verilator gets wrong, " + case_name(*from));
            continue;
        }
        if (f.kind != "DIFFERENT" && repeats(f.partner + "|" + f.kind + "|" + signature(f.detail))) {
            { std::lock_guard l(books); ++counts["repeat"]; count_fault(made.out, commit, true); }
            drop(seed, f, "the same message");
            continue;
        }
        const fs::path kept = out / "pending" / (std::to_string(seed) + "-" + f.partner);
        fs::create_directories(kept.string() + ".part");
        write(kept.string() + ".part/t.sv", made.out);
        write(kept.string() + ".part/about.txt", about_text({seed, f}));
        std::error_code e;
        fs::remove_all(kept, e);
        move_folder(kept.string() + ".part", kept);
    }
    std::error_code e;
    fs::remove_all(folder, e);
}

// ---------------------------------------------------------------- how much of the PC to use

// hunter.ps1 -Watch writes the seconds to idle.txt. An old file says nothing.
static long idle_seconds() {
    std::error_code e;
    const auto t = fs::last_write_time(out / "idle.txt", e);
    if (e || fs::file_time_type::clock::now() - t > std::chrono::seconds(30)) return -1;
    const string s = read(out / "idle.txt");
    return s.empty() || !isdigit(static_cast<unsigned char>(s[0])) ? -1 : atol(s.c_str());
}
static long free_megabytes() {   // of memory
    std::ifstream f("/proc/meminfo");
    for (string l; std::getline(f, l);) if (l.starts_with("MemAvailable:")) return atol(l.c_str() + 13) / 1024;
    return 0;
}
static bool disk_is_full() {   // the disk of WSL is a file on C:, which can be full before it is
    for (const fs::path& p : {work, fs::path("/mnt/c")}) {
        std::error_code e;
        if (const auto s = fs::space(p, e); !e && s.available < (10ull << 30)) return true;
    }
    return false;
}
// Moves this program and all that it started to the first n processors.
static void use_processors(int n) {
    cpu_set_t cpus;
    CPU_ZERO(&cpus);
    for (int i = 0; i < n; ++i) CPU_SET(i, &cpus);
    std::multimap<long, long> children;
    std::error_code e;
    for (auto& p : entries("/proc")) {
        const string name = p.path().filename();
        if (!isdigit(static_cast<unsigned char>(name[0]))) continue;
        const string s = read(p.path() / "stat");
        if (const size_t end = s.rfind(')'); end != s.npos && end + 4 < s.size()) children.insert({atol(s.c_str() + end + 4), atol(name.c_str())});
    }
    vector<long> all{long(getpid())};
    for (size_t i = 0; i < all.size(); ++i) {
        std::error_code gone;
        for (auto& t : entries("/proc/" + std::to_string(all[i]) + "/task")) sched_setaffinity(pid_t(atol(t.path().filename().c_str())), sizeof cpus, &cpus);
        for (auto [a, b] = children.equal_range(all[i]); a != b; ++a) all.push_back(a->second);
    }
}

// ---------------------------------------------------------------- times

static bool nights = false;   // run at night too
static bool night() { if (nights) return false; const int t = atoi(now("%H%M").c_str()); return t >= 2340 || t < 700; }

// Whether one of these files in the home folder is locked. Reads the list of locks, because trying a lock could make its owner fail.
static bool locked(std::initializer_list<const char*> names) {
    const string home = env_or("HOME", "/"), all = read("/proc/locks");
    for (const char* name : names) {
        struct stat s{};
        if (stat((home + "/" + name).c_str(), &s)) continue;
        char id[64];
        snprintf(id, sizeof id, "%02x:%02x:%lu ", major(s.st_dev), minor(s.st_dev), static_cast<unsigned long>(s.st_ino));
        if (has(all, id)) return true;
    }
    return false;
}
static bool timed_run() { return locked({"velosim-speed/lock", "velosim-nightly/lock"}); }   
static bool pull_request_test() { return locked({"velosim-pr/lock"}); }

// ---------------------------------------------------------------- the GPU

// Hardware that checks itself, a thousand copies of each design on the GPU, by `generator gpu`. Off unless OUT/gpu exists, because it slows the
// processor down. One design at a time. A Windows program can't be suspended from here, so it ends at once when everything has to stand still.
// Returns how many seconds to wait before the next design.
static int on_the_gpu() {
    if (!gpu_on() || asleep) return 1;
    if (gpu_program.empty() || !fs::exists(gpu_program)) { gpu_doing = "no program for it, see README.md"; return 5; }
    constexpr int OPEN = 3, MINUTES = 20;   // so many failures of one kind are kept, because one fault gives many
    static std::set<string> tried;
    static int unable = 0;
    // Open failures first, once with each VeloSim.
    fs::path open;
    std::map<string, int> kinds;
    long seed = 0;
    for (auto& p : entries(out / "new")) {
        const auto a = read_about(p.path());
        if (!a || a->f.partner != "gpu") continue;
        ++kinds[a->f.kind];
        if (open.empty() && a->version != commit && !tried.contains(p.path().filename())) open = p.path(), seed = a->seed;
    }
    if (open.empty()) {
        std::lock_guard l(books);
        long& last = counts["gpu seed"];
        seed = last = last ? last + 1 : next_seed;
    }
    const fs::path kept = work / "gpu";
    fs::remove_all(kept);
    fs::create_directories(kept);
    gpu_doing = open.empty() ? "running" : "trying a failure again";
    const Args command = csharp() + Args{"gpu", std::to_string(seed), std::to_string(seed), "--with", "hardware:cpu", "--minutes", std::to_string(MINUTES), "--backend", "vulkan", "--out", kept};
    const auto r = sh(command, work, (MINUTES + 2) * 60, false, {}, true, [] { return asleep || !gpu_on(); });
    if (r.code == STOPPED) {   // the same design again later
        std::lock_guard l(books);
        if (open.empty()) --counts["gpu seed"];
        gpu_doing = "waiting";
        return 1;
    }
    if (r.code != 0 && r.code != 1) {
        { std::lock_guard l(books); ++counts["gpu unable"]; }
        Log::warn("the GPU couldn't run a design", {{"seed", int64_t(seed)}, {"code", int64_t(r.code)}, {"why", brief(r.text())}});
        if (!open.empty()) tried.insert(open.filename());
        gpu_doing = "couldn't run the last design, see log";
        return ++unable < 3 ? 10 : 1800;
    }
    unable = 0;
    { std::lock_guard l(books); ++counts["gpu designs"]; if (r.code) ++counts["gpu wrong"]; }
    std::error_code e;
    if (!open.empty()) {
        tried.insert(open.filename());
        if (r.code) { Log::info("still open", {{"case", open.filename().string()}, {"partner", "gpu"}}); return 1; }
        write_log(open.filename(), "", "", "fixed", "gone with VeloSim " + commit);
        fs::rename(open, out / "done" / open.filename(), e);
        write_findings();
        return 1;
    }
    if (!r.code) return 1;
    string first;
    std::istringstream all(r.out);
    for (string l; first.empty() && std::getline(all, l);) if (has(l, "fails ")) first = l;
    const string kind = has(r.out, "fails on both") ? "fails on the processor too" : "fails only on the GPU", name = std::to_string(seed) + "-gpu";
    Log::warn("the GPU found something", {{"seed", int64_t(seed)}, {"kind", kind}, {"detail", first}});
    const fs::path from = kept / std::to_string(seed), to = out / "new" / name;
    if (kinds[kind] >= OPEN || !fs::exists(from) || fs::exists(to)) return 1;
    fs::rename(from / "t.sv", from / "gpu.sv", e);   // its module isn't `t`, and no other simulator can run it as it is
    string line;
    for (auto& a : command) line += (line.empty() ? "" : " ") + a;
    write(from / "command.txt", line + "\n\nSo it was made and run:\n" + read(from / "about.txt") + "\n" + r.out);
    write(from / "about.txt", std::to_string(seed) + "\nCHECK\ngpu\n" + kind + "\n" + first + "\n" + line + "\n" + commit + "\n" + now() + "\n");
    fs::remove_all(to.string() + ".part");
    fs::copy(from, to.string() + ".part", fs::copy_options::recursive);   // to another disk, so it can't be moved
    fs::rename(to.string() + ".part", to);
    write_log(name, "gpu: " + kind + ", " + first, "not known yet", "open", "");
    write_findings();
    return 1;
}

int main(int argc, char** argv) {
    int jobs = 6, most = int(std::thread::hardware_concurrency());   // while somebody uses the PC, and while nobody does
    long count = 0, first = 0, begin = 0;
    bool pause = true;
    for (int i = 1; i < argc; ++i) {
        const string a = argv[i];
        const auto value = [&] { if (++i >= argc) { fprintf(stderr, "%s needs a value\n", a.c_str()); exit(2); } return string(argv[i]); };
        if (a == "--source") source = fs::absolute(value());
        else if (a == "--tools") tools = fs::absolute(value());
        else if (a == "--out") out = fs::absolute(value());
        else if (a == "--work") work = fs::absolute(value());
        else if (a == "--jobs") jobs = std::max(1, atoi(value().c_str()));
        else if (a == "--most") most = atoi(value().c_str());
        else if (a == "--count") count = atol(value().c_str());
        else if (a == "--first") first = atol(value().c_str());
        else if (a == "--begin") begin = atol(value().c_str());
        else if (a == "--nights") nights = true;
        else if (a == "--no-pause") pause = false;
        else { fprintf(stderr, "unknown option %s\n", a.c_str()); return 2; }
    }
    vfe = env_or("VFE", ""), reader = env_or("READER", ""), verilator_program = env_or("VERILATOR", "verilator");
    cxx = env_or("CXX", cxx), dotnet = env_or("DOTNET", dotnet), slang = env_or("SLANG", ""), machine = env_or("HUNTER_MACHINE", ""), wavediff = env_or("WAVEDIFF", ""), gpu_program = env_or("GPU", "");
    if (source.empty() || out.empty() || work.empty() || !fs::exists(vfe) || !fs::exists(reader)) {
        fprintf(stderr, "set --source, --out and --work, and VFE, READER and VERILATOR in the environment\n");
        return 2;
    }
    most = std::max(most, jobs);
    if (tools.empty()) tools = source / "tools/RandomDesigns";
    if (pause && night()) return 75;
    for (const char* d : {"new", "pending", "done"}) fs::create_directories(out / d);
    for (auto& p : entries(out / "pending")) {   // stored whole, but its last step failed. about.txt is written last
        std::error_code e;
        if (p.path().extension() == ".part" && fs::exists(p.path() / "about.txt")) fs::rename(p.path(), out / "pending" / p.path().stem(), e);
    }
    fs::remove_all(work / "designs");
    fs::create_directories(work / "designs");
    for (auto& p : entries(work)) if (p.path().filename().string().starts_with("shrink")) fs::remove_all(p.path());   // left when a shrinker was stopped
    setenv("WORK", work.c_str(), 1);
    // Low priority, and only as many processors as jobs, whatever the compilers and .NET start. The rest stay free for the PC's user.
    setpriority(PRIO_PROCESS, 0, 19);
    use_processors(jobs);
    processors = jobs;
    std::set_terminate([] {   // hunter.sh starts it again. The reason would be lost, because nobody sees what it prints
        string why = "no exception";
        try { if (std::current_exception()) std::rethrow_exception(std::current_exception()); }
        catch (const GivenUp&) { why = "GivenUp"; }
        catch (const std::exception& e) { why = e.what(); }
        catch (...) { why = "an unknown exception"; }
        std::ofstream(out / "crash.txt", std::ios::app) << "pid " << getpid() << ": " << why << "\n";
        abort();
    });
    signal(SIGTERM, [](int) { stopping = true; });
    signal(SIGINT, [](int) { stopping = true; });
    commit = sh({"git", "log", "-1", "--format=%h of %cd", "--date=format:%Y-%m-%d %H:%M"}, source, 20).out;
    if (!commit.empty()) commit.pop_back();
    if (begin) next_seed = begin;
    load_state();
    if (first) next_seed = first;
    // Designs that agree are only counted, so this gets a few hundred lines a day. LogForge keeps 2 MB and three older files.
    logforge::LogConfig log;
    log.application = "Hunter";
    log.minimum_level = logforge::LogLevel::Info;
    log.file_path = (out / "log/hunter.ndjson").string();
    log.max_file_bytes = 2 << 20;
    log.file_retention = 3;
    fs::create_directories(out / "log");
    Log::configure(log);
    Log::info("start", {{"velosim", commit}, {"seed", int64_t(next_seed)}, {"jobs", int64_t(jobs)}});
    live_status("starting", 0, 0);
    std::atomic<long> started{0}, ended{0};
    std::atomic<bool> ready{false}, last{false};
    std::mutex door;
    int active = 0, allowed = jobs;   // designs that run, and that may run
    std::atomic<bool> finished{false};
    bool paused = false;
    std::thread clock([&] {
        int moved = 0;
        Clock::time_point since;
        std::optional<Clock::time_point> told;   // when it was told to stop
        const fs::path common = env_or("HUNTER_PAUSE", "/mnt/j/dev/hunter/pause");
        std::deque<long> recent;   // designs that had ended, for the speed of the last five minutes
        for (int tick = 0; !finished; ++tick) try {
            if (pause && night()) paused = true, stopping = true;
            const bool pr = pause && pull_request_test(), timed = pause && timed_run(), held = fs::exists(out / "pause") || (pause && fs::exists(common));
            making_room = pr;
            if (stopping && !giving_up) {   // designs that run may finish, if they are quick and nothing else needs the PC
                if (!told) told = Clock::now();
                giving_up = pr || timed || held || Clock::now() - *told > std::chrono::minutes(3);
            }
            const bool rest = (pr || timed || held) && !stopping;
            int awake = 0;
            if (rest) {
                if (!asleep) since = Clock::now(), asleep = true;
                awake = suspend_all();
            } else if (asleep) {
                slept += std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - since).count() + 1;
                asleep = false;
                signal_all(getpid(), SIGCONT, false);
            }
            {   // All processors after three minutes without a key or the mouse, and back at once.
                const long idle = pause ? idle_seconds() : -1;
                const int n = idle >= 180 ? most : jobs;
                unused = idle;
                if (n != processors) {
                    Log::info("processors", {{"now", int64_t(n)}, {"idle_seconds", int64_t(idle)}});
                    processors = n, moved = 2;
                }
                if (moved) --moved, use_processors(n);   // twice, for what started in between
                // A large model at -O3 can take more than 1 GB. The designs that run may still grow into the 3 GB that stay.
                const long room = std::max(0L, (free_megabytes() - 3000) / 1000);
                const bool full = disk_is_full();
                std::lock_guard l(door);
                allowed = full ? 0 : int(std::min<long>(n, std::max(1L, active + room)));
                short_of = full ? "disk" : allowed < n ? "memory" : "";
            }
            recent.push_back(ended);
            if (recent.size() > 151) recent.pop_front();
            live_status(stopping ? "stopping" : awake ? "pausing" : rest ? (held ? "paused" : "waiting") : !ready ? "starting" : "running", ended, recent.size() > 1 ? double(recent.back() - recent.front()) * 30 / double(recent.size() - 1) : 0);
            if (tick % 15 == 0 && ready) { status(!rest ? "Running." : held ? "Paused." : timed ? "Waiting: a timed run has the processor." : "Waiting: a pull request is being tested.", ended); save_state(); }
            std::this_thread::sleep_for(std::chrono::seconds(2));
        } catch (const std::exception& e) { Log::error("the clock failed", e.what()); std::this_thread::sleep_for(std::chrono::seconds(2)); }
    });
    const auto finish = [&] {
        finished = true;
        clock.join();
        save_state();
        live_status("ended", ended, 0);
        status(paused ? "Paused until 7:00 AM for the timed runs." : "Stopped.", ended);
        Log::info(paused ? "pause" : "stop", {{"designs", int64_t(ended.load())}});
        Log::shutdown();
        return paused ? 75 : 0;
    };
    try { prepare(); }
    catch (const GivenUp&) { return finish(); }
    find_cases();
    write_findings();
    vector<fs::path> reruns;
    if (read(work / "cases-ran-on") != commit) { reruns = cases; reruns.insert(reruns.end(), projects.begin(), projects.end()); }
    std::atomic<size_t> next_case{0}, cases_done{0};
    ready = true;
    vector<std::thread> pool;
    const auto enter = [&] { std::lock_guard l(door); return !asleep && active < allowed && ++active; };
    struct Leave { std::mutex& door; int& active; ~Leave() { std::lock_guard l(door); --active; } };
    for (int i = 0; i < most; ++i) pool.emplace_back([&] {
        while (!stopping) {
            if (count && started >= count && next_case >= reruns.size()) break;
            if (!enter()) { std::this_thread::sleep_for(std::chrono::seconds(1)); continue; }
            const Leave leave{door, active};
            if (const size_t i = next_case++; i < reruns.size()) {
                try { again(reruns[i]); }
                catch (const GivenUp&) { break; }
                catch (const std::exception& e) { Log::error("a rerun failed", e.what(), {{"case", case_name(reruns[i])}}); }
                try { if (++cases_done == reruns.size()) write(work / "cases-ran-on", commit), write_findings(); }
                catch (const std::exception& e) { Log::error("the findings could not be written", e.what()); }
                continue;
            }
            if (count && started++ >= count) break;
            long seed;
            { std::lock_guard l(books); seed = next_seed++; running.insert(seed); }
            try { one(seed); }
            catch (const GivenUp&) { break; }   // the seed stays in `running`, so it is the first after the next start
            catch (const std::exception& e) { Log::error("a design was given up", e.what(), {{"seed", int64_t(seed)}}); }
            { std::lock_guard l(books); running.erase(seed); }
            ++ended;
        }
    });
    vector<std::thread> shrinkers;
    for (int lane = 0; lane < 3; ++lane) shrinkers.emplace_back([&, lane] {
        while (!stopping) {
            bool did = false;
            try { if (!lane && !asleep) take_incoming(); did = !asleep && shrink_one(lane); }
            catch (const GivenUp&) { break; }
            catch (const std::exception& e) { Log::error("the shrinker failed", e.what()); std::this_thread::sleep_for(std::chrono::seconds(20)); }
            if (!did && last) break;
            if (!did) std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    });
    // Which merge brought a failure.
    std::thread blamer([&] {
        const fs::path root = env_or("BLAME_ROOT", "");
        while (!stopping && !root.empty() && !count) {
            try {
            for (auto& p : entries(out / "new")) {
                const auto a = read_about(p.path());
                if (stopping || !a || a->f.partner == "gpu" || a->f.partner == "name-vpi" || a->f.partner == "driver-vpi" || fs::exists(p.path() / "since.txt")) continue;
                const string partner = a->f.partner == "verilator" || a->f.partner == "velosim" || a->f.partner == "right output" ? "verilator-O0" : a->f.partner == "plain" ? "nofold" : a->f.partner;
                Result r;
                try { r = sh(csharp() + Args{"blame", p.path(), "--root", root, "--against", partner}, work, 12 * 3600, false, {}, true); }
                catch (const GivenUp&) { return; }
                if (r.code == STOPPED) break;   // it goes on with what it has built
                if (r.code) write(p.path() / "since.txt", "The search for the merge failed: " + brief(r.text()) + "\n");
                Log::info("since", {{"failure", p.path().filename().string()}, {"answer", read(p.path() / "since.txt")}});
                write_findings();
                break;   // the folder may have changed
            }
            } catch (const std::exception& e) { Log::error("the search for a merge failed", e.what()); }
            for (int i = 0; i < 30 && !stopping; ++i) std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    });
    std::thread gpu([&] {
        while (!stopping && !count) {
            int rest = 1;
            try { rest = on_the_gpu(); }
            catch (const GivenUp&) { return; }
            catch (const std::exception& e) { Log::error("the GPU's designs failed", e.what()); rest = 60; }
            for (int i = 0; i < rest && !stopping && gpu_on(); ++i) std::this_thread::sleep_for(std::chrono::seconds(1));
            if (!gpu_on()) gpu_doing = "", std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    });
    for (auto& t : pool) t.join();
    last = true;
    for (auto& t : shrinkers) t.join();
    blamer.join();
    gpu.join();
    return finish();
}
