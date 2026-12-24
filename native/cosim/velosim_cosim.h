#pragma once
/*
 * VeloSim Cross-Target Cosimulation Device ABI (v1)
 *
 * Pure C11 / C++20 flat-pin, static-allocation-first ABI shared across
 * VeloSim's C++, Rust (cosim_ffi), and C# (cosim_ffi / SharpTestBench) targets.
 *
 * Design principles:
 *   1. Zero string lookups and zero heap allocations in the hot step() path.
 *   2. Canonical 16-byte IEEE 1800 4-state word (aval, bval) matching W4 across
 *      C++, Rust (#[repr(C)]), and C# (LayoutKind.Sequential).
 *   3. Caller-owned static slab allocation by default (alloc == NULL enforces
 *      strict zero-heap operation and enables memcpy snapshot/restore).
 *   4. Structured error codes + slab-resident diagnostic strings (no C++
 *      exceptions ever cross extern "C").
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef VS_COSIM_API
#  if defined(_WIN32)
#    define VS_COSIM_API __declspec(dllexport)
#  elif defined(__GNUC__) || defined(__clang__)
#    define VS_COSIM_API __attribute__((visibility("default")))
#  else
#    define VS_COSIM_API
#  endif
#endif

#define VS_COSIM_ABI_VERSION 1u
#define VS_COSIM_MAGIC UINT64_C(0x5653434F53494D31) /* "VSCOSIM1" */

/* Canonical 16-byte 4-state word: 0=(0,0), 1=(1,0), Z=(0,1), X=(1,1). */
typedef struct vs_cosim_w4 {
    uint64_t a; /* aval */
    uint64_t b; /* bval */
} vs_cosim_w4;

typedef enum vs_cosim_dir {
    VS_COSIM_INPUT  = 1,
    VS_COSIM_OUTPUT = 2
} vs_cosim_dir;

typedef enum vs_cosim_port_flags {
    VS_COSIM_PORT_NONE      = 0u,
    VS_COSIM_PORT_CLOCK     = 1u << 0,
    VS_COSIM_PORT_RESET     = 1u << 1,
    VS_COSIM_PORT_TWO_STATE = 1u << 2
} vs_cosim_port_flags;

typedef enum vs_cosim_caps {
    VS_COSIM_CAP_NONE        = 0u,
    VS_COSIM_CAP_STATIC_ONLY = 1u << 0, /* Zero heap allocations required */
    VS_COSIM_CAP_SNAPSHOT    = 1u << 1, /* Supports snapshot()/restore() */
    VS_COSIM_CAP_SPARSE_HEAP = 1u << 2, /* May use host-supplied allocator */
    VS_COSIM_CAP_BACKDOOR    = 1u << 3  /* Supports read_mem/write_mem/load_hex */
} vs_cosim_caps;

typedef enum vs_cosim_status {
    VS_COSIM_OK                  = 0,
    VS_COSIM_ERR_INVALID_ARG     = 1,
    VS_COSIM_ERR_ABI_MISMATCH    = 2,
    VS_COSIM_ERR_BUFFER_TOO_SMALL = 3,
    VS_COSIM_ERR_ALIGNMENT       = 4,
    VS_COSIM_ERR_OOM             = 5,
    VS_COSIM_ERR_HEAP_FORBIDDEN  = 6,
    VS_COSIM_ERR_ADDR_OOB        = 7,
    VS_COSIM_ERR_UNKNOWN_CONTROL = 8,
    VS_COSIM_ERR_PROTOCOL        = 9,
    VS_COSIM_ERR_EXCEPTION       = 10,
    VS_COSIM_ERR_CANARY_CORRUPTED = 11,
    VS_COSIM_ERR_MEMORY_LEAK     = 12,
    VS_COSIM_ERR_CRASH           = 13,
    VS_COSIM_ERR_UNSUPPORTED     = 14
} vs_cosim_status;

typedef struct vs_cosim_port_desc {
    const char* name;
    uint32_t width;      /* 1..64 bits */
    uint32_t direction;  /* vs_cosim_dir */
    uint32_t flags;      /* vs_cosim_port_flags */
} vs_cosim_port_desc;

typedef struct vs_cosim_layout {
    uint32_t abi_version;
    uint32_t caps;           /* vs_cosim_caps bitmask */
    size_t   state_bytes;    /* Exact caller-provided slab size in bytes */
    size_t   state_align;    /* Power-of-two alignment (e.g., 64) */
    uint32_t in_port_count;
    uint32_t out_port_count;
} vs_cosim_layout;

