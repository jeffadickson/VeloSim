#include "static_uart.hpp"

extern "C" VS_COSIM_API const vs_cosim_vtable* velosim_cosim_get_vtable(void) {
    return vsrtl::cosim::StaticUart<1024, 32>::vtable();
}
