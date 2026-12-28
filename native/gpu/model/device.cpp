#include "device.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <utility>

#if defined(VELOSIM_GPU_HAS_WGPU)
#include <webgpu/webgpu.h>
#include <webgpu/wgpu.h>
#if defined(WGPU_STRLEN)
#error "VeloSim.Gpu uses the C interface of wgpu-native v22; this webgpu.h is from a later release that doesn't fit."
#endif

namespace velosim::gpu {

namespace {

constexpr uint32_t kGroup = 64;

// Copies the first memory of an instance to all of them.
const char* const kStart = R"(
@group(0) @binding(0) var<uniform> P: vec4<u32>; // instances, words
@group(0) @binding(1) var<storage, read_write> mem: array<u32>;
@group(0) @binding(2) var<storage, read> image: array<u32>;
@compute @workgroup_size(64) fn main(@builtin(global_invocation_id) id: vec3<u32>) {
  if (id.x >= P.x) { return; }
  for (var w = 0u; w < P.y; w++) { mem[w * P.x + id.x] = image[w]; }
}
)";

struct Buffer {
    WGPUBuffer it = nullptr;
    uint64_t size = 0;
    void release() { if (it) { wgpuBufferDestroy(it); wgpuBufferRelease(it); it = nullptr; } }
};

} // namespace

struct Device::Parts {
    WGPUInstance instance = nullptr;
    WGPUAdapter adapter = nullptr;
    WGPUDevice device = nullptr;
    WGPUQueue queue = nullptr;
    WGPUComputePipeline model = nullptr;
    Buffer params, memory, constants;
    WGPUBindGroup group = nullptr;
    std::string name, error;
    uint64_t most = 0;
    uint32_t instances = 0;

    ~Parts() {
        if (group) wgpuBindGroupRelease(group);
        params.release(); memory.release(); constants.release();
        if (model) wgpuComputePipelineRelease(model);
        if (queue) wgpuQueueRelease(queue);
        if (device) wgpuDeviceRelease(device);
        if (adapter) wgpuAdapterRelease(adapter);
        if (instance) wgpuInstanceRelease(instance);
    }

    void check(const char* what) {
        if (error.empty()) return;
        const std::string e = std::exchange(error, {});
        throw std::runtime_error(std::string(what) + ": " + e);
    }
    Buffer buffer(uint64_t size, WGPUBufferUsageFlags usage) {
        WGPUBufferDescriptor d{};
        d.size = (std::max<uint64_t>(size, 16) + 3) / 4 * 4;
        d.usage = usage;
        const Buffer b{wgpuDeviceCreateBuffer(device, &d), d.size};
        check("no memory on the GPU");
        return b;
    }
    Buffer filled(std::span<const uint8_t> bytes, WGPUBufferUsageFlags usage) {
        const Buffer b = buffer(bytes.size(), usage | WGPUBufferUsage_CopyDst);
        std::vector<uint8_t> all(bytes.begin(), bytes.end());
        all.resize(b.size);
        wgpuQueueWriteBuffer(queue, b.it, 0, all.data(), all.size());
        return b;
    }
    WGPUComputePipeline pipeline(const std::string& wgsl) {
        WGPUShaderModuleWGSLDescriptor text{};
        text.chain.sType = WGPUSType_ShaderModuleWGSLDescriptor;
        text.code = wgsl.c_str();
        WGPUShaderModuleDescriptor d{};
        d.nextInChain = &text.chain;
        const WGPUShaderModule module = wgpuDeviceCreateShaderModule(device, &d);
        check("the shader isn't valid");
        WGPUComputePipelineDescriptor p{};
        p.compute.module = module;
        p.compute.entryPoint = "main";
        const WGPUComputePipeline made = wgpuDeviceCreateComputePipeline(device, &p);
        wgpuShaderModuleRelease(module);
        check("the GPU's driver doesn't take the shader");
        return made;
    }
    WGPUBindGroup bind(WGPUComputePipeline to, const Buffer& a, const Buffer& b, const Buffer& c) {
        WGPUBindGroupEntry entries[3]{};
        const Buffer* const all[] = {&a, &b, &c};
        for (uint32_t i = 0; i < 3; ++i) { entries[i].binding = i; entries[i].buffer = all[i]->it; entries[i].size = all[i]->size; }
        const WGPUBindGroupLayout layout = wgpuComputePipelineGetBindGroupLayout(to, 0);
        WGPUBindGroupDescriptor d{};
        d.layout = layout;
        d.entryCount = 3;
        d.entries = entries;
        const WGPUBindGroup g = wgpuDeviceCreateBindGroup(device, &d);
        wgpuBindGroupLayoutRelease(layout);
        check("the buffers don't fit the shader");
        return g;
    }
    void submit(WGPUCommandEncoder encoder) {
        const WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, nullptr);
        check("the commands aren't valid");
        wgpuQueueSubmit(queue, 1, &commands);
        wgpuCommandBufferRelease(commands);
        wgpuCommandEncoderRelease(encoder);
        wgpuDevicePoll(device, true, nullptr);
        check("the GPU failed");
    }
    void dispatch(WGPUComputePipeline what, WGPUBindGroup with) {
        const WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(device, nullptr);
        const WGPUComputePassEncoder pass = wgpuCommandEncoderBeginComputePass(encoder, nullptr);
        wgpuComputePassEncoderSetPipeline(pass, what);
        wgpuComputePassEncoderSetBindGroup(pass, 0, with, 0, nullptr);
        wgpuComputePassEncoderDispatchWorkgroups(pass, (instances + kGroup - 1) / kGroup, 1, 1);
        wgpuComputePassEncoderEnd(pass);
        wgpuComputePassEncoderRelease(pass);
        submit(encoder);
    }
};

