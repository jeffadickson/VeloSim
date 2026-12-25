// The checks run in Release builds too.
#undef NDEBUG
#include "velosim_verilated.hpp"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace vsim_rt;

struct RuntimeHarness {
    VDelaySched sched;
    VTriggerSched trig;
    VWaitSched wait_sched;
    VDisableQueue dq;
    uint64_t now = 0;

    void settle() {
        for (;;) {
            bool prog = false;
            while (sched.resume_deferred() || trig.resume_ready() || wait_sched.resume_all()) prog = true;
            if (sched.resume_zero()) {
                prog = true;
                continue;
            }
            if (!prog) break;
        }
    }
};

VCoro inner_task(RuntimeHarness& h, std::shared_ptr<VProc> p, std::vector<std::string>& log, bool throw_exit) {
    VProcFinishGuard fg{p};
    log.push_back("inner_start");
    co_await h.sched.delay(h.now, 5, p);
    if (p->state == VProc::KILLED) co_return;
    log.push_back("inner_t5");
    if (throw_exit) throw VModelExit{};
    log.push_back("inner_end");
}

VCoro outer_task(RuntimeHarness& h, std::shared_ptr<VProc> p, std::vector<std::string>& log, bool throw_exit) {
    VProcFinishGuard fg{p};
    log.push_back("outer_start");
    co_await inner_task(h, p, log, throw_exit);
    if (p->state == VProc::KILLED) co_return;
    log.push_back("outer_after_inner");
}

void test_coro_nesting_and_modelexit() {
    {
        RuntimeHarness h;
        std::vector<std::string> log;
        auto root = VProc::spawn(nullptr);
        (void)outer_task(h, root, log, false);
        assert(log.size() == 2 && log[0] == "outer_start" && log[1] == "inner_start");
        assert(h.sched.next_time(0) == 5);
        h.now = 5;
        h.sched.resume_timed(5);
        h.settle();
        assert(log.size() == 5);
        assert(log[2] == "inner_t5" && log[3] == "inner_end" && log[4] == "outer_after_inner");
        assert(root->state == VProc::FINISHED);
    }
    // Async VModelExit unwinding must cleanly tear down caller + callee frames with 0 leaks.
    {
        RuntimeHarness h;
        std::vector<std::string> log;
        auto root = VProc::spawn(nullptr);
        (void)outer_task(h, root, log, true);
        h.now = 5;
        h.sched.resume_timed(5);
        h.settle();
        assert(log.size() == 3);
        assert(log[2] == "inner_t5");
        assert(root->state == VProc::FINISHED);
    }
}

void test_active_zero_timed_ordering_and_prune() {
    RuntimeHarness h;
    std::vector<int> order;
    auto root = VProc::spawn(nullptr);

    auto p_zero = VProc::spawn(root);
    auto fn_zero = [&](std::shared_ptr<VProc> p) -> VCoro {
        VProcFinishGuard fg{p};
        co_await h.sched.delay(0, 0, p);
        order.push_back(20);
    };
    auto p_act = VProc::spawn(root);
    auto fn_act = [&](std::shared_ptr<VProc> p) -> VCoro {
        VProcFinishGuard fg{p};
        co_await h.sched.defer_active(p);
        order.push_back(10);
    };
    auto p_t3 = VProc::spawn(root);
    auto fn_t3 = [&](std::shared_ptr<VProc> p) -> VCoro {
        VProcFinishGuard fg{p};
        co_await h.sched.delay(0, 3, p);
        order.push_back(30);
    };
    auto p_t1 = VProc::spawn(root);
    auto fn_t1 = [&](std::shared_ptr<VProc> p) -> VCoro {
        VProcFinishGuard fg{p};
        co_await h.sched.delay(0, 1, p);
        if (p->state == VProc::KILLED) co_return;
        order.push_back(999);
    };

    (void)fn_zero(p_zero);
    (void)fn_act(p_act);
    (void)fn_t3(p_t3);
    (void)fn_t1(p_t1);

    // Kill earlier timed process; next_time must skip t=1 and report t=0 (#0 / deferred).
    p_t1->kill_tree();
    assert(h.sched.next_time(0) == 0);
    h.settle();
    assert(order.size() == 2 && order[0] == 10 && order[1] == 20);
    // Prune killed timed entries so next_time skips t=1 -> t=3.
    assert(h.sched.next_time(0) == 3);
    h.now = 3;
    h.sched.resume_timed(3);
    h.settle();
    assert(order.size() == 3 && order[2] == 30);
}

