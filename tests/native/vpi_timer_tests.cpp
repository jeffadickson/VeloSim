// Lifetime of delayed (cbAfterDelay) VPI callbacks. The timer heap stores raw pointers, so
// each test checks the heap itself: a stale entry would only crash under a sanitizer.
#include "velosim_verilated.hpp"
#include <cstdio>

namespace {

int failures = 0;
int fired = 0;

#define CHECK(cond)                                                   \
    do {                                                              \
        if (!(cond)) {                                                \
            std::printf("FAIL %s:%d: %s\n", __func__, __LINE__, #cond); \
            ++failures;                                               \
        }                                                             \
    } while (0)

PLI_INT32 count_fire(p_cb_data) {
    ++fired;
    return 0;
}

vpiHandle after(uint32_t delay) {
    s_vpi_time time{};
    time.type = vpiSimTime;
    time.low = delay;
    s_cb_data data{};
    data.reason = cbAfterDelay;
    data.cb_rtn = count_fire;
    data.time = &time;
    return vpi_register_cb(&data);
}

// Releasing the handle of a waiting callback cancels it, and leaves the others alone.
void released_handle() {
    VerilatedContext ctx;
    int model = 0;
    auto& rt = vsim_rt::Runtime::instance();
    rt.attach(&ctx, [] {}, &model, "test");
    fired = 0;
    vpiHandle first = after(5);
    vpiHandle second = after(7);
    CHECK(first && second);
    CHECK(vpi_free_object(first) == 1);
    CHECK(vpi_free_object(first) == 0);
    CHECK(VerilatedVpi::cbNextDeadline() == 7);
    ctx.time(10);
    VerilatedVpi::callTimedCbs();
    CHECK(fired == 1);
    CHECK(rt.timer_heap.empty());
    rt.detach(&model);
}

// Attaching a model discards earlier callbacks, so nothing may remain scheduled. The previous
// test destroyed its context, so registering here also checks that detaching forgot it.
void registered_before_attach() {
    VerilatedContext ctx;
    int model = 0;
    auto& rt = vsim_rt::Runtime::instance();
    fired = 0;
    CHECK(rt.ctx == nullptr);
    CHECK(after(5) != nullptr);
    rt.attach(&ctx, [] {}, &model, "test");
    CHECK(rt.timer_heap.empty());
    if (rt.timer_heap.empty()) {
        ctx.time(10);
        VerilatedVpi::callTimedCbs();
        CHECK(fired == 0);
        // A callback registered after attaching still fires.
        CHECK(after(5) != nullptr);
        ctx.time(15);
        VerilatedVpi::callTimedCbs();
        CHECK(fired == 1);
    }
    rt.detach(&model);
}

// Removal is the other path that must unlink a waiting callback.
void removed_callback() {
    VerilatedContext ctx;
    int model = 0;
    auto& rt = vsim_rt::Runtime::instance();
    rt.attach(&ctx, [] {}, &model, "test");
    fired = 0;
    CHECK(vpi_remove_cb(after(5)) == 1);
    CHECK(rt.timer_heap.empty());
    ctx.time(10);
    VerilatedVpi::callTimedCbs();
    CHECK(fired == 0);
    rt.detach(&model);
}

}  // namespace

int main() {
    released_handle();
    registered_before_attach();
    removed_callback();
    if (!failures) std::puts("vpi timer tests passed");
    return failures ? 1 : 0;
}
