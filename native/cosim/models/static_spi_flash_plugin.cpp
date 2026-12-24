#include "static_spi_flash.hpp"

extern "C" VS_COSIM_API const vs_cosim_vtable* velosim_cosim_get_vtable(void) {
    return vsrtl::cosim::StaticSpiFlash<16384>::vtable();
}
