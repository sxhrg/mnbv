#pragma once

#include "hola/img/image.h"

#include <memory>

namespace hola::img {

class Selection;

enum class InpaintMethod : u8 {
    NearestNeighbor,
    Bilinear,
    Telea,
};

struct InpaintParams {
    InpaintMethod method = InpaintMethod::Telea;
    i32 radius = 3;
};

struct PatchTransfer {
    i32 src_x = 0;
    i32 src_y = 0;
    i32 dst_x = 0;
    i32 dst_y = 0;
    i32 width = 0;
    i32 height = 0;
};

// `mask` uses non-zero values for preserved pixels and zero for pixels that should be filled.
void inpaint_nearest(const f32* src,
                     const u8* mask,
                     f32* dst,
                     i32 width,
                     i32 height,
                     i32 channels,
                     i32 radius);

void inpaint_bilinear(const f32* src,
                      const u8* mask,
                      f32* dst,
                      i32 width,
                      i32 height,
                      i32 channels,
                      i32 radius);

void inpaint_telea(const f32* src,
                   const u8* mask,
                   f32* dst,
                   i32 width,
                   i32 height,
                   i32 channels,
                   i32 radius);

Result<std::shared_ptr<Image>> inpaint(const Image& src,
                                       const Image& keep_mask,
                                       const InpaintParams& params = {});

Result<std::shared_ptr<Image>> inpaint(const Image& src,
                                       const Selection& selection,
                                       const InpaintParams& params = {});

void patch_copy(const f32* src,
                f32* dst,
                i32 src_x,
                i32 src_y,
                i32 dst_x,
                i32 dst_y,
                i32 patch_w,
                i32 patch_h,
                i32 img_w,
                i32 img_h,
                i32 channels);

void patch_blend(const f32* src,
                 f32* dst,
                 i32 src_x,
                 i32 src_y,
                 i32 dst_x,
                 i32 dst_y,
                 i32 patch_w,
                 i32 patch_h,
                 i32 img_w,
                 i32 img_h,
                 i32 channels,
                 f32 blend_factor);

void patch_heal(const f32* src,
                f32* dst,
                i32 src_x,
                i32 src_y,
                i32 dst_x,
                i32 dst_y,
                i32 patch_w,
                i32 patch_h,
                i32 img_w,
                i32 img_h,
                i32 channels,
                f32 blend_factor);

Result<std::shared_ptr<Image>> patch_copy(const Image& src, const PatchTransfer& transfer);

Result<std::shared_ptr<Image>> patch_blend(const Image& src,
                                           const PatchTransfer& transfer,
                                           f32 blend_factor);

Result<std::shared_ptr<Image>> patch_heal(const Image& src,
                                          const PatchTransfer& transfer,
                                          f32 blend_factor);

} // namespace hola::img
