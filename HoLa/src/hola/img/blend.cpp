#include "hola/img/blend.h"
#include "hola/img/convert.h"
#include "hola/algo/math_utils.h"
#include <algorithm>

namespace hola::img {

static f32 blend_channel(f32 dst, f32 src, BlendMode mode) {
    switch (mode) {
    case BlendMode::Normal:
        return src;
    case BlendMode::Multiply:
        return dst * src;
    case BlendMode::Screen:
        return 1.0f - (1.0f - dst) * (1.0f - src);
    case BlendMode::Overlay:
        return dst < 0.5f
            ? 2.0f * dst * src
            : 1.0f - 2.0f * (1.0f - dst) * (1.0f - src);
    case BlendMode::Add:
        return std::min(dst + src, 1.0f);
    case BlendMode::Subtract:
        return std::max(dst - src, 0.0f);
    }
    return src;
}

Result<std::shared_ptr<Image>> blend(const Image& dst, const Image& src, BlendMode mode, f32 opacity) {
    if (dst.width() != src.width() || dst.height() != src.height())
        return Status::invalid_argument("Images must be same size for blending", "img");
    if (dst.format() != src.format())
        return Status::invalid_argument("Images must be same format for blending", "img");

    auto result = Image::create(dst.width(), dst.height(), dst.format());
    if (!result.ok()) return result.error();
    auto out = result.value();

    const auto& info = dst.format_info();
    i32 bpp = info.bytes_per_pixel;

    for (i32 y = 0; y < dst.height(); ++y) {
        const u8* dp = dst.row(y);
        const u8* sp = src.row(y);
        u8* op = out->row(y);

        for (i32 x = 0; x < dst.width(); ++x) {
            f32 dr, dg, db, da;
            f32 sr, sg, sb, sa;
            unpack_pixel(dp + x * bpp, dst.format(), dr, dg, db, da);
            unpack_pixel(sp + x * bpp, src.format(), sr, sg, sb, sa);

            // Apply blend formula per channel
            f32 br = blend_channel(dr, sr, mode);
            f32 bg = blend_channel(dg, sg, mode);
            f32 bb = blend_channel(db, sb, mode);

            // Composite: lerp between dst and blended by src_alpha * opacity
            f32 factor = sa * opacity;
            f32 or_ = dr + (br - dr) * factor;
            f32 og = dg + (bg - dg) * factor;
            f32 ob = db + (bb - db) * factor;
            f32 oa = da + (1.0f - da) * factor;

            pack_pixel(or_, og, ob, oa, dst.format(), op + x * bpp);
        }
    }
    return out;
}

} // namespace hola::img
