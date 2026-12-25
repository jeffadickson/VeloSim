// Runs the pieces of one model evaluation on several threads.
//
// WorkerPool starts and joins a team of threads. TaskPlan shares a fixed list of tasks out over that team ahead of time, so
// that evaluating a clock cycle needs no queue, no lock and no allocation. A model that is generated for one thread does not
// include this header.
//
// Rules for the tasks of a plan:
//   - The order of the list is the order in which one thread runs them, and a task may only depend on earlier ones.
//   - Two tasks of which at least one writes data that the other one touches need a dependency, direct or through other
//     tasks. Data means bytes: two bit fields in one word count as the same data. With that, results are the same at any
//     number of threads.
//   - Printing, DPI calls, random numbers and other effects outside the model belong in the serial part, before or after
//     run(), as does anything that needs a thread_local of the calling thread.
//   - A task must not call run() on the pool it runs on.
#pragma once
// Also by name: velosim_build precompiles a copy of this file.
#ifndef VELOSIM_THREADS_HPP
#define VELOSIM_THREADS_HPP
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <mutex>
#include <numeric>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_ARM64))
#include <intrin.h>
#elif defined(__x86_64__)
#include <immintrin.h>
#endif

namespace vsim_rt {

// Two lines, because Intel processors fetch cache lines in pairs.
inline constexpr std::size_t kThreadLine = 128;

// Waits about as long as a look at another lane's count takes. On ARM that is an instruction barrier: "yield" does nothing on
// most processors, and then the spinning loops below would give up far too soon.
inline void cpu_relax() noexcept {
#if defined(__x86_64__) || defined(_M_X64)
    _mm_pause();
#elif defined(__aarch64__)
    __asm__ __volatile__("isb");
#elif defined(_M_ARM64)
    __isb(_ARM64_BARRIER_SY);
#endif
}

// A team of threads, called lanes. Lane 0 is the thread that calls run(). The other lanes spin for a short time after their
// work, because the next cycle usually follows at once, and sleep after that. The destructor joins the threads, so on Windows
// a pool must not be a static object of a DLL.
class WorkerPool {
public:
    static constexpr unsigned kMaxLanes = 255;
    using Clock = std::chrono::steady_clock;
    // `number` is the same for all lanes of one call and grows from call to call.
    using LaneFn = void (*)(void* context, unsigned lane, std::uint64_t number);

    // The number of lanes worth starting here: more threads than processors only make a simulation slower.
    static unsigned usable_lanes(unsigned wanted) noexcept {
        const unsigned cpus = std::thread::hardware_concurrency();
        return std::clamp(cpus ? std::min(wanted, cpus) : wanted, 1u, kMaxLanes);
    }

    explicit WorkerPool(unsigned lanes, std::chrono::microseconds spin = std::chrono::microseconds(50))
        : spin_(spin), crowded_(usable_lanes(lanes) < lanes), errors_(std::clamp(lanes, 1u, kMaxLanes)) {
        const unsigned wanted = static_cast<unsigned>(errors_.size());
        done_ = std::make_unique<Done[]>(wanted);
        threads_.reserve(wanted - 1);
        // A system that refuses another thread gets a smaller team, not an error: the results don't depend on the size.
        try {
            for (unsigned lane = 1; lane < wanted; ++lane) threads_.emplace_back([this, lane] { work(lane); });
        } catch (const std::system_error&) {
        }
    }

    ~WorkerPool() {
        post(0);
        for (auto& thread : threads_) thread.join();
    }

    WorkerPool(const WorkerPool&) = delete;
    WorkerPool& operator=(const WorkerPool&) = delete;

    unsigned lanes() const noexcept { return static_cast<unsigned>(threads_.size()) + 1; }

