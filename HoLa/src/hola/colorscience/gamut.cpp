// hola/colorscience/gamut.cpp - Color space primaries and conversion matrices
#include "hola/colorscience/gamut.h"
#include "hola/algo/math_utils.h"
#include <cmath>

namespace hola::color {

// Standard illuminant white points (CIE xy)
static constexpr algo::Vec2 D65{0.3127f, 0.3290f};
static constexpr algo::Vec2 D60{0.32168f, 0.33767f};

// Primaries definitions
static const Primaries srgb_rec709_primaries = {
    {0.6400f, 0.3300f},  // red
    {0.3000f, 0.6000f},  // green
    {0.1500f, 0.0600f},  // blue
    D65                   // white
};

static const Primaries rec2020_primaries = {
    {0.7080f, 0.2920f},
    {0.1700f, 0.7970f},
    {0.1310f, 0.0460f},
    D65
};

static const Primaries acescg_primaries = {
    {0.7130f, 0.2930f},  // AP1 red
    {0.1650f, 0.8300f},  // AP1 green
    {0.1280f, 0.0440f},  // AP1 blue
    D60
};

static const Primaries aces2065_primaries = {
    {0.7347f, 0.2653f},  // AP0 red
    {0.0000f, 1.0000f},  // AP0 green
    {0.0001f, -0.0770f}, // AP0 blue
    D60
};

static const Primaries dci_p3_primaries = {
    {0.6800f, 0.3200f},
    {0.2650f, 0.6900f},
    {0.1500f, 0.0600f},
    D65
};

const Primaries& get_primaries(ColorSpace cs) {
    switch (cs) {
        case ColorSpace::Linear:
        case ColorSpace::sRGB:
        case ColorSpace::Rec709:
            return srgb_rec709_primaries;
        case ColorSpace::Rec2020:
            return rec2020_primaries;
        case ColorSpace::ACEScg:
            return acescg_primaries;
        case ColorSpace::ACES2065_1:
            return aces2065_primaries;
        case ColorSpace::DCI_P3:
            return dci_p3_primaries;
        default:
            return srgb_rec709_primaries;
    }
}

// Helper: multiply Mat3 by Vec3 (row-major)
static algo::Vec3 mat3_mul_vec3(const algo::Mat3& m, const algo::Vec3& v) {
    return {
        m.at(0, 0) * v.x + m.at(0, 1) * v.y + m.at(0, 2) * v.z,
        m.at(1, 0) * v.x + m.at(1, 1) * v.y + m.at(1, 2) * v.z,
        m.at(2, 0) * v.x + m.at(2, 1) * v.y + m.at(2, 2) * v.z
    };
}

// Compute Normalized Primary Matrix (NPM) from primaries
// Converts RGB to CIE XYZ
static algo::Mat3 compute_npm(const Primaries& p) {
    // Convert xy chromaticity to XYZ (Y=1)
    auto xy_to_XYZ = [](algo::Vec2 xy) -> algo::Vec3 {
        f32 X = xy.x / xy.y;
        f32 Z = (1.0f - xy.x - xy.y) / xy.y;
        return {X, 1.0f, Z};
    };

    algo::Vec3 Xr = xy_to_XYZ(p.red);
    algo::Vec3 Xg = xy_to_XYZ(p.green);
    algo::Vec3 Xb = xy_to_XYZ(p.blue);
    algo::Vec3 Xw = xy_to_XYZ(p.white);

    // Build matrix of primaries (columns are Xr, Xg, Xb) stored row-major
    algo::Mat3 P;
    P.at(0, 0) = Xr.x; P.at(0, 1) = Xg.x; P.at(0, 2) = Xb.x;
    P.at(1, 0) = Xr.y; P.at(1, 1) = Xg.y; P.at(1, 2) = Xb.y;
    P.at(2, 0) = Xr.z; P.at(2, 1) = Xg.z; P.at(2, 2) = Xb.z;

    // Solve for S = P_inv * Xw
    algo::Mat3 P_inv = P.inverse();
    algo::Vec3 S = mat3_mul_vec3(P_inv, Xw);

    // NPM = P * diag(S)
    algo::Mat3 npm;
    npm.at(0, 0) = Xr.x * S.x; npm.at(0, 1) = Xg.x * S.y; npm.at(0, 2) = Xb.x * S.z;
    npm.at(1, 0) = Xr.y * S.x; npm.at(1, 1) = Xg.y * S.y; npm.at(1, 2) = Xb.y * S.z;
    npm.at(2, 0) = Xr.z * S.x; npm.at(2, 1) = Xg.z * S.y; npm.at(2, 2) = Xb.z * S.z;

    return npm;
}

// Bradford chromatic adaptation matrix (XYZ cone response)
static const algo::Mat3& bradford_matrix() {
    static algo::Mat3 M;
    static bool init = false;
    if (!init) {
        M.at(0, 0) =  0.8951f; M.at(0, 1) =  0.2664f; M.at(0, 2) = -0.1614f;
        M.at(1, 0) = -0.7502f; M.at(1, 1) =  1.7135f; M.at(1, 2) =  0.0367f;
        M.at(2, 0) =  0.0389f; M.at(2, 1) = -0.0685f; M.at(2, 2) =  1.0296f;
        init = true;
    }
    return M;
}

algo::Mat3 bradford_adaptation(const algo::Vec2& src_white, const algo::Vec2& dst_white) {
    // Convert xy to XYZ (Y=1)
    auto xy_to_XYZ = [](algo::Vec2 xy) -> algo::Vec3 {
        f32 X = xy.x / xy.y;
        f32 Z = (1.0f - xy.x - xy.y) / xy.y;
        return {X, 1.0f, Z};
    };

    algo::Vec3 src_XYZ = xy_to_XYZ(src_white);
    algo::Vec3 dst_XYZ = xy_to_XYZ(dst_white);

    const algo::Mat3& M = bradford_matrix();
    algo::Mat3 M_inv = M.inverse();

    algo::Vec3 src_cone = mat3_mul_vec3(M, src_XYZ);
    algo::Vec3 dst_cone = mat3_mul_vec3(M, dst_XYZ);

    // Diagonal scale matrix
    algo::Mat3 scale = algo::Mat3::identity();
    scale.at(0, 0) = dst_cone.x / src_cone.x;
    scale.at(1, 1) = dst_cone.y / src_cone.y;
    scale.at(2, 2) = dst_cone.z / src_cone.z;

    // adaptation = M_inv * scale * M
    return M_inv * (scale * M);
}

static bool whites_match(const algo::Vec2& a, const algo::Vec2& b) {
    f32 dx = a.x - b.x;
    f32 dy = a.y - b.y;
    return (dx * dx + dy * dy) < 1e-6f;
}

algo::Mat3 compute_conversion_matrix(ColorSpace src, ColorSpace dst) {
    if (src == dst) return algo::Mat3::identity();

    return compute_conversion_matrix(get_primaries(src), get_primaries(dst));
}

algo::Mat3 compute_conversion_matrix(const Primaries& src, const Primaries& dst) {
    algo::Mat3 src_npm = compute_npm(src);
    algo::Mat3 dst_npm = compute_npm(dst);
    algo::Mat3 dst_npm_inv = dst_npm.inverse();

    if (whites_match(src.white, dst.white)) {
        // No chromatic adaptation needed
        return dst_npm_inv * src_npm;
    }

    // Apply Bradford chromatic adaptation
    algo::Mat3 adapt = bradford_adaptation(src.white, dst.white);
    return dst_npm_inv * (adapt * src_npm);
}

void convert_rgb(const f32* src_rgb, f32* dst_rgb, i32 pixel_count,
                 ColorSpace src_cs, ColorSpace dst_cs) {
    convert_rgb(src_rgb, dst_rgb, pixel_count, 3, src_cs, dst_cs);
}

void convert_rgb(const f32* src_rgb,
                 f32* dst_rgb,
                 i32 pixel_count,
                 i32 channels,
                 ColorSpace src_cs,
                 ColorSpace dst_cs) {
    if (!src_rgb || !dst_rgb || pixel_count <= 0 || channels < 3) {
        return;
    }

    const algo::Mat3 M = compute_conversion_matrix(src_cs, dst_cs);
    for (i32 i = 0; i < pixel_count; ++i) {
        const i32 off = i * channels;
        algo::Vec3 rgb{src_rgb[off], src_rgb[off + 1], src_rgb[off + 2]};
        algo::Vec3 out = mat3_mul_vec3(M, rgb);
        dst_rgb[off]     = out.x;
        dst_rgb[off + 1] = out.y;
        dst_rgb[off + 2] = out.z;
    }
}

} // namespace hola::color