VCoro fork_grandchild(RuntimeHarness& h, std::shared_ptr<VProc> p, int& bad) {
    VProcFinishGuard fg{p};
    co_await h.sched.delay(h.now, 3, p);
    if (p->state == VProc::KILLED) co_return;
    bad = 1;
}

VCoro finished_middle_fork_owner(RuntimeHarness& h, std::shared_ptr<VProc> p, int& bad) {
    VProcFinishGuard fg{p};
    auto gc = VProc::spawn(p);
    (void)fork_grandchild(h, gc, bad);
    co_await h.sched.delay(h.now, 1, p);
    // Middle finishes at t=1 while grandchild waits until t=3!
}

void test_disable_finished_parent_live_grandchild_and_join_any() {
    RuntimeHarness h;
    int bad = 0;
    auto root = VProc::spawn(nullptr);
    auto mid = VProc::spawn(root);
    h.dq.add(mid);
    (void)finished_middle_fork_owner(h, mid, bad);

    h.now = 1;
    h.sched.resume_timed(1);
    h.settle();
    assert(mid->state == VProc::FINISHED);
    assert(mid->has_live_descendant());
    assert(h.sched.next_time(1) == 3);

    // Disabling mid after mid finished MUST kill its live grandchild!
    h.now = 2;
    h.dq.disable_all();
    assert(h.sched.next_time(2) == ~0ULL);
    assert(bad == 0);

    // join_any + double-kill idempotency + VTriggerSched
    auto b1 = VProc::spawn(root);
    auto b2 = VProc::spawn(root);
    VForkSync sync;
    sync.init(1, root, &h.sched);
    sync.watch(b1);
    sync.watch(b2);
    int woken = 0;
    auto run_joiner = [&](std::shared_ptr<VProc> p) -> VCoro {
        VProcFinishGuard fg{p};
        co_await sync.join(p);
        woken++;
    };
    auto run_b1 = [&](std::shared_ptr<VProc> p) -> VCoro {
        VProcFinishGuard fg{p};
        co_await h.trig.await_trigger(p);
        if (p->state == VProc::KILLED) co_return;
    };
    auto run_b2 = [&](std::shared_ptr<VProc> p) -> VCoro {
        VProcFinishGuard fg{p};
        co_await h.sched.delay(h.now, 4, p);
        if (p->state == VProc::KILLED) co_return;
    };
    (void)run_b1(b1);
    (void)run_b2(b2);
    (void)run_joiner(root);
    h.trig.fire();
    h.settle();
    assert(woken == 1);
    b2->kill_tree();
    b2->kill_tree();
    assert(h.sched.next_time(2) == ~0ULL);
}

void test_clear_while_suspended() {
    RuntimeHarness h;
    auto root = VProc::spawn(nullptr);
    auto fn = [&](std::shared_ptr<VProc> p) -> VCoro {
        VProcFinishGuard fg{p};
        co_await h.sched.delay(0, 10, p);
    };
    (void)fn(root);
    h.sched.clear();
    h.trig.clear();
    h.wait_sched.clear();
    h.dq.clear();
    assert(h.sched.next_time(0) == ~0ULL);
}

void test_already_killed_await() {
    RuntimeHarness h;
    int ran = 0;
    auto p = VProc::spawn(nullptr);
    p->kill_tree();
    VForkSync sync;
    sync.init(1, p, &h.sched);
    auto fn = [&](std::shared_ptr<VProc> proc) -> VCoro {
        VProcFinishGuard fg{proc};
        co_await h.sched.delay(0, 10, proc);
        if (proc->state == VProc::KILLED) {
            co_await h.sched.defer_active(proc);
            co_await sync.join(proc);
            if (proc->state == VProc::KILLED) co_return;
        }
        ran = 1;
    };
    (void)fn(p);
    assert(ran == 0);
    assert(p->state == VProc::KILLED);
    assert(h.sched.next_time(0) == ~0ULL);
}

VCoro inner_timed_task(RuntimeHarness& h, std::shared_ptr<VProc> p, std::vector<uint64_t>& events) {
    VProcFinishGuard fg{p};
    co_await h.sched.delay(h.now, 5, p);
    if (p->state == VProc::KILLED) co_return;
    events.push_back(999);
}

