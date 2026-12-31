// Standalone experiment. The model runtime never includes this file.
#include "velosim_verilated.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace vsim_rt;
using Call = VTimedCalls::Call;
struct Entry {
    uint64_t at, turn;
    Call call;
    void* self;
    uint8_t touches;
    bool operator<(const Entry& b) const {
        return at < b.at || (at == b.at && turn < b.turn);
    }
};

// Group physical storage by callback. Each bucket caches its earliest
// entry. Only the winning bucket needs a new search on removal. The
// single-bucket control uses the same code but ignores callback identity.
template<bool Split> class Buckets {
    struct Bucket {
        Call key;
        std::vector<Entry> entries;
        size_t first = 0;
        const Entry& head() const { return entries[first]; }
        void add(Entry e) {
            if (!entries.empty() && e < head()) first = entries.size();
            entries.push_back(e);
        }
        Entry pop() {
            const auto e = head();
            entries[first] = entries.back();
            entries.pop_back();
            first = 0;
            for (size_t i = 1; i < entries.size(); ++i)
                if (entries[i] < head()) first = i;
            return e;
        }
    };
    std::vector<Bucket> groups;
    static constexpr size_t none = ~size_t{};
    size_t next = none;
    void consider(size_t i) {
        if (!groups[i].entries.empty() && (next == none || groups[i].head() < groups[next].head()))
            next = i;
    }
public:
    void add(uint64_t at, uint64_t turn, Call fn, void* self, uint8_t touches) {
        size_t i = 0;
        if constexpr (Split) while (i < groups.size() && groups[i].key != fn) ++i;
        if (i == groups.size()) groups.push_back({fn, {}});
        groups[i].add({at, turn, fn, self, touches});
        consider(i);
    }
    bool empty() const { return next == none; }
    uint64_t next_at() const { return groups[next].head().at; }
    void run_first() {
        const auto e = groups[next].pop();
        next = none;
        for (size_t i = 0; i < groups.size(); ++i) consider(i);
        // No bucket reference survives the call. It may add more work.
        auto outer = g_touches.running;
        if (outer | e.touches) {
            g_touches.add(outer);
            g_touches.running = e.touches;
        }
        e.call(e.self);
        if (outer | e.touches) {
            g_touches.add(e.touches);
            g_touches.running = outer;
        }
    }
};

struct Event {
    uint64_t time, turn, id, kind, touches;
    bool operator==(const Event&) const = default;
};
struct Result {
    std::vector<Event> trace;
    uint64_t sum = 0, touches = 0;
    double ns = 0;
};
template<class Queue, bool Trace> struct Run {
    struct Process {
        Run* owner;
        uint64_t id, turn;
        Call fn;
    };
    Queue queue;
    uint64_t now = 0, serial = 0, limit;
    bool ties;
    Result result;

    void schedule(Process& p) {
        p.turn = ++serial;
        const uint64_t delay = ties ? 1 : 1 + ((serial * 17 + p.id * 13) % 31);
        queue.add(now + delay, serial, p.fn, &p, uint8_t(p.id % 3));
    }
    template<size_t K> static void fire(void* self) {
        auto& p = *static_cast<Process*>(self);
        auto& r = *p.owner;
        if constexpr (Trace)
            r.result.trace.push_back({r.now, p.turn, p.id, K, g_touches.running});
        r.result.sum = r.result.sum * 31 + p.id + K * 101 + p.turn + r.now;
        if (r.serial < r.limit) r.schedule(p);
    }
    template<size_t... I> static auto functions(std::index_sequence<I...>) {
        return std::array<Call, sizeof...(I)>{&fire<I>...};
    }
    Result measure(int count, int kinds, bool same, uint64_t events) {
        const auto calls = functions(std::make_index_sequence<16>{});
        std::vector<Process> processes(count);
        ties = same;
        limit = events;
        g_touches = {};
        for (int i = 0; i < count; ++i) {
            processes[i] = {this, uint64_t(i), 0, calls[i % kinds]};
            schedule(processes[i]);
        }
        auto start = std::chrono::steady_clock::now();
        while (!queue.empty()) {
            now = queue.next_at();
            queue.run_first();
        }
        auto elapsed = std::chrono::steady_clock::now() - start;
        result.ns = std::chrono::duration<double, std::nano>(elapsed).count() / events;
        result.touches = g_touches.count;
        return std::move(result);
    }
};
template<bool Trace> Result run(int version, int n, int k, bool ties) {
    const auto events = Trace ? 16384 : 200000;
    if (version == 0) return Run<VTimedCalls, Trace>{}.measure(n, k, ties, events);
    if (version == 1) return Run<Buckets<false>, Trace>{}.measure(n, k, ties, events);
    return Run<Buckets<true>, Trace>{}.measure(n, k, ties, events);
}

// A trace records what was added and what actually ran. Recreate the same
// insertion pattern without executing RTL or timing any file operations.
struct Op {
    char action;
    uint64_t at, turn;
    unsigned kind, touches;
};
struct Fired {
    const Op* op;
    unsigned kind, touches;
};
Fired fired;
template<size_t Kind> void record_call(void* self) {
    fired = {static_cast<const Op*>(self), Kind, g_touches.running};
}
template<size_t... I> auto callbacks(std::index_sequence<I...>) {
    return std::array<Call, sizeof...(I)>{&record_call<I>...};
}
const auto calls = callbacks(std::make_index_sequence<256>{});

