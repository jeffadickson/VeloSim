// The GPU, through wgpu-native (Vulkan, DirectX 12 or Metal).
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace velosim::gpu {

/// Memory for many instances of a model on one GPU, and the shader that runs them. All errors are std::runtime_error.
class Device {
public:
    /// backend: "vulkan", "dx12", "metal" or empty for the best one.
    explicit Device(const std::string& backend = "");
    ~Device();
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    std::string adapter() const;
    /// Bytes that one buffer may have.
    uint64_t most_memory() const;

    void load(const std::string& wgsl, std::span<const uint8_t> constants);
    /// Gives every instance the same memory.
    void start(uint32_t instances, std::span<const uint8_t> image);
    /// Runs all instances and waits for them.
    void run(uint32_t first, uint32_t count, uint32_t seed);
    /// Words `first` to `first + count - 1` of all instances: word w of instance i is at (w - first) * instances + i.
    std::vector<uint32_t> read(uint32_t first, uint32_t count);

private:
    struct Parts;
    std::unique_ptr<Parts> p_;
};

} // namespace velosim::gpu