VCoro caller_with_disabled_task(RuntimeHarness& h, std::shared_ptr<VProc> p, std::vector<uint64_t>& events) {
    VProcFinishGuard fg{p};
    auto tp = VProc::spawn(p);
    tp->is_scope_wrapper = true;
    h.dq.add(tp);
    co_await inner_timed_task(h, tp, events);
    if (p->state == VProc::KILLED) co_return;
    // Must resume at t=1 right after tp is disabled, while caller p stays alive.
    events.push_back(h.now);
}

VCoro short_lived_wrapper_spawn(RuntimeHarness& h, std::shared_ptr<VProc> owner, int& bad) {
    auto wr = VProc::spawn(owner);
    wr->is_scope_wrapper = true;
    VProcFinishGuard fg{wr};
    h.dq.add(wr);
    auto child = VProc::spawn(wr);
    auto child_fn = [&](std::shared_ptr<VProc> p) -> VCoro {
        VProcFinishGuard cfg{p};
        co_await h.sched.delay(h.now, 10, p);
        if (p->state == VProc::KILLED) co_return;
        bad = 1;
    };
    (void)child_fn(child);
    co_return;
}

void test_immediate_kill_unwind_and_scope_wrapper() {
    // 1. Immediate kill-unwind resumes live caller at t=1, not at t=5.
    {
        RuntimeHarness h;
        std::vector<uint64_t> events;
        auto root = VProc::spawn(nullptr, &h.sched);
        (void)caller_with_disabled_task(h, root, events);
        assert(events.empty());
        assert(h.sched.next_time(0) == 5);
        h.now = 1;
        h.dq.disable_all();
        h.settle();
        assert(events.size() == 1 && events[0] == 1);
        assert(root->state == VProc::FINISHED);
        assert(h.sched.next_time(1) == ~0ULL);
    }

    // 2. VDisableQueue retains finished is_scope_wrapper until its join_none child is killed or finishes.
    {
        RuntimeHarness h;
        int bad = 0;
        auto root = VProc::spawn(nullptr, &h.sched);
        {
            auto tmp_parent = VProc::spawn(root);
            (void)short_lived_wrapper_spawn(h, tmp_parent, bad);
            tmp_parent->finish();
        }
        // Drop outer child ref while wr remains in root->children & dq.
        root->children.clear();
        assert(h.dq.procs.size() == 1);
        h.now = 2;
        h.dq.disable_all();
        h.settle();
        assert(bad == 0);
        assert(h.sched.next_time(2) == ~0ULL);
    }

    // 3. kill_fork_children_except & collect_fork_children_except keep active wrapper chain alive.
    {
        RuntimeHarness h;
        auto root = VProc::spawn(nullptr, &h.sched);
        auto sibling_fork = VProc::spawn(root);
        auto w1 = VProc::spawn(root);
        w1->is_scope_wrapper = true;
        auto nested_fork = VProc::spawn(w1);
        auto w2 = VProc::spawn(w1);
        w2->is_scope_wrapper = true;
        auto inner_fork = VProc::spawn(w2);

        std::vector<std::shared_ptr<VProc>> collected;
        w2->process_owner()->collect_fork_children_except(w2.get(), collected);
        assert(collected.size() == 3);

        w2->process_owner()->kill_fork_children_except(w2.get());
        assert(sibling_fork->state == VProc::KILLED);
        assert(nested_fork->state == VProc::KILLED);
        assert(inner_fork->state == VProc::KILLED);
        assert(w1->state == VProc::RUNNING);
        assert(w2->state == VProc::RUNNING);
        assert(root->state == VProc::RUNNING);
    }
}

VCoro dyn_wait_task(RuntimeHarness& h, std::shared_ptr<VProc> p, std::function<bool()> poll,
                    std::vector<std::string>& log, const char* tag) {
    VProcFinishGuard fg{p};
    log.push_back(std::string(tag) + "_start");
    co_await h.sched.await_dyn_trigger(p, std::move(poll));
    if (p->state == VProc::KILLED) {
        log.push_back(std::string(tag) + "_killed");
        co_return;
    }
    log.push_back(std::string(tag) + "_resumed");
}

