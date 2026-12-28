#pragma once

// Zero-dependency single-header C++20 static-only structured logger SDK for LogForge.
// Emits canonical NDJSON over Console, rotating File, TCP, or UDP.

#ifndef _WIN32
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#else
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cstring>
#include <deque>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <new>
#include <mutex>
#include <optional>
#include <source_location>
#include <sstream>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#ifdef _WIN32
#include <process.h>
#elif defined(__APPLE__)
#include <pthread.h>
#elif defined(__linux__)
#include <sys/syscall.h>
#endif

namespace logforge {

enum class LogLevel {
    Trace = 0,
    Debug = 1,
    Info = 2,
    Warn = 3,
    Error = 4,
    Fatal = 5,
    Off = 99
};

inline const char* to_string(LogLevel lvl) noexcept {
    switch (lvl) {
        case LogLevel::Trace: return "Trace";
        case LogLevel::Debug: return "Debug";
        case LogLevel::Info: return "Info";
        case LogLevel::Warn: return "Warn";
        case LogLevel::Error: return "Error";
        case LogLevel::Fatal: return "Fatal";
        case LogLevel::Off: return "Off";
    }
    return "Info";
}

struct QuantityValue {
    std::string kind;
    double si_value = 0.0;
    std::optional<std::string> display_unit;
    std::optional<double> standard_uncertainty;
};

struct ListValue;
struct MapValue;
using Value = std::variant<std::monostate, bool, int64_t, double, std::string, QuantityValue, ListValue, MapValue>;
using Field = std::pair<std::string, Value>;

struct ListValue {
    std::vector<Value> items;
};

struct MapValue {
    std::vector<Field> items;
};

struct Artifact {
    std::string kind;
    std::string path;
    std::optional<std::string> label;
    std::optional<std::string> mime_type;
};

struct LogRecord {
    std::string timestamp_utc;
    LogLevel level = LogLevel::Info;
    std::string logger;
    std::string message;
    std::optional<std::string> exception;
    std::optional<std::string> run_id;
    std::string machine;
    std::string application;
    int process_id = 0;
    std::optional<std::string> stage;
    std::optional<double> elapsed_ms;
    std::map<std::string, Value> properties;
    std::vector<Artifact> artifacts;
    uint64_t thread_id = 0; // The system's number of the thread that logged; 0 isn't written
};

enum class RedactionMode {
    Erase = 0,
    Mask = 1,
    HmacHash = 2 // The same value always gives the same token, so records can still be matched
};

enum class RollInterval {
    None = 0,
    Hourly = 1,
    Daily = 2
};

enum class WriterPriority {
    Lowest = 0,
    BelowNormal = 1,
    Normal = 2
};

// What happens to a record when the queue is full because the writer can't keep up
enum class WhenFull {
    DropOldest = 0, // The oldest waiting record is lost and counted in Log::dropped_count(); logging never waits
    Wait = 1        // The call waits until the writer has made room; nothing is lost
};

// Where a sink's filter and function run
enum class SinkThread {
    Writer = 0, // On LogForge's thread, after the logging call has returned; Log::flush() waits for it
    Caller = 1  // In the logging call, which then has to complete the record itself
};

struct LogConfig {
    bool enabled = true;
    std::string application = "cpp-app";
    std::string machine;
    std::optional<std::string> run_id;
    LogLevel minimum_level = LogLevel::Trace;
    bool console_enabled = false;
    bool console_pretty = false;
    bool console_colorize = true;
    std::optional<std::string> file_path;
    uint64_t max_file_bytes = 10ULL * 1024ULL * 1024ULL;
    size_t file_retention = 5;
    bool compress_rotated_files = false;
    std::string file_compression = "gz"; // or "zip"
    RollInterval roll_interval = RollInterval::None;
    uint32_t max_age_days = 0;
    uint64_t max_total_bytes = 0;
    uint64_t circular_max_bytes = 0;
    size_t circular_segments = 4;
    std::optional<std::string> spool_dir;
    uint64_t max_spool_bytes = 16ULL * 1024ULL * 1024ULL;
    bool flush_on_exit = true;
    std::optional<std::string> tcp_endpoint;
    std::optional<std::string> udp_endpoint;
    std::optional<std::string> http_endpoint; // http://host:port/path; one POST per record. No https
    // The queue takes memory only for what waits in it. It is full at the first of these two limits.
    size_t queue_capacity = 1024 * 1024;
    uint64_t queue_max_bytes = 4ULL * 1024ULL * 1024ULL; // Some 40,000 small records
    WhenFull when_full = WhenFull::DropOldest;
    size_t file_buffer_bytes = 64 * 1024;
    uint32_t flush_interval_ms = 250;
    WriterPriority writer_priority = WriterPriority::Normal; // A lower one lets the queue grow while the processors are busy
    std::optional<std::string> filter_spec; // "warn,net=debug,*db*=off". Not given: the environment variable LOGFORGE_FILTER
    bool include_caller = false;
    bool redact_enabled = true;
    RedactionMode redact_mode = RedactionMode::Erase;
    std::string redact_hmac_key = "logforge-default-redaction-key";
    bool deferred_async = false; // Without effect: the writer thread always does all the formatting
    std::vector<std::string> redact_keys = {
        "password", "passwd", "secret", "token", "api_key",
        "apikey", "authorization", "cookie", "credit_card", "ssn"
    };
    size_t sampling_initial = 0;
    size_t sampling_thereafter = 0;
    // Take the place of the console and of our own HTTP, on the writer thread. The first gets the text of one or more
    // lines; the second the body of one POST to http_endpoint, and returns whether it arrived. They must not throw.
    std::function<void(const std::string&)> console_output;
    std::function<bool(const std::string&)> http_output;
};

namespace detail {

#ifdef _WIN32
// Without WSACleanup: it would run before the exit handler that sends what still waits, and the system does it anyway.
inline void ensure_wsa() {
    static const int started = [] {
        WSADATA wsa{};
        return WSAStartup(MAKEWORD(2, 2), &wsa);
    }();
    (void)started;
}
using SocketHandle = SOCKET;
constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
inline void close_socket(SocketHandle s) {
    if (s != kInvalidSocket) closesocket(s);
}
#else
inline void ensure_wsa() {}
using SocketHandle = int;
constexpr SocketHandle kInvalidSocket = -1;
inline void close_socket(SocketHandle s) {
    if (s >= 0) ::close(s);
}
#endif

inline std::string default_hostname() {
#ifdef _WIN32
    char buf[256]{};
    DWORD sz = sizeof(buf);
    if (GetComputerNameA(buf, &sz)) return std::string(buf);
    return "win-cpp";
#else
    char buf[256]{};
    if (gethostname(buf, sizeof(buf)) == 0) return std::string(buf);
    return "cpp-host";
#endif
}

inline int current_pid() {
#ifdef _WIN32
    return _getpid();
#else
    return static_cast<int>(getpid());
#endif
}

inline uint64_t system_thread_id() {
#if defined(_WIN32)
    return GetCurrentThreadId();
#elif defined(__APPLE__)
    uint64_t number = 0;
    pthread_threadid_np(nullptr, &number);
    return number;
#elif defined(__linux__)
    return static_cast<uint64_t>(syscall(SYS_gettid));
#else
    return static_cast<uint64_t>(std::hash<std::thread::id>{}(std::this_thread::get_id()));
#endif
}

// The system's number of this thread. Asking for it costs a system call, so it is kept.
inline uint64_t& current_thread_id() {
    thread_local uint64_t id = 0;
    if (id == 0) id = system_thread_id();
    return id;
}

// Text as the path of a file. The C interface takes UTF-8 on Windows too, where a narrow text is otherwise in the
// system's code page.
inline std::filesystem::path path_of(const std::string& text) {
#if defined(_WIN32) && defined(LOGFORGE_UTF8_PATHS)
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
#else
    return std::filesystem::path(text);
#endif
}

inline std::string iso_utc(std::chrono::system_clock::time_point when) {
    using namespace std::chrono;
    const auto us = duration_cast<microseconds>(when.time_since_epoch()) % 1000000;
    const std::time_t tt = system_clock::to_time_t(when);
    std::tm tm_utc{};
#ifdef _WIN32
    gmtime_s(&tm_utc, &tt);
#else
    gmtime_r(&tt, &tm_utc);
#endif
    char text[40];
    const size_t length = std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%S", &tm_utc);
    std::snprintf(text + length, sizeof(text) - length, ".%06dZ", static_cast<int>(us.count()));
    return text;
}

inline std::string infer_mime(const std::string& kind, const std::string& path) {
    auto dot = path.find_last_of('.');
    if (dot != std::string::npos) {
        std::string ext = path.substr(dot);
        for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".png") return "image/png";
        if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
        if (ext == ".zip") return "application/zip";
    }
    if (kind == "screenshot") return "image/png";
    if (kind == "playwright_trace") return "application/zip";
    return "application/octet-stream";
}

// The shortest text that gives the same number again
inline void append_number(std::string& out, double v) {
    char text[40];
#if defined(__cpp_lib_to_chars) || defined(_MSC_VER) || (defined(_LIBCPP_VERSION) && _LIBCPP_VERSION >= 140000 && !defined(__APPLE__))
    out.append(text, std::to_chars(text, text + sizeof(text), v).ptr);
#else
    for (int digits = 15; digits <= 17; ++digits) {
        std::snprintf(text, sizeof(text), "%.*g", digits, v);
        if (std::strtod(text, nullptr) == v) break;
    }
    out += text;
#endif
}

inline std::string number_text(double v) {
    std::string out;
    append_number(out, v);
    return out;
}

inline void append_json_string(std::string& out, std::string_view s) {
    out.push_back('"');
    size_t copied = 0; // What needs no escape goes in as a whole
    for (size_t i = 0; i < s.size(); ++i) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c >= 0x20 && c != '"' && c != '\\') continue;
        out.append(s, copied, i - copied);
        copied = i + 1;
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: {
                char buf[7];
                std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                out += buf;
                break;
            }
        }
    }
    out.append(s, copied);
    out.push_back('"');
}

inline void append_json_number(std::string& out, double v) {
    if (std::isfinite(v)) append_number(out, v);
    else out += "null";
}

inline void append_json_value(std::string& out, const Value& value) {
    std::visit([&](const auto& v) {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, std::monostate>) {
            out += "null";
        } else if constexpr (std::is_same_v<T, bool>) {
            out += (v ? "true" : "false");
        } else if constexpr (std::is_same_v<T, int64_t>) {
            out += std::to_string(v);
        } else if constexpr (std::is_same_v<T, double>) {
            append_json_number(out, v);
        } else if constexpr (std::is_same_v<T, std::string>) {
            append_json_string(out, v);
        } else if constexpr (std::is_same_v<T, QuantityValue>) {
            out += "{\"version\":1,\"kind\":";
            append_json_string(out, v.kind);
            out += ",\"siValue\":";
            append_json_number(out, v.si_value);
            if (v.display_unit) {
                out += ",\"displayUnit\":";
                append_json_string(out, *v.display_unit);
            }
            if (v.standard_uncertainty) {
                out += ",\"standardUncertainty\":";
                append_json_number(out, *v.standard_uncertainty);
            }
            out.push_back('}');
        } else if constexpr (std::is_same_v<T, ListValue>) {
            out.push_back('[');
            for (size_t i = 0; i < v.items.size(); ++i) {
                if (i > 0) out.push_back(',');
                append_json_value(out, v.items[i]);
            }
            out.push_back(']');
        } else if constexpr (std::is_same_v<T, MapValue>) {
            out.push_back('{');
            for (size_t i = 0; i < v.items.size(); ++i) {
                if (i > 0) out.push_back(',');
                append_json_string(out, v.items[i].first);
                out.push_back(':');
                append_json_value(out, v.items[i].second);
            }
            out.push_back('}');
        }
    }, value);
}

inline std::string serialize_record(const LogRecord& r) {
    std::string out;
    out.reserve(300);
    out.push_back('{');
    auto add_str = [&](const char* k, const std::string& v, bool comma) {
        if (comma) out.push_back(',');
        append_json_string(out, k);
        out.push_back(':');
        append_json_string(out, v);
    };

    add_str("timestampUtc", r.timestamp_utc, false);
    add_str("level", to_string(r.level), true);
    add_str("logger", r.logger, true);
    add_str("message", r.message, true);
    if (r.run_id) add_str("runId", *r.run_id, true);
    add_str("machine", r.machine, true);
    add_str("application", r.application, true);
    out += ",\"processId\":" + std::to_string(r.process_id);
    if (r.thread_id != 0) out += ",\"threadId\":" + std::to_string(r.thread_id);
    if (r.stage) add_str("stage", *r.stage, true);
    if (r.elapsed_ms) {
        if (std::isfinite(*r.elapsed_ms)) {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(3) << *r.elapsed_ms;
            out += ",\"elapsedMs\":" + oss.str();
        } else {
            out += ",\"elapsedMs\":null";
        }
    }
    if (r.exception) add_str("exception", *r.exception, true);

    out += ",\"properties\":{";
    bool first = true;
    for (const auto& [k, val] : r.properties) {
        if (!first) out.push_back(',');
        first = false;
        append_json_string(out, k);
        out.push_back(':');
        append_json_value(out, val);
    }
    out.push_back('}');

    out += ",\"artifacts\":[";
    for (size_t i = 0; i < r.artifacts.size(); ++i) {
        if (i > 0) out.push_back(',');
        const auto& a = r.artifacts[i];
        out.push_back('{');
        add_str("kind", a.kind, false);
        add_str("path", a.path, true);
        if (a.label) add_str("label", *a.label, true);
        if (a.mime_type) add_str("mimeType", *a.mime_type, true);
        out.push_back('}');
    }
    out += "]}";
    return out;
}

inline bool parse_host_port(const std::string& ep, std::string& host, std::string& port) {
    auto pos = ep.rfind(':');
    if (pos == std::string::npos || pos == 0 || pos + 1 >= ep.size()) return false;
    host = ep.substr(0, pos);
    port = ep.substr(pos + 1);
    return true;
}

// connect() with a limit of three seconds.
inline bool connect_socket(SocketHandle sock, const sockaddr* address, int length) {
#ifdef _WIN32
    u_long nonblocking = 1;
    ioctlsocket(sock, FIONBIO, &nonblocking);
    bool connected = connect(sock, address, length) == 0;
    if (!connected && WSAGetLastError() == WSAEWOULDBLOCK) {
        fd_set done, failed;
        FD_ZERO(&done);
        FD_ZERO(&failed);
        FD_SET(sock, &done);
        FD_SET(sock, &failed);
        timeval limit{};
        limit.tv_sec = 3;
        connected = select(0, nullptr, &done, &failed, &limit) > 0 && FD_ISSET(sock, &done);
    }
    nonblocking = 0;
    ioctlsocket(sock, FIONBIO, &nonblocking);
#else
    const int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);
    bool connected = connect(sock, address, static_cast<socklen_t>(length)) == 0;
    if (!connected && errno == EINPROGRESS) {
        pollfd waiting{sock, POLLOUT, 0};
        int error = 0;
        socklen_t size = sizeof(error);
        connected = poll(&waiting, 1, 3000) == 1 && getsockopt(sock, SOL_SOCKET, SO_ERROR, &error, &size) == 0 && error == 0;
    }
    fcntl(sock, F_SETFL, flags);
#endif
    return connected;
}

inline SocketHandle connect_tcp(const std::string& ep) {
    ensure_wsa();
    std::string host, port;
    if (!parse_host_port(ep, host, port)) return kInvalidSocket;
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* res = nullptr;
    if (getaddrinfo(host.c_str(), port.c_str(), &hints, &res) != 0 || !res) return kInvalidSocket;
    SocketHandle sock = kInvalidSocket;
    for (addrinfo* p = res; p != nullptr; p = p->ai_next) {
        sock = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (sock == kInvalidSocket) continue;
        if (connect_socket(sock, p->ai_addr, static_cast<int>(p->ai_addrlen))) break;
        close_socket(sock);
        sock = kInvalidSocket;
    }
    freeaddrinfo(res);
    return sock;
}

