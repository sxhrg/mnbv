#include "hola/rhi/multi_output.h"
#include "hola/img/pixel.h"
#include <algorithm>

namespace hola::rhi {

MultiOutput::MultiOutput(i32 width, i32 height)
    : width_(width), height_(height) {}

Result<void> MultiOutput::add_channel(std::string name, PixelFormat format) {
    if (name.empty()) {
        return Status::invalid_argument("Channel name cannot be empty", "rhi");
    }
    if (has_channel(name)) {
        return Status(StatusCode::AlreadyExists, "Channel already exists: " + name, "rhi");
    }

    OutputChannel ch;
    ch.name = std::move(name);
    ch.format = format;
    channels_.push_back(std::move(ch));
    return {};
}

std::shared_ptr<img::Image> MultiOutput::channel(std::string_view name) const {
    for (const auto& ch : channels_) {
        if (ch.name == name) return ch.image;
    }
    return nullptr;
}

OutputChannel* MultiOutput::find_channel(std::string_view name) {
    for (auto& ch : channels_) {
        if (ch.name == name) return &ch;
    }
    return nullptr;
}

Result<void> MultiOutput::allocate() {
    for (auto& ch : channels_) {
        if (!ch.image) {
            auto result = img::Image::create(width_, height_, ch.format);
            if (!result.ok()) return result.error();
            ch.image = result.value();
        }
    }
    return {};
}

void MultiOutput::clear_all() {
    for (auto& ch : channels_) {
        if (ch.image) {
            ch.image->fill(0.0f, 0.0f, 0.0f, 0.0f);
        }
    }
}

bool MultiOutput::has_channel(std::string_view name) const {
    for (const auto& ch : channels_) {
        if (ch.name == name) return true;
    }
    return false;
}

void MultiOutput::remove_channel(std::string_view name) {
    channels_.erase(
        std::remove_if(channels_.begin(), channels_.end(),
            [&](const OutputChannel& ch) { return ch.name == name; }),
        channels_.end());
}

std::shared_ptr<img::Image> MultiOutput::merged() const {
    // Return the "beauty" channel if it exists, otherwise the first channel
    for (const auto& ch : channels_) {
        if (ch.name == "beauty" && ch.image) return ch.image;
    }
    if (!channels_.empty() && channels_[0].image) {
        return channels_[0].image;
    }
    return nullptr;
}

i64 MultiOutput::total_memory() const {
    i64 total = 0;
    for (const auto& ch : channels_) {
        if (ch.image) {
            total += static_cast<i64>(ch.image->stride()) * ch.image->height();
        }
    }
    return total;
}

} // namespace hola::rhi
