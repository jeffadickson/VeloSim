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
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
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
#include <mutex>
#include <optional>
#include <source_location>
#include <sstream>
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

using Value = std::variant<std::monostate, bool, int64_t, double, std::string, QuantityValue>;
using Field = std::pair<std::string, Value>;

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
};

enum class RedactionMode {
    Erase = 0,
    Mask = 1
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
    // The queue takes memory only for what waits in it. It is full at the first of these two limits.
    size_t queue_capacity = 1024 * 1024;
    uint64_t queue_max_bytes = 256ULL * 1024ULL * 1024ULL;
    WhenFull when_full = WhenFull::DropOldest;
    size_t file_buffer_bytes = 64 * 1024;
    uint32_t flush_interval_ms = 250;
    WriterPriority writer_priority = WriterPriority::Lowest;
    std::optional<std::string> filter_spec;
    bool include_caller = false;
    bool redact_enabled = true;
    RedactionMode redact_mode = RedactionMode::Erase;
    bool deferred_async = false; // Without effect: the writer thread always does all the formatting
    std::vector<std::string> redact_keys = {
        "password", "passwd", "secret", "token", "api_key",
        "apikey", "authorization", "cookie", "credit_card", "ssn"
    };
    size_t sampling_initial = 0;
    size_t sampling_thereafter = 0;
};