// Leaves a viewer alone for a while after a failed attempt that took long. Windows needs two seconds to report a refused
// connection, and one attempt per record would hold up the file and the shutdown.
class ConnectPause {
public:
    using Clock = std::chrono::steady_clock;
    bool is_over() const { return Clock::now() >= until_; }
    void attempt_failed(Clock::time_point started_at) {
        const auto now = Clock::now();
        if (now - started_at >= std::chrono::milliseconds(100)) until_ = now + std::chrono::seconds(5);
    }
private:
    Clock::time_point until_{};
};

inline bool send_all(SocketHandle sock, std::string_view data) {
#ifdef MSG_NOSIGNAL
    constexpr int flags = MSG_NOSIGNAL; // A closed connection is an error here, not the end of the program
#else
    constexpr int flags = 0;
#endif
    while (!data.empty()) {
        const auto n = send(sock, data.data(), static_cast<int>(std::min<size_t>(data.size(), 1 << 30)), flags);
        if (n <= 0) return false;
        data.remove_prefix(static_cast<size_t>(n));
    }
    return true;
}

inline void set_nonblocking(SocketHandle sock) {
#ifdef _WIN32
    u_long nonblocking = 1;
    ioctlsocket(sock, FIONBIO, &nonblocking);
#else
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) | O_NONBLOCK);
#endif
}

// Sends as much as a non-blocking socket takes, for which it waits up to 200 ms: the number of bytes, or -1 if the
// connection is lost.
inline int64_t send_some(SocketHandle sock, std::string_view data) {
#ifdef MSG_NOSIGNAL
    constexpr int flags = MSG_NOSIGNAL;
#else
    constexpr int flags = 0;
#endif
    pollfd waiting{};
    waiting.fd = sock;
    waiting.events = POLLOUT;
#ifdef _WIN32
    if (WSAPoll(&waiting, 1, 200) == 0) return 0;
    const auto n = send(sock, data.data(), static_cast<int>(std::min<size_t>(data.size(), 1 << 30)), flags);
    return n < 0 && WSAGetLastError() == WSAEWOULDBLOCK ? 0 : n;
#else
    if (poll(&waiting, 1, 200) == 0) return 0;
    const auto n = send(sock, data.data(), data.size(), flags);
    return n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) ? 0 : n;
#endif
}

// Posts one line and waits up to 5 s for the answer. True if it is 2xx.
inline bool post_http(const std::string& url, const std::string& line, ConnectPause& pause) {
    constexpr std::string_view scheme = "http://";
    if (url.rfind(scheme, 0) != 0) return false;
    std::string host = url.substr(scheme.size()), path = "/api/ingest";
    if (const auto slash = host.find('/'); slash != std::string::npos) {
        path = host.substr(slash);
        host.resize(slash);
    }
    const auto colon = host.rfind(':');
    const bool has_port = colon != std::string::npos && host.find(']', colon) == std::string::npos;
    if (!pause.is_over()) return false;
    const auto started_at = ConnectPause::Clock::now();
    const SocketHandle sock = connect_tcp(has_port ? host : host + ":80");
    if (sock == kInvalidSocket) {
        pause.attempt_failed(started_at);
        return false;
    }
#ifdef _WIN32
    const DWORD limit = 5000;
#else
    timeval limit{};
    limit.tv_sec = 5;
#endif
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&limit), sizeof(limit));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&limit), sizeof(limit));
    std::string answer;
    if (send_all(sock, "POST " + path + " HTTP/1.1\r\nHost: " + host + "\r\nContent-Type: application/x-ndjson\r\nContent-Length: " +
                           std::to_string(line.size() + 1) + "\r\nConnection: close\r\n\r\n" + line + "\n")) {
        char part[256];
        while (answer.size() < 12) {
            const auto n = recv(sock, part, sizeof(part), 0);
            if (n <= 0) break;
            answer.append(part, static_cast<size_t>(n));
        }
    }
    close_socket(sock);
    if (answer.empty()) pause.attempt_failed(started_at);
    return answer.size() >= 12 && answer.rfind("HTTP/1.", 0) == 0 && answer[9] == '2';
}

// Keeps a removed sink from being called again. Several threads may be in a sink at once, and a sink may log or remove itself.
class SinkGate {
public:
    class Visit {
    public:
        explicit Visit(SinkGate& gate) : gate_(gate) {
            std::lock_guard<std::mutex> lk(gate_.mu_);
            if (gate_.removed_) return;
            inside().push_back(&gate_);
            ++gate_.running_;
            entered_ = true;
        }
        ~Visit() {
            if (!entered_) return;
            inside().pop_back();
            std::lock_guard<std::mutex> lk(gate_.mu_);
            --gate_.running_;
            if (gate_.removed_) gate_.left_.notify_all();
        }
        Visit(const Visit&) = delete;
        Visit& operator=(const Visit&) = delete;
        explicit operator bool() const noexcept { return entered_; }

    private:
        SinkGate& gate_;
        bool entered_ = false;
    };

    // Waits for the calls of other threads
    void close() {
        const auto own = std::count(inside().begin(), inside().end(), this);
        std::unique_lock<std::mutex> lk(mu_);
        removed_ = true;
        left_.wait(lk, [&] { return running_ <= own; });
    }

private:
    static std::vector<const SinkGate*>& inside() {
        thread_local std::vector<const SinkGate*> gates;
        return gates;
    }

    std::mutex mu_;
    std::condition_variable left_;
    std::ptrdiff_t running_ = 0;
    bool removed_ = false;
};

struct SinkEntry {
    uint64_t id = 0;
    LogLevel min_level = LogLevel::Trace;
    std::function<bool(const LogRecord&)> filter;
    std::function<void(const LogRecord&)> fn;
    SinkThread thread = SinkThread::Writer;
    std::shared_ptr<SinkGate> gate = std::make_shared<SinkGate>();
};

inline void call_sink(const SinkEntry& sink, const LogRecord& rec) {
    if (rec.level < sink.min_level) return;
    const SinkGate::Visit visit(*sink.gate);
    if (visit && (!sink.filter || sink.filter(rec))) sink.fn(rec);
}

// The settings that a record is made with. Records share it until a setting changes.
struct RecordContext {
    LogConfig config;
    std::map<std::string, Value> global_props;
    std::vector<SinkEntry> sinks; // Those that run on the writer's thread
};

// What a logging call leaves for the writer: its own copies of what it was given, and nothing formatted yet
struct PendingRecord {
    std::chrono::system_clock::time_point time;
    LogLevel level = LogLevel::Info;
    std::string message;
    std::optional<size_t> template_fields; // The message is a template for so many of the last fields
    std::optional<std::string> exception;
    std::optional<std::string> logger;
    std::optional<std::string> stage;
    std::optional<double> elapsed_ms;
    std::vector<Artifact> artifacts;
    uint64_t thread_id = 0;
    std::vector<Field> fields; // Those of open scopes first; a later one wins
    std::unique_ptr<LogRecord> ready; // Set, and everything else unused, if a sink or patcher needed the whole record
};

// How a record waits in the queue: as plain bytes, one value after the other, in this process's memory only.
// The same function counts the bytes (out is null) and writes them.
class Packer {
public:
    explicit Packer(char* out = nullptr) noexcept : out_(out) {}
    size_t size() const noexcept { return size_; }

    void raw(const void* data, size_t size) noexcept {
        if (out_ && size > 0) std::memcpy(out_ + size_, data, size);
        size_ += size;
    }
    template <typename T>
    void number(T value) noexcept { raw(&value, sizeof(value)); }
    void count(size_t value) noexcept { // Seven bits per byte
        for (; value >= 128; value >>= 7) number(static_cast<uint8_t>(value | 128));
        number(static_cast<uint8_t>(value));
    }
    void text(std::string_view value) noexcept {
        count(value.size());
        raw(value.data(), value.size());
    }
    void maybe(const std::optional<std::string>& value) noexcept {
        number(static_cast<uint8_t>(value.has_value()));
        if (value) text(*value);
    }
    void field(const Field& field) noexcept {
        text(field.first);
        this->value(field.second);
    }
    void value(const Value& value) noexcept {
        number(static_cast<uint8_t>(value.index()));
        if (const auto* b = std::get_if<bool>(&value)) number(static_cast<uint8_t>(*b));
        else if (const auto* i = std::get_if<int64_t>(&value)) number(*i);
        else if (const auto* d = std::get_if<double>(&value)) number(*d);
        else if (const auto* s = std::get_if<std::string>(&value)) text(*s);
        else if (const auto* q = std::get_if<QuantityValue>(&value)) {
            text(q->kind);
            number(q->si_value);
            maybe(q->display_unit);
            number(static_cast<uint8_t>(q->standard_uncertainty.has_value()));
            if (q->standard_uncertainty) number(*q->standard_uncertainty);
        } else if (const auto* list = std::get_if<ListValue>(&value)) {
            count(list->items.size());
            for (const auto& item : list->items) this->value(item);
        } else if (const auto* map = std::get_if<MapValue>(&value)) {
            count(map->items.size());
            for (const auto& item : map->items) field(item);
        }
    }
    void record(const PendingRecord& r) noexcept {
        number(r.time.time_since_epoch().count());
        number(static_cast<uint8_t>(r.level));
        number(static_cast<uint8_t>(r.ready != nullptr)); // The object itself waits beside the bytes
        if (r.ready) return;
        number(r.thread_id);
        text(r.message);
        count(r.template_fields ? *r.template_fields + 1 : 0);
        maybe(r.exception);
        maybe(r.logger);
        maybe(r.stage);
        number(static_cast<uint8_t>(r.elapsed_ms.has_value()));
        if (r.elapsed_ms) number(*r.elapsed_ms);
        count(r.artifacts.size());
        for (const auto& a : r.artifacts) {
            text(a.kind);
            text(a.path);
            maybe(a.label);
            maybe(a.mime_type);
        }
        count(r.fields.size());
        for (const auto& f : r.fields) field(f);
    }

private:
    char* out_;
    size_t size_ = 0;
};

// Reads what Packer wrote.
class Unpacker {
public:
    explicit Unpacker(const char* in) noexcept : in_(in) {}

    template <typename T>
    T number() noexcept {
        T value;
        std::memcpy(&value, in_, sizeof(value));
        in_ += sizeof(value);
        return value;
    }
    size_t count() noexcept {
        size_t value = 0;
        for (int shift = 0;; shift += 7) {
            const auto part = number<uint8_t>();
            value |= static_cast<size_t>(part & 127) << shift;
            if (part < 128) return value;
        }
    }
    std::string text() {
        const size_t size = count();
        in_ += size;
        return std::string(in_ - size, size);
    }
    std::optional<std::string> maybe() { return number<uint8_t>() ? std::optional(text()) : std::nullopt; }
    Field field() {
        std::string name = text();
        return {std::move(name), value()};
    }
    Value value() {
        switch (number<uint8_t>()) {
            case 1: return number<uint8_t>() != 0;
            case 2: return number<int64_t>();
            case 3: return number<double>();
            case 4: return text();
            case 5: {
                QuantityValue q;
                q.kind = text();
                q.si_value = number<double>();
                q.display_unit = maybe();
                if (number<uint8_t>()) q.standard_uncertainty = number<double>();
                return q;
            }
            case 6: {
                ListValue list;
                list.items.resize(count());
                for (auto& item : list.items) item = value();
                return list;
            }
            case 7: {
                MapValue map;
                map.items.resize(count());
                for (auto& item : map.items) item = field();
                return map;
            }
            default: return std::monostate{};
        }
    }
    PendingRecord record() {
        PendingRecord r;
        r.time = std::chrono::system_clock::time_point(std::chrono::system_clock::duration(number<std::chrono::system_clock::rep>()));
        r.level = static_cast<LogLevel>(number<uint8_t>());
        if (number<uint8_t>()) return r;
        r.thread_id = number<uint64_t>();
        r.message = text();
        if (const size_t n = count()) r.template_fields = n - 1;
        r.exception = maybe();
        r.logger = maybe();
        r.stage = maybe();
        if (number<uint8_t>()) r.elapsed_ms = number<double>();
        r.artifacts.resize(count());
        for (auto& a : r.artifacts) {
            a.kind = text();
            a.path = text();
            a.label = maybe();
            a.mime_type = maybe();
        }
        r.fields.resize(count());
        for (auto& f : r.fields) f = field();
        return r;
    }

private:
    const char* in_;
};

// About the memory of a record that waits as an object
inline size_t object_bytes(const LogRecord& r) noexcept {
    Packer packer;
    for (const auto& f : r.properties) packer.value(f.second);
    return packer.size() + sizeof(LogRecord) + r.message.size() + (r.exception ? r.exception->size() : 0) + r.properties.size() * (sizeof(Field) + 48);
}

inline std::string lower_ascii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

inline std::string trim_ascii(std::string_view s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) ++start;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) --end;
    return std::string(s.substr(start, end - start));
}

inline std::optional<LogLevel> parse_level_str(std::string_view s) {
    auto k = lower_ascii(trim_ascii(s));
    if (k == "trace" || k == "trc") return LogLevel::Trace;
    if (k == "debug" || k == "dbg") return LogLevel::Debug;
    if (k == "info" || k == "inf" || k == "success") return LogLevel::Info;
    if (k == "warn" || k == "wrn" || k == "warning") return LogLevel::Warn;
    if (k == "error" || k == "err") return LogLevel::Error;
    if (k == "fatal" || k == "ftl" || k == "crit" || k == "critical") return LogLevel::Fatal;
    if (k == "off" || k == "none") return LogLevel::Off;
    return std::nullopt;
}

inline std::optional<std::string> read_env_var(const char* name) {
#ifdef _WIN32
    char* buf = nullptr;
    size_t len = 0;
    if (_dupenv_s(&buf, &len, name) != 0 || !buf) return std::nullopt;
    std::string val(buf);
    std::free(buf);
    return val;
#else
    const char* v = std::getenv(name);
    if (!v) return std::nullopt;
    return std::string(v);
#endif
}

struct FilterRule {
    std::string prefix;
    LogLevel level = LogLevel::Trace;
};

inline std::vector<FilterRule> parse_filter_spec(std::string_view spec) {
    std::vector<FilterRule> rules;
    size_t pos = 0;
    while (pos <= spec.size()) {
        size_t comma = spec.find(',', pos);
        auto part = (comma == std::string_view::npos) ? spec.substr(pos) : spec.substr(pos, comma - pos);
        auto trimmed = trim_ascii(part);
        if (!trimmed.empty()) {
            auto eq = trimmed.find('=');
            if (eq == std::string::npos) {
                rules.push_back(FilterRule{"", parse_level_str(trimmed).value_or(LogLevel::Info)});
            } else {
                auto pfx = trim_ascii(std::string_view(trimmed).substr(0, eq));
                auto rhs = trim_ascii(std::string_view(trimmed).substr(eq + 1));
                rules.push_back(FilterRule{std::move(pfx), parse_level_str(rhs).value_or(LogLevel::Info)});
            }
        }
        if (comma == std::string_view::npos) break;
        pos = comma + 1;
    }
    std::sort(rules.begin(), rules.end(), [](const FilterRule& a, const FilterRule& b) {
        return a.prefix.size() > b.prefix.size();
    });
    return rules;
}

inline bool module_matches_pattern(std::string_view logger_name, std::string_view pattern) {
    if (pattern.empty()) return true;
    auto l_mod = lower_ascii(logger_name);
    auto l_pat = lower_ascii(pattern);
    if (l_pat.back() == '*') { // "net*" at the start, "*net*" anywhere
        l_pat.pop_back();
        if (!l_pat.empty() && l_pat.front() == '*') return l_mod.find(l_pat.substr(1)) != std::string::npos;
        return l_mod.rfind(l_pat, 0) == 0;
    }
    if (l_mod == l_pat) return true;
    if (l_mod.size() > l_pat.size() && l_mod.rfind(l_pat, 0) == 0) {
        char sep = l_mod[l_pat.size()];
        return sep == '.' || sep == ':' || sep == '/';
    }
    return false;
}

