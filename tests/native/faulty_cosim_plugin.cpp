/*
 * Adversarial Cosim Plugin for VeloSim Fault-Handling Qualification.
 *
 * Config modes:
 *   mode=need_heap   -> attempts host allocator during init (fails in strict static mode)
 *   mode=clean_heap  -> allocates & frees cleanly via host tracked allocator
 *   mode=oom         -> requests huge block to verify max_heap_bytes ceiling
 *   mode=leak        -> allocates via host tracked allocator and forgets to free in destroy()
 *   mode=overrun     -> overwrites 1 byte past the end of the static slab in step()
 *   mode=exception   -> throws std::runtime_error inside C++ step (caught at extern "C" boundary)
 *   mode=crash       -> triggers a real SIGSEGV (null deref) in step() when cmd pin == 1
 *   mode=abort       -> prints to stderr and calls abort() in step()
 *   mode=hang        -> loops forever in step()
 */

#include "../../native/cosim/velosim_cosim.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <stdexcept>

namespace {

enum FaultMode : int {
    MODE_CLEAN_HEAP = 0,
    MODE_NEED_HEAP  = 1,
    MODE_OOM        = 2,
    MODE_LEAK       = 3,
    MODE_OVERRUN    = 4,
    MODE_EXCEPTION  = 5,
    MODE_CRASH      = 6,
    MODE_HANG       = 7,
    MODE_ABORT      = 8
};

struct alignas(64) FaultyState {
    int mode = MODE_CLEAN_HEAP;
    vs_cosim_allocator alloc{};
    int has_alloc = 0;
    void* heap_block = nullptr;
    size_t heap_size = 0;
    char err[256]{};
    uint64_t payload[8]{};
};

FaultMode parseMode(const char* cfg) noexcept {
    if (!cfg) return MODE_CLEAN_HEAP;
    if (std::strstr(cfg, "mode=need_heap")) return MODE_NEED_HEAP;
    if (std::strstr(cfg, "mode=oom")) return MODE_OOM;
    if (std::strstr(cfg, "mode=leak")) return MODE_LEAK;
    if (std::strstr(cfg, "mode=overrun")) return MODE_OVERRUN;
    if (std::strstr(cfg, "mode=exception")) return MODE_EXCEPTION;
    if (std::strstr(cfg, "mode=crash")) return MODE_CRASH;
    if (std::strstr(cfg, "mode=hang")) return MODE_HANG;
    if (std::strstr(cfg, "mode=abort")) return MODE_ABORT;
    return MODE_CLEAN_HEAP;
}

vs_cosim_status qLayout(const char* /*cfg*/, vs_cosim_layout* out) noexcept {
    if (!out) return VS_COSIM_ERR_INVALID_ARG;
    out->abi_version = VS_COSIM_ABI_VERSION;
    out->caps = VS_COSIM_CAP_SPARSE_HEAP;
    out->state_bytes = sizeof(FaultyState);
    out->state_align = alignof(FaultyState);
    out->in_port_count = 1;
    out->out_port_count = 1;
    return VS_COSIM_OK;
}

vs_cosim_status dPorts(const char* /*cfg*/, vs_cosim_port_desc* in, uint32_t ic,
                       vs_cosim_port_desc* out, uint32_t oc) noexcept {
    if (ic < 1 || oc < 1 || !in || !out) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
    in[0] = {"cmd", 32, VS_COSIM_INPUT, VS_COSIM_PORT_NONE};
    out[0] = {"rsp", 32, VS_COSIM_OUTPUT, VS_COSIM_PORT_NONE};
    return VS_COSIM_OK;
}

vs_cosim_status initFn(void* buf, size_t bytes, const char* cfg, const vs_cosim_allocator* alloc) noexcept {
    if (!buf || bytes < sizeof(FaultyState)) return VS_COSIM_ERR_BUFFER_TOO_SMALL;
    auto* st = ::new (buf) FaultyState();
    st->mode = parseMode(cfg);
    if (alloc) {
        st->alloc = *alloc;
        st->has_alloc = 1;
    }
    if (st->mode == MODE_NEED_HEAP || st->mode == MODE_CLEAN_HEAP || st->mode == MODE_LEAK || st->mode == MODE_OOM) {
        if (!st->has_alloc || !st->alloc.alloc_fn) {
            std::snprintf(st->err, sizeof(st->err), "dynamic allocation requested in strict static mode");
            return VS_COSIM_ERR_HEAP_FORBIDDEN;
        }
        size_t req = (st->mode == MODE_OOM) ? (512ULL * 1024ULL * 1024ULL) : 256ULL;
        st->heap_block = st->alloc.alloc_fn(st->alloc.user, req, 16);
        if (!st->heap_block) {
            std::snprintf(st->err, sizeof(st->err), "tracked allocator denied %zu-byte request", req);
            return VS_COSIM_ERR_OOM;
        }
        st->heap_size = req;
        std::memset(st->heap_block, 0x3C, req);
    }
    return VS_COSIM_OK;
}

vs_cosim_status resetFn(void* /*state*/) noexcept { return VS_COSIM_OK; }

void throwSomething() {
    throw std::runtime_error("intentional C++ model logic error");
}

vs_cosim_status stepFn(void* state, uint64_t /*t*/, const vs_cosim_w4* in, vs_cosim_w4* out) noexcept {
    auto* st = static_cast<FaultyState*>(state);
    if (!st || !in || !out) return VS_COSIM_ERR_INVALID_ARG;
    try {
        if (st->mode == MODE_EXCEPTION && (in[0].a & 1ULL) != 0ULL) {
            throwSomething();
        }
        if (st->mode == MODE_OVERRUN && (in[0].a & 1ULL) != 0ULL) {
            /* Intentionally corrupt 1 byte past the end of the static slab (into the host's trailing canary). */
            auto* raw = reinterpret_cast<volatile uint8_t*>(st);
            raw[sizeof(FaultyState)] = 0xFF;
        }
        if (st->mode == MODE_CRASH && (in[0].a & 1ULL) != 0ULL) {
            volatile int* p = nullptr;
            *p = 42;
        }
        if (st->mode == MODE_ABORT && (in[0].a & 1ULL) != 0ULL) {
            std::fputs("faulty model gives up\n", stderr);
            std::fflush(stderr);
            std::abort();
        }
        if (st->mode == MODE_HANG && (in[0].a & 1ULL) != 0ULL) {
            volatile uint64_t spin = 0;
            while (true) { spin = spin + 1; }
        }
        out[0] = vs_cosim_w4{in[0].a + 1ULL, 0ULL};
        return VS_COSIM_OK;
    } catch (const std::exception& ex) {
        std::snprintf(st->err, sizeof(st->err), "caught C++ exception: %s", ex.what());
        return VS_COSIM_ERR_EXCEPTION;
    } catch (...) {
        std::snprintf(st->err, sizeof(st->err), "caught unknown C++ exception");
        return VS_COSIM_ERR_EXCEPTION;
    }
}

vs_cosim_status destroyFn(void* state) noexcept {
    auto* st = static_cast<FaultyState*>(state);
    if (!st) return VS_COSIM_ERR_INVALID_ARG;
    if (st->mode != MODE_LEAK && st->heap_block && st->has_alloc && st->alloc.free_fn) {
        st->alloc.free_fn(st->alloc.user, st->heap_block, st->heap_size);
        st->heap_block = nullptr;
    }
    st->~FaultyState();
    return VS_COSIM_OK;
}

const char* errFn(const void* state) noexcept {
    return state ? static_cast<const FaultyState*>(state)->err : "null";
}

const vs_cosim_vtable kFaultyTable = {
    VS_COSIM_ABI_VERSION,
    VS_COSIM_MAGIC,
    "velosim.faulty_test_device",
    &qLayout,
    &dPorts,
    &initFn,
    &resetFn,
    &stepFn,
    &destroyFn,
    &errFn,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr
};

} // namespace

extern "C" VS_COSIM_API const vs_cosim_vtable* velosim_cosim_get_vtable(void) {
    return &kFaultyTable;
}