namespace detail {

#ifdef _WIN32
struct WsaInit {
    WsaInit() {
        WSADATA wsa{};
        WSAStartup(MAKEWORD(2, 2), &wsa);
    }
    ~WsaInit() { WSACleanup(); }
};
inline void ensure_wsa() {
    static WsaInit init;
    (void)init;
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

inline std::string iso_utc(std::chrono::system_clock::time_point when) {
    using namespace std::chrono;
    const auto ms = duration_cast<milliseconds>(when.time_since_epoch()) % 1000;
    const std::time_t tt = system_clock::to_time_t(when);
    std::tm tm_utc{};
#ifdef _WIN32
    gmtime_s(&tm_utc, &tt);
#else
    gmtime_r(&tt, &tm_utc);
#endif
    char text[40];
    const size_t length = std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%S", &tm_utc);
    std::snprintf(text + length, sizeof(text) - length, ".%03dZ", static_cast<int>(ms.count()));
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
        std::visit([&](const auto& v) {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, std::monostate>) {
                out += "null";
            } else if constexpr (std::is_same_v<T, bool>) {
                out += (v ? "true" : "false");
            } else if constexpr (std::is_same_v<T, int64_t>) {
                out += std::to_string(v);
            } else if constexpr (std::is_same_v<T, double>) {
                if (std::isfinite(v)) {
                    std::ostringstream oss;
                    oss << v;
                    out += oss.str();
                } else {
                    out += "null";
                }
            } else if constexpr (std::is_same_v<T, std::string>) {
                append_json_string(out, v);
            } else if constexpr (std::is_same_v<T, QuantityValue>) {
                out += "{\"version\":1,";
                append_json_string(out, "kind");
                out.push_back(':');
                append_json_string(out, v.kind);
                if (std::isfinite(v.si_value)) {
                    std::ostringstream oss;
                    oss << v.si_value;
                    out += ",\"siValue\":" + oss.str();
                } else {
                    out += ",\"siValue\":null";
                }
                if (v.display_unit) {
                    out.push_back(',');
                    append_json_string(out, "displayUnit");
                    out.push_back(':');
                    append_json_string(out, *v.display_unit);
                }
                if (v.standard_uncertainty) {
                    if (std::isfinite(*v.standard_uncertainty)) {
                        std::ostringstream uoss;
                        uoss << *v.standard_uncertainty;
                        out += ",\"standardUncertainty\":" + uoss.str();
                    } else {
                        out += ",\"standardUncertainty\":null";
                    }
                }
                out.push_back('}');
            }
        }, val);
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

// Keeps a removed sink from being called again. A sink may remove itself, so its own thread can lock it twice.
struct SinkGate {
    std::recursive_mutex mu;
    bool removed = false;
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
    std::lock_guard<std::recursive_mutex> lk(sink.gate->mu);
    if (sink.gate->removed || (sink.filter && !sink.filter(rec))) return;
    sink.fn(rec);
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
    std::optional<std::string> exception;
    std::optional<std::string> logger;
    std::optional<std::string> stage;
    std::optional<double> elapsed_ms;
    std::vector<Artifact> artifacts;
    std::vector<Field> fields; // Those of open scopes first; a later one wins
    std::unique_ptr<LogRecord> ready; // Set, and everything else unused, if a sink or patcher needed the whole record

    size_t bytes() const noexcept {
        size_t sum = sizeof(*this) + message.capacity() + fields.capacity() * sizeof(Field) + artifacts.capacity() * sizeof(Artifact);
        if (exception) sum += exception->capacity();
        for (const auto& [name, value] : fields) {
            if (const auto* text = std::get_if<std::string>(&value)) sum += text->capacity();
        }
        if (ready) {
            sum += sizeof(LogRecord) + ready->message.capacity() + ready->properties.size() * (sizeof(Field) + 48);
            if (ready->exception) sum += ready->exception->capacity();
            for (const auto& [name, value] : ready->properties) {
                if (const auto* text = std::get_if<std::string>(&value)) sum += text->capacity();
            }
        }
        return sum;
    }
};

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
    if (k == "trace") return LogLevel::Trace;
    if (k == "debug") return LogLevel::Debug;
    if (k == "info" || k == "success") return LogLevel::Info;
    if (k == "warn" || k == "warning") return LogLevel::Warn;
    if (k == "error") return LogLevel::Error;
    if (k == "fatal") return LogLevel::Fatal;
    if (k == "off") return LogLevel::Off;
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
                if (auto lvl = parse_level_str(trimmed)) {
                    rules.push_back(FilterRule{"", *lvl});
                }
            } else {
                auto pfx = trim_ascii(std::string_view(trimmed).substr(0, eq));
                auto rhs = trim_ascii(std::string_view(trimmed).substr(eq + 1));
                if (auto lvl = parse_level_str(rhs)) {
                    rules.push_back(FilterRule{std::move(pfx), *lvl});
                }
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
    if (!l_pat.empty() && l_pat.back() == '*') {
        l_pat.pop_back();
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
            oss << v;
        } else if constexpr (std::is_same_v<T, std::string>) {
            oss << v;
        } else if constexpr (std::is_same_v<T, QuantityValue>) {
            oss << v.si_value << ' ' << v.display_unit.value_or("SI");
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

inline void redact_record_if_enabled(LogRecord& rec, const LogConfig& cfg) {
    if (!cfg.redact_enabled || cfg.redact_keys.empty() || rec.properties.empty()) return;
    std::vector<std::string> lower_keys;
    lower_keys.reserve(cfg.redact_keys.size());
    for (const auto& k : cfg.redact_keys) {
        lower_keys.push_back(lower_ascii(k));
    }
    for (auto& [k, v] : rec.properties) {
        auto lk = lower_ascii(k);
        for (const auto& rk : lower_keys) {
            if (!rk.empty() && lk == rk) {
                if (cfg.redact_mode == RedactionMode::Mask) {
                    auto raw = format_value_inline(v);
                    std::string masked = raw.size() <= 4 ? "****" : ("***" + raw.substr(raw.size() - 4));
                    v = Value(std::move(masked));
                } else {
                    v = Value(std::string("[REDACTED]"));
                }
                break;
            }
        }
    }
}

inline LogRecord complete_record(PendingRecord&& pending, const RecordContext& context) {
    const LogConfig& cfg = context.config;
    auto props = context.global_props;
    for (auto& [k, v] : pending.fields) {
        props[std::move(k)] = std::move(v);
    }
    std::optional<std::string> run_id = cfg.run_id;
    if (auto it = props.find("RunId"); it != props.end() && std::holds_alternative<std::string>(it->second)) {
        run_id = std::get<std::string>(it->second);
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
        std::move(pending.artifacts)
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

inline void rotate_and_prune_file(
    const std::string& path_str,
    size_t retention,
    bool compress_gz = false,
    uint32_t max_age_days = 0,
    uint64_t max_total_bytes = 0,
    uint64_t active_bytes = 0) {
    static std::atomic<uint64_t> rot_seq{1};
    std::error_code ec;
    auto p = std::filesystem::path(path_str);
    auto parent = p.has_parent_path() ? p.parent_path() : std::filesystem::path(".");
    auto fname = p.filename().string();
    uint64_t seq = rot_seq.fetch_add(1, std::memory_order_relaxed);
    auto bak = parent / (fname + "." + std::to_string(seq) + ".bak");
    while (std::filesystem::exists(bak, ec)) {
        seq = rot_seq.fetch_add(1, std::memory_order_relaxed);
        bak = parent / (fname + "." + std::to_string(seq) + ".bak");
    }
    std::filesystem::rename(p, bak, ec);
    if (!ec && compress_gz) {
        std::ifstream src(bak, std::ios::binary);
        if (src) {
            std::vector<uint8_t> raw((std::istreambuf_iterator<char>(src)), std::istreambuf_iterator<char>());
            src.close();
            auto gz = gzip_compress_bytes(raw);
            auto gz_path = std::filesystem::path(bak.string() + ".gz");
            std::ofstream dst(gz_path, std::ios::binary | std::ios::trunc);
            if (dst) {
                dst.write(reinterpret_cast<const char*>(gz.data()), static_cast<std::streamsize>(gz.size()));
                dst.close();
                std::filesystem::remove(bak, ec);
            }
        }
    }

    std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> rotated;
    std::string prefix = fname + ".";
    for (const auto& entry : std::filesystem::directory_iterator(parent, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        auto ename = entry.path().filename().string();
        bool is_bak = (ename.size() > 4 && ename.substr(ename.size() - 4) == ".bak");
        bool is_gz = (ename.size() > 7 && ename.substr(ename.size() - 7) == ".bak.gz");
        if (ename.rfind(prefix, 0) == 0 && (is_bak || is_gz)) {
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

class Dispatcher {
public:
    explicit Dispatcher(LogConfig cfg) : cfg_(std::move(cfg)) {
        worker_ = std::thread([this] { run(); });
    }

    ~Dispatcher() { shutdown(); }

    // The caller's part: it hands over its copies and goes on. Waking the writer costs a system call, so a record
    // waits up to 10 ms for others to join it. An urgent record (Error or Fatal) wakes the writer at once.
    void enqueue(PendingRecord record, const std::shared_ptr<const RecordContext>& context, bool urgent = true) {
        const size_t bytes = record.bytes();
        std::unique_lock<std::mutex> lk(mu_);
        if (stopping_) return;
        if (is_full(bytes)) {
            if (cfg_.when_full == WhenFull::Wait) {
                // A sink that logs would wait for itself, so its record goes in regardless.
                if (!on_writer()) {
                    urgent_ = true;
                    cv_.notify_one();
                    const Hurry hurry(*this);
                    cv_room_.wait(lk, [&] { return stopping_ || !is_full(bytes); });
                    if (stopping_) return;
                }
            } else {
                while (waiting_ > 0 && is_full(bytes)) drop_oldest();
            }
        }
        if (chunks_.empty() || chunks_.back().records.size() == kChunkRecords || chunks_.back().context != context) {
            chunks_.push_back(spare_.records.capacity() > 0 ? std::move(spare_) : Chunk{});
            spare_ = Chunk{};
            chunks_.back().context = context;
            chunks_.back().records.reserve(kChunkRecords);
        }
        chunks_.back().records.push_back(std::move(record));
        chunks_.back().bytes += bytes;
        ++waiting_;
        waiting_bytes_ += bytes;
        if (urgent) urgent_ = true;
        if (urgent || waiting_ == wake_count()) cv_.notify_one();
    }

    uint64_t dropped_count() const noexcept {
        return dropped_count_.load(std::memory_order_relaxed);
    }

    bool on_writer() const noexcept { return std::this_thread::get_id() == worker_.get_id(); }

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
        return cv_flushed_.wait_for(lk, timeout, [&] {
            return waiting_ == 0 && !in_flight_ && !force_flush_;
        });
    }

    void shutdown() {
        if (!worker_.joinable()) return;
        set_worker_priority(WriterPriority::Normal); // Before the lock, which the writer may be holding
        stop();
        set_worker_priority(WriterPriority::Normal);
        worker_.join();
        if (file_stream_.is_open()) {
            file_stream_.flush();
            file_stream_.close();
        }
        close_socket(tcp_sock_);
        tcp_sock_ = kInvalidSocket;
    }

private:
    static constexpr size_t kChunkRecords = 256;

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

    // Records with the same settings. A whole chunk goes to the writer at once.
    struct Chunk {
        std::shared_ptr<const RecordContext> context;
        std::vector<PendingRecord> records;
        size_t first = 0; // Those before it were dropped
        size_t bytes = 0;
    };

    struct Line {
        std::string json;
        std::string pretty;
    };

    size_t capacity() const noexcept { return std::max<size_t>(64, cfg_.queue_capacity); }

    // Half of the smallest queue at most, so that waiting for company never makes a queue drop records.
    size_t wake_count() const noexcept { return std::min<size_t>(kChunkRecords, capacity() / 2); }

    // One record always has room, however large it is.
    bool is_full(size_t more_bytes) const noexcept {
        return waiting_ >= capacity() || (waiting_ > 0 && waiting_bytes_ + more_bytes > cfg_.queue_max_bytes);
    }

    void drop_oldest() {
        Chunk& chunk = chunks_.front();
        PendingRecord& record = chunk.records[chunk.first++];
        const size_t bytes = record.bytes();
        record = PendingRecord{};
        chunk.bytes -= bytes;
        waiting_bytes_ -= bytes;
        --waiting_;
        dropped_count_.fetch_add(1, std::memory_order_relaxed);
        if (chunk.first == chunk.records.size()) chunks_.pop_front();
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
        if (!cfg_.console_enabled && !cfg_.file_path && !cfg_.tcp_endpoint && !cfg_.udp_endpoint) return line;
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
    }

    void run() {
        {
            // Not if somebody waits already: the new thread may start later than that.
            const std::lock_guard<std::mutex> lk(mu_);
            if (hurries_ == 0 && !stopping_) set_current_thread_priority(cfg_.writer_priority);
        }
        auto flush_iv = std::chrono::milliseconds(std::max<uint32_t>(10, cfg_.flush_interval_ms));
        last_flush_ = std::chrono::steady_clock::now();
        Chunk chunk;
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

            chunk = std::move(chunks_.front());
            chunks_.pop_front();
            const size_t count = chunk.records.size() - chunk.first;
            waiting_ -= count;
            waiting_bytes_ -= chunk.bytes;
            if (waiting_ == 0) urgent_ = false;
            in_flight_ = true;
            lk.unlock();
            cv_room_.notify_all();

            for (size_t i = chunk.first; i < chunk.records.size(); ++i) {
                dispatch(format(chunk.records[i], *chunk.context));
                if (std::chrono::steady_clock::now() - last_flush_ >= flush_iv) flush_file_if_dirty();
            }
            chunk.records.clear();
            chunk.context.reset();
            chunk.first = chunk.bytes = 0;

            lk.lock();
            if (spare_.records.capacity() == 0) spare_ = std::move(chunk);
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

    void dispatch(const Line& item) {
        const std::string& line = item.json;
        if (cfg_.console_enabled) {
            if (cfg_.console_pretty && !item.pretty.empty()) {
                std::cout << item.pretty << '\n';
            } else {
                std::cout << line << '\n';
            }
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
                rotate_and_prune_file(*cfg_.file_path, eff_retention, cfg_.compress_rotated_files, cfg_.max_age_days, eff_max_total, 0);
                current_file_bytes_ = 0;
            }
            if (!file_stream_.is_open()) {
                const std::filesystem::path p(*cfg_.file_path);
                if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
                size_t buf_bytes = std::clamp<size_t>(cfg_.file_buffer_bytes, 4096, 4 * 1024 * 1024);
                if (file_buf_.size() != buf_bytes) {
                    file_buf_.resize(buf_bytes);
                    file_stream_.rdbuf()->pubsetbuf(file_buf_.data(), static_cast<std::streamsize>(file_buf_.size()));
                }
                current_file_bytes_ = std::filesystem::exists(p, ec) ? std::filesystem::file_size(p, ec) : 0;
                file_stream_.open(*cfg_.file_path, std::ios::app | std::ios::binary);
            }
            if (file_stream_) {
                file_stream_.write(line.data(), static_cast<std::streamsize>(line.size()));
                file_stream_.put('\n');
                current_file_bytes_ += static_cast<uint64_t>(line.size() + 1);
                file_dirty_ = true;
            }
        }
        if (cfg_.tcp_endpoint) {
            std::string payload = line + "\n";
            bool delivered = false;
            for (int attempt = 0; attempt < 2; ++attempt) {
                if (tcp_sock_ == kInvalidSocket && tcp_pause_.is_over()) {
                    const auto started_at = ConnectPause::Clock::now();
                    tcp_sock_ = connect_tcp(*cfg_.tcp_endpoint);
                    if (tcp_sock_ == kInvalidSocket) tcp_pause_.attempt_failed(started_at);
                }
                if (tcp_sock_ != kInvalidSocket) {
                    size_t sent = 0;
                    bool ok = true;
                    while (sent < payload.size()) {
                        int n = send(tcp_sock_, payload.data() + sent, static_cast<int>(payload.size() - sent), 0);
                        if (n <= 0) { ok = false; break; }
                        sent += static_cast<size_t>(n);
                    }
                    if (ok) {
                        drain_tcp_spool();
                        delivered = true;
                        break;
                    }
                    close_socket(tcp_sock_);
                    tcp_sock_ = kInvalidSocket;
                }
            }
            if (!delivered) enqueue_tcp_spool(line);
        }
        if (cfg_.udp_endpoint) {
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
    }

    void enqueue_tcp_spool(const std::string& line) {
        if (!cfg_.spool_dir || cfg_.spool_dir->empty()) return;
        std::error_code ec;
        std::filesystem::create_directories(*cfg_.spool_dir, ec);
        auto sp = std::filesystem::path(*cfg_.spool_dir) / "logforge-spool-tcp.ndjson";
        uint64_t max_b = cfg_.max_spool_bytes > 0 ? cfg_.max_spool_bytes : (16ULL * 1024ULL * 1024ULL);
        uint64_t existing = std::filesystem::exists(sp, ec) ? std::filesystem::file_size(sp, ec) : 0;
        if (existing + line.size() + 1 > max_b) return;
        std::ofstream ofs(sp, std::ios::app | std::ios::binary);
        if (ofs) {
            ofs.write(line.data(), static_cast<std::streamsize>(line.size()));
            ofs.put('\n');
        }
    }

    void drain_tcp_spool() {
        if (!cfg_.spool_dir || cfg_.spool_dir->empty() || tcp_sock_ == kInvalidSocket) return;
        std::error_code ec;
        auto sp = std::filesystem::path(*cfg_.spool_dir) / "logforge-spool-tcp.ndjson";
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
        size_t sent_idx = 0;
        for (; sent_idx < lines.size(); ++sent_idx) {
            std::string payload = lines[sent_idx] + "\n";
            size_t sent = 0;
            bool ok = true;
            while (sent < payload.size()) {
                int n = send(tcp_sock_, payload.data() + sent, static_cast<int>(payload.size() - sent), 0);
                if (n <= 0) { ok = false; break; }
                sent += static_cast<size_t>(n);
            }
            if (!ok) break;
        }
        for (size_t k = sent_idx; k < lines.size(); ++k) {
            enqueue_tcp_spool(lines[k]);
        }
    }

    LogConfig cfg_;
    std::mutex mu_;
    std::condition_variable cv_;
    std::condition_variable cv_flushed_;
    std::condition_variable cv_room_;
    std::deque<Chunk> chunks_;
    Chunk spare_; // An empty one with its memory, so that a steady stream of records allocates none
    size_t waiting_ = 0;
    size_t waiting_bytes_ = 0;
    int hurries_ = 0; // Threads that wait for the writer
    bool stopping_ = false;
    bool urgent_ = false;
    bool in_flight_ = false;
    std::thread worker_;
    SocketHandle tcp_sock_ = kInvalidSocket;
    ConnectPause tcp_pause_;
    std::ofstream file_stream_;
    std::vector<char> file_buf_;
    bool file_dirty_ = false;
    bool force_flush_ = false;
    std::chrono::steady_clock::time_point last_flush_{};
    std::atomic<uint64_t> dropped_count_{0};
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
               (config.console_enabled || config.file_path || config.tcp_endpoint || config.udp_endpoint ||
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
    if (!st.config.enabled || (st.sinks.empty() && !st.dispatcher && !st.backtrace_enabled)) {
        effective_min_level().store(static_cast<int>(LogLevel::Off), std::memory_order_relaxed);
    } else if (st.backtrace_enabled || !st.filter_rules.empty()) {
        effective_min_level().store(static_cast<int>(LogLevel::Trace), std::memory_order_relaxed);
    } else {
        effective_min_level().store(static_cast<int>(st.config.minimum_level), std::memory_order_relaxed);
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
    auto& bucket = st.sample_buckets[key];
    if (bucket.second != now_sec) {
        bucket.second = now_sec;
        bucket.count = 0;
    }
    ++bucket.count;
    if (bucket.count <= st.config.sampling_initial) return true;
    if (st.config.sampling_thereafter == 0) return false;
    return ((bucket.count - st.config.sampling_initial - 1) % st.config.sampling_thereafter) == 0;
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
        if (!spec || spec->empty()) {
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
        st.config.filter_spec = spec.empty() ? std::nullopt : std::optional<std::string>(spec);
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
    }

    static void enable_backtrace(size_t capacity = 64) {
        auto& st = detail::global_state();
        std::lock_guard<std::mutex> lk(st.mu);
        st.backtrace_enabled = capacity > 0;
        st.backtrace_capacity = capacity;
        while (st.backtrace_ring.size() > st.backtrace_capacity) {
            st.backtrace_ring.pop_front();
        }
        detail::recompute_effective_min_level(st);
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
        oss << "Metric " << name << "=" << value;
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
        oss << "Quantity " << name << "=" << si_value << ' ' << display_unit.value_or("SI");
        if (standard_uncertainty) oss << " +/- " << *standard_uncertainty;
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
        std::string rendered;
        rendered.reserve(tmpl.size() + 32);
        auto format_val = [](const Value& v) -> std::string {
            return std::visit([](const auto& arg) -> std::string {
                using T = std::decay_t<decltype(arg)>;
                if constexpr (std::is_same_v<T, std::monostate>) return "null";
                else if constexpr (std::is_same_v<T, bool>) return arg ? "true" : "false";
                else if constexpr (std::is_same_v<T, int64_t>) return std::to_string(arg);
                else if constexpr (std::is_same_v<T, double>) {
                    std::ostringstream oss;
                    oss << arg;
                    return oss.str();
                } else if constexpr (std::is_same_v<T, std::string>) return arg;
                else if constexpr (std::is_same_v<T, QuantityValue>) {
                    std::ostringstream oss;
                    oss << arg.si_value << (arg.display_unit ? (" " + *arg.display_unit) : "");
                    return oss.str();
                } else return "";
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
                    for (const auto& [fk, fv] : fields) {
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
        fields.emplace_back("MessageTemplate", Value(tmpl));
        emit_with_caller(level, rendered, std::nullopt, std::nullopt, std::move(fields), loc);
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
                     const std::string& message,
                     std::optional<std::string> exception,
                     std::optional<std::string> logger,
                     std::optional<std::string> stage,
                     std::optional<double> elapsed_ms,
                     std::vector<Artifact> artifacts,
                     std::vector<Field> fields) {
        if (!is_enabled(level)) return;
        auto& st = detail::global_state();
        detail::PendingRecord pending;
        std::shared_ptr<const detail::RecordContext> context;
        std::vector<detail::SinkEntry> sinks;
        std::vector<detail::PatcherEntry> patchers;
        std::deque<LogRecord> backtrace_dump;
        bool has_dispatcher = false;
        bool level_pass = false;
        bool bt_enabled = false;
        size_t bt_capacity = 0;

        {
            std::lock_guard<std::mutex> lk(st.mu);
            if (!st.config.enabled) return;
            if (st.sinks.empty() && !st.dispatcher && !st.backtrace_enabled) return;

            const std::string& resolved_logger = logger ? *logger : st.config.application;
            if (detail::is_module_disabled(st, resolved_logger)) return;

            level_pass = detail::module_level_allows(st, level, resolved_logger);
            bt_enabled = st.backtrace_enabled;
            bt_capacity = st.backtrace_capacity;
            if (!level_pass && !bt_enabled) return;
            if (level_pass && level != LogLevel::Fatal && !detail::sample_allow_locked(st, level, resolved_logger, message)) {
                return;
            }

            // Only what the caller alone can give: the time, copies of the arguments, and the fields of its open scopes
            pending.time = std::chrono::system_clock::now();
            pending.level = level;
            pending.message = message;
            pending.exception = std::move(exception);
            pending.logger = std::move(logger);
            pending.stage = std::move(stage);
            pending.elapsed_ms = elapsed_ms;
            pending.artifacts = std::move(artifacts);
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
                if (st.dispatcher) st.dispatcher->enqueue(std::move(pending), st.context(), level >= LogLevel::Error);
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
            if (static_cast<int>(level) >= static_cast<int>(LogLevel::Error)) {
                if (!st.backtrace_ring.empty()) {
                    backtrace_dump = std::move(st.backtrace_ring);
                    st.backtrace_ring.clear();
                }
            } else if (bt_capacity > 0 && st.backtrace_enabled) {
                if (st.backtrace_ring.size() >= st.backtrace_capacity) {
                    st.backtrace_ring.pop_front();
                }
                st.backtrace_ring.push_back(rec);
            }
        }

        for (auto& b_rec : backtrace_dump) {
            b_rec.properties["Backtrace"] = Value(true);
            deliver_record(std::move(b_rec), sinks, has_dispatcher);
        }
        deliver_record(std::move(rec), sinks, has_dispatcher);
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
        for (auto& sink : removed) {
            std::lock_guard<std::recursive_mutex> lk(sink.gate->mu);
            sink.gate->removed = true;
        }
        return true;
    }

    static void emit_with_caller(LogLevel level,
                                 const std::string& message,
                                 std::optional<std::string> exception,
                                 std::optional<std::string> logger,
                                 std::vector<Field> fields,
                                 const std::source_location& loc) {
        if (!is_enabled(level)) return;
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
        emit(level, message, std::move(exception), std::move(logger), std::nullopt, std::nullopt, {}, std::move(fields));
    }

    static void deliver_record(LogRecord rec,
                               const std::vector<detail::SinkEntry>& sinks,
                               bool has_dispatcher) {
        for (const auto& s : sinks) {
            if (s.thread == SinkThread::Caller || !has_dispatcher) detail::call_sink(s, rec);
        }
        if (has_dispatcher) {
            auto& st = detail::global_state();
            std::lock_guard<std::mutex> lk(st.mu);
            if (st.dispatcher) {
                const bool urgent = rec.level >= LogLevel::Error;
                detail::PendingRecord pending;
                pending.ready = std::make_unique<LogRecord>(std::move(rec));
                st.dispatcher->enqueue(std::move(pending), st.context(), urgent);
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