    // Calls fn(context, lane, number) once for each lane below `lanes`, and returns when all of them have finished. If calls throw,
    // the exception of the lowest lane is thrown again here. Only one thread may call run() at a time.
    void run(unsigned lanes, LaneFn fn, void* context) {
        lanes = std::min(lanes, this->lanes());
        if (lanes <= 1) {
            fn(context, 0, number_ += 1);
            return;
        }
        // Most models make the same call in every cycle. Not writing to the line that the other lanes watch until the ticket is
        // ready saves them a cache miss.
        if (fn_ != fn) fn_ = fn;
        if (context_ != context) context_ = context;
        const std::uint64_t ticket = post(lanes);
        call(0, ticket);
        for (unsigned lane = 1; lane < lanes; ++lane) wait_until(done_[lane].ticket, ticket, 0);
        if (failed_.load(std::memory_order_relaxed)) rethrow();
    }

    // Spins until `value` has reached `target`. Soon gives the processor away between looks, because on a busy machine the other
    // lane may be waiting for it. `lane` is the one that waits.
    void wait_until(const std::atomic<std::uint64_t>& value, std::uint64_t target, unsigned lane) noexcept {
        for (unsigned spins = crowded_ ? 16 : 64; spins > 0; --spins) {
            if (value.load(std::memory_order_acquire) >= target) return;
            cpu_relax();
        }
        const auto start = Clock::now();
        while (value.load(std::memory_order_acquire) < target) std::this_thread::yield();
        if (lane == 0) longest_wait_ = std::max(longest_wait_, Clock::now() - start);
    }

    // Call this after a run whose work takes at most `work`. If lane 0 waited longer than that for another lane, the system had
    // paused that lane. All plans of the pool then leave the other lanes alone for 16 times as long, but for 2 seconds at most.
    void check_waits(Clock::duration work) noexcept {
        const auto wait = std::exchange(longest_wait_, Clock::duration::zero());
        if (wait <= std::max<Clock::duration>(work, std::chrono::milliseconds(1))) return;
        held_up_ = true;
        held_up_until_ = Clock::now() + std::min<Clock::duration>(wait * 16, std::chrono::seconds(2));
    }

    bool held_up() noexcept {
        if (held_up_ && Clock::now() >= held_up_until_) held_up_ = false;
        return held_up_;
    }

private:
    struct alignas(kThreadLine) Done {
        std::atomic<std::uint64_t> ticket{0};
    };

    // A ticket is a running number with the number of lanes it is for in the low 8 bits. A lane that a ticket doesn't call
    // reads nothing else, so run() never has to wait for it. Zero lanes ends the threads.
    std::uint64_t post(unsigned lanes) noexcept {
        const std::uint64_t ticket = (number_ += 1) << 8 | lanes;
        // Sequentially consistent, as in work(): either this sees the sleeper, or the sleeper sees the new ticket.
        ticket_.store(ticket, std::memory_order_seq_cst);
        if (sleepers_.load(std::memory_order_seq_cst)) ticket_.notify_all();
        return ticket;
    }

    void work(unsigned lane) noexcept {
        std::uint64_t seen = 0;
        for (;;) {
            seen = next_ticket(seen);
            const unsigned lanes = static_cast<unsigned>(seen & 255);
            if (lanes == 0) return;
            if (lane >= lanes) continue;
            call(lane, seen);
            done_[lane].ticket.store(seen, std::memory_order_release);
        }
    }

    std::uint64_t next_ticket(std::uint64_t seen) noexcept {
        std::uint64_t ticket = ticket_.load(std::memory_order_acquire);
        if (ticket != seen) return ticket;
        if (!crowded_) {
            const auto start = Clock::now();
            do {
                for (unsigned i = 0; i < 64; ++i) {
                    cpu_relax();
                    if ((ticket = ticket_.load(std::memory_order_acquire)) != seen) return ticket;
                }
            } while (Clock::now() - start < spin_);
        }
        sleepers_.fetch_add(1, std::memory_order_seq_cst);
        while ((ticket = ticket_.load(std::memory_order_seq_cst)) == seen) ticket_.wait(seen, std::memory_order_seq_cst);
        sleepers_.fetch_sub(1, std::memory_order_relaxed);
        return ticket;
    }