void test_dyn_trigger_poll_kill_and_clear() {
    {
        RuntimeHarness h;
        std::vector<std::string> log;
        bool fire = false;
        int polls = 0;
        auto p = VProc::spawn(nullptr, &h.sched);
        (void)dyn_wait_task(h, p, [&]() { ++polls; return fire; }, log, "d1");
        assert(p->state == VProc::WAITING);
        assert(h.sched.dyn_trigs.size() == 1);
        assert(h.sched.dyn_ready.empty());

        h.sched.check_dyn_triggers();
        assert(polls == 1);
        assert(h.sched.dyn_trigs.size() == 1);
        assert(h.sched.dyn_ready.empty());
        assert(!h.sched.resume_dyn_triggers());
        assert(log == std::vector<std::string>({"d1_start"}));

        fire = true;
        h.sched.check_dyn_triggers();
        assert(polls == 2);
        assert(h.sched.dyn_trigs.empty());
        assert(h.sched.dyn_ready.size() == 1);
        assert(h.sched.resume_dyn_triggers());
        assert(log == std::vector<std::string>({"d1_start", "d1_resumed"}));
        assert(p->state == VProc::FINISHED);
        h.sched.clear();
    }
    {
        RuntimeHarness h;
        std::vector<std::string> log;
        int polls = 0;
        auto root = VProc::spawn(nullptr, &h.sched);
        auto child = VProc::spawn(root, &h.sched);
        (void)dyn_wait_task(h, child, [&]() { ++polls; return true; }, log, "dk");
        assert(h.sched.dyn_trigs.size() == 1);
        child->kill_tree();
        assert(child->state == VProc::KILLED);
        h.sched.check_dyn_triggers();
        assert(polls == 0);
        assert(h.sched.dyn_trigs.empty());
        assert(h.sched.dyn_ready.empty());
        assert(!h.sched.resume_dyn_triggers());
        assert(log == std::vector<std::string>({"dk_start"}));
        root->kill_tree();
        h.sched.clear();
    }
    {
        RuntimeHarness h;
        std::vector<std::string> log;
        auto p = VProc::spawn(nullptr, &h.sched);
        (void)dyn_wait_task(h, p, []() { return false; }, log, "dc");
        assert(h.sched.dyn_trigs.size() == 1);
        h.sched.clear();
        assert(h.sched.dyn_trigs.empty());
        assert(h.sched.dyn_ready.empty());
    }
}

void test_vproc_rng_stability() {
    RuntimeHarness h;
    auto p1 = VProc::spawn(nullptr, &h.sched);
    p1->rng.seed(77);
    const uint64_t expected_child = p1->rng();
    const uint64_t expected_after = p1->rng();

    p1->rng.seed(77);
    {
        VProcActiveGuard outer{p1};
        assert(active_process_rng == &p1->rng);
        auto w = VProc::spawn(p1, nullptr, true);
        assert(w->is_scope_wrapper);
        assert(w->process_owner().get() == p1.get());
        auto c = VProc::spawn(w);
        assert(!c->is_scope_wrapper);
        assert(c->rng() == std::mt19937_64{expected_child}());
        {
            VProcActiveGuard wg{w};
            assert(active_process_rng == &p1->rng);
            VProcActiveGuard cg{c};
            assert(active_process_rng == &c->rng);
            assert(active_process_rng != &p1->rng);
        }
        assert(active_process_rng == &p1->rng);
        assert(sv_rand() == expected_after);
    }
    assert(active_process_rng == nullptr);

    struct FakeHandle {
        std::shared_ptr<VProc> vproc;
    };
    {
        auto h1 = std::make_shared<FakeHandle>();
        h1->vproc = p1;
        p1->sv_process_handle = h1;
        assert(p1.use_count() == 2);
        auto h2 = std::static_pointer_cast<FakeHandle>(p1->sv_process_handle.lock());
        assert(h2.get() == h1.get());
    }
    assert(p1->sv_process_handle.expired());
    assert(p1.use_count() == 1);
}