Device::Device(const std::string& backend) : p_(std::make_unique<Parts>()) {
    WGPUInstanceExtras extras{};
    extras.chain.sType = static_cast<WGPUSType>(WGPUSType_InstanceExtras);
    extras.backends = backend == "vulkan" ? WGPUInstanceBackend_Vulkan : backend == "dx12" ? WGPUInstanceBackend_DX12 : backend == "metal" ? WGPUInstanceBackend_Metal : WGPUInstanceBackend_Primary;
    if (!backend.empty() && extras.backends == static_cast<WGPUInstanceBackendFlags>(WGPUInstanceBackend_Primary)) throw std::runtime_error("unknown backend '" + backend + "'");
    WGPUInstanceDescriptor d{};
    d.nextInChain = &extras.chain;
    p_->instance = wgpuCreateInstance(&d);
    WGPURequestAdapterOptions options{};
    options.powerPreference = WGPUPowerPreference_HighPerformance;
    wgpuInstanceRequestAdapter(p_->instance, &options, [](WGPURequestAdapterStatus status, WGPUAdapter adapter, char const*, void* to) {
        if (status == WGPURequestAdapterStatus_Success) *static_cast<WGPUAdapter*>(to) = adapter;
    }, &p_->adapter);
    if (!p_->adapter) throw std::runtime_error("no GPU found for " + (backend.empty() ? std::string("Vulkan, DirectX 12 or Metal") : backend));
    WGPUAdapterInfo info{};
    wgpuAdapterGetInfo(p_->adapter, &info);
    const char* const kinds[] = {"undefined", "none", "WebGPU", "DirectX 11", "DirectX 12", "Metal", "Vulkan", "OpenGL", "OpenGL ES"};
    p_->name = std::string(info.device ? info.device : "?") + " (" + (static_cast<size_t>(info.backendType) < std::size(kinds) ? kinds[info.backendType] : "?") + ")";
    wgpuAdapterInfoFreeMembers(info);

    WGPUSupportedLimits has{};
    wgpuAdapterGetLimits(p_->adapter, &has);
    WGPURequiredLimits wants{};
    wants.limits = has.limits;
    p_->most = std::min<uint64_t>(has.limits.maxBufferSize, has.limits.maxStorageBufferBindingSize);
    WGPUDeviceDescriptor dd{};
    dd.requiredLimits = &wants;
    dd.uncapturedErrorCallbackInfo.userdata = p_.get();
    dd.uncapturedErrorCallbackInfo.callback = [](WGPUErrorType, char const* message, void* to) {
        Parts& p = *static_cast<Parts*>(to);
        if (p.error.empty()) p.error = message ? message : "unknown error";
    };
    wgpuAdapterRequestDevice(p_->adapter, &dd, [](WGPURequestDeviceStatus status, WGPUDevice device, char const*, void* to) {
        if (status == WGPURequestDeviceStatus_Success) *static_cast<WGPUDevice*>(to) = device;
    }, &p_->device);
    if (!p_->device) throw std::runtime_error("the GPU " + p_->name + " can't be used");
    p_->queue = wgpuDeviceGetQueue(p_->device);
    p_->params = p_->buffer(16, WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst);
}