    void call(unsigned lane, std::uint64_t ticket) noexcept {
        try {
            fn_(context_, lane, ticket >> 8);
        } catch (...) {
            errors_[lane] = std::current_exception();
            failed_.store(true, std::memory_order_relaxed);
        }
    }

    void rethrow() {
        failed_.store(false, std::memory_order_relaxed);
        std::exception_ptr first;
        for (auto& error : errors_) {
            if (error && !first) first = error;
            error = nullptr;
        }
        std::rethrow_exception(first);
    }

    // Written by run(), read by the lanes it calls.
    alignas(kThreadLine) std::atomic<std::uint64_t> ticket_{0};
    LaneFn fn_ = nullptr;
    void* context_ = nullptr;
    // Written when a lane goes to sleep or fails, which is rare.
    alignas(kThreadLine) std::atomic<unsigned> sleepers_{0};
    std::atomic<bool> failed_{false};
    std::uint64_t number_ = 0;
    Clock::duration longest_wait_{};
    Clock::time_point held_up_until_{};
    bool held_up_ = false;
    const std::chrono::microseconds spin_;
    const bool crowded_;
    std::vector<std::exception_ptr> errors_;
    std::unique_ptr<Done[]> done_;
    std::vector<std::thread> threads_;
};

// One piece of logic. `cost` is about the number of instructions it runs. Its dependencies are `dep_count` indexes of earlier
// tasks, starting at `first_dep` in the list that is passed along with the tasks, so both lists can be constant tables.
struct PlanTask {
    void (*run)(void* model);
    std::uint32_t cost;
    std::uint32_t first_dep;
    std::uint32_t dep_count;
};

// What threads cost, in the same unit as PlanTask::cost.
struct PlanCosts {
    std::uint32_t start = 3000;     // starting and joining a second lane
    std::uint32_t lane = 300;       // every further lane
    std::uint32_t handover = 600;   // using a result of another lane
};

// A fixed division of tasks over the lanes of a pool. Each lane runs its own list and counts what it has finished; a task that
// needs a result of another lane waits for that lane's count. The plan uses fewer lanes than the pool has, down to one, when it
// expects more of them not to help.
//
// When other programs need the processors, the system can pause a lane for many milliseconds, and the whole cycle with it. After
// such a pause the plan runs on the calling thread alone for a while, so that a busy machine costs the gain of threads and
// not much more.
class TaskPlan {
public:
    TaskPlan(WorkerPool& pool, const PlanTask* tasks, std::size_t count, const std::uint32_t* deps, PlanCosts costs = {})
        : pool_(pool) {
        for (std::size_t i = 0; i < count; ++i)
            for (std::uint32_t d = 0; d < tasks[i].dep_count; ++d)
                if (deps[tasks[i].first_dep + d] >= i) throw std::invalid_argument("TaskPlan: a task depends on a later task");
        const Input in{tasks, count, deps, costs};
        for (std::size_t i = 0; i < count; ++i) serial_cost_ += weight(tasks[i]);
        Layout best;
        best.lanes.resize(1);
        best.lanes[0].resize(count);
        std::iota(best.lanes[0].begin(), best.lanes[0].end(), 0u);
        best.length = serial_cost_;
        if (pool.lanes() > 1 && count > 1) {
            const auto order = by_urgency(in);
            for (unsigned lanes = 2; lanes <= std::min<std::size_t>(pool.lanes(), count); ++lanes) {
                Layout layout = divide(in, order, lanes);
                // Another lane has to earn its place by at least 1/32, or it only keeps a processor busy.
                if (layout.length + best.length / 32 < best.length) best = std::move(layout);
            }
        }
        planned_cost_ = best.length;
        build(in, best);
    }

    unsigned lanes() const noexcept { return static_cast<unsigned>(lanes_.size()); }
    // The expected length of a run on one lane and as planned, in units of PlanTask::cost.
    std::uint64_t serial_cost() const noexcept { return serial_cost_; }
    std::uint64_t planned_cost() const noexcept { return planned_cost_; }