void test_semaphore_fast_path_and_fifo() {
    RuntimeHarness h;
    VSemaphore sem;
    sem.keys = 1;
    std::vector<std::string> log;
    auto waiter = [&](std::shared_ptr<VProc> p, int64_t need, const char* tag) -> VCoro {
        co_await sem.get(p, need);
        log.push_back(tag);
        co_return;
    };
    auto p1 = VProc::spawn(nullptr, &h.sched);
    auto p2 = VProc::spawn(nullptr, &h.sched);
    auto p3 = VProc::spawn(nullptr, &h.sched);
    (void)waiter(p1, 2, "w2");
    assert(log.empty());
    assert(sem.waiters.size() == 1);
    assert(sem.keys == 1);
    // IEEE 1800 / Verilator: p2 requesting 1 key succeeds immediately even though p1 waits for 2.
    (void)waiter(p2, 1, "fast1");
    assert(log.size() == 1 && log[0] == "fast1");
    assert(sem.keys == 0);
    assert(sem.waiters.size() == 1);
    // Queue p3 needing 1 key behind p1 (needing 2): put(2) must wake p1 first (FIFO).
    (void)waiter(p3, 1, "queued1");
    assert(sem.waiters.size() == 2);
    sem.put(2, &h.sched);
    assert(sem.keys == 0);
    assert(sem.waiters.size() == 1);
    assert(h.sched.resume_deferred());
    assert(log.size() == 2 && log[1] == "w2");
    sem.put(1, &h.sched);
    assert(h.sched.resume_deferred());
    assert(log.size() == 3 && log[2] == "queued1");
    assert(sem.keys == 0 && sem.waiters.empty());
}

void test_wait_storage_is_reused() {
    RuntimeHarness h;
    std::vector<int> log;
    auto ticker = [&](std::shared_ptr<VProc> p, int id) -> VCoro {
        for (int i = 0; i < 3; ++i) {
            co_await h.sched.delay(h.now, 5, p);
            log.push_back(id);
            co_await h.trig.await_trigger(p);
        }
    };
    auto p1 = VProc::spawn(nullptr, &h.sched);
    auto p2 = VProc::spawn(nullptr, &h.sched);
    (void)ticker(p1, 1);
    (void)ticker(p2, 2);
    const VCoroSlot* slot = p1->suspended_slot.p;
    for (int i = 0; i < 3; ++i) {
        // Equal deadlines wake in the order the processes started waiting.
        h.now += 5;
        assert(h.sched.resume_timed(h.now));
        assert((log == std::vector<int>{1, 2}));
        log.clear();
        assert(h.sched.timed.empty() && h.trig.waiting.items.size() == 2);
        assert(p1->suspended_slot.p == slot);
        h.trig.fire(h.now);
        assert(h.trig.waiting.empty());
        h.settle();
    }
    assert(!p1->suspended_slot.lock() && p1->spare_slot.get() == slot);
    assert(p1.use_count() == 1 && p2.use_count() == 1);
}

void test_timed_queue_order() {
    // Compare with a plain sorted list, with ties, new earliest deadlines and killed processes.
    VTimedQueue queue;
    std::vector<std::pair<uint64_t, std::shared_ptr<VProc>>> expected;
    std::mt19937 rng(7);
    uint64_t now = 0;
    size_t woken = 0;
    for (int step = 0; step < 20000; ++step) {
        const bool growing = (step / 2000) % 2 == 0;
        const uint32_t action = rng() % 10;
        if (action < (growing ? 6u : 3u)) {
            const uint64_t deadline = now + 1 + rng() % 12;
            auto p = VProc::spawn(nullptr);
            queue.add(deadline, VTimed{VCoroHandle{std::noop_coroutine(), p}});
            auto at = std::upper_bound(expected.begin(), expected.end(), deadline,
                                       [](uint64_t d, const auto& e) { return d < e.first; });
            expected.insert(at, {deadline, std::move(p)});
        } else if (action == 9 && !expected.empty()) {
            auto victim = expected.begin() + static_cast<std::ptrdiff_t>(rng() % expected.size());
            victim->second->state = VProc::KILLED;
            expected.erase(victim);
        } else {
            assert(queue.next_live() == (expected.empty() ? ~0ULL : expected.front().first));
            queue.prune_killed();
            assert(queue.empty() == expected.empty());
            if (expected.empty()) continue;
            assert(queue.next_at() == expected.front().first);
            now = queue.next_at();
            assert(queue.pop().process.slot->proc == expected.front().second);
            expected.erase(expected.begin());
            ++woken;
        }
        assert(queue.size() <= std::max<size_t>(64, 2 * expected.size() + 64));
    }
    assert(woken > 1000);
}

struct ClockProbe {
    RuntimeHarness& h;
    std::vector<int>& log;
    int id;
    static void tick(void* self) {
        auto& c = *static_cast<ClockProbe*>(self);
        assert(g_touches.running == TOUCH_CLOCK);
        c.log.push_back(c.id);
        c.h.sched.call_after(c.h.now, 5, &tick, self, TOUCH_CLOCK);
    }
};