/*
 * Optional tracked host allocator.
 * When NULL is passed to init(), the device MUST operate in strict static mode
 * using only [state_buf, state_buf + state_bytes) and return
 * VS_COSIM_ERR_HEAP_FORBIDDEN if dynamic memory is required.
 */
typedef struct vs_cosim_allocator {
    void* user;
    void* (*alloc_fn)(void* user, size_t size, size_t align);
    void  (*free_fn)(void* user, void* ptr, size_t size);
} vs_cosim_allocator;

typedef struct vs_cosim_vtable {
    uint32_t    abi_version;
    uint64_t    magic;
    const char* model_name;

    /* Query exact static workspace layout and port counts for optional config string (key=value;...). */
    vs_cosim_status (*query_layout)(const char* config, vs_cosim_layout* out_layout);

    /* Populate caller-owned input and output port descriptor arrays. */
    vs_cosim_status (*describe_ports)(
        const char* config,
        vs_cosim_port_desc* in_ports, uint32_t in_cap,
        vs_cosim_port_desc* out_ports, uint32_t out_cap);

    /* Construct device state in caller-owned aligned static slab. */
    vs_cosim_status (*init)(
        void* state_buf, size_t state_bytes,
        const char* config,
        const vs_cosim_allocator* alloc_or_null);

    /* Reset device state without reallocating. */
    vs_cosim_status (*reset)(void* state);

    /* Hot-path evaluation: flat 16-byte W4 input/output pin arrays. */
    vs_cosim_status (*step)(
        void* state,
        uint64_t sim_time,
        const vs_cosim_w4* in_pins,
        vs_cosim_w4* out_pins);

    /* Destroy device state and release any allocator-backed blocks. */
    vs_cosim_status (*destroy)(void* state);

    /* Non-allocating last diagnostic string owned by the state slab (never NULL). */
    const char* (*last_error)(const void* state);

    /* Optional binary snapshot/restore (NULL if VS_COSIM_CAP_SNAPSHOT not set). */
    vs_cosim_status (*snapshot)(const void* state, void* dst, size_t dst_bytes, size_t* out_written);
    vs_cosim_status (*restore)(void* state, const void* src, size_t src_bytes);

    /* Optional memory backdoor (NULL if VS_COSIM_CAP_BACKDOOR not set). */
    vs_cosim_status (*read_mem)(const void* state, uint64_t word_addr, vs_cosim_w4* out_val);
    vs_cosim_status (*write_mem)(void* state, uint64_t word_addr, vs_cosim_w4 val);
    vs_cosim_status (*load_hex)(void* state, const char* path, uint64_t base_word_addr, size_t* out_loaded);
} vs_cosim_vtable;

/* Plugin entry point exported by shared cosim device libraries (.so/.dylib/.dll). */
typedef const vs_cosim_vtable* (*vs_cosim_get_vtable_fn)(void);
#define VS_COSIM_ENTRY_SYMBOL "velosim_cosim_get_vtable"

static inline const char* vs_cosim_status_name(vs_cosim_status s) {
    switch (s) {
        case VS_COSIM_OK:                   return "OK";
        case VS_COSIM_ERR_INVALID_ARG:      return "INVALID_ARG";
        case VS_COSIM_ERR_ABI_MISMATCH:     return "ABI_MISMATCH";
        case VS_COSIM_ERR_BUFFER_TOO_SMALL: return "BUFFER_TOO_SMALL";
        case VS_COSIM_ERR_ALIGNMENT:        return "ALIGNMENT";
        case VS_COSIM_ERR_OOM:              return "OOM";
        case VS_COSIM_ERR_HEAP_FORBIDDEN:   return "HEAP_FORBIDDEN";
        case VS_COSIM_ERR_ADDR_OOB:         return "ADDR_OOB";
        case VS_COSIM_ERR_UNKNOWN_CONTROL:  return "UNKNOWN_CONTROL";
        case VS_COSIM_ERR_PROTOCOL:         return "PROTOCOL";
        case VS_COSIM_ERR_EXCEPTION:        return "EXCEPTION";
        case VS_COSIM_ERR_CANARY_CORRUPTED: return "CANARY_CORRUPTED";
        case VS_COSIM_ERR_MEMORY_LEAK:      return "MEMORY_LEAK";
        case VS_COSIM_ERR_CRASH:            return "CRASH";
        case VS_COSIM_ERR_UNSUPPORTED:      return "UNSUPPORTED";
        default:                            return "UNKNOWN";
    }
}

#ifdef __cplusplus
}
#endif
