#include "static_dram.hpp"

extern "C" VS_COSIM_API const vs_cosim_vtable* velosim_cosim_get_vtable(void) {
    return vsrtl::cosim::StaticDram<4096, 4, 64, 32>::vtable();
}
