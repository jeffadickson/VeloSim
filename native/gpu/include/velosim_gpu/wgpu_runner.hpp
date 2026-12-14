#pragma once

#include "velosim_gpu/soa_batch.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace velosim::gpu {

struct GpuRunResult {
    bool ok = false;
    bool wgpu_compiled = false;
    std::string adapter_name;
    std::string error;
    double elapsed_ms = 0.0;
};

// Returns true if this binary was compiled with wgpu-native support (Vulkan/DX12/Metal).
bool wgpu_backend_available();

// Execute a generated WGSL SoA batch shader on the selected GPU adapter via wgpu-native.
// Updates soa_buf in place with final per-instance state read back from the GPU.
GpuRunResult run_wgsl_batch_wgpu(const std::string& wgsl_source,
                                 const SoaLayout& layout,
                                 std::vector<uint32_t>& soa_buf,
                                 const BatchConfig& cfg,
                                 uint32_t workgroup_size = 64);

} // namespace velosim::gpu
