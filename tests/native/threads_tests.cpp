// The worker pool and task plans that multithreaded models run on. With --bench it prints what threads cost on this machine.
#include "velosim_threads.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>

namespace {

using namespace vsim_rt;
using Clock = std::chrono::steady_clock;

int failures = 0;

void check(bool ok, const std::string& what) {
    if (ok) return;
    ++failures;
    std::printf("FAIL: %s\n", what.c_str());
}

// Counts rounds up to a limit, or for half a second: on a busy machine a single call can take milliseconds.
class Rounds {
public:
    explicit Rounds(unsigned limit) : limit_(limit) {}
    bool next() { return done_ < limit_ && Clock::now() < end_ && ++done_; }
    unsigned done() const { return done_; }

private:
    unsigned limit_, done_ = 0;
    Clock::time_point end_ = Clock::now() + std::chrono::milliseconds(500);
};

void every_lane_runs_once() {
    for (const unsigned lanes : {1u, 2u, 3u, 4u, 8u}) {
        WorkerPool pool(lanes);
        std::vector<unsigned> calls(lanes, 0);
        Rounds rounds(2000);
        while (rounds.next())
            pool.run(lanes, [](void* c, unsigned lane, std::uint64_t) { ++(*static_cast<std::vector<unsigned>*>(c))[lane]; }, &calls);
        for (const unsigned n : calls) check(n == rounds.done(), "each of " + std::to_string(lanes) + " lanes runs once per call");
    }
}

// Lanes that a call leaves out must neither run nor disturb the next call.
void changing_team_size() {
    WorkerPool pool(4);
    std::vector<unsigned> calls(4, 0), expected(4, 0);
    Rounds rounds(5000);
    while (rounds.next()) {
        const unsigned lanes = 1 + rounds.done() * 7 % 4;
        for (unsigned lane = 0; lane < lanes; ++lane) ++expected[lane];
        pool.run(lanes, [](void* c, unsigned lane, std::uint64_t) { ++(*static_cast<std::vector<unsigned>*>(c))[lane]; }, &calls);
    }
    check(calls == expected, "team size changes from call to call");
}

// With no spinning allowed, the lanes go to sleep between calls and have to be woken every time.
void sleeping_lanes_wake() {
    WorkerPool pool(3, std::chrono::microseconds(0));
    std::atomic<unsigned> total{0};
    Rounds rounds(3000);
    while (rounds.next()) {
        if (rounds.done() % 100 == 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        pool.run(3, [](void* c, unsigned, std::uint64_t) { ++*static_cast<std::atomic<unsigned>*>(c); }, &total);
    }
    check(total == rounds.done() * 3, "sleeping lanes wake up");
}

void pool_exceptions() {
    WorkerPool pool(4);
    for (int round = 0; round < 100; ++round) {
        std::string caught;
        try {
            pool.run(4, [](void*, unsigned lane, std::uint64_t) { if (lane >= 1) throw std::runtime_error(std::to_string(lane)); }, nullptr);
        } catch (const std::runtime_error& e) {
            caught = e.what();
        }
        check(caught == "1", "the exception of the lowest lane is thrown");
    }
    unsigned calls = 0;
    pool.run(1, [](void* c, unsigned, std::uint64_t) { ++*static_cast<unsigned*>(c); }, &calls);
    check(calls == 1, "the pool still works after an exception");
}

// A made-up design: task i mixes the values it depends on into its own value, and some tasks also update shared state in turn.
constexpr unsigned kNodes = 300;
struct Net {
    std::uint64_t value[kNodes] = {};
    std::uint64_t shared[4] = {};
    std::vector<std::uint32_t> deps[kNodes];
    bool throws[kNodes] = {};
};

template <unsigned I>
void node(void* model) {
    Net& net = *static_cast<Net*>(model);
    std::uint64_t v = net.value[I] + I + 1;
    for (const auto d : net.deps[I]) v = (v ^ net.value[d]) * 0x9E3779B97F4A7C15u + (v >> 29);
    net.value[I] = v;
    if (I % 5 == 0) net.shared[I % 4] = net.shared[I % 4] * 31 + v;
    if (net.throws[I]) throw std::runtime_error(std::to_string(I));
}

template <std::size_t... I>
constexpr auto node_table(std::index_sequence<I...>) {
    using Fn = void (*)(void*);
    return std::array<Fn, sizeof...(I)>{&node<I>...};
}
constexpr auto kNodeFns = node_table(std::make_index_sequence<kNodes>{});

struct Graph {
    std::vector<PlanTask> tasks;
    std::vector<std::uint32_t> deps;
};

Graph random_graph(Net& net, std::mt19937& rng) {
    Graph g;
    const unsigned fan = 1 + rng() % 4, reach = 1 + rng() % kNodes;
    std::uint32_t last[4];
    std::fill(last, last + 4, ~0u);
    for (unsigned i = 0; i < kNodes; ++i) {
        const auto first = static_cast<std::uint32_t>(g.deps.size());
        auto& reads = net.deps[i];
        reads.clear();
        if (i)
            for (unsigned k = rng() % (fan + 1); k > 0; --k) reads.push_back(i - 1 - rng() % std::min(i, reach));
        g.deps.insert(g.deps.end(), reads.begin(), reads.end());
        // Updates of the same shared value stay in order.
        if (i % 5 == 0) {
            if (last[i % 4] != ~0u) g.deps.push_back(last[i % 4]);
            last[i % 4] = i;
        }
        g.tasks.push_back({kNodeFns[i], static_cast<std::uint32_t>(rng() % 4000), first, static_cast<std::uint32_t>(g.deps.size()) - first});
    }
    return g;
}

void same_results_at_any_thread_count() {
    std::mt19937 rng(1);
    WorkerPool one(1), two(2), three(3), four(4), eight(8);
    unsigned widest = 1;
    for (int design = 0; design < 20; ++design) {
        auto reference = std::make_unique<Net>();
        const Graph g = random_graph(*reference, rng);
        const Net start = *reference;
        constexpr int cycles = 40;
        for (int c = 0; c < cycles; ++c)
            for (const auto& task : g.tasks) task.run(reference.get());
        for (WorkerPool* pool : {&one, &two, &three, &four, &eight}) {
            auto net = std::make_unique<Net>(start);
            // Free threads, so that the plan uses every lane it can.
            TaskPlan plan(*pool, g.tasks.data(), g.tasks.size(), g.deps.data(), PlanCosts{0, 0, 0});
            widest = std::max(widest, plan.lanes());
            check(plan.planned_cost() <= plan.serial_cost(), "a plan is never longer than one lane");
            for (int c = 0; c < cycles; ++c) plan.run(net.get());
            check(std::equal(net->value, net->value + kNodes, reference->value) &&
                      std::equal(net->shared, net->shared + 4, reference->shared),
                  "design " + std::to_string(design) + " gives the same values on " + std::to_string(pool->lanes()) + " lanes");
        }
    }
    check(widest == 8, "the designs exercise all lanes");
}

void plan_exceptions() {
    std::mt19937 rng(2);
    WorkerPool one(1), four(4);
    for (int design = 0; design < 10; ++design) {
        auto start = std::make_unique<Net>();
        const Graph g = random_graph(*start, rng);
        for (const unsigned t : {40u, 41u, 170u, 299u}) start->throws[t] = true;
        std::vector<Net> results;
        for (WorkerPool* pool : {&one, &four}) {
            Net net = *start;
            TaskPlan plan(*pool, g.tasks.data(), g.tasks.size(), g.deps.data(), PlanCosts{0, 0, 0});
            for (int c = 0; c < 20; ++c) {
                std::string caught;
                try {
                    plan.run(&net);
                } catch (const std::runtime_error& e) {
                    caught = e.what();
                }
                check(caught == "40", "the exception of the earliest task is thrown");
            }
            results.push_back(net);
        }
        check(std::equal(results[0].value, results[0].value + kNodes, results[1].value), "the other tasks still run after a throw");
    }
}

void small_work_stays_on_one_lane() {
    WorkerPool pool(4);
    const auto nothing = [](void*) {};
    const std::vector<PlanTask> small(8, PlanTask{nothing, 50, 0, 0}), large(8, PlanTask{nothing, 100000, 0, 0});
    check(TaskPlan(pool, small.data(), small.size(), nullptr).lanes() == 1, "small work stays on one lane");
    check(TaskPlan(pool, large.data(), large.size(), nullptr).lanes() == 4, "large work is shared out");
    TaskPlan empty(pool, nullptr, 0, nullptr);
    empty.run(nullptr);
    check(empty.lanes() == 1, "a plan without tasks runs");

    std::vector<PlanTask> chain;
    std::vector<std::uint32_t> deps;
    for (std::uint32_t i = 0; i < 8; ++i) {
        chain.push_back({nothing, 100000, i ? i - 1 : 0, i ? 1u : 0u});
        if (i) deps.push_back(i - 1);
    }
    check(TaskPlan(pool, chain.data(), chain.size(), deps.data()).lanes() == 1, "a chain stays on one lane");

    const std::uint32_t later = 1;
    const PlanTask bad[] = {{nothing, 1, 0, 1}, {nothing, 1, 0, 0}};
    bool rejected = false;
    try {
        TaskPlan plan(pool, bad, 2, &later);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected, "a dependency on a later task is rejected");
}

// A lane that the system holds up must not slow down every cycle after it.
void held_up_lane() {
    WorkerPool pool(2);
    static std::atomic<unsigned> runs{0};
    static std::thread::id caller;
    caller = std::this_thread::get_id();
    const auto task = [](void*) {
        ++runs;
        if (std::this_thread::get_id() != caller) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    };
    const PlanTask tasks[] = {{task, 100000, 0, 0}, {task, 100000, 0, 0}};
    TaskPlan plan(pool, tasks, 2, nullptr);
    check(plan.lanes() == 2, "both lanes are in use");
    for (int c = 0; c < 200; ++c) plan.run(nullptr);
    check(runs == 400, "every task runs once in each cycle, with or without the other lane");
    check(plan.runs_alone() > 150, "a lane that is held up is left out for a while");
    // It is left out for two seconds at most.
    bool shared = false;
    for (int tries = 0; tries < 80 && !shared; ++tries) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        const auto before = plan.runs_alone();
        plan.run(nullptr);
        shared = plan.runs_alone() == before;
    }
    check(shared, "the lane gets another chance later");
}

// ---- Measurements ----

// The median time of one round, from many small batches. Stops after half a second, for machines that are busy.
template <class Body>
double median_ns(unsigned rounds, Body body) {
    const unsigned batch = std::max(1u, rounds / 1000);
    const auto end = Clock::now() + std::chrono::milliseconds(500);
    std::vector<double> times;
    do {
        const auto start = Clock::now();
        for (unsigned i = 0; i < batch; ++i) body();
        times.push_back(std::chrono::duration<double, std::nano>(Clock::now() - start).count() / batch);
    } while (times.size() < 10000 && Clock::now() < end);
    std::nth_element(times.begin(), times.begin() + times.size() / 2, times.end());
    return times[times.size() / 2];
}

// Integer work on private data, about `n` * 4 instructions.
std::uint64_t spin_work(std::uint64_t seed, unsigned n) {
    for (unsigned i = 0; i < n; ++i) {
        seed ^= seed << 7;
        seed ^= seed >> 9;
#if defined(__GNUC__) || defined(__clang__)
        __asm__ __volatile__("" : "+r"(seed));
#endif
    }
    return seed;
}

struct alignas(kThreadLine) Cell {
    std::uint64_t value = 1;
};
struct Bench {
    unsigned per_lane = 0;
    Cell cells[64];
};

void bench() {
    const unsigned cpus = std::thread::hardware_concurrency();
    std::printf("%u processors\n\nStarting and joining the team, nothing to do:\n", cpus);
    std::vector<unsigned> sizes;
    for (const unsigned lanes : {2u, 4u, 8u})
        if (lanes <= cpus) sizes.push_back(lanes);
        else std::printf("  %u threads: not measured, the machine has too few processors\n", lanes);
    for (const unsigned lanes : sizes) {
        WorkerPool pool(lanes);
        std::printf("  %u threads: %.0f ns\n", lanes, median_ns(20000, [&] { pool.run(lanes, [](void*, unsigned, std::uint64_t) {}, nullptr); }));
    }
    if (cpus >= 2) {
        // Two lanes that take turns: each step waits for the last one of the other lane.
        struct Turns {
            WorkerPool pool{2};
            struct alignas(kThreadLine) Count { std::atomic<std::uint64_t> value{0}; } counts[2];
            std::uint64_t base = 0;
        } turns;
        constexpr unsigned steps = 1000;
        const double both = median_ns(200, [&] {
            turns.pool.run(2, [](void* c, unsigned lane, std::uint64_t) {
                auto& t = *static_cast<Turns*>(c);
                const std::uint64_t base = t.base;
                for (unsigned i = 1; i <= steps; ++i) {
                    t.pool.wait_until(t.counts[1 - lane].value, lane == 0 ? base + i - 1 : base + i, lane);
                    t.counts[lane].value.store(base + i, std::memory_order_release);
                }
            }, &turns);
            turns.base += steps;
        });
        std::printf("\nUsing a result of another thread: %.0f ns\n", both / (2 * steps));
    }
    std::printf("\nSpeed against one thread, by instructions per cycle, for evenly divided work:\n  instructions");
    for (const unsigned lanes : sizes) std::printf("  %u threads", lanes);
    std::printf("\n");
    for (const unsigned total : {1000u, 2000u, 5000u, 10000u, 20000u, 50000u, 128000u, 500000u}) {
        std::printf("  %12u", total);
        Bench data;
        const unsigned rounds = std::max(20u, 4000000u / total);
        data.per_lane = total / 4;
        const double serial = median_ns(rounds, [&] { data.cells[0].value = spin_work(data.cells[0].value, data.per_lane); });
        for (const unsigned lanes : sizes) {
            WorkerPool pool(lanes);
            data.per_lane = total / 4 / lanes;
            const double shared = median_ns(rounds, [&] {
                pool.run(lanes, [](void* c, unsigned lane, std::uint64_t) {
                    auto& b = *static_cast<Bench*>(c);
                    b.cells[lane].value = spin_work(b.cells[lane].value, b.per_lane);
                }, &data);
            });
            std::printf("  %8.2fx", serial / shared);
        }
        std::printf("\n");
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--bench") == 0) {
        bench();
        return 0;
    }
    every_lane_runs_once();
    changing_team_size();
    sleeping_lanes_wake();
    pool_exceptions();
    same_results_at_any_thread_count();
    plan_exceptions();
    small_work_stays_on_one_lane();
    held_up_lane();
    if (failures == 0) std::printf("threads tests passed\n");
    return failures ? 1 : 0;
}