Device::~Device() = default;

std::string Device::adapter() const { return p_->name; }
uint64_t Device::most_memory() const { return p_->most; }

void Device::load(const std::string& wgsl, std::span<const uint8_t> constants) {
    if (p_->model) wgpuComputePipelineRelease(std::exchange(p_->model, nullptr));
    p_->model = p_->pipeline(wgsl);
    p_->constants.release();
    p_->constants = p_->filled(constants, WGPUBufferUsage_Storage);
}

void Device::start(uint32_t instances, std::span<const uint8_t> image) {
    if (!p_->model) throw std::runtime_error("no shader");
    p_->instances = instances;
    const uint64_t bytes = static_cast<uint64_t>(instances) * image.size();
    if (bytes > p_->most) throw std::runtime_error(std::to_string(instances) + " instances of " + std::to_string(image.size()) + " bytes are more than the GPU's " + std::to_string(p_->most));
    if (instances > 65535u * kGroup) throw std::runtime_error("too many instances");
    if (p_->group) wgpuBindGroupRelease(std::exchange(p_->group, nullptr));
    if (p_->memory.size != bytes) {
        p_->memory.release();
        p_->memory = p_->buffer(bytes, WGPUBufferUsage_Storage | WGPUBufferUsage_CopySrc);
    }
    Buffer first = p_->filled(image, WGPUBufferUsage_Storage);
    const uint32_t sizes[4] = {instances, static_cast<uint32_t>(image.size() / 4), 0, 0};
    wgpuQueueWriteBuffer(p_->queue, p_->params.it, 0, sizes, sizeof sizes);
    const WGPUComputePipeline copy = p_->pipeline(kStart);
    const WGPUBindGroup with = p_->bind(copy, p_->params, p_->memory, first);
    p_->dispatch(copy, with);
    wgpuBindGroupRelease(with);
    wgpuComputePipelineRelease(copy);
    first.release();
    p_->group = p_->bind(p_->model, p_->params, p_->memory, p_->constants);
}

void Device::run(uint32_t first, uint32_t count, uint32_t seed) {
    const uint32_t params[4] = {p_->instances, first, count, seed};
    wgpuQueueWriteBuffer(p_->queue, p_->params.it, 0, params, sizeof params);
    p_->dispatch(p_->model, p_->group);
}

std::vector<uint32_t> Device::read(uint32_t first, uint32_t count) {
    std::vector<uint32_t> words(static_cast<size_t>(p_->instances) * count);
    Buffer to = p_->buffer(words.size() * 4, WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst);
    const WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(p_->device, nullptr);
    wgpuCommandEncoderCopyBufferToBuffer(encoder, p_->memory.it, static_cast<uint64_t>(first) * p_->instances * 4, to.it, 0, words.size() * 4);
    p_->submit(encoder);
    int state = -1;
    wgpuBufferMapAsync(to.it, WGPUMapMode_Read, 0, words.size() * 4, [](WGPUBufferMapAsyncStatus status, void* at) { *static_cast<int*>(at) = status; }, &state);
    while (state < 0) wgpuDevicePoll(p_->device, true, nullptr);
    const void* const bytes = state == WGPUBufferMapAsyncStatus_Success ? wgpuBufferGetConstMappedRange(to.it, 0, words.size() * 4) : nullptr;
    if (bytes) std::memcpy(words.data(), bytes, words.size() * 4);
    wgpuBufferUnmap(to.it);
    to.release();
    if (!bytes) throw std::runtime_error("can't read the GPU's memory");
    return words;
}

} // namespace velosim::gpu

#else

namespace velosim::gpu {
struct Device::Parts {};
Device::Device(const std::string&) { throw std::runtime_error("built without wgpu-native: configure with -DVELOSIM_GPU_WITH_WGPU=ON -DVELOSIM_WGPU_PREFIX=..."); }
Device::~Device() = default;
std::string Device::adapter() const { return ""; }
uint64_t Device::most_memory() const { return 0; }
void Device::load(const std::string&, std::span<const uint8_t>) {}
void Device::start(uint32_t, std::span<const uint8_t>) {}
void Device::run(uint32_t, uint32_t, uint32_t) {}
std::vector<uint32_t> Device::read(uint32_t, uint32_t) { return {}; }
} // namespace velosim::gpu

#endif
