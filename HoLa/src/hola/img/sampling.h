#pragma once

#include "hola/img/image.h"

namespace hola::img {

enum class SampleBorderMode : i32 {
    Clamp = 0,
    Transparent,
    Wrap,
    Mirror,
};

// Sample an interleaved RGBA32F buffer laid out as width*height*4 floats.
void sample_nearest(const f32* src,
                    i32 width,
                    i32 height,
                    f32 x,
                    f32 y,
                    f32* out_rgba,
                    SampleBorderMode border = SampleBorderMode::Clamp);

void sample_bilinear(const f32* src,
                     i32 width,
                     i32 height,
                     f32 x,
                     f32 y,
                     f32* out_rgba,
                     SampleBorderMode border = SampleBorderMode::Clamp);

void sample_bicubic(const f32* src,
                    i32 width,
                    i32 height,
                    f32 x,
                    f32 y,
                    f32* out_rgba,
                    SampleBorderMode border = SampleBorderMode::Clamp);

[[nodiscard]] f32 sample_bilinear_channel(const f32* src,
                                          i32 width,
                                          i32 height,
                                          f32 x,
                                          f32 y,
                                          i32 channel,
                                          SampleBorderMode border = SampleBorderMode::Clamp);

void sample_nearest(const Image& image,
                    f32 x,
                    f32 y,
                    f32* out_rgba,
                    SampleBorderMode border = SampleBorderMode::Clamp);

void sample_bilinear(const Image& image,
                     f32 x,
                     f32 y,
                     f32* out_rgba,
                     SampleBorderMode border = SampleBorderMode::Clamp);

void sample_bicubic(const Image& image,
                    f32 x,
                    f32 y,
                    f32* out_rgba,
                    SampleBorderMode border = SampleBorderMode::Clamp);

[[nodiscard]] f32 sample_bilinear_channel(const Image& image,
                                          f32 x,
                                          f32 y,
                                          i32 channel,
                                          SampleBorderMode border = SampleBorderMode::Clamp);

} // namespace hola::img