void test_call_after_keeps_turn() {
    RuntimeHarness h;
    std::vector<int> log;
    auto process = [&](std::shared_ptr<VProc> p, int id) -> VCoro {
        for (;;) {
            co_await h.sched.delay(h.now, 5, p);
            if (p->state == VProc::KILLED) co_return;
            log.push_back(id);
        }
    };
    ClockProbe first{h, log, 1}, last{h, log, 3};
    auto p = VProc::spawn(nullptr, &h.sched);
    h.sched.call_after(0, 5, &ClockProbe::tick, &first, TOUCH_CLOCK);
    (void)process(p, 2);
    h.sched.call_after(0, 5, &ClockProbe::tick, &last, TOUCH_CLOCK);
    for (h.now = 5; h.now < 50; h.now += 5) {
        assert(h.sched.next_time(h.now - 1) == h.now && h.sched.has_timed_at(h.now));
        const auto before = g_touches;
        log.clear();
        assert(h.sched.resume_timed(h.now));
        assert((log == std::vector<int>{1, 2, 3}));
        assert(static_cast<uint32_t>(g_touches.count) >= static_cast<uint32_t>(before.count) + 2 && g_touches.running == before.running);
        assert(!h.sched.has_timed_at(h.now));
    }
    // A clock counts as pending even when every process is gone.
    p->kill_tree();
    assert(h.sched.resume_deferred());
    assert(h.sched.next_time(0) == h.now);
    h.sched.clear();
    assert(h.sched.next_time(0) == ~0ULL && p.use_count() == 1);
}

struct ManyClocks {
    RuntimeHarness h;
    std::mt19937 rng{11};
    std::vector<int> log;
    std::vector<std::pair<uint64_t, int>> expected;  // by time, then in the order they were added

    void expect(uint64_t deadline, int id) {
        expected.insert(std::upper_bound(expected.begin(), expected.end(), deadline, [](uint64_t d, const auto& e) { return d < e.first; }),
                        {deadline, id});
    }
    uint64_t pause(int id) { return id % 4 ? 5 * (1 + id % 3) : 1 + rng() % 12; }
};
struct ManyClocksOne {
    ManyClocks& all;
    int id;
    void wait() {
        const uint64_t ticks = all.pause(id);
        all.expect(all.h.now + ticks, id);
        all.h.sched.call_after(all.h.now, ticks, [](void* self) {
            auto& c = *static_cast<ManyClocksOne*>(self);
            c.all.log.push_back(c.id);
            c.wait();
        }, this, TOUCH_CLOCK);
    }
};

void test_many_clocks_and_processes() {
    // Clocks and processes of equal and random periods, against a plain sorted list.
    for (int clocks : {1, 2, 3, 20}) {
        for (int processes : {0, 1, 5}) {
            ManyClocks m;
            auto process = [&m](std::shared_ptr<VProc> p, int id) -> VCoro {
                for (;;) {
                    const uint64_t ticks = m.pause(id);
                    m.expect(m.h.now + ticks, id);
                    co_await m.h.sched.delay(m.h.now, ticks, p);
                    if (p->state == VProc::KILLED) co_return;
                    m.log.push_back(id);
                }
            };
            std::vector<ManyClocksOne> clock;
            for (int i = 0; i < clocks; ++i) clock.push_back({m, i + 1});
            for (auto& c : clock) c.wait();
            for (int i = 0; i < processes; ++i) (void)process(VProc::spawn(nullptr, &m.h.sched), 100 + i);
            m.h.sched.busy = false;
            size_t alone = 0;
            for (int step = 0; step < 2000; ++step) {
                const uint64_t next = m.expected.front().first;
                assert(m.h.sched.next_time(m.h.now) == next && !m.h.sched.has_timed_at(next - 1));
                m.h.now = next;
                std::vector<int> due;
                while (m.expected.front().first == next) {
                    due.push_back(m.expected.front().second);
                    m.expected.erase(m.expected.begin());
                    if (m.expected.empty()) break;
                }
                const bool only_clocks = std::all_of(due.begin(), due.end(), [](int id) { return id < 100; });
                assert(m.h.sched.clock_alone(next) == only_clocks);
                m.log.clear();
                if (only_clocks) {
                    m.h.sched.run_clocks(next);
                    ++alone;
                } else {
                    assert(m.h.sched.resume_timed(next));
                }
                assert(m.log == due && !m.h.sched.has_timed_at(next));
            }
            assert((processes == 0) == (alone == 2000) && (alone > 0 || clocks < 4));
            m.h.sched.clear();
            assert(m.h.sched.next_time(0) == ~0ULL);
        }
    }
}