    // Runs every task once and returns when all have finished. A task that throws doesn't stop the others, at any number of
    // lanes. Afterwards the exception of the earliest such task in the list is thrown again.
    void run(void* model) {
        if (model_ != model) model_ = model;
        if (lanes() > 1 && pool_.held_up()) {
            ++runs_alone_;
            run_steps(solo_, 0, 0);
        } else {
            run_shared();
        }
        if (error_) {
            error_task_ = ~0u;
            std::rethrow_exception(std::exchange(error_, nullptr));
        }
    }

    // How many runs stayed on the calling thread because a lane had been held up.
    std::uint64_t runs_alone() const noexcept { return runs_alone_; }

private:
    void run_shared() {
        pool_.run(lanes(), [](void* self, unsigned lane, std::uint64_t number) {
            static_cast<TaskPlan*>(self)->run_lane(lane, number);
        }, this);
        // An instruction takes less than a nanosecond.
        pool_.check_waits(std::chrono::nanoseconds(serial_cost_));
    }

    struct Wait {
        std::uint32_t lane;
        std::uint32_t steps;
    };
    struct Step {
        void (*run)(void* model);
        std::uint32_t task;
        std::uint32_t wait_count;
        bool publish;
    };
    struct alignas(kThreadLine) Lane {
        std::vector<Step> steps;
        std::vector<Wait> waits;
        // Alone on its line: other lanes read it while this one runs.
        alignas(kThreadLine) std::atomic<std::uint64_t> finished{0};
    };
    struct Input {
        const PlanTask* tasks;
        std::size_t count;
        const std::uint32_t* deps;
        PlanCosts costs;
    };
    struct Layout {
        std::vector<std::vector<std::uint32_t>> lanes;
        std::uint64_t length = 0;
    };

    static std::uint64_t weight(const PlanTask& task) noexcept { return std::max<std::uint32_t>(task.cost, 1); }