inline std::string format_value_inline(const Value& val) {
    std::ostringstream oss;
    std::visit([&](const auto& v) {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, std::monostate>) {
            oss << "null";
        } else if constexpr (std::is_same_v<T, bool>) {
            oss << (v ? "true" : "false");
        } else if constexpr (std::is_same_v<T, int64_t>) {
            oss << v;
        } else if constexpr (std::is_same_v<T, double>) {
            oss << number_text(v);
        } else if constexpr (std::is_same_v<T, std::string>) {
            oss << v;
        } else if constexpr (std::is_same_v<T, QuantityValue>) {
            oss << number_text(v.si_value) << ' ' << v.display_unit.value_or("SI");
        } else {
            std::string json;
            append_json_value(json, val);
            oss << json;
        }
    }, val);
    return oss.str();
}

inline std::string format_pretty_console(const LogRecord& rec, bool colorize) {
    const char* reset = colorize ? "\x1b[0m" : "";
    const char* dim = colorize ? "\x1b[2m" : "";
    const char* color = "";
    const char* lbl = to_string(rec.level);
    bool is_success = false;
    if (auto it = rec.properties.find("LogSubLevel");
        it != rec.properties.end() && std::holds_alternative<std::string>(it->second) &&
        std::get<std::string>(it->second) == "Success") {
        is_success = true;
    }
    if (colorize) {
        if (is_success) color = "\x1b[32m";
        else {
            switch (rec.level) {
                case LogLevel::Trace: color = "\x1b[90m"; break;
                case LogLevel::Debug: color = "\x1b[36m"; break;
                case LogLevel::Info: color = "\x1b[34m"; break;
                case LogLevel::Warn: color = "\x1b[33m"; break;
                case LogLevel::Error: color = "\x1b[31m"; break;
                case LogLevel::Fatal: color = "\x1b[35;1m"; break;
                case LogLevel::Off: color = ""; break;
            }
        }
    }
    if (is_success) lbl = "Success";

    std::ostringstream oss;
    oss << dim << rec.timestamp_utc << reset << " | "
        << color << std::left << std::setw(7) << lbl << reset << " | "
        << rec.logger << " | " << rec.message;
    if (rec.stage) oss << " [stage=" << *rec.stage << ']';
    if (rec.elapsed_ms) oss << " (" << std::fixed << std::setprecision(1) << *rec.elapsed_ms << "ms)";
    if (!rec.properties.empty()) {
        oss << " {";
        bool first = true;
        for (const auto& [k, v] : rec.properties) {
            if (!first) oss << ", ";
            first = false;
            oss << k << '=' << format_value_inline(v);
        }
        oss << '}';
    }
    if (rec.exception) oss << "\n  EXC: " << *rec.exception;
    return oss.str();
}