void test_waits_by_plain_pointer() {
    RuntimeHarness h;
    std::vector<int> log;
    auto child = [&](VProc* p) -> VCoro {
        co_await h.sched.delay(h.now, 1, p);
        log.push_back(3);
    };
    auto process = [&](VProc* p) -> VCoro {
        for (int i = 0; i < 2; ++i) {
            co_await h.sched.delay(h.now, 5, p);
            log.push_back(1);
            assert(g_active_vproc.get() == p);
            // Another process that starts and waits here must leave this one active.
            auto c = VProc::spawn(g_active_vproc, &h.sched);
            {
                VProcActiveGuard active{c};
                (void)child(c.get());
            }
            assert(g_active_vproc.get() == p);
            co_await h.trig.await_trigger(p);
            log.push_back(2);
        }
    };
    auto p = VProc::spawn(nullptr, &h.sched);
    (void)process(p.get());  // not active yet, so the wait has to find its own reference
    assert(p.use_count() == 2);
    for (int i = 0; i < 2; ++i) {
        h.now += 5;
        assert(h.sched.resume_timed(h.now));
        assert(p.use_count() == 2 && !g_active_vproc);
        assert(h.sched.resume_timed(++h.now));
        h.trig.fire(h.now);
        h.settle();
    }
    assert((log == std::vector<int>{1, 3, 2, 1, 3, 2}));
    assert(p.use_count() == 1 && !g_active_vproc && !active_process_rng);
}

void test_slot_references() {
    auto p = VProc::spawn(nullptr);
    VSlotWeakRef weak;
    {
        auto slot = VSlotRef::make(nullptr, p);
        weak = slot;
        auto copy = weak.lock();
        assert(copy.get() == slot.get() && slot->strong == 2);
    }
    // Still named by a weak reference, so the slot is neither live nor reusable.
    assert(!weak.lock() && !p->spare_slot && p.use_count() == 1);
    weak.reset();
    // Retiring a slot hands over its process, and gives the slot back only if nothing else names it.
    {
        auto slot = VSlotRef::make(nullptr, p);
        const VCoroSlot* where = slot.get();
        auto owner = slot.retire();
        assert(owner == p && !slot && p.use_count() == 2 && p->spare_slot.get() == where);
        auto shared = VSlotRef::make(nullptr, p);
        auto other = shared;
        owner = shared.retire();
        assert(owner == p && !shared && other->proc == p && other->strong == 1 && !p->spare_slot);
    }
    assert(p.use_count() == 1 && p->spare_slot);
    assert(!VSlotRef::make(nullptr, nullptr).retire());
    // The slot holds the last reference to its process.
    auto last = VSlotRef::make(nullptr, std::move(p));
    last.reset();
}

void test_killed_waiters_do_not_fire() {
    RuntimeHarness h;
    std::vector<int> log;
    VEvent ev;
    auto waiter = [&](std::shared_ptr<VProc> p, int id) -> VCoro {
        VProcFinishGuard fg{p};
        co_await ev.await_trigger(p, &h.sched);
        if (p->state == VProc::KILLED) co_return;
        log.push_back(id);
    };
    std::vector<std::shared_ptr<VProc>> procs;
    for (int i = 0; i < 4; ++i) {
        procs.push_back(VProc::spawn(nullptr, &h.sched));
        (void)waiter(procs.back(), i);
    }
    procs[1]->kill_tree();
    ev.trigger(0, &h.sched);
    h.settle();
    assert((log == std::vector<int>{0, 2, 3}));
    assert(ev.st->waiters.empty());
    for (const auto& p : procs) assert(p.use_count() == 1);
}

