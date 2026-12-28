// The connection from velosim_log.hpp to LogForge. It is linked into VeloSim's programs, and velosim_build links it into models.
//
// Messages are printed on stderr before the call that reports something returns, so they are complete and in order even if the
// program ends right after. VELOSIM_LOG=<file> or VELOSIM_LOG=tcp://host:port also sends them, and what the design prints, to
// LogForge, whose own thread makes and writes the JSON lines. A record still costs its call close to a microsecond, so another
// thread of low priority makes these calls for the design, which only copies its text.

#if !defined(_WIN32)
#include <csignal>
#include <ctime>
#include <sys/resource.h>
// signal.h defines this, and LogForge has a member of that name.
#undef si_value
#endif
// A name of our own, because the program that a model is part of may use another version of LogForge itself.
#define logforge vsim_logforge
#include "logforge.hpp"

#include "velosim_log.hpp"

#include <condition_variable>
#include <cstring>
#include <deque>
#include <thread>
#if defined(__linux__)
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace {

using logforge::Log;
using logforge::LogLevel;
using vsim_log::Level;

std::atomic<bool> closed{false};  // The program is ending and LogForge has written its queue.
thread_local std::string_view whole;  // The text of the message that this thread reports, with the end of its line

void to_stderr(std::string_view text) {
    std::fwrite(text.data(), 1, text.size(), stderr);
    std::fflush(stderr);
}

// What waits for LogForge's thread. `Printed` below is the large buffer, so this one is small enough that its records are written
// in the time that a crash leaves them.
constexpr size_t kQueue = 65536;
void record(LogLevel level, const char* logger, std::string text, std::vector<logforge::Field> fields) {
    Log::emit(level, text, std::nullopt, logger, std::nullopt, std::nullopt, {}, std::move(fields));
}

std::string_view without_end(std::string_view text) {
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.remove_suffix(1);
    return text;
}

LogLevel level_of(std::string_view line) {
    const size_t at = line.find('%');
    if (at == line.npos) return LogLevel::Info;
    const std::string_view rest = line.substr(at + 1);
    if (rest.starts_with("Error")) return LogLevel::Error;
    if (rest.starts_with("Fatal")) return LogLevel::Fatal;
    return rest.starts_with("Warning") ? LogLevel::Warn : LogLevel::Info;
}

// What the design prints, on its way to LogForge. Every text is stored as its time, its length and its characters.
class Printed {
public:
    void add(std::string_view text, uint64_t time) {
        const uint64_t head[2] = {time, text.size()};
        std::unique_lock guard(lock);
        if (!worker.joinable() && !stopping) worker = std::thread([this] { run(); });
        // So far ahead, the design makes records itself. Waiting for a thread of low priority could take forever.
        while (waiting > kMost) {
            guard.unlock();
            next();
            guard.lock();
        }
        if (chunks.empty() || chunks.back().size() >= kChunk) {
            chunks.emplace_back().reserve(kChunk + 4096);
            if (chunks.size() == 2) work.notify_one();
        }
        std::string& last = chunks.back();
        last.append(reinterpret_cast<const char*>(head), sizeof head).append(text);
        waiting += sizeof head + text.size();
    }

    // Turns all that was printed until now into records, in this thread.
    void drain() {
        while (next()) {}
    }

    // For the end of the program. This thread does what is left, because the other one may get little time.
    void finish() {
        {
            const std::lock_guard guard(lock);
            stopping = true;
        }
        work.notify_one();
        drain();
        if (worker.joinable()) worker.join();
        const std::lock_guard guard(order);
        if (!open.empty()) line();
    }

    bool empty() const { return waiting == 0; }

private:
    static constexpr size_t kChunk = 64 << 10, kMost = 128 << 20;

    void run() {
#if defined(_WIN32)
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
#elif defined(__linux__)
        setpriority(PRIO_PROCESS, static_cast<id_t>(syscall(SYS_gettid)), 19);  // Only this thread
#endif
        for (;;) {
            {
                std::unique_lock guard(lock);
                // A full chunk wakes this thread at once. Less than that can wait a little, which saves the design the call.
                work.wait_for(guard, std::chrono::milliseconds(20), [this] { return stopping || chunks.size() > 1; });
                if (stopping) return;
            }
            next();
        }
    }

    // Makes the records of the oldest chunk. False if there was none.
    bool next() {
        const std::lock_guard one_at_a_time(order);
        std::string chunk;
        {
            const std::lock_guard guard(lock);
            if (chunks.empty()) return false;
            chunk = std::move(chunks.front());
            chunks.pop_front();
        }
        for (size_t at = 0; at < chunk.size();) {
            uint64_t head[2];
            std::memcpy(head, chunk.data() + at, sizeof head);
            at += sizeof head;
            split(std::string_view(chunk).substr(at, head[1]), head[0]);
            at += head[1];
        }
        {
            const std::lock_guard guard(lock);
            waiting -= chunk.size();
        }
        return true;
    }

    // A record for each line. $write can take several calls to finish one.
    void split(std::string_view text, uint64_t now) {
        time = now;
        for (size_t end; (end = text.find('\n')) != text.npos; text.remove_prefix(end + 1)) {
            open.append(text.substr(0, end));
            line();
        }
        open.append(text);
    }
    void line() {
        const LogLevel level = level_of(open);
        record(level, "design", std::exchange(open, {}), {{"SimTime", static_cast<int64_t>(time)}});
    }

    std::mutex lock;   // for chunks, stopping and worker
    std::mutex order;  // held while records are made, so that they keep their order. Taken before `lock`
    std::condition_variable work;
    std::deque<std::string> chunks;
    std::atomic<size_t> waiting{0};
    bool stopping = false;
    std::thread worker;
    std::string open;
    uint64_t time = 0;
};
Printed& design() {
    static Printed all;
    return all;
}

void printed(std::string_view text, uint64_t time) {
    if (!closed) design().add(text, time);
}

void message(Level level, std::string_view text) {
    if (closed) return to_stderr(text);
    const bool logging = vsim_log::receiver.printed != nullptr;
    if (logging) {
        design().drain();  // What was printed before comes first in the log too.
        to_stderr(text);
    }
    whole = text;
    record(static_cast<LogLevel>(level), "velosim", std::string(without_end(text)), {});
    whole = {};
    if (logging && level >= Level::error) Log::flush();  // The program may be about to abort.
}

#if !defined(_WIN32)
// The other threads still run while a crash is handled. Give them time to write what they have.
extern "C" void write_queue_and_crash(int number) {
    timespec left{0, 10'000'000};
    for (int i = 0; i < 1000 && !design().empty(); ++i) nanosleep(&left, nullptr);
    left = {0, 300'000'000};
    while (nanosleep(&left, &left) != 0) {}
    std::signal(number, SIG_DFL);
    std::raise(number);
}
#endif

const bool ready = [] {
    if (vsim_log::receiver.message) return true;  // Another library of this program has done it.
    logforge::LogConfig config;
    config.application = "velosim";
    config.minimum_level = LogLevel::Info;
    config.redact_enabled = false;  // Only the fields above, and none is secret
    config.queue_capacity = kQueue;
    config.when_full = logforge::WhenFull::Wait;  // Nothing that a design prints may be lost.
    const char* target = std::getenv("VELOSIM_LOG");
    const bool wanted = target && *target;
    if (wanted) {
        const std::string_view name = target;
        if (name.starts_with("tcp://")) config.tcp_endpoint = std::string(name.substr(6));
        else config.file_path = std::string(name);
        // One file that keeps growing. LogForge would delete the oldest parts of a long log.
        config.max_file_bytes = UINT64_MAX;
        config.file_retention = 0;
    }
    design();
    Log::configure(std::move(config));
    // With a log, message() prints itself: a sink in the calling thread would make LogForge build every record there.
    if (!wanted)
        Log::add_sink([](const logforge::LogRecord&) { to_stderr(whole); }, LogLevel::Info,
                      [](const logforge::LogRecord&) { return !whole.empty(); }, logforge::SinkThread::Caller);
    vsim_log::receiver = {message, wanted ? printed : nullptr};
    // Runs before LogForge ends its queue, because that was registered first.
    std::atexit([] {
        design().finish();
        Log::flush();
        closed = true;
    });
#if !defined(_WIN32)
    if (wanted)
        for (const int number : {SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL}) {
            struct sigaction now{};
            if (sigaction(number, nullptr, &now) == 0 && now.sa_handler == SIG_DFL) std::signal(number, write_queue_and_crash);
        }
#endif
    return true;
}();

}  // namespace
