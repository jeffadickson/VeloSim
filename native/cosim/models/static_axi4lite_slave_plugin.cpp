#include "static_axi4lite_slave.hpp"

extern "C" VS_COSIM_API const vs_cosim_vtable* velosim_cosim_get_vtable(void) {
    return vsrtl::cosim::StaticAxi4LiteSlave<1024>::vtable();
}