// A loop that only waits goes back to its list without being resumed, in turn with processes that are.
void test_loops_wait_in_place() {
    VDelaySched sched;
    VTriggerSched trig{.sched = &sched};
    std::vector<std::string> log;
    auto loop = [&](std::shared_ptr<VProc> p, int id, int left) -> VCoro {
        VProcFinishGuard fg{p};
        auto stays = [&](bool changed) {
            log.push_back("ask " + std::to_string(id) + (changed ? "+" : ""));
            return --left != 0;
        };
        co_await trig.await_loop(p.get(), stays);
        if (p->state == VProc::KILLED) co_return;
        log.push_back("run " + std::to_string(id));
    };
    auto plain = [&](std::shared_ptr<VProc> p) -> VCoro {
        VProcFinishGuard fg{p};
        co_await trig.await_trigger(p.get());
        if (p->state == VProc::KILLED) co_return;
        log.push_back("plain");
    };
    auto start = [&](auto&& body, auto... args) {
        auto p = VProc::spawn(nullptr, &sched);
        VProcActiveGuard guard(p);
        (void)body(p, args...);
        return p;
    };
    const auto a = start(loop, 0, 2), b = start(loop, 1, 3), c = start(plain), d = start(loop, 2, 2), e = start(loop, 3, 9);
    trig.fire();
    assert(trig.resume_ready());
    // Only the first question and those after a resumed process say that something may have changed.
    assert((log == std::vector<std::string>{"ask 0+", "ask 1", "plain", "ask 2+", "ask 3"}));
    assert(trig.waiting.items.size() == 4 && trig.ready_q.empty() && !g_active_vproc);
    log.clear();
    b->suspend(); // Isn't asked while it is suspended
    e->kill_tree();
    trig.fire();
    trig.resume_ready();
    assert((log == std::vector<std::string>{"ask 0+", "run 0", "ask 2+", "run 2"}));
    assert(a->state == VProc::FINISHED && c->state == VProc::FINISHED && d->state == VProc::FINISHED && trig.waiting.empty());
    b->resume();
    sched.resume_deferred();
    assert(log.back() == "run 1" && b->state == VProc::FINISHED);
    // Alone in the list
    const auto f = start(loop, 4, 2);
    log.clear();
    for (int i = 0; i < 2; ++i) {
        trig.fire();
        assert(trig.resume_ready());
    }
    assert((log == std::vector<std::string>{"ask 4+", "ask 4+", "run 4"}) && f->state == VProc::FINISHED);
}

// Of the processes on `wait (x)`, only those whose condition holds are resumed. The others keep their order.
void test_conditions_without_resuming() {
    VDelaySched sched;
    VWaitSched waits;
    std::vector<int> log;
    bool flags[5]{};
    auto waiter = [&](std::shared_ptr<VProc> p, int id) -> VCoro {
        VProcFinishGuard fg{p};
        const auto holds = [&]() -> bool { return flags[id]; };
        while (!holds()) {
            co_await waits.await_until(p.get(), holds);
            if (p->state == VProc::KILLED) co_return;
        }
        log.push_back(id);
    };
    std::vector<std::shared_ptr<VProc>> procs;
    for (int i = 0; i < 5; ++i) {
        procs.push_back(VProc::spawn(nullptr, &sched));
        VProcActiveGuard guard(procs.back());
        (void)waiter(procs.back(), i);
    }
    assert(!waits.any_to_run());
    waits.resume_all();
    assert(log.empty() && waits.waiting.size() == 5);
    flags[1] = flags[3] = true;
    assert(waits.any_to_run());
    waits.resume_all();
    assert((log == std::vector<int>{1, 3}) && waits.waiting.size() == 3);
    procs[0]->suspend();
    procs[2]->kill_tree();
    waits.resume_all();
    assert(waits.waiting.size() == 1); // The suspended one is held by its process, the killed one is gone
    flags[0] = flags[4] = true;
    waits.resume_all();
    assert((log == std::vector<int>{1, 3, 4}) && waits.waiting.empty());
    procs[0]->resume();
    sched.resume_deferred();
    assert((log == std::vector<int>{1, 3, 4, 0}));
    for (const auto& p : procs) assert(p->is_dead());
}

} // namespace

int main() {
    test_coro_nesting_and_modelexit();
    test_active_zero_timed_ordering_and_prune();
    test_disable_finished_parent_live_grandchild_and_join_any();
    test_clear_while_suspended();
    test_already_killed_await();
    test_immediate_kill_unwind_and_scope_wrapper();
    test_dyn_trigger_poll_kill_and_clear();
    test_vproc_rng_stability();
    test_semaphore_fast_path_and_fifo();
    test_wait_storage_is_reused();
    test_timed_queue_order();
    test_call_after_keeps_turn();
    test_many_clocks_and_processes();
    test_waits_by_plain_pointer();
    test_slot_references();
    test_killed_waiters_do_not_fire();
    test_loops_wait_in_place();
    test_conditions_without_resuming();
    std::puts("CORO_RUNTIME_TESTS_OK");
    return 0;
}

