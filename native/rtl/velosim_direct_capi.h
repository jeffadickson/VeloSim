#pragma once
/*
 * VeloSim Direct C ABI Wrapper for SharpTestBench DirectSimSession.
 * Compile alongside any generated V<Top>.h model by defining:
 *   #define VELOSIM_DIRECT_MODEL_CLASS V<Top>
 */
#include "external_model.h"
#include <cstdint>
#include <cstring>
#include <new>

#ifndef VELOSIM_DIRECT_MODEL_CLASS
#error "Define VELOSIM_DIRECT_MODEL_CLASS before including velosim_direct_capi.h"
#endif

extern "C" {

VS_VPI_API void* vs_direct_create(void) {
    return new (std::nothrow) VELOSIM_DIRECT_MODEL_CLASS();
}

VS_VPI_API void vs_direct_destroy(void* handle) {
    delete static_cast<vsrtl::Model*>(handle);
}

VS_VPI_API const char* vs_direct_model_name(void* handle) {
    auto* m = static_cast<vsrtl::Model*>(handle);
    return m ? m->name().c_str() : "";
}

VS_VPI_API int32_t vs_direct_signal_count(void* handle) {
    auto* m = static_cast<vsrtl::Model*>(handle);
    return m ? static_cast<int32_t>(m->signals().size()) : 0;
}

VS_VPI_API int32_t vs_direct_signal_info(
    void* handle,
    int32_t id,
    const char** name,
    int32_t* width,
    int32_t* direction,
    int32_t* is_signed,
    int32_t* two_state) {
    auto* m = static_cast<vsrtl::Model*>(handle);
    if (!m || id < 0 || static_cast<size_t>(id) >= m->signals().size()) return -1;
    const auto& s = m->signals()[static_cast<size_t>(id)];
    if (name) *name = s.name ? s.name : "";
    if (width) *width = s.width;
    if (direction) {
        *direction = s.direction == vpiInput ? 1
                   : s.direction == vpiOutput ? 2
                   : 5;
    }
    if (is_signed) *is_signed = s.is_signed ? 1 : 0;
    if (two_state) *two_state = s.two_state ? 1 : 0;
    return 0;
}

VS_VPI_API int32_t vs_direct_find_signal(void* handle, const char* name) {
    auto* m = static_cast<vsrtl::Model*>(handle);
    if (!m || !name) return -1;
    const auto& sigs = m->signals();
    for (size_t i = 0; i < sigs.size(); ++i) {
        if (sigs[i].name && std::strcmp(sigs[i].name, name) == 0)
            return static_cast<int32_t>(i);
    }
    return -1;
}

VS_VPI_API int32_t vs_direct_get64(
    void* handle,
    int32_t id,
    uint64_t* value,
    uint64_t* unknown,
    uint64_t* highz,
    int32_t* width) {
    auto* m = static_cast<vsrtl::Model*>(handle);
    if (!m || id < 0 || static_cast<size_t>(id) >= m->signals().size()) return -1;
    const auto w = m->get(static_cast<size_t>(id));
    const uint64_t mask = w.w >= 64 ? ~0ULL : ((1ULL << w.w) - 1ULL);
    if (value) *value = static_cast<uint64_t>(w.v) & mask;
    if (unknown) *unknown = static_cast<uint64_t>(w.x) & mask;
    if (highz) *highz = static_cast<uint64_t>(w.z) & mask;
    if (width) *width = w.w;
    return 0;
}

VS_VPI_API int32_t vs_direct_put64(
    void* handle,
    int32_t id,
    uint64_t value,
    uint64_t unknown,
    uint64_t highz,
    int32_t width) {
    auto* m = static_cast<vsrtl::Model*>(handle);
    if (!m || id < 0 || static_cast<size_t>(id) >= m->signals().size()) return -1;
    int32_t w = width > 0 ? width : m->signals()[static_cast<size_t>(id)].width;
    if (w > 64) w = 64;
    m->put(static_cast<size_t>(id), vsrtl::word(value, unknown, highz, w));
    return 0;
}

VS_VPI_API uint64_t vs_direct_time(void* handle) {
    auto* m = static_cast<vsrtl::Model*>(handle);
    return m ? m->time() : 0ULL;
}

VS_VPI_API void vs_direct_time_inc(void* handle, uint64_t delta) {
    auto* m = static_cast<vsrtl::Model*>(handle);
    if (m) m->timeInc(delta);
}

VS_VPI_API void vs_direct_eval(void* handle) {
    auto* m = static_cast<vsrtl::Model*>(handle);
    if (m) m->eval();
}

VS_VPI_API void vs_direct_final(void* handle) {
    auto* m = static_cast<vsrtl::Model*>(handle);
    if (m) m->final();
}

VS_VPI_API int32_t vs_direct_got_finish(void* handle) {
    auto* m = static_cast<vsrtl::Model*>(handle);
    return (m && m->gotFinish()) ? 1 : 0;
}

} // extern "C"
