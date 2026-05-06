#include "hola/ai/content_detect.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

using namespace hola;
using namespace hola::ai;
using namespace hola::img;

namespace {

std::shared_ptr<Image> make_split_color(i32 w,
                                        i32 h,
                                        f32 left_r,
                                        f32 left_g,
                                        f32 left_b,
                                        f32 right_r,
                                        f32 right_g,
                                        f32 right_b) {
    auto img = Image::create(w, h, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < h; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < w; ++x) {
            const bool left = x < w / 2;
            const f32 r = left ? left_r : right_r;
            const f32 g = left ? left_g : right_g;
            const f32 b = left ? left_b : right_b;
            row[x * 4 + 0] = static_cast<u8>(r * 255.0f + 0.5f);
            row[x * 4 + 1] = static_cast<u8>(g * 255.0f + 0.5f);
            row[x * 4 + 2] = static_cast<u8>(b * 255.0f + 0.5f);
            row[x * 4 + 3] = 255;
        }
    }
    return img;
}

std::shared_ptr<Image> make_text_banner(i32 w, i32 h) {
    auto img = Image::create(w, h, PixelFormat::RGBA8).value();
    img->fill(1.0f, 1.0f, 1.0f, 1.0f);

    const i32 y0 = h / 3;
    const i32 y1 = (h * 2) / 3;
    const i32 x0 = w / 8;
    const i32 x1 = w - w / 8;

    for (i32 y = y0; y < y1; ++y) {
        u8* row = img->row(y);
        for (i32 x = x0; x < x1; ++x) {
            row[x * 4 + 0] = 235;
            row[x * 4 + 1] = 235;
            row[x * 4 + 2] = 235;
            row[x * 4 + 3] = 255;
        }
    }

    for (i32 y = y0 + 4; y < y1 - 4; ++y) {
        u8* row = img->row(y);
        for (i32 x = x0 + 6; x < x1 - 6; ++x) {
            const i32 local = x - (x0 + 6);
            if ((local % 11) >= 5) {
                continue;
            }
            row[x * 4 + 0] = 20;
            row[x * 4 + 1] = 20;
            row[x * 4 + 2] = 20;
            row[x * 4 + 3] = 255;
        }
    }

    return img;
}

std::shared_ptr<Image> make_outdoor_scene(i32 w, i32 h) {
    auto img = Image::create(w, h, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < h; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < w; ++x) {
            if (y < h / 2) {
                row[x * 4 + 0] = 70;
                row[x * 4 + 1] = 145;
                row[x * 4 + 2] = 235;
            } else {
                row[x * 4 + 0] = 45;
                row[x * 4 + 1] = 155;
                row[x * 4 + 2] = 60;
            }
            row[x * 4 + 3] = 255;
        }
    }
    return img;
}

std::shared_ptr<Image> make_portrait_scene(i32 w, i32 h) {
    auto img = Image::create(w, h, PixelFormat::RGBA8).value();
    img->fill(0.20f, 0.24f, 0.30f, 1.0f);

    const f32 cx = static_cast<f32>(w) * 0.5f;
    const f32 cy = static_cast<f32>(h) * 0.48f;
    const f32 rx = static_cast<f32>(w) * 0.18f;
    const f32 ry = static_cast<f32>(h) * 0.27f;

    for (i32 y = 0; y < h; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < w; ++x) {
            const f32 dx = (static_cast<f32>(x) + 0.5f - cx) / rx;
            const f32 dy = (static_cast<f32>(y) + 0.5f - cy) / ry;
            if (dx * dx + dy * dy > 1.0f) {
                continue;
            }

            row[x * 4 + 0] = 214;
            row[x * 4 + 1] = 168;
            row[x * 4 + 2] = 132;
            row[x * 4 + 3] = 255;
        }
    }

    for (i32 y = h / 3; y < h / 3 + 3; ++y) {
        u8* row = img->row(y);
        for (i32 x = w / 2 - 12; x <= w / 2 - 6; ++x) {
            row[x * 4 + 0] = 32;
            row[x * 4 + 1] = 22;
            row[x * 4 + 2] = 18;
        }
        for (i32 x = w / 2 + 6; x <= w / 2 + 12; ++x) {
            row[x * 4 + 0] = 32;
            row[x * 4 + 1] = 22;
            row[x * 4 + 2] = 18;
        }
    }

    for (i32 y = (h * 11) / 18; y < (h * 11) / 18 + 2; ++y) {
        u8* row = img->row(y);
        for (i32 x = w / 2 - 10; x <= w / 2 + 10; ++x) {
            row[x * 4 + 0] = 96;
            row[x * 4 + 1] = 44;
            row[x * 4 + 2] = 44;
        }
    }

    return img;
}

