#pragma once

#include "velosim_gpu/ir.hpp"
#include "velosim_gpu/soa_batch.hpp"

#include <string>

namespace velosim::gpu {

struct WgslEmitOptions {
    uint32_t workgroup_size = 64;
    bool force_two_state = false;
    bool drive_inputs_with_ca90_150 = false;
};

struct WgslEmitResult {
    bool ok = false;
    std::string error;
    std::string wgsl;
    SoaLayout layout;
};

// Emit a portable WebGPU/WGSL compute shader implementing fused K-cycle SoA batch
// simulation for a validated velosim.rtl.v1 design.
WgslEmitResult emit_wgsl_batch_shader(const Design& d, const WgslEmitOptions& opts = {});

} // namespace velosim::gpu