// SHA-256 (FIPS 180-4) and HMAC (RFC 2104), for RedactionMode::HmacHash
inline std::array<uint8_t, 32> sha256(std::string data) {
    static constexpr uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    const uint64_t bits = static_cast<uint64_t>(data.size()) * 8;
    data.push_back(static_cast<char>(0x80));
    while (data.size() % 64 != 56) data.push_back('\0');
    for (int shift = 56; shift >= 0; shift -= 8) data.push_back(static_cast<char>((bits >> shift) & 0xFF));
    auto rotate = [](uint32_t v, int n) { return (v >> n) | (v << (32 - n)); };
    for (size_t at = 0; at < data.size(); at += 64) {
        uint32_t w[64];
        for (size_t i = 0; i < 16; ++i) {
            w[i] = 0;
            for (size_t b = 0; b < 4; ++b) w[i] = (w[i] << 8) | static_cast<uint8_t>(data[at + i * 4 + b]);
        }
        for (size_t i = 16; i < 64; ++i) {
            const uint32_t s0 = rotate(w[i - 15], 7) ^ rotate(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotate(w[i - 2], 17) ^ rotate(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t v[8];
        std::copy(std::begin(h), std::end(h), v);
        for (size_t i = 0; i < 64; ++i) {
            const uint32_t s1 = rotate(v[4], 6) ^ rotate(v[4], 11) ^ rotate(v[4], 25);
            const uint32_t t1 = v[7] + s1 + ((v[4] & v[5]) ^ (~v[4] & v[6])) + k[i] + w[i];
            const uint32_t s0 = rotate(v[0], 2) ^ rotate(v[0], 13) ^ rotate(v[0], 22);
            const uint32_t t2 = s0 + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            std::copy_backward(v, v + 7, v + 8);
            v[4] += t1;
            v[0] = t1 + t2;
        }
        for (size_t i = 0; i < 8; ++i) h[i] += v[i];
    }
    std::array<uint8_t, 32> out{};
    for (size_t i = 0; i < 32; ++i) out[i] = static_cast<uint8_t>(h[i / 4] >> (24 - 8 * (i % 4)));
    return out;
}

inline std::string hmac_token(std::string key, const std::string& value) {
    if (key.empty()) key = "logforge-default-redaction-key";
    auto as_text = [](const std::array<uint8_t, 32>& bytes) { return std::string(bytes.begin(), bytes.end()); };
    if (key.size() > 64) key = as_text(sha256(key));
    key.resize(64, '\0');
    std::string inner = key, outer = key;
    for (char& c : inner) c = static_cast<char>(c ^ 0x36);
    for (char& c : outer) c = static_cast<char>(c ^ 0x5c);
    const auto hash = sha256(outer + as_text(sha256(inner + value)));
    std::string out = "hmac:";
    for (size_t i = 0; i < 8; ++i) {
        out.push_back("0123456789abcdef"[hash[i] >> 4]);
        out.push_back("0123456789abcdef"[hash[i] & 15]);
    }
    return out;
}

inline Value redacted(const Value& value, const LogConfig& cfg) {
    if (cfg.redact_mode == RedactionMode::Mask) {
        const auto raw = format_value_inline(value);
        std::string masked = "****";
        if (raw.size() > 4) {
            size_t from = raw.size(); // The last four characters, which can be longer in UTF-8
            for (int left = 4; left > 0 && from > 0;) {
                if ((static_cast<unsigned char>(raw[--from]) & 0xC0) != 0x80) --left;
            }
            if (from > 0) masked = "***" + raw.substr(from);
        }
        return masked;
    }
    if (cfg.redact_mode == RedactionMode::HmacHash) {
        // A quantity's number without its unit, and nothing for null, as in the other languages
        std::string raw;
        if (const auto* quantity = std::get_if<QuantityValue>(&value)) raw = number_text(quantity->si_value);
        else if (!std::holds_alternative<std::monostate>(value)) raw = format_value_inline(value);
        return hmac_token(cfg.redact_hmac_key, raw);
    }
    return std::string("[REDACTED]");
}

// Hides the secrets inside a list or map.
inline void redact_nested(Value& value, const std::vector<std::string>& lower_keys, const LogConfig& cfg);

inline void redact_field(const std::string& name, Value& value, const std::vector<std::string>& lower_keys, const LogConfig& cfg) {
    const auto lower = lower_ascii(name);
    if (!lower.empty() && std::find(lower_keys.begin(), lower_keys.end(), lower) != lower_keys.end()) value = redacted(value, cfg);
    else redact_nested(value, lower_keys, cfg);
}

inline void redact_nested(Value& value, const std::vector<std::string>& lower_keys, const LogConfig& cfg) {
    if (auto* list = std::get_if<ListValue>(&value)) {
        for (auto& item : list->items) redact_nested(item, lower_keys, cfg);
    } else if (auto* map = std::get_if<MapValue>(&value)) {
        for (auto& [name, item] : map->items) redact_field(name, item, lower_keys, cfg);
    }
}

inline void redact_record_if_enabled(LogRecord& rec, const LogConfig& cfg) {
    if (!cfg.redact_enabled || cfg.redact_keys.empty() || rec.properties.empty()) return;
    std::vector<std::string> lower_keys;
    lower_keys.reserve(cfg.redact_keys.size());
    for (const auto& k : cfg.redact_keys) lower_keys.push_back(lower_ascii(k));
    for (auto& [name, value] : rec.properties) redact_field(name, value, lower_keys, cfg);
}

// Puts the values of the fields where the template has their names in braces.
inline std::string render_template(const std::string& tmpl, const Field* fields, size_t count) {
    std::string rendered;
    rendered.reserve(tmpl.size() + 32);
    auto format_val = [](const Value& v) -> std::string {
        return std::visit([](const auto& arg) -> std::string {
            using T = std::decay_t<decltype(arg)>;
            if constexpr (std::is_same_v<T, std::monostate>) return "null";
            else if constexpr (std::is_same_v<T, bool>) return arg ? "true" : "false";
            else if constexpr (std::is_same_v<T, int64_t>) return std::to_string(arg);
            else if constexpr (std::is_same_v<T, double>) {
                return number_text(arg);
            } else if constexpr (std::is_same_v<T, std::string>) return arg;
            else if constexpr (std::is_same_v<T, QuantityValue>) {
                return number_text(arg.si_value) + (arg.display_unit ? (" " + *arg.display_unit) : "");
            } else return format_value_inline(arg);
        }, v);
    };
    for (size_t i = 0; i < tmpl.size(); ++i) {
        if (tmpl[i] == '{') {
            if (i + 1 < tmpl.size() && tmpl[i + 1] == '{') {
                rendered.push_back('{');
                ++i;
                continue;
            }
            auto close = tmpl.find('}', i + 1);
            if (close != std::string::npos) {
                std::string key = tmpl.substr(i + 1, close - i - 1);
                auto colon = key.find(':');
                if (colon != std::string::npos) key = key.substr(0, colon);
                bool found = false;
                for (const auto& [fk, fv] : std::span(fields, count)) {
                    if (fk == key) {
                        rendered += format_val(fv);
                        found = true;
                        break;
                    }
                }
                if (!found) rendered.append(tmpl, i, close - i + 1);
                i = close;
                continue;
            }
        } else if (tmpl[i] == '}' && i + 1 < tmpl.size() && tmpl[i + 1] == '}') {
            rendered.push_back('}');
            ++i;
            continue;
        }
        rendered.push_back(tmpl[i]);
    }
    return rendered;
}

inline LogRecord complete_record(PendingRecord&& pending, const RecordContext& context) {
    const LogConfig& cfg = context.config;
    auto props = context.global_props;
    if (pending.template_fields) {
        const size_t count = *pending.template_fields;
        std::string rendered = render_template(pending.message, pending.fields.data() + pending.fields.size() - count, count);
        pending.fields.emplace_back("MessageTemplate", Value(std::exchange(pending.message, std::move(rendered))));
    }
    for (auto& [k, v] : pending.fields) {
        props[std::move(k)] = std::move(v);
    }
    auto name_of = [&](const char* name, const char* other_name) -> std::optional<std::string> {
        auto it = props.find(name);
        if (it == props.end()) it = props.find(other_name);
        if (it == props.end()) return std::nullopt;
        const Value& value = it->second;
        if (const auto* text = std::get_if<std::string>(&value)) return *text;
        const bool is_plain = std::holds_alternative<int64_t>(value) || std::holds_alternative<double>(value) || std::holds_alternative<bool>(value);
        return is_plain ? std::optional(format_value_inline(value)) : std::nullopt;
    };
    std::optional<std::string> run_id = cfg.run_id;
    if (auto name = name_of("RunId", "runId")) run_id = std::move(name);
    if (!pending.stage) {
        pending.stage = name_of("Stage", "stage");
    }
    return LogRecord{
        iso_utc(pending.time),
        pending.level,
        pending.logger ? std::move(*pending.logger) : cfg.application,
        std::move(pending.message),
        std::move(pending.exception),
        std::move(run_id),
        cfg.machine,
        cfg.application,
        current_pid(),
        std::move(pending.stage),
        pending.elapsed_ms,
        std::move(props),
        std::move(pending.artifacts),
        pending.thread_id
    };
}

inline uint64_t roll_bucket_now(RollInterval interval) {
    if (interval == RollInterval::None) return 0;
    auto secs = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count());
    return interval == RollInterval::Hourly ? (secs / 3600ULL) : (secs / 86400ULL);
}

inline uint32_t crc32_bytes(const uint8_t* data, size_t len) noexcept {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint32_t>(data[i]);
        for (int b = 0; b < 8; ++b) {
            uint32_t mask = (crc & 1u) ? 0xFFFFFFFFu : 0u;
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

inline std::vector<uint8_t> gzip_compress_bytes(const std::vector<uint8_t>& data) {
    static constexpr uint16_t kLenBase[29] = {
        3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258
    };
    static constexpr uint8_t kLenExtra[29] = {
        0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0
    };
    static constexpr uint16_t kDistBase[30] = {
        1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577
    };
    static constexpr uint8_t kDistExtra[30] = {
        0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13
    };

    struct BitWriter {
        std::vector<uint8_t> out;
        uint64_t buf = 0;
        uint32_t bits = 0;
        void write_lsb(uint32_t val, uint32_t count) {
            buf |= (static_cast<uint64_t>(val) << bits);
            bits += count;
            while (bits >= 8) {
                out.push_back(static_cast<uint8_t>(buf & 0xFFu));
                buf >>= 8;
                bits -= 8;
            }
        }
        void write_msb(uint32_t val, uint32_t count) {
            uint32_t rev = 0;
            for (uint32_t k = 0; k < count; ++k) {
                rev = (rev << 1) | (val & 1u);
                val >>= 1;
            }
            write_lsb(rev, count);
        }
        void write_litlen(uint16_t sym) {
            if (sym <= 143) write_msb(0x30u + sym, 8);
            else if (sym <= 255) write_msb(0x190u + (sym - 144u), 9);
            else if (sym <= 279) write_msb(sym - 256u, 7);
            else write_msb(0xC0u + (sym - 280u), 8);
        }
        void finish() {
            if (bits > 0) out.push_back(static_cast<uint8_t>(buf & 0xFFu));
        }
    };

    BitWriter bw;
    bw.out.reserve(data.size() / 2 + 16);
    // BFINAL=1, BTYPE=01 (Fixed Huffman)
    bw.write_lsb(1, 1);
    bw.write_lsb(1, 2);

    constexpr size_t kWinSize = 32768;
    constexpr size_t kWinMask = kWinSize - 1;
    constexpr size_t kHashSize = 8192;
    constexpr size_t kInvalid = static_cast<size_t>(-1);
    std::vector<size_t> head(kHashSize, kInvalid);
    std::vector<size_t> prev(kWinSize, kInvalid);

    auto hash3 = [&](size_t i) -> size_t {
        uint32_t v = (static_cast<uint32_t>(data[i]) << 16) |
                     (static_cast<uint32_t>(data[i + 1]) << 8) |
                     static_cast<uint32_t>(data[i + 2]);
        return ((v * 2654435761u) >> 19) & (kHashSize - 1);
    };

    const size_t n = data.size();
    size_t i = 0;
    while (i < n) {
        size_t best_len = 0, best_dist = 0;
        if (i + 3 <= n) {
            size_t h = hash3(i);
            size_t cand = head[h];
            size_t steps = 0;
            size_t max_len = std::min<size_t>(n - i, 258);
            while (cand != kInvalid && i > cand && (i - cand) <= kWinSize && steps < 16) {
                size_t m = 0;
                while (m < max_len && data[cand + m] == data[i + m]) ++m;
                if (m >= 3 && m > best_len) {
                    best_len = m;
                    best_dist = i - cand;
                    if (best_len >= 64) break;
                }
                size_t next_c = prev[cand & kWinMask];
                if (next_c >= cand) break;
                cand = next_c;
                ++steps;
            }
            prev[i & kWinMask] = head[h];
            head[h] = i;
        }
        if (best_len >= 3) {
            size_t l_idx = 0;
            for (size_t k = 29; k-- > 0;) {
                if (best_len >= kLenBase[k]) { l_idx = k; break; }
            }
            bw.write_litlen(static_cast<uint16_t>(257 + l_idx));
            if (kLenExtra[l_idx] > 0)
                bw.write_lsb(static_cast<uint32_t>(best_len - kLenBase[l_idx]), kLenExtra[l_idx]);
            size_t d_idx = 0;
            for (size_t k = 30; k-- > 0;) {
                if (best_dist >= kDistBase[k]) { d_idx = k; break; }
            }
            bw.write_msb(static_cast<uint32_t>(d_idx), 5);
            if (kDistExtra[d_idx] > 0)
                bw.write_lsb(static_cast<uint32_t>(best_dist - kDistBase[d_idx]), kDistExtra[d_idx]);
            size_t end = std::min(i + best_len, n);
            for (size_t k = i + 1; k < end; ++k) {
                if (k + 3 <= n) {
                    size_t h = hash3(k);
                    prev[k & kWinMask] = head[h];
                    head[h] = k;
                }
            }
            i += best_len;
        } else {
            bw.write_litlen(data[i]);
            ++i;
        }
    }
    bw.write_litlen(256);
    bw.finish();

    std::vector<uint8_t> gz;
    gz.reserve(10 + bw.out.size() + 8);
    // RFC 1952 GZip header
    const uint8_t hdr[10] = { 0x1F, 0x8B, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF };
    gz.insert(gz.end(), hdr, hdr + 10);
    gz.insert(gz.end(), bw.out.begin(), bw.out.end());
    uint32_t crc = crc32_bytes(data.data(), data.size());
    uint32_t isize = static_cast<uint32_t>(data.size());
    for (int s = 0; s < 4; ++s) gz.push_back(static_cast<uint8_t>((crc >> (s * 8)) & 0xFFu));
    for (int s = 0; s < 4; ++s) gz.push_back(static_cast<uint8_t>((isize >> (s * 8)) & 0xFFu));
    return gz;
}

inline WriterPriority parse_writer_priority(std::string_view raw, WriterPriority fallback = WriterPriority::Lowest) noexcept {
    std::string s;
    s.reserve(raw.size());
    for (char c : raw) s.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    if (s == "low" || s == "lowest") return WriterPriority::Lowest;
    if (s == "below-normal" || s == "belownormal" || s == "below_normal") return WriterPriority::BelowNormal;
    if (s == "normal") return WriterPriority::Normal;
    return fallback;
}

#ifdef _WIN32
inline void set_thread_priority(HANDLE thread, WriterPriority prio) noexcept {
    int win_prio = THREAD_PRIORITY_LOWEST;
    if (prio == WriterPriority::BelowNormal) win_prio = THREAD_PRIORITY_BELOW_NORMAL;
    else if (prio == WriterPriority::Normal) win_prio = THREAD_PRIORITY_NORMAL;
    SetThreadPriority(thread, win_prio);
}
#endif

inline void set_current_thread_priority(WriterPriority prio) noexcept {
#ifdef _WIN32
    set_thread_priority(GetCurrentThread(), prio);
#else
    (void)prio;
#endif
}

// The same data as a ZIP archive with one file.
inline std::vector<uint8_t> zip_bytes(const std::string& name, const std::vector<uint8_t>& data) {
    const auto gz = gzip_compress_bytes(data); // 10 bytes of header, the compressed data, 4 bytes checksum, 4 bytes size
    const size_t packed_size = gz.size() - 18;
    std::vector<uint8_t> out;
    const auto put = [&](uint64_t value, int bytes) {
        for (int i = 0; i < bytes; ++i) out.push_back(static_cast<uint8_t>(value >> (8 * i)));
    };
    const auto put_details = [&] {
        put(20, 2);     // Needs version 2.0
        put(0x0800, 2); // The name is UTF-8
        put(8, 2);      // Deflate
        put(0, 2);      // Midnight on January 1, 1980; the file's own time isn't kept
        put(0x21, 2);
        put(crc32_bytes(data.data(), data.size()), 4);
        put(packed_size, 4);
        put(data.size(), 4);
        put(name.size(), 2);
        put(0, 2);
    };
    put(0x04034b50, 4);
    put_details();
    out.insert(out.end(), name.begin(), name.end());
    out.insert(out.end(), gz.begin() + 10, gz.begin() + 10 + static_cast<std::ptrdiff_t>(packed_size));
    const size_t directory = out.size();
    put(0x02014b50, 4);
    put(20, 2);
    put_details();
    put(0, 14); // No comment, first disk, no attributes, starts at 0
    out.insert(out.end(), name.begin(), name.end());
    const size_t directory_size = out.size() - directory;
    put(0x06054b50, 4);
    put(0, 4);
    put(1, 2);
    put(1, 2);
    put(directory_size, 4);
    put(directory, 4);
    put(0, 2);
    return out;
}

inline void rotate_and_prune_file(
    const std::string& path_str,
    size_t retention,
    bool compress_gz = false,
    uint32_t max_age_days = 0,
    uint64_t max_total_bytes = 0,
    uint64_t active_bytes = 0,
    bool as_zip = false) {
    static std::atomic<uint64_t> rot_seq{1};
    std::error_code ec;
    auto p = path_of(path_str);
    const auto parent = p.has_parent_path() ? p.parent_path() : std::filesystem::path(".");
    const auto fname = p.filename();
    uint64_t seq = rot_seq.fetch_add(1, std::memory_order_relaxed);
    const auto numbered = [&](uint64_t number) {
        auto name = parent / fname;
        name += "." + std::to_string(number) + ".bak";
        return name;
    };
    auto bak = numbered(seq);
    while (std::filesystem::exists(bak, ec)) {
        seq = rot_seq.fetch_add(1, std::memory_order_relaxed);
        bak = numbered(seq);
    }
    std::filesystem::rename(p, bak, ec);
    if (!ec && compress_gz) {
        std::ifstream src(bak, std::ios::binary);
        if (src) {
            std::vector<uint8_t> raw((std::istreambuf_iterator<char>(src)), std::istreambuf_iterator<char>());
            src.close();
            const auto name = bak.filename().u8string();
            const auto gz = as_zip ? zip_bytes(std::string(name.begin(), name.end()), raw) : gzip_compress_bytes(raw);
            auto gz_path = bak;
            gz_path += as_zip ? ".zip" : ".gz";
            std::ofstream dst(gz_path, std::ios::binary | std::ios::trunc);
            if (dst) {
                dst.write(reinterpret_cast<const char*>(gz.data()), static_cast<std::streamsize>(gz.size()));
                dst.close();
                std::filesystem::remove(bak, ec);
            }
        }
    }

    std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> rotated;
    const auto prefix = std::filesystem::path(fname).concat(".").native();
    for (const auto& entry : std::filesystem::directory_iterator(parent, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const auto ename = entry.path().filename();
        const bool is_bak = ename.extension() == ".bak" || 
            ((ename.extension() == ".gz" || ename.extension() == ".zip") && ename.stem().extension() == ".bak");
        if (is_bak && ename.native().rfind(prefix, 0) == 0) {
            rotated.emplace_back(entry.last_write_time(ec), entry.path());
        }
    }
    // Sort newest first
    std::sort(rotated.begin(), rotated.end(), [](const auto& a, const auto& b) {
        return a.first > b.first;
    });

    if (max_age_days > 0) {
        auto now_ft = std::filesystem::file_time_type::clock::now();
        auto cutoff = now_ft - std::chrono::hours(static_cast<int64_t>(max_age_days) * 24);
        std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> kept;
        for (auto& item : rotated) {
            if (item.first < cutoff) std::filesystem::remove(item.second, ec);
            else kept.push_back(std::move(item));
        }
        rotated.swap(kept);
    }

    if (retention > 0 && rotated.size() > retention) {
        for (size_t i = retention; i < rotated.size(); ++i) {
            std::filesystem::remove(rotated[i].second, ec);
        }
        rotated.resize(retention);
    }

    if (max_total_bytes > 0) {
        uint64_t total = active_bytes;
        for (const auto& item : rotated) {
            auto sz = std::filesystem::file_size(item.second, ec);
            if (!ec) total += sz;
        }
        while (!rotated.empty() && total > max_total_bytes) {
            auto oldest = rotated.back().second;
            rotated.pop_back();
            auto sz = std::filesystem::file_size(oldest, ec);
            if (!ec && total >= sz) total -= sz;
            else total = 0;
            std::filesystem::remove(oldest, ec);
        }
    }
}

// Takes finished lines to one viewer or server on a thread of its own, so that a slow one holds up neither the file nor
// the other connections. It has a queue with the same limits as the writer's.
class Sender {
public:
    enum class Kind { Tcp, Http, Udp };

    Sender(Kind kind, const LogConfig& cfg, std::atomic<uint64_t>& dropped) : kind_(kind), cfg_(cfg), dropped_(dropped) {
        worker_ = std::thread([this] { run(); });
    }

    ~Sender() { shutdown(); }

    bool on_thread() const noexcept { return std::this_thread::get_id() == worker_.get_id(); }

    // With WhenFull::Wait the writer waits here, and so in the end does the program.
    void push(const std::vector<std::string>& lines) {
        std::unique_lock<std::mutex> lk(mu_);
        for (const auto& line : lines) {
            if (cfg_.when_full == WhenFull::Wait) {
                cv_room_.wait(lk, [&] { return !is_full(line.size()); });
            } else {
                while (!lines_.empty() && is_full(line.size())) {
                    bytes_ -= lines_.front().size();
                    lines_.pop_front();
                    dropped_.fetch_add(1, std::memory_order_relaxed);
                }
            }
            bytes_ += line.size();
            lines_.push_back(line);
            if (lines_.size() == 1) cv_.notify_one();
        }
    }

    bool flush(std::chrono::steady_clock::time_point until) {
        std::unique_lock<std::mutex> lk(mu_);
        return cv_idle_.wait_until(lk, until, [&] { return lines_.empty() && !busy_; });
    }

    // From now on, a viewer that takes nothing for 5 s is given up. Before, it may take as long as it likes.
    void end_soon() noexcept { ending_ = true; }

    // Sends what waits.
    void shutdown() {
        if (!worker_.joinable()) return;
        end_soon();
        {
            std::lock_guard<std::mutex> lk(mu_);
            closed_ = true;
            cv_.notify_one();
        }
        worker_.join();
        close_tcp();
    }

private:
    using Clock = std::chrono::steady_clock;
    static constexpr size_t kBatchBytes = 256 * 1024;

    bool is_full(size_t more_bytes) const noexcept {
        return lines_.size() >= std::max<size_t>(64, cfg_.queue_capacity) || (!lines_.empty() && bytes_ + more_bytes > cfg_.queue_max_bytes);
    }

    void run() {
        std::vector<std::string> batch;
        std::unique_lock<std::mutex> lk(mu_);
        while (true) {
            cv_.wait(lk, [&] { return closed_ || !lines_.empty(); });
            if (lines_.empty()) break;
            // Over TCP several lines go out together. The others send one by one, so what waits stays in the queue.
            size_t size = 0;
            do {
                size += lines_.front().size();
                bytes_ -= lines_.front().size();
                batch.push_back(std::move(lines_.front()));
                lines_.pop_front();
            } while (kind_ == Kind::Tcp && !lines_.empty() && size < kBatchBytes);
            busy_ = true;
            lk.unlock();
            cv_room_.notify_all();

            if (kind_ == Kind::Tcp) send_tcp(batch);
            else if (kind_ == Kind::Http) send_http(batch.front());
            else send_udp(batch.front());
            batch.clear();

            lk.lock();
            busy_ = false;
            if (lines_.empty()) cv_idle_.notify_all();
        }
    }

    void send_tcp(const std::vector<std::string>& lines) {
        size_t sent = 0;
        for (int attempt = 0; attempt < 2 && sent < lines.size() && !given_up_; ++attempt) {
            if (tcp_sock_ == kInvalidSocket && tcp_pause_.is_over()) {
                const auto started_at = ConnectPause::Clock::now();
                tcp_sock_ = connect_tcp(*cfg_.tcp_endpoint);
                if (tcp_sock_ == kInvalidSocket) tcp_pause_.attempt_failed(started_at);
                else set_nonblocking(tcp_sock_);
            }
            if (tcp_sock_ == kInvalidSocket) break;
            sent += send_lines(lines, sent);
            if (sent < lines.size()) close_tcp();
        }
        if (sent == lines.size()) {
            drain_spool("tcp", [&](const std::string& kept) { return send_lines({kept}, 0) == 1; });
        }
        for (; sent < lines.size(); ++sent) enqueue_spool("tcp", lines[sent]);
    }

    // How many lines the connection took completely, from the one with the number `first` on.
    size_t send_lines(const std::vector<std::string>& lines, size_t first) {
        std::string data;
        std::vector<size_t> ends;
        for (size_t i = first; i < lines.size(); ++i) {
            data.append(lines[i]).push_back('\n');
            ends.push_back(data.size());
        }
        size_t done = 0;
        auto last_progress = Clock::now();
        while (done < data.size()) {
            const auto n = send_some(tcp_sock_, std::string_view(data).substr(done));
            if (n < 0) break;
            const auto now = Clock::now();
            if (n > 0) {
                done += static_cast<size_t>(n);
                last_progress = now;
            } else if (!ending_) {
                last_progress = now;
            } else if (now - last_progress >= std::chrono::seconds(5)) {
                given_up_ = true;
                break;
            }
        }
        return static_cast<size_t>(std::upper_bound(ends.begin(), ends.end(), done) - ends.begin());
    }

    void send_http(const std::string& line) {
        const auto post = [&](const std::string& text) {
            if (!cfg_.http_output) return post_http(*cfg_.http_endpoint, text, http_pause_);
            if (!http_pause_.is_over()) return false;
            const auto started_at = ConnectPause::Clock::now();
            const bool sent = cfg_.http_output(text + "\n");
            if (!sent) http_pause_.attempt_failed(started_at);
            return sent;
        };
        if (post(line)) drain_spool("http", post);
        else enqueue_spool("http", line);
    }

    void send_udp(const std::string& line) {
        ensure_wsa();
        std::string host, port;
        if (parse_host_port(*cfg_.udp_endpoint, host, port)) {
            addrinfo hints{};
            hints.ai_family = AF_INET;
            hints.ai_socktype = SOCK_DGRAM;
            addrinfo* res = nullptr;
            if (getaddrinfo(host.c_str(), port.c_str(), &hints, &res) == 0 && res) {
                SocketHandle u = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
                if (u != kInvalidSocket) {
                    std::string payload = line + "\n";
                    sendto(u, payload.data(), static_cast<int>(payload.size()), 0, res->ai_addr, static_cast<int>(res->ai_addrlen));
                    close_socket(u);
                }
                freeaddrinfo(res);
            }
        }
    }

    void close_tcp() {
        if (tcp_sock_ != kInvalidSocket) close_socket(tcp_sock_);
        tcp_sock_ = kInvalidSocket;
    }

    void enqueue_spool(const std::string& kind, const std::string& line) {
        if (!cfg_.spool_dir || cfg_.spool_dir->empty()) return;
        std::error_code ec;
        std::filesystem::create_directories(path_of(*cfg_.spool_dir), ec);
        auto sp = path_of(*cfg_.spool_dir) / ("logforge-spool-" + kind + ".ndjson");
        uint64_t max_b = cfg_.max_spool_bytes > 0 ? cfg_.max_spool_bytes : (16ULL * 1024ULL * 1024ULL);
        uint64_t existing = std::filesystem::exists(sp, ec) ? std::filesystem::file_size(sp, ec) : 0;
        if (existing + line.size() + 1 > max_b) return;
        std::ofstream ofs(sp, std::ios::app | std::ios::binary);
        if (ofs) {
            ofs.write(line.data(), static_cast<std::streamsize>(line.size()));
            ofs.put('\n');
        }
    }

    template <typename Send>
    void drain_spool(const std::string& kind, Send send_line) {
        if (!cfg_.spool_dir || cfg_.spool_dir->empty()) return;
        std::error_code ec;
        auto sp = path_of(*cfg_.spool_dir) / ("logforge-spool-" + kind + ".ndjson");
        if (!std::filesystem::exists(sp, ec)) return;
        std::vector<std::string> lines;
        {
            std::ifstream ifs(sp);
            std::string ln;
            while (std::getline(ifs, ln)) {
                if (!ln.empty() && ln.back() == '\r') ln.pop_back();
                if (!ln.empty()) lines.push_back(std::move(ln));
            }
        }
        std::filesystem::remove(sp, ec);
        size_t sent = 0;
        while (sent < lines.size() && send_line(lines[sent])) ++sent;
        for (; sent < lines.size(); ++sent) enqueue_spool(kind, lines[sent]);
    }

    const Kind kind_;
    const LogConfig& cfg_;
    std::atomic<uint64_t>& dropped_;
    std::mutex mu_;
    std::condition_variable cv_;
    std::condition_variable cv_room_;
    std::condition_variable cv_idle_;
    std::deque<std::string> lines_;
    size_t bytes_ = 0;
    bool busy_ = false;
    bool closed_ = false;
    std::atomic<bool> ending_{false};
    bool given_up_ = false;
    SocketHandle tcp_sock_ = kInvalidSocket;
    ConnectPause tcp_pause_;
    ConnectPause http_pause_;
    std::thread worker_;
};

class Dispatcher {
public:
    explicit Dispatcher(LogConfig cfg) : cfg_(std::move(cfg)) {
        if (cfg_.tcp_endpoint) senders_.push_back(std::make_unique<Sender>(Sender::Kind::Tcp, cfg_, dropped_count_));
        if (cfg_.http_endpoint) senders_.push_back(std::make_unique<Sender>(Sender::Kind::Http, cfg_, dropped_count_));
        if (cfg_.udp_endpoint) senders_.push_back(std::make_unique<Sender>(Sender::Kind::Udp, cfg_, dropped_count_));
        worker_ = std::thread([this] { run(); });
    }

    ~Dispatcher() { shutdown(); }

    // The caller's part: it hands over its copies and goes on. Waking the writer costs a system call, so a record
    // waits up to 10 ms for others to join it. An urgent record (Error or Fatal) wakes the writer at once.
    // Call it with the lock of the global state, and first make sure that must_wait() is false.
    void enqueue(PendingRecord record, const std::shared_ptr<const RecordContext>& context, bool urgent = true) {
        const auto [packed, bytes] = sizes(record);
        std::unique_lock<std::mutex> lk(mu_);
        if (stopping_) return;
        if (cfg_.when_full == WhenFull::DropOldest) {
            while (waiting_ > 0 && is_full(bytes)) drop_oldest();
        }
        Slab& slab = slab_with_room(packed);
        const Head head{static_cast<uint32_t>(packed), bytes};
        std::memcpy(slab.memory.get() + slab.end, &head, sizeof(head));
        Packer(slab.memory.get() + slab.end + sizeof(head)).record(record);
        slab.end += packed;
        if (slab.contexts.empty() || slab.contexts.back().second != context) slab.contexts.emplace_back(slab.records, context);
        ++slab.records;
        slab.bytes += bytes;
        if (record.ready) slab.objects.push_back(std::move(record.ready));
        ++waiting_;
        waiting_bytes_ += bytes;
        if (urgent) urgent_ = true;
        if (urgent || waiting_ == wake_count()) cv_.notify_one();
    }

    // With WhenFull::Wait, whether the queue has no room for this record. A sink that logs would wait for itself, so its
    // record goes in regardless.
    bool must_wait(const PendingRecord& record) {
        if (cfg_.when_full != WhenFull::Wait || on_writer()) return false;
        const size_t bytes = sizes(record).bytes;
        std::lock_guard<std::mutex> lk(mu_);
        return !stopping_ && is_full(bytes);
    }

    // Without the lock of the global state, because a sink that logs needs it.
    void wait_for_room(const PendingRecord& record) {
        const size_t bytes = sizes(record).bytes;
        std::unique_lock<std::mutex> lk(mu_);
        urgent_ = true;
        cv_.notify_one();
        const Hurry hurry(*this);
        cv_room_.wait(lk, [&] { return stopping_ || !is_full(bytes); });
    }

    uint64_t dropped_count() const noexcept {
        return dropped_count_.load(std::memory_order_relaxed);
    }

    // On a thread of this object, which must not wait for itself.
    bool on_writer() const noexcept {
        return std::this_thread::get_id() == worker_.get_id() ||
               std::any_of(senders_.begin(), senders_.end(), [](const auto& sender) { return sender->on_thread(); });
    }

    void stop() {
        std::lock_guard<std::mutex> lk(mu_);
        stopping_ = true;
        cv_.notify_all();
        cv_room_.notify_all();
    }

    // False if it takes longer, and for a sink, which can't wait for its own record.
    bool flush(std::chrono::milliseconds timeout) {
        if (on_writer()) return false;
        set_worker_priority(WriterPriority::Normal); // Before the lock, which the writer may be holding
        std::unique_lock<std::mutex> lk(mu_);
        force_flush_ = true;
        const Hurry hurry(*this);
        cv_.notify_one();
        const auto until = std::chrono::steady_clock::now() + timeout;
        if (!cv_flushed_.wait_until(lk, until, [&] { return waiting_ == 0 && !in_flight_ && !force_flush_; })) return false;
        lk.unlock();
        const bool sent = std::all_of(senders_.begin(), senders_.end(), [&](const auto& sender) { return sender->flush(until); });
        lk.lock(); // For ~Hurry
        return sent;
    }

    void shutdown() {
        if (!worker_.joinable()) return;
        set_worker_priority(WriterPriority::Normal); // Before the lock, which the writer may be holding
        stop();
        for (const auto& sender : senders_) sender->end_soon(); // The writer may be waiting for one that is full
        set_worker_priority(WriterPriority::Normal);
        worker_.join();
        if (file_stream_.is_open()) {
            file_stream_.flush();
            file_stream_.close();
        }
        for (const auto& sender : senders_) sender->shutdown();
    }

private:
    static constexpr size_t kWakeRecords = 256;

    void set_worker_priority(WriterPriority prio) noexcept {
#ifdef _WIN32
        set_thread_priority(worker_.native_handle(), prio);
#else
        (void)prio;
#endif
    }

    // While a thread waits for the writer, the writer has normal priority. On a busy machine it could otherwise get
    // no time for seconds, and the waiting thread with it. Made and destroyed with mu_ held.
    class Hurry {
    public:
        explicit Hurry(Dispatcher& owner) noexcept : owner_(owner) {
            if (owner_.hurries_++ == 0) owner_.set_worker_priority(WriterPriority::Normal);
        }
        ~Hurry() {
            if (--owner_.hurries_ == 0 && !owner_.stopping_) owner_.set_worker_priority(owner_.cfg_.writer_priority);
        }
        Hurry(const Hurry&) = delete;
        Hurry& operator=(const Hurry&) = delete;

    private:
        Dispatcher& owner_;
    };

    struct Sizes {
        size_t packed; // In a slab
        size_t bytes;  // What the record counts for in the queue
    };

    static Sizes sizes(const PendingRecord& record) noexcept {
        Packer counter;
        counter.record(record);
        const size_t packed = sizeof(Head) + counter.size();
        return {packed, packed + (record.ready ? object_bytes(*record.ready) : 0)};
    }

    // Stands before each packed record.
    struct Head {
        uint32_t packed;  // Its size with this head
        uint64_t bytes;   // What it counts for in the queue: more, if an object waits beside it
    };

    // A piece of the queue's memory. It is allocated once and goes back to spare_ when the writer has emptied it, so
    // once the queue has been at its fullest, it allocates nothing more. A whole slab goes to the writer at once.
    struct Slab {
        std::unique_ptr<char[]> memory;
        size_t size = 0;
        size_t begin = 0; // Records before it were dropped
        size_t end = 0;
        size_t first = 0; // The number of the record at begin
        size_t records = 0;
        size_t bytes = 0; // Of the records from begin on
        std::vector<std::pair<size_t, std::shared_ptr<const RecordContext>>> contexts; // From this record on
        std::vector<std::unique_ptr<LogRecord>> objects;
        size_t first_object = 0;
        std::unique_ptr<Slab> next;

        void clear() noexcept {
            begin = end = first = records = bytes = first_object = 0;
            contexts.clear();
            objects.clear();
        }

        Head head() const noexcept {
            Head result;
            std::memcpy(&result, memory.get() + begin, sizeof(result));
            return result;
        }

        PendingRecord take() {
            PendingRecord record = Unpacker(memory.get() + begin + sizeof(Head)).record();
            if (is_object()) record.ready = std::move(objects[first_object]);
            skip();
            return record;
        }

        void skip() noexcept {
            const Head h = head();
            if (is_object()) objects[first_object++].reset();
            begin += h.packed;
            bytes -= static_cast<size_t>(h.bytes);
            ++first;
        }

    private:
        bool is_object() const noexcept { return head().bytes != head().packed; }
    };

    // Large enough for some hundred records, small enough that a quiet program needs little.
    static constexpr size_t kSlabBytes = 64 * 1024;

    static std::unique_ptr<Slab> make_slab(size_t size) {
        auto slab = std::make_unique<Slab>();
        slab->memory.reset(new char[size]); // Not set to zero: the system gives it only when it is used
        slab->size = size;
        return slab;
    }

    // A record that is larger than a slab gets one of its own, which is freed afterwards.
    Slab& slab_with_room(size_t packed) {
        if (last_ && last_->size - last_->end >= packed) return *last_;
        std::unique_ptr<Slab> slab;
        if (packed > kSlabBytes) {
            slab = make_slab(packed);
        } else if (spare_) {
            slab = std::move(spare_);
            spare_ = std::move(slab->next);
        } else {
            slab = make_slab(kSlabBytes);
        }
        Slab* added = slab.get();
        (last_ ? last_->next : slabs_) = std::move(slab);
        last_ = added;
        return *added;
    }

    std::unique_ptr<Slab> take_slab() noexcept {
        std::unique_ptr<Slab> slab = std::move(slabs_);
        slabs_ = std::move(slab->next);
        if (!slabs_) last_ = nullptr;
        return slab;
    }

    void give_back(std::unique_ptr<Slab> slab) noexcept {
        if (slab->size != kSlabBytes) return;
        slab->clear();
        slab->next = std::move(spare_);
        spare_ = std::move(slab);
    }

    struct Line {
        std::string json;
        std::string pretty;
    };

    size_t capacity() const noexcept { return std::max<size_t>(64, cfg_.queue_capacity); }

    // Half of the smallest queue at most, so that waiting for company never makes a queue drop records.
    size_t wake_count() const noexcept { return std::min<size_t>(kWakeRecords, capacity() / 2); }

    // One record always has room, however large it is.
    bool is_full(size_t more_bytes) const noexcept {
        return waiting_ >= capacity() || (waiting_ > 0 && waiting_bytes_ + more_bytes > cfg_.queue_max_bytes);
    }

    void drop_oldest() {
        waiting_bytes_ -= static_cast<size_t>(slabs_->head().bytes);
        --waiting_;
        dropped_count_.fetch_add(1, std::memory_order_relaxed);
        slabs_->skip();
        if (slabs_->first == slabs_->records) give_back(take_slab());
    }

    // Completes a record, gives it to the sinks and makes its text.
    Line format(PendingRecord& pending, const RecordContext& context) const {
        LogRecord record;
        if (pending.ready) {
            record = std::move(*pending.ready);
        } else {
            record = complete_record(std::move(pending), context);
            redact_record_if_enabled(record, context.config);
        }
        for (const auto& sink : context.sinks) {
            try {
                call_sink(sink, record);
            } catch (const std::exception& error) {
                std::fprintf(stderr, "LogForge: a sink failed: %s\n", error.what());
            } catch (...) {
                std::fputs("LogForge: a sink failed\n", stderr);
            }
        }
        Line line;
        if (!cfg_.console_enabled && !cfg_.file_path && !cfg_.tcp_endpoint && !cfg_.udp_endpoint && !cfg_.http_endpoint) return line;
        line.json = serialize_record(record);
        if (cfg_.console_enabled && cfg_.console_pretty) line.pretty = format_pretty_console(record, cfg_.console_colorize);
        return line;
    }

    void flush_file_if_dirty() {
        if (file_dirty_ && file_stream_.is_open()) {
            file_stream_.flush();
            file_dirty_ = false;
            last_flush_ = std::chrono::steady_clock::now();
        }
        if (console_dirty_) {
            if (cfg_.console_output) {
                cfg_.console_output(console_text_);
                console_text_.clear();
            } else {
                std::cout.flush();
            }
            console_dirty_ = false;
        }
    }

    void run() {
        {
            // Not if somebody waits already: the new thread may start later than that.
            const std::lock_guard<std::mutex> lk(mu_);
            if (hurries_ == 0 && !stopping_) set_current_thread_priority(cfg_.writer_priority);
        }
        auto flush_iv = std::chrono::milliseconds(std::max<uint32_t>(10, cfg_.flush_interval_ms));
        last_flush_ = std::chrono::steady_clock::now();
        std::unique_lock<std::mutex> lk(mu_);
        while (true) {
            cv_.wait_for(lk, std::chrono::milliseconds(10), [&] {
                return stopping_ || urgent_ || waiting_ >= wake_count() || force_flush_;
            });
            if (waiting_ == 0) {
                urgent_ = false;
                if (force_flush_ || std::chrono::steady_clock::now() - last_flush_ >= flush_iv || stopping_) {
                    flush_file_if_dirty();
                    force_flush_ = false;
                    cv_flushed_.notify_all();
                }
                if (stopping_) break;
                continue;
            }

            std::unique_ptr<Slab> slab = take_slab();
            waiting_ -= slab->records - slab->first;
            waiting_bytes_ -= slab->bytes;
            if (waiting_ == 0) urgent_ = false;
            in_flight_ = true;
            lk.unlock();
            cv_room_.notify_all();

            for (size_t context = 0; slab->first < slab->records;) {
                while (context + 1 < slab->contexts.size() && slab->contexts[context + 1].first <= slab->first) ++context;
                PendingRecord record = slab->take();
                dispatch(format(record, *slab->contexts[context].second));
                if (outgoing_.size() >= kWakeRecords) send_out();
                if (std::chrono::steady_clock::now() - last_flush_ >= flush_iv) flush_file_if_dirty();
            }
            send_out();
            slab->contexts.clear(); // Sinks that were removed go now, not under the lock

            lk.lock();
            give_back(std::move(slab));
            if (waiting_ == 0) {
                lk.unlock();
                flush_file_if_dirty();
                lk.lock();
            }
            in_flight_ = false;
            if (waiting_ == 0) {
                force_flush_ = false;
                cv_flushed_.notify_all();
            }
        }
        flush_file_if_dirty();
    }

    void send_out() {
        if (outgoing_.empty()) return;
        for (const auto& sender : senders_) sender->push(outgoing_);
        outgoing_.clear();
    }

    void dispatch(Line item) {
        const std::string& line = item.json;
        if (cfg_.console_enabled) {
            console_dirty_ = true;
            const std::string& text = cfg_.console_pretty && !item.pretty.empty() ? item.pretty : line;
            if (cfg_.console_output) console_text_.append(text).push_back('\n');
            else std::cout << text << '\n';
        }
        if (cfg_.file_path) {
            std::error_code ec;
            uint64_t eff_max_file = std::max<uint64_t>(256, cfg_.max_file_bytes);
            size_t eff_retention = cfg_.file_retention;
            uint64_t eff_max_total = cfg_.max_total_bytes;
            if (cfg_.circular_max_bytes > 0) {
                size_t segs = std::max<size_t>(2, cfg_.circular_segments);
                eff_max_file = std::max<uint64_t>(256, cfg_.circular_max_bytes / segs);
                eff_retention = segs - 1;
                eff_max_total = cfg_.circular_max_bytes;
            }
            uint64_t bucket = roll_bucket_now(cfg_.roll_interval);
            bool time_roll = (cfg_.roll_interval != RollInterval::None && bucket != last_bucket_ && current_file_bytes_ > 0);
            bool size_roll = (current_file_bytes_ >= eff_max_file && current_file_bytes_ > 0);
            if (time_roll || size_roll) {
                if (file_stream_.is_open()) {
                    file_stream_.flush();
                    file_stream_.close();
                    file_dirty_ = false;
                }
                last_bucket_ = bucket;
                rotate_and_prune_file(*cfg_.file_path, eff_retention, cfg_.compress_rotated_files, cfg_.max_age_days, eff_max_total, 0,
                                      lower_ascii(cfg_.file_compression) == "zip");
                current_file_bytes_ = 0;
            }
            if (!file_stream_.is_open()) {
                const auto p = path_of(*cfg_.file_path);
                if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
                size_t buf_bytes = std::clamp<size_t>(cfg_.file_buffer_bytes, 4096, 4 * 1024 * 1024);
                if (file_buf_.size() != buf_bytes) {
                    file_buf_.resize(buf_bytes);
                    file_stream_.rdbuf()->pubsetbuf(file_buf_.data(), static_cast<std::streamsize>(file_buf_.size()));
                }
                current_file_bytes_ = std::filesystem::exists(p, ec) ? std::filesystem::file_size(p, ec) : 0;
                file_stream_.open(p, std::ios::app | std::ios::binary);
            }
            if (file_stream_) {
                file_stream_.write(line.data(), static_cast<std::streamsize>(line.size()));
                file_stream_.put('\n');
                current_file_bytes_ += static_cast<uint64_t>(line.size() + 1);
                file_dirty_ = true;
            }
        }
        if (!senders_.empty()) outgoing_.push_back(std::move(item.json));
    }

    LogConfig cfg_;
    std::mutex mu_;
    std::condition_variable cv_;
    std::condition_variable cv_flushed_;
    std::condition_variable cv_room_;
    std::unique_ptr<Slab> slabs_; // The oldest first
    Slab* last_ = nullptr;
    std::unique_ptr<Slab> spare_;
    size_t waiting_ = 0;
    size_t waiting_bytes_ = 0;
    int hurries_ = 0; // Threads that wait for the writer
    bool stopping_ = false;
    bool urgent_ = false;
    bool in_flight_ = false;
    std::thread worker_;
    std::ofstream file_stream_;
    std::vector<char> file_buf_;
    bool file_dirty_ = false;
    bool console_dirty_ = false;
    std::string console_text_; // Waits for console_output
    bool force_flush_ = false;
    std::chrono::steady_clock::time_point last_flush_{};
    std::atomic<uint64_t> dropped_count_{0};
    std::vector<std::unique_ptr<Sender>> senders_;
    std::vector<std::string> outgoing_; // Lines on their way to the senders
    uint64_t current_file_bytes_ = 0;
    uint64_t last_bucket_ = 0;
};

inline std::vector<std::vector<Field>>& thread_scope_stack() {
    thread_local std::vector<std::vector<Field>> stack;
    return stack;
}

struct PatcherEntry {
    uint64_t id = 0;
    std::function<void(LogRecord&)> fn;
};

struct SampleBucket {
    int64_t second = 0;
    size_t count = 0;
};

struct GlobalState {
    std::mutex mu;
    LogConfig config;
    std::map<std::string, Value> global_props;
    std::vector<SinkEntry> sinks;
    uint64_t next_sink_id = 1;
    std::vector<PatcherEntry> patchers;
    uint64_t next_patcher_id = 1;
    std::vector<std::string> disabled_modules;
    std::vector<FilterRule> filter_rules;
    bool backtrace_enabled = false;
    size_t backtrace_capacity = 0;
    std::optional<LogLevel> backtrace_max_level; // Set: keeps only what isn't logged, up to this level
    bool backtrace_auto_dump = true;
    std::deque<LogRecord> backtrace_ring;
    std::unordered_map<std::string, SampleBucket> sample_buckets;
    std::shared_ptr<Dispatcher> dispatcher;
    std::vector<std::shared_ptr<Dispatcher>> retired; // Stopped by one of their own sinks, so not joined yet
    std::shared_ptr<const RecordContext> shared_context; // Copies of the settings for the writer

    GlobalState() {
        config.machine = default_hostname();
    }

    // Both need mu. Everything that changes config, global_props or sinks calls context_changed().
    void context_changed() noexcept { shared_context.reset(); }
    const std::shared_ptr<const RecordContext>& context() {
        if (!shared_context) {
            RecordContext made{config, global_props, {}};
            std::copy_if(sinks.begin(), sinks.end(), std::back_inserter(made.sinks),
                         [](const auto& sink) { return sink.thread == SinkThread::Writer; });
            shared_context = std::make_shared<const RecordContext>(std::move(made));
        }
        return shared_context;
    }

    bool needs_dispatcher() const {
        return config.enabled &&
               (config.console_enabled || config.file_path || config.tcp_endpoint || config.udp_endpoint || config.http_endpoint ||
                std::any_of(sinks.begin(), sinks.end(), [](const auto& sink) { return sink.thread == SinkThread::Writer; }));
    }
};

inline GlobalState& global_state() {
    static GlobalState st;
    return st;
}

// Ends a dispatcher without the state's lock, because its sinks may be logging.
inline void retire(std::shared_ptr<Dispatcher> old) {
    if (!old) return;
    if (!old->on_writer()) {
        old->shutdown(); // Also writes what waits
        return;
    }
    old->stop();
    auto& st = global_state();
    std::lock_guard<std::mutex> lk(st.mu);
    st.retired.push_back(std::move(old));
}

inline std::atomic<int>& effective_min_level() {
    static std::atomic<int> lvl{static_cast<int>(LogLevel::Off)};
    return lvl;
}

inline void recompute_effective_min_level(const GlobalState& st) noexcept {
    if (!st.config.enabled || (st.sinks.empty() && !(st.dispatcher && st.needs_dispatcher()) && !st.backtrace_enabled)) {
        effective_min_level().store(static_cast<int>(LogLevel::Off), std::memory_order_relaxed);
    } else if (st.backtrace_enabled) {
        effective_min_level().store(static_cast<int>(LogLevel::Trace), std::memory_order_relaxed);
    } else {
        // The lowest level that some module may log. A rule without a module replaces the minimum level.
        int lowest = static_cast<int>(LogLevel::Off);
        bool for_all = false;
        for (const auto& rule : st.filter_rules) {
            lowest = std::min(lowest, static_cast<int>(rule.level));
            for_all = for_all || rule.prefix.empty();
        }
        if (!for_all) lowest = std::min(lowest, static_cast<int>(st.config.minimum_level));
        effective_min_level().store(lowest, std::memory_order_relaxed);
    }
}

inline bool is_module_disabled(const GlobalState& st, const std::string& logger_name) {
    for (const auto& disabled : st.disabled_modules) {
        if (module_matches_pattern(logger_name, disabled)) {
            return true;
        }
    }
    return false;
}

inline bool module_level_allows(const GlobalState& st, LogLevel lvl, const std::string& logger_name) {
    for (const auto& rule : st.filter_rules) {
        if (module_matches_pattern(logger_name, rule.prefix)) {
            return static_cast<int>(lvl) >= static_cast<int>(rule.level);
        }
    }
    return static_cast<int>(lvl) >= static_cast<int>(st.config.minimum_level);
}

inline bool sample_allow_locked(GlobalState& st, LogLevel lvl, const std::string& logger, const std::string& msg) {
    if (st.config.sampling_initial == 0) return true;
    auto now_sec = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    std::string key = std::to_string(static_cast<int>(lvl)) + "|" + logger + "|" + msg;
    if (st.sample_buckets.size() > 4096) st.sample_buckets.clear();
    auto& bucket = st.sample_buckets[key];
    if (bucket.second != now_sec) {
        bucket.second = now_sec;
        bucket.count = 0;
    }
    ++bucket.count;
    if (bucket.count <= st.config.sampling_initial) return true;
    if (st.config.sampling_thereafter == 0) return false;
    return ((bucket.count - st.config.sampling_initial) % st.config.sampling_thereafter) == 0;
}

} // namespace detail

class ScopeGuard {
public:
    explicit ScopeGuard(std::vector<Field> fields) : active_(true) {
        detail::thread_scope_stack().push_back(std::move(fields));
    }
    ScopeGuard() noexcept : active_(false) {}
    ScopeGuard(const ScopeGuard&) = delete;
    ScopeGuard& operator=(const ScopeGuard&) = delete;
    ScopeGuard(ScopeGuard&& other) noexcept : active_(other.active_) { other.active_ = false; }
    ~ScopeGuard() {
        if (active_ && !detail::thread_scope_stack().empty()) {
            detail::thread_scope_stack().pop_back();
        }
    }
private:
    bool active_ = true;
};

class StageGuard {
public:
    StageGuard(std::string stage_name, std::vector<Field> fields, std::optional<std::string> logger_name = std::nullopt)
        : state_(std::make_unique<State>(std::move(stage_name), std::move(fields), std::move(logger_name))) {}
    StageGuard() noexcept = default;

    StageGuard(const StageGuard&) = delete;
    StageGuard& operator=(const StageGuard&) = delete;
    StageGuard(StageGuard&&) noexcept = default;

    void fail(std::string error) {
        if (state_) state_->failure = std::move(error);
    }

    void attach_artifact(std::string kind, std::string path, std::optional<std::string> label = std::nullopt) {
        if (!state_) return;
        auto mime = detail::infer_mime(kind, path);
        state_->artifacts.push_back(Artifact{std::move(kind), std::move(path), std::move(label), mime});
    }

    ~StageGuard();

private:
    struct State {
        std::string stage_name;
        std::vector<Field> fields;
        std::optional<std::string> logger_name;
        std::chrono::steady_clock::time_point start;
        std::optional<std::string> failure;
        std::vector<Artifact> artifacts;
        bool finished = false;

        State(std::string name, std::vector<Field> f, std::optional<std::string> ln)
            : stage_name(std::move(name)),
              fields(std::move(f)),
              logger_name(std::move(ln)),
              start(std::chrono::steady_clock::now()) {}
    };
    std::unique_ptr<State> state_;
};

class BoundLogger;

class Log {
public:
    static inline bool is_enabled(LogLevel lvl) noexcept {
#ifdef LOGFORGE_DISABLED
        (void)lvl;
        return false;
#else
        return static_cast<int>(lvl) >= detail::effective_min_level().load(std::memory_order_relaxed);
#endif
    }

    static inline bool is_any_enabled() noexcept {
#ifdef LOGFORGE_DISABLED
        return false;
#else
        return detail::effective_min_level().load(std::memory_order_relaxed) < static_cast<int>(LogLevel::Off);
#endif
    }

    static inline uint64_t dropped_count() noexcept {
#ifdef LOGFORGE_DISABLED
        return 0;
#else
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        return st.dispatcher ? st.dispatcher->dropped_count() : 0;
#endif
    }

    static void install_exit_flush() {
#ifndef LOGFORGE_DISABLED
        static std::atomic<bool> installed{false};
        bool expected = false;
        if (installed.compare_exchange_strong(expected, true)) {
            std::atexit([] {
                try {
                    Log::shutdown();
                } catch (...) {}
            });
        }
#endif
    }

    static void configure(LogConfig cfg) {
        if (cfg.machine.empty()) cfg.machine = detail::default_hostname();
        auto spec = cfg.filter_spec;
        if (!spec) {
            spec = detail::read_env_var("LOGFORGE_FILTER");
        }
        auto rules = (spec && !spec->empty()) ? detail::parse_filter_spec(*spec) : std::vector<detail::FilterRule>{};

        auto& st = detail::global_state();
        std::shared_ptr<detail::Dispatcher> old;
        bool install_exit = false;
        {
            std::lock_guard<std::mutex> lk(st.mu);
            old = std::move(st.dispatcher);
            st.config = std::move(cfg);
            st.context_changed();
            st.filter_rules = std::move(rules);
            st.sample_buckets.clear();
            if (st.needs_dispatcher()) {
                st.dispatcher = std::make_shared<detail::Dispatcher>(st.config);
            }
            install_exit = st.config.enabled && st.config.flush_on_exit;
            detail::recompute_effective_min_level(st);
        }
        if (install_exit) install_exit_flush();
        detail::retire(std::move(old));
    }

    static void set_enabled(bool enabled) {
        auto& st = detail::global_state();
        std::shared_ptr<detail::Dispatcher> old;
        {
            std::lock_guard<std::mutex> lk(st.mu);
            st.config.enabled = enabled;
            st.context_changed();
            if (!enabled) {
                old = std::move(st.dispatcher);
            } else if (!st.dispatcher) {
                if (st.needs_dispatcher()) st.dispatcher = std::make_shared<detail::Dispatcher>(st.config);
            }
            detail::recompute_effective_min_level(st);
        }
        detail::retire(std::move(old));
    }

    static void set_minimum_level(LogLevel lvl) {
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        st.config.minimum_level = lvl;
        st.context_changed();
        detail::recompute_effective_min_level(st);
    }

    static void set_filter_spec(const std::string& spec) {
        auto rules = detail::parse_filter_spec(spec);
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        st.config.filter_spec = spec;
        st.context_changed();
        st.filter_rules = std::move(rules);
        detail::recompute_effective_min_level(st);
    }

    static void disable(const std::string& module_prefix) {
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        if (std::find(st.disabled_modules.begin(), st.disabled_modules.end(), module_prefix) == st.disabled_modules.end()) {
            st.disabled_modules.push_back(module_prefix);
        }
    }

    static void enable(const std::string& module_prefix) {
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        st.disabled_modules.erase(
            std::remove(st.disabled_modules.begin(), st.disabled_modules.end(), module_prefix),
            st.disabled_modules.end());
        const auto wanted = detail::lower_ascii(module_prefix);
        std::erase_if(st.filter_rules, [&](const auto& rule) {
            return rule.level == LogLevel::Off && !rule.prefix.empty() && detail::lower_ascii(rule.prefix) == wanted;
        });
        detail::recompute_effective_min_level(st);
    }

    static void enable_backtrace(size_t capacity = 64) {
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        st.backtrace_enabled = capacity > 0;
        st.backtrace_capacity = capacity;
        st.backtrace_max_level.reset();
        st.backtrace_auto_dump = true;
        while (st.backtrace_ring.size() > st.backtrace_capacity) {
            st.backtrace_ring.pop_front();
        }
        detail::recompute_effective_min_level(st);
    }

    // Keeps the last records that weren't logged because of their level, up to max_level. An error logs them after itself,
    // unless auto_dump_on_error is off.
    static void enable_backtrace(size_t capacity, LogLevel max_level, bool auto_dump_on_error = true) {
        enable_backtrace(std::max<size_t>(1, capacity));
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        st.backtrace_ring.clear();
        st.backtrace_max_level = max_level;
        st.backtrace_auto_dump = auto_dump_on_error;
    }

    static void disable_backtrace() {
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        st.backtrace_enabled = false;
        st.backtrace_capacity = 0;
        st.backtrace_ring.clear();
        detail::recompute_effective_min_level(st);
    }

    static size_t dump_backtrace() {
        auto& st = detail::global_state();
        std::deque<LogRecord> records;
        std::vector<detail::SinkEntry> sinks;
        bool has_dispatcher = false;
        {
            std::lock_guard<std::mutex> lk(st.mu);
            records = std::move(st.backtrace_ring);
            st.backtrace_ring.clear();
            sinks = st.sinks;
            has_dispatcher = (st.dispatcher != nullptr);
        }
        size_t count = records.size();
        for (auto& rec : records) {
            rec.properties["Backtrace"] = Value(true);
            deliver_record(std::move(rec), sinks, has_dispatcher);
        }
        return count;
    }

    static uint64_t add_sink(
        std::function<void(const LogRecord&)> sink,
        LogLevel min_level = LogLevel::Trace,
        std::function<bool(const LogRecord&)> filter = nullptr,
        SinkThread thread = SinkThread::Writer) {
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        uint64_t id = st.next_sink_id++;
        st.sinks.push_back(detail::SinkEntry{id, min_level, std::move(filter), std::move(sink), thread});
        st.context_changed();
        if (!st.dispatcher && st.needs_dispatcher()) st.dispatcher = std::make_shared<detail::Dispatcher>(st.config);
        detail::recompute_effective_min_level(st);
        return id;
    }

    // Both first give the sink what was logged for it before (for up to 5 s), and it isn't called once they return.
    // Don't hold a lock that the sink takes.
    static bool remove_sink(uint64_t id) {
        return remove_sinks_if([id](const auto& s) { return s.id == id; });
    }

    static void clear_sinks() {
        remove_sinks_if([](const auto&) { return true; });
    }

    static uint64_t add_patcher(std::function<void(LogRecord&)> patcher) {
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        uint64_t id = st.next_patcher_id++;
        st.patchers.push_back(detail::PatcherEntry{id, std::move(patcher)});
        return id;
    }

    static bool remove_patcher(uint64_t id) {
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        auto it = std::remove_if(st.patchers.begin(), st.patchers.end(), [id](const auto& p) { return p.id == id; });
        bool removed = it != st.patchers.end();
        st.patchers.erase(it, st.patchers.end());
        return removed;
    }

    static void clear_patchers() {
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        st.patchers.clear();
    }

    static void set_global_property(const std::string& key, Value val) {
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        st.global_props[key] = std::move(val);
        st.context_changed();
    }

    static void set_run_id(std::optional<std::string> run_id) {
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        st.config.run_id = std::move(run_id);
        st.context_changed();
    }

    static BoundLogger bind(std::vector<Field> fields, std::optional<std::string> logger_name = std::nullopt);
    static BoundLogger with_logger(std::string logger_name);
    static BoundLogger with_caller(std::source_location loc = std::source_location::current());

    [[nodiscard]] static ScopeGuard scope(std::vector<Field> fields) {
        if (!is_any_enabled()) return ScopeGuard();
        return ScopeGuard(std::move(fields));
    }

    [[nodiscard]] static StageGuard stage(std::string stage_name, std::vector<Field> fields = {}) {
        if (!is_enabled(LogLevel::Info)) return StageGuard();
        return StageGuard(std::move(stage_name), std::move(fields));
    }

    [[nodiscard]] static ScopeGuard correlation(
        std::optional<std::string> trace_id = std::nullopt,
        std::optional<std::string> span_id = std::nullopt) {
        if (!is_any_enabled()) return ScopeGuard();
        auto gen_hex = []() {
            static std::atomic<uint64_t> seq{1};
            uint64_t n = seq.fetch_add(1, std::memory_order_relaxed);
            uint64_t t = static_cast<uint64_t>(
                std::chrono::steady_clock::now().time_since_epoch().count());
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%08x%08x",
                          static_cast<unsigned>((t ^ 0x9e3779b9ULL) & 0xffffffffULL),
                          static_cast<unsigned>(n & 0xffffffffULL));
            return std::string(buf);
        };
        return scope({
            {"TraceId", Value(trace_id.has_value() ? *trace_id : gen_hex())},
            {"SpanId", Value(span_id.has_value() ? *span_id : gen_hex())}
        });
    }

    static void metric(const std::string& name, double value,
                       std::optional<std::string> unit = std::nullopt,
                       std::vector<Field> fields = {}) {
        if (!is_enabled(LogLevel::Info)) return;
        fields.emplace_back("MetricName", name);
        fields.emplace_back("MetricValue", value);
        std::ostringstream oss;
        oss << "Metric " << name << "=" << detail::number_text(value);
        if (unit) {
            oss << ' ' << *unit;
            fields.emplace_back("MetricUnit", *unit);
        }
        emit(LogLevel::Info, oss.str(), std::nullopt, std::nullopt, std::nullopt, std::nullopt, {}, std::move(fields));
    }

    static void quantity(const std::string& name, double si_value, const std::string& kind,
                         std::optional<std::string> display_unit = std::nullopt,
                         std::optional<double> standard_uncertainty = std::nullopt,
                         std::vector<Field> fields = {}) {
        if (!is_enabled(LogLevel::Info)) return;
        fields.emplace_back(name, QuantityValue{kind, si_value, display_unit, standard_uncertainty});
        std::ostringstream oss;
        oss << "Quantity " << name << "=" << detail::number_text(si_value) << ' ' << display_unit.value_or("SI");
        if (standard_uncertainty) oss << " +/- " << detail::number_text(*standard_uncertainty);
        oss << " (" << kind << ')';
        emit(LogLevel::Info, oss.str(), std::nullopt, std::nullopt, std::nullopt, std::nullopt, {}, std::move(fields));
    }

    static void measurement(const std::string& name, double si_value, double standard_uncertainty,
                            const std::string& kind, std::optional<std::string> display_unit = std::nullopt,
                            std::vector<Field> fields = {}) {
        quantity(name, si_value, kind, std::move(display_unit), standard_uncertainty, std::move(fields));
    }

    static void trace(const std::string& msg, std::vector<Field> fields = {},
                      std::source_location loc = std::source_location::current()) {
        emit_with_caller(LogLevel::Trace, msg, std::nullopt, std::nullopt, std::move(fields), loc);
    }
    static void debug(const std::string& msg, std::vector<Field> fields = {},
                      std::source_location loc = std::source_location::current()) {
        emit_with_caller(LogLevel::Debug, msg, std::nullopt, std::nullopt, std::move(fields), loc);
    }
    static void info(const std::string& msg, std::vector<Field> fields = {},
                     std::source_location loc = std::source_location::current()) {
        emit_with_caller(LogLevel::Info, msg, std::nullopt, std::nullopt, std::move(fields), loc);
    }
    static void success(const std::string& msg, std::vector<Field> fields = {},
                        std::source_location loc = std::source_location::current()) {
        fields.emplace_back("LogSubLevel", std::string("Success"));
        emit_with_caller(LogLevel::Info, msg, std::nullopt, std::nullopt, std::move(fields), loc);
    }
    static void warn(const std::string& msg, std::vector<Field> fields = {},
                     std::source_location loc = std::source_location::current()) {
        emit_with_caller(LogLevel::Warn, msg, std::nullopt, std::nullopt, std::move(fields), loc);
    }
    static void error(const std::string& msg, std::optional<std::string> ex = std::nullopt,
                      std::vector<Field> fields = {},
                      std::source_location loc = std::source_location::current()) {
        emit_with_caller(LogLevel::Error, msg, std::move(ex), std::nullopt, std::move(fields), loc);
    }
    static void fatal(const std::string& msg, std::optional<std::string> ex = std::nullopt,
                      std::vector<Field> fields = {},
                      std::source_location loc = std::source_location::current()) {
        emit_with_caller(LogLevel::Fatal, msg, std::move(ex), std::nullopt, std::move(fields), loc);
    }

    static void log_template(LogLevel level, const std::string& tmpl, std::vector<Field> fields = {},
                             std::source_location loc = std::source_location::current()) {
        if (!is_enabled(level)) return;
        emit_with_caller(level, tmpl, std::nullopt, std::nullopt, std::move(fields), loc, true);
    }

    static bool apply_remote_filter_json(const std::string& json_body) {
        auto extract_json_string = [&](const char* key) -> std::optional<std::string> {
            std::string pattern = std::string("\"") + key + "\"";
            auto pos = json_body.find(pattern);
            if (pos == std::string::npos) return std::nullopt;
            pos += pattern.size();
            while (pos < json_body.size() && (json_body[pos] == ' ' || json_body[pos] == '\t' || json_body[pos] == '\r' || json_body[pos] == '\n' || json_body[pos] == ':')) ++pos;
            if (pos >= json_body.size() || json_body[pos] != '"') return std::nullopt;
            ++pos;
            std::string out;
            while (pos < json_body.size()) {
                char c = json_body[pos++];
                if (c == '\\' && pos < json_body.size()) {
                    char esc = json_body[pos++];
                    if (esc == 'n') out.push_back('\n');
                    else if (esc == 'r') out.push_back('\r');
                    else if (esc == 't') out.push_back('\t');
                    else out.push_back(esc);
                } else if (c == '"') {
                    return out;
                } else {
                    out.push_back(c);
                }
            }
            return std::nullopt;
        };
        if (auto spec = extract_json_string("effectiveFilterSpec")) {
            set_filter_spec(*spec);
            return true;
        }
        if (auto spec = extract_json_string("defaultFilterSpec")) {
            set_filter_spec(*spec);
            return true;
        }
        if (auto spec = extract_json_string("filterSpec")) {
            set_filter_spec(*spec);
            return true;
        }
        return false;
    }

    template <typename Fn>
    static auto catch_call(Fn&& fn,
                           const std::string& context_msg = "Unhandled exception caught",
                           bool reraise = false,
                           std::vector<Field> fields = {},
                           std::source_location loc = std::source_location::current())
        -> std::conditional_t<std::is_void_v<std::invoke_result_t<Fn>>, void, std::optional<std::invoke_result_t<Fn>>> {
        using R = std::invoke_result_t<Fn>;
        try {
            if constexpr (std::is_void_v<R>) {
                std::forward<Fn>(fn)();
                return;
            } else {
                return std::optional<R>(std::forward<Fn>(fn)());
            }
        } catch (const std::exception& ex) {
            emit_with_caller(LogLevel::Error, context_msg, std::string(ex.what()), std::nullopt, std::move(fields), loc);
            if (reraise) throw;
            if constexpr (!std::is_void_v<R>) return std::nullopt;
        } catch (...) {
            emit_with_caller(LogLevel::Error, context_msg, std::string("unknown exception"), std::nullopt, std::move(fields), loc);
            if (reraise) throw;
            if constexpr (!std::is_void_v<R>) return std::nullopt;
        }
    }

    template <typename Fn, typename T>
    static T catch_or(Fn&& fn,
                      T fallback,
                      const std::string& context_msg = "Unhandled exception caught",
                      std::vector<Field> fields = {},
                      std::source_location loc = std::source_location::current()) {
        auto res = catch_call(std::forward<Fn>(fn), context_msg, false, std::move(fields), loc);
        if (res.has_value()) return *res;
        return fallback;
    }

    static void screenshot(const std::string& msg, const std::string& image_path,
                           std::optional<std::string> label = std::nullopt, std::vector<Field> fields = {}) {
        Artifact art{"screenshot", image_path, label.value_or("Screenshot"), detail::infer_mime("screenshot", image_path)};
        emit(LogLevel::Info, msg, std::nullopt, std::nullopt, std::nullopt, std::nullopt, {std::move(art)}, std::move(fields));
    }

    static void playwright_trace(const std::string& msg, const std::string& trace_zip_path,
                                 std::optional<std::string> label = std::nullopt, std::vector<Field> fields = {}) {
        Artifact art{"playwright_trace", trace_zip_path, label.value_or("Playwright Trace"), "application/zip"};
        emit(LogLevel::Info, msg, std::nullopt, std::nullopt, std::nullopt, std::nullopt, {std::move(art)}, std::move(fields));
    }

    static void artifact(const std::string& msg, std::string kind, std::string path,
                         std::optional<std::string> label = std::nullopt, std::vector<Field> fields = {}) {
        auto mime = detail::infer_mime(kind, path);
        Artifact art{std::move(kind), std::move(path), std::move(label), std::move(mime)};
        emit(LogLevel::Info, msg, std::nullopt, std::nullopt, std::nullopt, std::nullopt, {std::move(art)}, std::move(fields));
    }

    static bool flush(std::chrono::milliseconds timeout = std::chrono::milliseconds(5000)) {
        auto& st = detail::global_state();
        std::shared_ptr<detail::Dispatcher> dispatcher;
        {
            std::lock_guard<std::mutex> lk(st.mu);
            if (st.dispatcher && st.dispatcher->on_writer()) return false;
            dispatcher = st.dispatcher;
        }
        return !dispatcher || dispatcher->flush(timeout); // Without the lock, because a sink may be logging
    }

    static void shutdown() {
        auto& st = detail::global_state();
        std::shared_ptr<detail::Dispatcher> old;
        {
            std::lock_guard<std::mutex> lk(st.mu);
            old = std::move(st.dispatcher);
            detail::recompute_effective_min_level(st);
        }
        detail::retire(std::move(old));
    }

    static void emit(LogLevel level,
                     std::string message,
                     std::optional<std::string> exception,
                     std::optional<std::string> logger,
                     std::optional<std::string> stage,
                     std::optional<double> elapsed_ms,
                     std::vector<Artifact> artifacts,
                     std::vector<Field> fields,
                     uint64_t thread_id = 0,   // 0: this thread's
                     bool is_template = false, // The message has the names of fields in braces
                     std::optional<std::chrono::system_clock::time_point> time = std::nullopt) { // None: now
        if (!is_enabled(level)) return;
        // Before anything that may take time, such as waiting for a lock
        if (!time) time = std::chrono::system_clock::now();
        auto& st = detail::global_state();
        detail::PendingRecord pending;
        std::shared_ptr<const detail::RecordContext> context;
        std::vector<detail::SinkEntry> sinks;
        std::vector<detail::PatcherEntry> patchers;
        bool has_dispatcher = false;
        bool level_pass = false;
        bool bt_enabled = false;
        bool dump_after = false;
        size_t bt_capacity = 0;

        {
            std::unique_lock<std::mutex> lk(st.mu);
            if (!st.config.enabled) return;
            if (st.sinks.empty() && !st.dispatcher && !st.backtrace_enabled) return;

            const std::string& resolved_logger = logger ? *logger : st.config.application;
            if (detail::is_module_disabled(st, resolved_logger)) return;

            level_pass = detail::module_level_allows(st, level, resolved_logger);
            bt_enabled = st.backtrace_enabled;
            bt_capacity = st.backtrace_capacity;
            if (!level_pass && (!bt_enabled || (st.backtrace_max_level && level > *st.backtrace_max_level))) return;
            dump_after = st.backtrace_max_level.has_value();
            if (level_pass && level != LogLevel::Fatal && !detail::sample_allow_locked(st, level, resolved_logger, message)) {
                return;
            }

            // Only what the caller alone can give: the time, copies of the arguments, and the fields of its open scopes
            pending.time = *time;
            pending.level = level;
            pending.thread_id = thread_id != 0 ? thread_id : detail::current_thread_id();
            pending.message = std::move(message);
            pending.exception = std::move(exception);
            pending.logger = std::move(logger);
            pending.stage = std::move(stage);
            pending.elapsed_ms = elapsed_ms;
            pending.artifacts = std::move(artifacts);
            if (is_template) pending.template_fields = fields.size();
            for (const auto& frame : detail::thread_scope_stack()) {
                pending.fields.insert(pending.fields.end(), frame.begin(), frame.end());
            }
            if (pending.fields.empty()) {
                pending.fields = std::move(fields);
            } else {
                pending.fields.insert(pending.fields.end(), std::make_move_iterator(fields.begin()), std::make_move_iterator(fields.end()));
            }

            const bool needed_here = std::any_of(st.sinks.begin(), st.sinks.end(), [&](const auto& sink) {
                return level >= sink.min_level && (sink.thread == SinkThread::Caller || !st.dispatcher);
            });
            if (!needed_here && st.patchers.empty() && !bt_enabled) {
                hand_over(lk, std::move(pending), level >= LogLevel::Error);
                return;
            }
            context = st.context();
            sinks = st.sinks;
            patchers = st.patchers;
            has_dispatcher = (st.dispatcher != nullptr);
        }

        // Patchers and the sinks of the caller's thread need the whole record now.
        LogRecord rec = detail::complete_record(std::move(pending), *context);
        for (const auto& p : patchers) {
            p.fn(rec);
        }
        detail::redact_record_if_enabled(rec, context->config);

        std::deque<LogRecord> backtrace_dump;
        if (bt_enabled) {
            std::lock_guard<std::mutex> lk(st.mu);
            if (!level_pass) {
                if (st.backtrace_enabled && st.backtrace_capacity > 0) {
                    if (st.backtrace_ring.size() >= st.backtrace_capacity) {
                        st.backtrace_ring.pop_front();
                    }
                    st.backtrace_ring.push_back(std::move(rec));
                }
                return;
            }
            if (level >= LogLevel::Error && st.backtrace_auto_dump) {
                if (!st.backtrace_ring.empty()) {
                    backtrace_dump = std::move(st.backtrace_ring);
                    st.backtrace_ring.clear();
                }
            } else if (bt_capacity > 0 && st.backtrace_enabled && !dump_after) {
                if (st.backtrace_ring.size() >= st.backtrace_capacity) {
                    st.backtrace_ring.pop_front();
                }
                st.backtrace_ring.push_back(rec);
            }
        }

        if (dump_after) deliver_record(std::move(rec), sinks, has_dispatcher);
        for (auto& b_rec : backtrace_dump) {
            b_rec.properties["Backtrace"] = Value(true);
            deliver_record(std::move(b_rec), sinks, has_dispatcher);
        }
        if (!dump_after) deliver_record(std::move(rec), sinks, has_dispatcher);
    }

    // For a program that completes its records itself: hands one to the sinks on LogForge's thread and to the outputs as it
    // is, without level, sampling, patchers, redaction and the sinks of the caller's thread.
    static void write_record(LogRecord record) {
        auto& st = detail::global_state();
        std::unique_lock<std::mutex> lk(st.mu);
        if (!st.dispatcher) return;
        const bool urgent = record.level >= LogLevel::Error;
        detail::PendingRecord pending;
        pending.ready = std::make_unique<LogRecord>(std::move(record));
        hand_over(lk, std::move(pending), urgent);
    }

    // For the child of a fork(), which has no writer thread: starts a new one. What waited belongs to the parent,
    // which writes it. No other thread may have been inside LogForge except in log calls that had already returned.
    static void after_fork_in_child() {
        auto& st = detail::global_state();
        new (&st.mu) std::mutex; // The parent's writer or another thread may have held it
        new std::shared_ptr<detail::Dispatcher>(std::move(st.dispatcher)); // Never destroyed: its thread isn't here
        st.dispatcher.reset();
        detail::current_thread_id() = 0;
        std::lock_guard<std::mutex> lk(st.mu);
        if (st.needs_dispatcher()) st.dispatcher = std::make_shared<detail::Dispatcher>(st.config);
        detail::recompute_effective_min_level(st);
    }

private:
    template <typename Match>
    static bool remove_sinks_if(Match match) {
        auto& st = detail::global_state();
        std::vector<detail::SinkEntry> removed;
        std::shared_ptr<detail::Dispatcher> dispatcher;
        {
            std::lock_guard<std::mutex> lk(st.mu);
            auto it = std::stable_partition(st.sinks.begin(), st.sinks.end(), [&](const auto& s) { return !match(s); });
            removed.assign(std::make_move_iterator(it), std::make_move_iterator(st.sinks.end()));
            if (removed.empty()) return false;
            st.sinks.erase(it, st.sinks.end());
            st.context_changed();
            detail::recompute_effective_min_level(st);
            if (st.dispatcher && !st.dispatcher->on_writer()) dispatcher = st.dispatcher;
        }
        if (dispatcher) dispatcher->flush(std::chrono::milliseconds(5000));
        for (auto& sink : removed) sink.gate->close();
        return true;
    }

    static void emit_with_caller(LogLevel level,
                                 const std::string& message,
                                 std::optional<std::string> exception,
                                 std::optional<std::string> logger,
                                 std::vector<Field> fields,
                                 const std::source_location& loc,
                                 bool is_template = false) {
        if (!is_enabled(level)) return;
        const auto time = std::chrono::system_clock::now(); // First, so that nothing here makes it late
        bool want_caller = false;
        {
            auto& st = detail::global_state();
            std::lock_guard<std::mutex> lk(st.mu);
            want_caller = st.config.include_caller;
        }
        if (want_caller) {
            fields.emplace_back("SourceFile", std::string(loc.file_name()));
            fields.emplace_back("SourceLine", static_cast<int64_t>(loc.line()));
            fields.emplace_back("SourceFunction", std::string(loc.function_name()));
        }
        emit(level, message, std::move(exception), std::move(logger), std::nullopt, std::nullopt, {}, std::move(fields), 0, is_template, time);
    }

    static void hand_over(std::unique_lock<std::mutex>& lk, detail::PendingRecord pending, bool urgent) {
        auto& st = detail::global_state();
        while (st.dispatcher && st.dispatcher->must_wait(pending)) {
            const auto dispatcher = st.dispatcher;
            lk.unlock();
            dispatcher->wait_for_room(pending);
            lk.lock();
        }
        if (st.dispatcher) st.dispatcher->enqueue(std::move(pending), st.context(), urgent);
    }

    static void deliver_record(LogRecord rec,
                               const std::vector<detail::SinkEntry>& sinks,
                               bool has_dispatcher) {
        for (const auto& s : sinks) {
            if (s.thread == SinkThread::Caller || !has_dispatcher) detail::call_sink(s, rec);
        }
        if (has_dispatcher) {
            auto& st = detail::global_state();
            std::unique_lock<std::mutex> lk(st.mu);
            if (st.dispatcher) {
                const bool urgent = rec.level >= LogLevel::Error;
                detail::PendingRecord pending;
                pending.ready = std::make_unique<LogRecord>(std::move(rec));
                hand_over(lk, std::move(pending), urgent);
            }
        }
    }
};

class BoundLogger {
public:
    BoundLogger(std::map<std::string, Value> bound_fields, std::optional<std::string> logger_name)
        : bound_fields_(std::move(bound_fields)), logger_name_(std::move(logger_name)) {}

    BoundLogger bind(std::vector<Field> extra, std::optional<std::string> logger_override = std::nullopt) const {
        auto merged = bound_fields_;
        for (auto& [k, v] : extra) {
            merged[k] = std::move(v);
        }
        return BoundLogger(std::move(merged), logger_override ? logger_override : logger_name_);
    }

    BoundLogger with_logger(std::string logger_name) const {
        return BoundLogger(bound_fields_, std::move(logger_name));
    }

    BoundLogger with_caller(std::source_location loc = std::source_location::current()) const {
        return bind({
            {"SourceFile", std::string(loc.file_name())},
            {"SourceLine", static_cast<int64_t>(loc.line())},
            {"SourceFunction", std::string(loc.function_name())}
        });
    }

    void trace(const std::string& msg, std::vector<Field> fields = {}) const { emit_bound(LogLevel::Trace, msg, std::nullopt, std::move(fields)); }
    void debug(const std::string& msg, std::vector<Field> fields = {}) const { emit_bound(LogLevel::Debug, msg, std::nullopt, std::move(fields)); }
    void info(const std::string& msg, std::vector<Field> fields = {}) const { emit_bound(LogLevel::Info, msg, std::nullopt, std::move(fields)); }
    void success(const std::string& msg, std::vector<Field> fields = {}) const {
        fields.emplace_back("LogSubLevel", std::string("Success"));
        emit_bound(LogLevel::Info, msg, std::nullopt, std::move(fields));
    }
    void warn(const std::string& msg, std::vector<Field> fields = {}) const { emit_bound(LogLevel::Warn, msg, std::nullopt, std::move(fields)); }
    void error(const std::string& msg, std::optional<std::string> ex = std::nullopt, std::vector<Field> fields = {}) const {
        emit_bound(LogLevel::Error, msg, std::move(ex), std::move(fields));
    }
    void fatal(const std::string& msg, std::optional<std::string> ex = std::nullopt, std::vector<Field> fields = {}) const {
        emit_bound(LogLevel::Fatal, msg, std::move(ex), std::move(fields));
    }

    [[nodiscard]] StageGuard stage(std::string stage_name, std::vector<Field> fields = {}) const {
        if (!Log::is_enabled(LogLevel::Info)) return StageGuard();
        return StageGuard(std::move(stage_name), merge_fields(std::move(fields)), logger_name_);
    }

    template <typename Fn>
    auto catch_call(Fn&& fn, const std::string& context_msg = "Unhandled exception caught", bool reraise = false) const
        -> std::conditional_t<std::is_void_v<std::invoke_result_t<Fn>>, void, std::optional<std::invoke_result_t<Fn>>> {
        using R = std::invoke_result_t<Fn>;
        try {
            if constexpr (std::is_void_v<R>) {
                std::forward<Fn>(fn)();
                return;
            } else {
                return std::optional<R>(std::forward<Fn>(fn)());
            }
        } catch (const std::exception& ex) {
            emit_bound(LogLevel::Error, context_msg, std::string(ex.what()), {});
            if (reraise) throw;
            if constexpr (!std::is_void_v<R>) return std::nullopt;
        } catch (...) {
            emit_bound(LogLevel::Error, context_msg, std::string("unknown exception"), {});
            if (reraise) throw;
            if constexpr (!std::is_void_v<R>) return std::nullopt;
        }
    }

private:
    std::vector<Field> merge_fields(std::vector<Field> extra) const {
        std::vector<Field> merged;
        merged.reserve(bound_fields_.size() + extra.size());
        for (const auto& [k, v] : bound_fields_) merged.emplace_back(k, v);
        for (auto& kv : extra) merged.push_back(std::move(kv));
        return merged;
    }

    void emit_bound(LogLevel lvl, const std::string& msg, std::optional<std::string> ex, std::vector<Field> extra) const {
        if (!Log::is_enabled(lvl)) return;
        Log::emit(lvl, msg, std::move(ex), logger_name_, std::nullopt, std::nullopt, {}, merge_fields(std::move(extra)));
    }

    std::map<std::string, Value> bound_fields_;
    std::optional<std::string> logger_name_;
};

inline BoundLogger Log::bind(std::vector<Field> fields, std::optional<std::string> logger_name) {
    std::map<std::string, Value> m;
    for (auto& [k, v] : fields) m[k] = std::move(v);
    return BoundLogger(std::move(m), std::move(logger_name));
}

inline BoundLogger Log::with_logger(std::string logger_name) {
    return BoundLogger({}, std::move(logger_name));
}

inline BoundLogger Log::with_caller(std::source_location loc) {
    return bind({
        {"SourceFile", std::string(loc.file_name())},
        {"SourceLine", static_cast<int64_t>(loc.line())},
        {"SourceFunction", std::string(loc.function_name())}
    });
}

inline StageGuard::~StageGuard() {
    if (!state_ || state_->finished) return;
    state_->finished = true;
    auto end = std::chrono::steady_clock::now();
    double elapsed = std::chrono::duration<double, std::milli>(end - state_->start).count();
    std::ostringstream oss;
    if (state_->failure) {
        oss << "Stage '" << state_->stage_name << "' failed after " << std::fixed << std::setprecision(1) << elapsed << "ms: " << *state_->failure;
        Log::emit(LogLevel::Error, oss.str(), state_->failure, state_->logger_name, state_->stage_name, elapsed, std::move(state_->artifacts), std::move(state_->fields));
    } else {
        oss << "Stage '" << state_->stage_name << "' completed in " << std::fixed << std::setprecision(1) << elapsed << "ms";
        Log::emit(LogLevel::Info, oss.str(), std::nullopt, state_->logger_name, state_->stage_name, elapsed, std::move(state_->artifacts), std::move(state_->fields));
    }
}

} // namespace logforge

#ifdef LOGFORGE_DISABLED
#define LOGFORGE_TRACE(msg, ...) ((void)0)
#define LOGFORGE_DEBUG(msg, ...) ((void)0)
#define LOGFORGE_INFO(msg, ...)  ((void)0)
#define LOGFORGE_SUCCESS(msg, ...) ((void)0)
#define LOGFORGE_WARN(msg, ...)  ((void)0)
#define LOGFORGE_ERROR(msg, ex, ...) ((void)0)
#define LOGFORGE_EVERY_N(lvl, n, msg, ...) ((void)0)
#define LOGFORGE_FIRST_N(lvl, n, msg, ...) ((void)0)
#define LOGFORGE_CATCH(stmt) do { try { stmt; } catch (...) {} } while (0)
#else
#define LOGFORGE_TRACE(msg, ...) \
    do { if (::logforge::Log::is_enabled(::logforge::LogLevel::Trace)) [[unlikely]] { \
        ::logforge::Log::trace((msg), {{"SourceFile", std::string(__FILE__)}, {"SourceLine", int64_t(__LINE__)}, ##__VA_ARGS__}); \
    } } while (0)
#define LOGFORGE_DEBUG(msg, ...) \
    do { if (::logforge::Log::is_enabled(::logforge::LogLevel::Debug)) [[unlikely]] { \
        ::logforge::Log::debug((msg), {{"SourceFile", std::string(__FILE__)}, {"SourceLine", int64_t(__LINE__)}, ##__VA_ARGS__}); \
    } } while (0)
#define LOGFORGE_INFO(msg, ...) \
    do { if (::logforge::Log::is_enabled(::logforge::LogLevel::Info)) [[unlikely]] { \
        ::logforge::Log::info((msg), {{"SourceFile", std::string(__FILE__)}, {"SourceLine", int64_t(__LINE__)}, ##__VA_ARGS__}); \
    } } while (0)
#define LOGFORGE_SUCCESS(msg, ...) \
    do { if (::logforge::Log::is_enabled(::logforge::LogLevel::Info)) [[unlikely]] { \
        ::logforge::Log::success((msg), {{"SourceFile", std::string(__FILE__)}, {"SourceLine", int64_t(__LINE__)}, ##__VA_ARGS__}); \
    } } while (0)
#define LOGFORGE_WARN(msg, ...) \
    do { if (::logforge::Log::is_enabled(::logforge::LogLevel::Warn)) [[unlikely]] { \
        ::logforge::Log::warn((msg), {{"SourceFile", std::string(__FILE__)}, {"SourceLine", int64_t(__LINE__)}, ##__VA_ARGS__}); \
    } } while (0)
#define LOGFORGE_ERROR(msg, ex, ...) \
    do { if (::logforge::Log::is_enabled(::logforge::LogLevel::Error)) [[unlikely]] { \
        ::logforge::Log::error((msg), (ex), {{"SourceFile", std::string(__FILE__)}, {"SourceLine", int64_t(__LINE__)}, ##__VA_ARGS__}); \
    } } while (0)
#define LOGFORGE_EVERY_N(lvl, n, msg, ...) \
    do { \
        if (::logforge::Log::is_enabled((lvl))) [[unlikely]] { \
            static ::std::atomic<size_t> _lf_every_cnt{0}; \
            size_t _lf_step = (n) > 0 ? static_cast<size_t>(n) : 1; \
            size_t _lf_cur = _lf_every_cnt.fetch_add(1, ::std::memory_order_relaxed); \
            if ((_lf_cur % _lf_step) == 0) { \
                ::logforge::Log::emit((lvl), (msg), ::std::nullopt, ::std::nullopt, ::std::nullopt, ::std::nullopt, {}, {{"SourceFile", std::string(__FILE__)}, {"SourceLine", int64_t(__LINE__)}, ##__VA_ARGS__}); \
            } \
        } \
    } while (0)
#define LOGFORGE_FIRST_N(lvl, n, msg, ...) \
    do { \
        if (::logforge::Log::is_enabled((lvl))) [[unlikely]] { \
            static ::std::atomic<size_t> _lf_first_cnt{0}; \
            size_t _lf_cur = _lf_first_cnt.fetch_add(1, ::std::memory_order_relaxed); \
            if (_lf_cur < static_cast<size_t>(n)) { \
                ::logforge::Log::emit((lvl), (msg), ::std::nullopt, ::std::nullopt, ::std::nullopt, ::std::nullopt, {}, {{"SourceFile", std::string(__FILE__)}, {"SourceLine", int64_t(__LINE__)}, ##__VA_ARGS__}); \
            } \
        } \
    } while (0)
#define LOGFORGE_CATCH(stmt) \
    do { \
        try { stmt; } \
        catch (const ::std::exception& _lf_ex) { \
            ::logforge::Log::error("Unhandled exception caught", ::std::string(_lf_ex.what()), {{"SourceFile", std::string(__FILE__)}, {"SourceLine", int64_t(__LINE__)}}); \
        } catch (...) { \
            ::logforge::Log::error("Unhandled unknown exception caught", ::std::string("unknown exception"), {{"SourceFile", std::string(__FILE__)}, {"SourceLine", int64_t(__LINE__)}}); \
        } \
    } while (0)
#endif