    // Tasks with the most work behind them first. A task always comes after the ones it depends on.
    static std::vector<std::uint32_t> by_urgency(const Input& in) {
        std::vector<std::uint64_t> behind(in.count, 0);
        for (std::size_t i = in.count; i-- > 0;) {
            behind[i] += weight(in.tasks[i]);
            for (std::uint32_t d = 0; d < in.tasks[i].dep_count; ++d) {
                auto& before = behind[in.deps[in.tasks[i].first_dep + d]];
                before = std::max(before, behind[i]);
            }
        }
        std::vector<std::uint32_t> order(in.count);
        std::iota(order.begin(), order.end(), 0u);
        std::sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) {
            return behind[a] != behind[b] ? behind[a] > behind[b] : a < b;
        });
        return order;
    }

    // Gives each task in turn to the lane that can start it first.
    static Layout divide(const Input& in, const std::vector<std::uint32_t>& order, unsigned lanes) {
        Layout layout;
        layout.lanes.resize(lanes);
        std::vector<std::uint64_t> free(lanes, 0), end(in.count, 0);
        std::vector<std::uint32_t> home(in.count, 0);
        for (const std::uint32_t t : order) {
            const PlanTask& task = in.tasks[t];
            unsigned chosen = 0;
            std::uint64_t earliest = ~std::uint64_t{0};
            for (unsigned lane = 0; lane < lanes; ++lane) {
                std::uint64_t start = free[lane];
                for (std::uint32_t d = 0; d < task.dep_count; ++d) {
                    const std::uint32_t dep = in.deps[task.first_dep + d];
                    start = std::max(start, end[dep] + (home[dep] == lane ? 0 : in.costs.handover));
                }
                if (start < earliest) {
                    earliest = start;
                    chosen = lane;
                }
            }
            home[t] = chosen;
            end[t] = free[chosen] = earliest + weight(task);
            layout.lanes[chosen].push_back(t);
        }
        layout.length = *std::max_element(free.begin(), free.end()) + in.costs.start + std::uint64_t{in.costs.lane} * (lanes - 2);
        return layout;
    }

    void build(const Input& in, const Layout& layout) {
        for (std::size_t i = 0; i < in.count; ++i)
            solo_.steps.push_back({in.tasks[i].run, static_cast<std::uint32_t>(i), 0, false});
        const std::size_t lanes = layout.lanes.size();
        lanes_ = std::vector<Lane>(lanes);
        std::vector<Wait> place(in.count);
        for (std::size_t lane = 0; lane < lanes; ++lane) {
            const auto& list = layout.lanes[lane];
            for (std::size_t i = 0; i < list.size(); ++i)
                place[list[i]] = {static_cast<std::uint32_t>(lane), static_cast<std::uint32_t>(i + 1)};
            stride_ = std::max<std::uint64_t>(stride_, list.size() + 1);
        }
        std::vector<std::vector<bool>> awaited(lanes);
        for (std::size_t lane = 0; lane < lanes; ++lane) awaited[lane].resize(layout.lanes[lane].size() + 1);
        std::vector<std::uint32_t> need(lanes), known(lanes);
        for (std::size_t lane = 0; lane < lanes; ++lane) {
            std::fill(known.begin(), known.end(), 0u);
            for (const std::uint32_t t : layout.lanes[lane]) {
                const PlanTask& task = in.tasks[t];
                std::fill(need.begin(), need.end(), 0u);
                for (std::uint32_t d = 0; d < task.dep_count; ++d) {
                    const Wait dep = place[in.deps[task.first_dep + d]];
                    need[dep.lane] = std::max(need[dep.lane], dep.steps);
                }
                std::uint32_t waits = 0;
                // Only the last task that is needed from a lane matters, and only if an earlier step didn't wait as long.
                for (std::size_t other = 0; other < lanes; ++other) {
                    if (other == lane || need[other] <= known[other]) continue;
                    known[other] = need[other];
                    awaited[other][need[other]] = true;
                    lanes_[lane].waits.push_back({static_cast<std::uint32_t>(other), need[other]});
                    ++waits;
                }
                lanes_[lane].steps.push_back({task.run, t, waits, false});
            }
        }
        for (std::size_t lane = 0; lane < lanes; ++lane)
            for (std::size_t i = 0; i < lanes_[lane].steps.size(); ++i) lanes_[lane].steps[i].publish = awaited[lane][i + 1];
    }

    void run_lane(unsigned index, std::uint64_t number) noexcept {
        // Every run counts on from a new base, so the counts never have to be cleared.
        run_steps(lanes_[index], index, number * stride_);
    }

    void run_steps(Lane& lane, unsigned index, std::uint64_t base) noexcept {
        void* const model = model_;
        const Wait* wait = lane.waits.data();
        const Step* const first = lane.steps.data();
        const Step* const last = first + lane.steps.size();
        for (const Step* step = first; step != last; ++step) {
            for (std::uint32_t i = 0; i < step->wait_count; ++i, ++wait)
                pool_.wait_until(lanes_[wait->lane].finished, base + wait->steps, index);
            try {
                step->run(model);
            } catch (...) {
                const std::lock_guard<std::mutex> lock(error_lock_);
                if (step->task < error_task_) {
                    error_task_ = step->task;
                    error_ = std::current_exception();
                }
            }
            if (step->publish)
                lane.finished.store(base + static_cast<std::uint64_t>(step - first) + 1, std::memory_order_release);
        }
    }

    WorkerPool& pool_;
    std::vector<Lane> lanes_;
    void* model_ = nullptr;
    Lane solo_;     // all tasks in the order of the list
    std::uint64_t runs_alone_ = 0;
    std::uint64_t stride_ = 1;
    std::uint64_t serial_cost_ = 0;
    std::uint64_t planned_cost_ = 0;
    std::mutex error_lock_;
    std::exception_ptr error_;
    std::uint32_t error_task_ = ~0u;
};

}  // namespace vsim_rt

#endif // VELOSIM_THREADS_HPP
