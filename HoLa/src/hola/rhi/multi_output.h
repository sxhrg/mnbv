#pragma once
#include "hola/img/image.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>

namespace hola::rhi {

// A named output channel (e.g., "beauty", "depth", "normal", "motion", "alpha")
struct OutputChannel {
    std::string name;
    PixelFormat format = PixelFormat::RGBA8;
    std::shared_ptr<img::Image> image;
};

// Multi-channel render output (like EXR multi-layer)
class MultiOutput {
public:
    MultiOutput(i32 width, i32 height);

    // Add an output channel
    Result<void> add_channel(std::string name, PixelFormat format = PixelFormat::RGBA8);

    // Get a channel by name
    std::shared_ptr<img::Image> channel(std::string_view name) const;
    OutputChannel* find_channel(std::string_view name);

    // Get all channels
    const std::vector<OutputChannel>& channels() const { return channels_; }

    // Allocate all channel images
    Result<void> allocate();

    // Clear all channel data (fill with zeros)
    void clear_all();

    // Resolution
    i32 width() const { return width_; }
    i32 height() const { return height_; }

    // Channel count
    i32 channel_count() const { return static_cast<i32>(channels_.size()); }

    // Check if a channel exists
    bool has_channel(std::string_view name) const;

    // Remove a channel
    void remove_channel(std::string_view name);

    // Merge all channels into a single RGBA image (using the "beauty" or first channel)
    std::shared_ptr<img::Image> merged() const;

    // Estimated total memory
    i64 total_memory() const;

private:
    i32 width_, height_;
    std::vector<OutputChannel> channels_;
};

// Standard channel names
namespace channels {
    constexpr const char* Beauty = "beauty";
    constexpr const char* Alpha = "alpha";
    constexpr const char* Depth = "depth";
    constexpr const char* Normal = "normal";
    constexpr const char* Motion = "motion";
    constexpr const char* ObjectId = "object_id";
    constexpr const char* Diffuse = "diffuse";
    constexpr const char* Specular = "specular";
    constexpr const char* Emission = "emission";
    constexpr const char* AO = "ambient_occlusion";
}

} // namespace hola::rhi
