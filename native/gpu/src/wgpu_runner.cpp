#include "velosim_gpu/wgpu_runner.hpp"

#include <chrono>
#include <cstring>

#if defined(VELOSIM_GPU_HAS_WGPU)
#include <webgpu/webgpu.h>
#include <webgpu/wgpu.h>
#if defined(WGPU_STRLEN)
#error "VeloSim.Gpu uses the wgpu-native v22 C API; this webgpu.h is from a later, incompatible release."
#endif
#endif

namespace velosim::gpu {

bool wgpu_backend_available() {
#if defined(VELOSIM_GPU_HAS_WGPU)
    return true;
#else
    return false;
#endif
}

GpuRunResult run_wgsl_batch_wgpu(const std::string& wgsl_source,
                                 const SoaLayout& layout,
                                 std::vector<uint32_t>& soa_buf,
                                 const BatchConfig& cfg,
                                 uint32_t workgroup_size) {
    GpuRunResult res;
#if !defined(VELOSIM_GPU_HAS_WGPU)
    (void)wgsl_source;
    (void)layout;
    (void)soa_buf;
    (void)cfg;
    (void)workgroup_size;
    res.wgpu_compiled = false;
    res.ok = false;
    res.error = "VeloSim.Gpu was built without wgpu-native. Reconfigure CMake with "
                "-DVELOSIM_GPU_WITH_WGPU=ON -DVELOSIM_WGPU_PREFIX=/path/to/wgpu-native "
                "or run the emitted .wgsl in native/gpu/webgpu/index.html.";
    return res;
#else
    res.wgpu_compiled = true;
    if (soa_buf.size() != layout.total_u32_elements()) {
        res.error = "SoA buffer size mismatch.";
        return res;
    }

    // wgpu-native aborts the process on a validation error, so check the default WebGPU limits first.
    constexpr uint64_t kMaxStorageBindingBytes = 128ull * 1024ull * 1024ull;
    constexpr uint64_t kMaxWorkgroupsPerDimension = 65535ull;
    const uint64_t workgroups = workgroup_size == 0u ? 0u
        : (static_cast<uint64_t>(layout.num_instances) + workgroup_size - 1u) / workgroup_size;
    if (workgroups == 0u || soa_buf.empty()) {
        res.error = "Nothing to run: instances and workgroup size must be nonzero.";
        return res;
    }
    if (workgroups > kMaxWorkgroupsPerDimension ||
        static_cast<uint64_t>(soa_buf.size()) * sizeof(uint32_t) > kMaxStorageBindingBytes) {
        res.error = "Batch exceeds WebGPU limits (65535 workgroups, 128 MiB of state). Use fewer instances.";
        return res;
    }

    WGPUInstanceDescriptor inst_desc{};
    WGPUInstance instance = wgpuCreateInstance(&inst_desc);
    if (!instance) {
        res.error = "wgpuCreateInstance failed.";
        return res;
    }

    struct AdapterWait { WGPUAdapter adapter = nullptr; bool done = false; } aw;
    WGPURequestAdapterOptions adapter_opts{};
    adapter_opts.powerPreference = WGPUPowerPreference_HighPerformance;
    wgpuInstanceRequestAdapter(
        instance, &adapter_opts,
        [](WGPURequestAdapterStatus status, WGPUAdapter adapter, char const*, void* ud) {
            auto* w = static_cast<AdapterWait*>(ud);
            if (status == WGPURequestAdapterStatus_Success) w->adapter = adapter;
            w->done = true;
        },
        &aw);
    if (!aw.adapter) {
        wgpuInstanceRelease(instance);
        res.error = "No compatible Vulkan/DX12/Metal WebGPU adapter found.";
        return res;
    }

    WGPUAdapterInfo info{};
    wgpuAdapterGetInfo(aw.adapter, &info);
    if (info.device) res.adapter_name = info.device;

    struct DeviceWait { WGPUDevice device = nullptr; bool done = false; } dw;
    WGPUDeviceDescriptor dev_desc{};
    wgpuAdapterRequestDevice(
        aw.adapter, &dev_desc,
        [](WGPURequestDeviceStatus status, WGPUDevice device, char const*, void* ud) {
            auto* w = static_cast<DeviceWait*>(ud);
            if (status == WGPURequestDeviceStatus_Success) w->device = device;
            w->done = true;
        },
        &dw);
    if (!dw.device) {
        wgpuAdapterRelease(aw.adapter);
        wgpuInstanceRelease(instance);
        res.error = "wgpuAdapterRequestDevice failed.";
        return res;
    }

    WGPUQueue queue = wgpuDeviceGetQueue(dw.device);

    WGPUShaderModuleWGSLDescriptor wgsl_desc{};
    wgsl_desc.chain.sType = WGPUSType_ShaderModuleWGSLDescriptor;
    wgsl_desc.code = wgsl_source.c_str();
    WGPUShaderModuleDescriptor sm_desc{};
    sm_desc.nextInChain = &wgsl_desc.chain;
    WGPUShaderModule shader = wgpuDeviceCreateShaderModule(dw.device, &sm_desc);

    WGPUComputePipelineDescriptor pipe_desc{};
    pipe_desc.compute.module = shader;
    pipe_desc.compute.entryPoint = "main";
    WGPUComputePipeline pipeline = wgpuDeviceCreateComputePipeline(dw.device, &pipe_desc);

    struct ParamsUniform {
        uint32_t num_instances;
        uint32_t num_cycles;
        uint32_t base_seed_lo;
        uint32_t base_seed_hi;
    } params{
        layout.num_instances,
        cfg.num_cycles,
        static_cast<uint32_t>(cfg.base_seed),
        static_cast<uint32_t>(cfg.base_seed >> 32)
    };

    const uint64_t state_bytes = static_cast<uint64_t>(soa_buf.size()) * sizeof(uint32_t);

    WGPUBufferDescriptor ubo_desc{};
    ubo_desc.size = sizeof(ParamsUniform);
    ubo_desc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
    WGPUBuffer ubo = wgpuDeviceCreateBuffer(dw.device, &ubo_desc);
    wgpuQueueWriteBuffer(queue, ubo, 0, &params, sizeof(params));

    WGPUBufferDescriptor sbo_desc{};
    sbo_desc.size = state_bytes;
    sbo_desc.usage = WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst | WGPUBufferUsage_CopySrc;
    WGPUBuffer sbo = wgpuDeviceCreateBuffer(dw.device, &sbo_desc);
    wgpuQueueWriteBuffer(queue, sbo, 0, soa_buf.data(), state_bytes);

    WGPUBufferDescriptor read_desc{};
    read_desc.size = state_bytes;
    read_desc.usage = WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst;
    WGPUBuffer readback = wgpuDeviceCreateBuffer(dw.device, &read_desc);

    WGPUBindGroupEntry entries[2]{};
    entries[0].binding = 0;
    entries[0].buffer = ubo;
    entries[0].size = sizeof(ParamsUniform);
    entries[1].binding = 1;
    entries[1].buffer = sbo;
    entries[1].size = state_bytes;

    WGPUBindGroupLayout bgl = wgpuComputePipelineGetBindGroupLayout(pipeline, 0);
    WGPUBindGroupDescriptor bg_desc{};
    bg_desc.layout = bgl;
    bg_desc.entryCount = 2;
    bg_desc.entries = entries;
    WGPUBindGroup bind_group = wgpuDeviceCreateBindGroup(dw.device, &bg_desc);

    auto t0 = std::chrono::steady_clock::now();

    WGPUCommandEncoderDescriptor enc_desc{};
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(dw.device, &enc_desc);
    WGPUComputePassDescriptor pass_desc{};
    WGPUComputePassEncoder pass = wgpuCommandEncoderBeginComputePass(encoder, &pass_desc);
    wgpuComputePassEncoderSetPipeline(pass, pipeline);
    wgpuComputePassEncoderSetBindGroup(pass, 0, bind_group, 0, nullptr);
    wgpuComputePassEncoderDispatchWorkgroups(pass, static_cast<uint32_t>(workgroups), 1, 1);
    wgpuComputePassEncoderEnd(pass);
    wgpuComputePassEncoderRelease(pass);

    wgpuCommandEncoderCopyBufferToBuffer(encoder, sbo, 0, readback, 0, state_bytes);
    WGPUCommandBufferDescriptor cmd_desc{};
    WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(encoder, &cmd_desc);
    wgpuQueueSubmit(queue, 1, &cmd);

    struct MapWait { WGPUBufferMapAsyncStatus status = WGPUBufferMapAsyncStatus_Unknown; bool done = false; } mw;
    wgpuBufferMapAsync(
        readback, WGPUMapMode_Read, 0, state_bytes,
        [](WGPUBufferMapAsyncStatus status, void* ud) {
            auto* m = static_cast<MapWait*>(ud);
            m->status = status;
            m->done = true;
        },
        &mw);
    while (!mw.done) {
        wgpuDevicePoll(dw.device, true, nullptr);
    }

    auto t1 = std::chrono::steady_clock::now();
    res.elapsed_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

    if (mw.status == WGPUBufferMapAsyncStatus_Success) {
        const void* ptr = wgpuBufferGetConstMappedRange(readback, 0, state_bytes);
        if (ptr) {
            std::memcpy(soa_buf.data(), ptr, state_bytes);
            res.ok = true;
        } else {
            res.error = "wgpuBufferGetConstMappedRange returned null.";
        }
        wgpuBufferUnmap(readback);
    } else {
        res.error = "GPU readback buffer map failed.";
    }

    wgpuCommandBufferRelease(cmd);
    wgpuCommandEncoderRelease(encoder);
    wgpuBindGroupRelease(bind_group);
    wgpuBindGroupLayoutRelease(bgl);
    wgpuBufferRelease(readback);
    wgpuBufferRelease(sbo);
    wgpuBufferRelease(ubo);
    wgpuComputePipelineRelease(pipeline);
    wgpuShaderModuleRelease(shader);
    wgpuQueueRelease(queue);
    wgpuDeviceRelease(dw.device);
    wgpuAdapterRelease(aw.adapter);
    wgpuInstanceRelease(instance);
    return res;
#endif
}

} // namespace velosim::gpu