struct Capture {
    std::vector<Op> ops;
    size_t dispatched = 0, peak = 0, kinds = 0, ties = 0;
    explicit Capture(const char* path) {
        std::ifstream input(path);
        if (!input) throw std::runtime_error("cannot open trace");
        size_t pending = 0;
        uint64_t last_at = 0, last_turn = 0;
        Op op{};
        while (input >> op.action) {
            if (!(input >> op.at >> op.turn >> op.kind >> op.touches) ||
                op.kind >= calls.size() || op.touches > 255 || op.at == ~uint64_t{})
                throw std::runtime_error("invalid or unsupported trace entry");
            if (op.action == '+') {
                if (!ops.empty() && op.turn <= last_turn) throw std::runtime_error("non-increasing turn");
                last_turn = op.turn;
                peak = std::max(peak, ++pending);
                kinds = std::max(kinds, size_t(op.kind + 1));
            } else if (op.action == '-' && pending) {
                if (dispatched && last_at == op.at) ++ties;
                last_at = op.at;
                ++dispatched;
                --pending;
            } else throw std::runtime_error("invalid operation");
            ops.push_back(op);
        }
        if (!input.eof() || !dispatched) throw std::runtime_error("empty or unreadable trace");
        // Pending clocks at $finish or at the capture limit must not be drained.
    }
};

template<class Queue, bool Verify> Result replay(Capture& trace, size_t repeats) {
    Result r;
    g_touches = {};
    auto start = std::chrono::steady_clock::now();
    for (size_t i = 0; i < repeats; ++i) {
        Queue q;
        for (auto& op : trace.ops) {
            if (op.action == '+') {
                q.add(op.at, op.turn, calls[op.kind], &op, uint8_t(op.touches));
                continue;
            }
            const auto deadline = q.next_at();
            if constexpr (Verify) fired = {};
            q.run_first();
            if constexpr (Verify) {
                if (!fired.op || deadline != op.at || fired.op->at != op.at || fired.op->turn != op.turn ||
                    fired.kind != op.kind || fired.touches != op.touches || g_touches.running)
                    throw std::runtime_error("wrong dispatch at turn " + std::to_string(op.turn));
            }
            r.sum = 31 * r.sum + deadline + fired.op->turn + 101 * fired.kind + fired.touches;
        }
    }
    auto elapsed = std::chrono::steady_clock::now() - start;
    r.ns = std::chrono::duration<double, std::nano>(elapsed).count() / (trace.dispatched * repeats);
    r.touches = g_touches.count;
    return r;
}
template<bool Verify> Result measure_trace(Capture& t, int variant, size_t repeats) {
    if (!variant) return replay<VTimedCalls, Verify>(t, repeats);
    if (variant == 1) return replay<Buckets<false>, Verify>(t, repeats);
    return replay<Buckets<true>, Verify>(t, repeats);
}
void benchmark_trace(const char* path) {
    Capture t(path);
    std::array<std::vector<double>, 3> samples;
    for (int pass = -1; pass < 10; ++pass) {
        std::array<Result, 3> results;
        for (int j = 0; j < 3; ++j) {
            const int v = (j + pass + 3) % 3;
            results[v] = pass < 0 ? measure_trace<true>(t, v, 1) :
                measure_trace<false>(t, v, (200000 + t.dispatched - 1) / t.dispatched);
            if (pass > 0) samples[v].push_back(results[v].ns);
        }
        for (int v : {1, 2})
            if (results[v].sum != results[0].sum || results[v].touches != results[0].touches)
                throw std::runtime_error("replay diverged");
    }
    std::cout << path << ',' << t.dispatched << ',' << t.peak << ',' << t.kinds << ',' << t.ties;
    for (auto& s : samples) {
        std::sort(s.begin(), s.end());
        std::cout << ',' << s[s.size()/2];
    }
    std::cout << std::endl;
}
} // namespace

int main(int argc, char** argv) try {
    if (argc > 1) {
        std::cout << "trace,dispatches,peak,kinds,tied,current_ns,flat_ns,grouped_ns\n";
        for (int i = 1; i < argc; ++i) benchmark_trace(argv[i]);
        return 0;
    }
    std::cout << "pending,kinds,ties,current_ns,flat_ns,grouped_ns\n";
    for (auto [n,k] : {std::pair{1,1}, {8,4}, {64,1}, {64,4}, {64,16}, {256,16}}) {
        for (bool ties : {false, true}) {
            const auto ref = run<true>(0,n,k,ties);
            if (ref.trace.size() != 16384) throw std::runtime_error("missing event");
            for (int v : {1,2}) {
                auto r = run<true>(v,n,k,ties);
                if (r.trace != ref.trace || r.touches != ref.touches) throw std::runtime_error("dispatch order changed");
            }
            std::array<std::vector<double>,3> samples;
            for (int pass = 0; pass < 10; ++pass) {
                std::array<Result,3> results;
                for (int j = 0; j < 3; ++j) {
                    int v = (j + pass) % 3;
                    results[v] = run<false>(v,n,k,ties);
                    if (pass) samples[v].push_back(results[v].ns);
                }
                for (int v : {1,2})
                    if (results[v].sum != results[0].sum || results[v].touches != results[0].touches)
                        throw std::runtime_error("timed run diverged");
            }
            std::cout << n << ',' << k << ',' << ties;
            for (auto& s : samples) {
                std::sort(s.begin(), s.end());
                std::cout << ',' << s[s.size()/2];
            }
            std::cout << std::endl;
        }
    }
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