std::shared_ptr<Image> make_high_quality_scene(i32 w, i32 h) {
    auto img = Image::create(w, h, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < h; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < w; ++x) {
            const bool checker = ((x / 6) + (y / 6)) % 2 == 0;
            row[x * 4 + 0] = checker ? 220 : 35;
            row[x * 4 + 1] = checker ? 190 : 55;
            row[x * 4 + 2] = checker ? 60 : 200;
            row[x * 4 + 3] = 255;
        }
    }
    return img;
}

bool has_tag(const std::vector<std::string>& tags, const char* value) {
    return std::find(tags.begin(), tags.end(), value) != tags.end();
}

bool has_detection(const std::vector<ObjectDetection>& detections,
                   const char* label,
                   f32 min_confidence = 0.0f) {
    return std::any_of(detections.begin(),
                       detections.end(),
                       [&](const ObjectDetection& detection) {
                           return detection.label == label &&
                                  detection.confidence >= min_confidence;
                       });
}

} // namespace

int main() {
    auto split = make_split_color(64, 32, 0.86f, 0.12f, 0.12f, 0.12f, 0.18f, 0.86f);
    auto dominant = detect_dominant_colors(*split, 2);
    if (!dominant.ok() || dominant.value().size() != 2) {
        std::fprintf(stderr, "dominant color detection failed\n");
        return 1;
    }

    bool saw_red = false;
    bool saw_blue = false;
    for (const auto& color : dominant.value()) {
        if (color.name == "red" && color.percentage > 40.0f) {
            saw_red = true;
        }
        if (color.name == "blue" && color.percentage > 40.0f) {
            saw_blue = true;
        }
    }
    if (!saw_red || !saw_blue) {
        std::fprintf(stderr, "dominant colors did not match split palette\n");
        return 2;
    }

    auto banner = make_text_banner(192, 96);
    auto text_regions = detect_text_regions(*banner);
    if (!text_regions.ok() || text_regions.value().empty()) {
        std::fprintf(stderr, "text region detection failed\n");
        return 3;
    }

    const auto& region = text_regions.value().front();
    if (!(region.x < 40.0f && region.y < 40.0f && region.w > 100.0f && region.h > 20.0f &&
          region.confidence > 0.3f)) {
        std::fprintf(stderr,
                     "text region geometry unexpected: x=%.2f y=%.2f w=%.2f h=%.2f c=%.2f\n",
                     region.x,
                     region.y,
                     region.w,
                     region.h,
                     region.confidence);
        return 4;
    }

    auto text_objects = detect_objects(*banner, 0.35f);
    if (!text_objects.ok() || !has_detection(text_objects.value(), "text", 0.35f)) {
        std::fprintf(stderr, "object detection did not recover text banner\n");
        return 5;
    }

    auto good = make_high_quality_scene(64, 64);
    auto poor = Image::create(64, 64, PixelFormat::RGBA8).value();
    poor->fill(0.03f, 0.03f, 0.03f, 1.0f);

    const f32 good_quality = estimate_quality(*good);
    const f32 poor_quality = estimate_quality(*poor);
    if (!(good_quality > poor_quality && good_quality > 40.0f && poor_quality < 35.0f)) {
        std::fprintf(stderr,
                     "quality estimate unexpected: good=%.2f poor=%.2f\n",
                     good_quality,
                     poor_quality);
        return 6;
    }

    auto outdoor = make_outdoor_scene(96, 64);
    auto content = analyze_content(*outdoor);
    if (!content.ok()) {
        std::fprintf(stderr, "content analysis failed\n");
        return 7;
    }

    const auto& tags = content.value();
    if (!(has_tag(tags.scene_tags, "outdoor") && has_tag(tags.object_tags, "sky") &&
          has_tag(tags.object_tags, "plant") && tags.brightness > 0.2f &&
          tags.saturation > 0.2f)) {
        std::fprintf(stderr, "content tags unexpected\n");
        return 8;
    }

    auto outdoor_objects = detect_objects(*outdoor, 0.35f);
    if (!outdoor_objects.ok() || !has_detection(outdoor_objects.value(), "sky", 0.35f) ||
        !has_detection(outdoor_objects.value(), "plant", 0.35f)) {
        std::fprintf(stderr, "object detection did not recover outdoor scene regions\n");
        return 9;
    }

    auto portrait = make_portrait_scene(96, 96);
    auto faces = detect_faces(*portrait, 0.45f);
    if (!faces.ok() || faces.value().empty()) {
        std::fprintf(stderr, "face detection failed on portrait scene\n");
        return 10;
    }

    auto portrait_objects = detect_objects(*portrait, 0.35f);
    if (!portrait_objects.ok() || !has_detection(portrait_objects.value(), "person", 0.35f)) {
        std::fprintf(stderr, "object detection did not recover portrait person\n");
        return 11;
    }

    std::printf("content_detect probe passed\n");
    return 0;
}
