#pragma once
#include "hola/img/image.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <memory>

namespace hola::ai {

// Detected face
struct FaceDetection {
    f32 x, y, w, h;            // bounding box (normalized 0-1)
    f32 confidence = 0;
    f32 landmarks[10] = {};     // 5 points: left_eye, right_eye, nose, left_mouth, right_mouth (x,y pairs)
};

// Detected object/region of interest
struct ObjectDetection {
    std::string label;
    f32 x, y, w, h;            // bounding box (normalized 0-1)
    f32 confidence = 0;
};

// Image content tags
struct ContentTags {
    std::vector<std::string> scene_tags;    // "outdoor", "indoor", "night", "sunset"
    std::vector<std::string> object_tags;   // "person", "car", "tree"
    std::vector<std::string> mood_tags;     // "bright", "dark", "warm", "cool"
    f32 brightness = 0;         // 0-1 average brightness
    f32 contrast = 0;           // 0-1 contrast level
    f32 saturation = 0;         // 0-1 average saturation
    f32 sharpness = 0;          // 0-1 sharpness estimate
    bool is_blurry = false;
    bool has_faces = false;
    i32 face_count = 0;
};

// Simple face detection using skin color + edge features
Result<std::vector<FaceDetection>> detect_faces(
    const img::Image& input, f32 min_confidence = 0.5f);

// Detect common semantic objects/regions using scene heuristics
Result<std::vector<ObjectDetection>> detect_objects(
    const img::Image& input, f32 min_confidence = 0.35f);

// Analyze image content and generate tags
Result<ContentTags> analyze_content(const img::Image& input);

// Detect dominant colors in image
struct DominantColor {
    f32 r, g, b;
    f32 percentage;             // 0-100 percentage of sampled image area
    std::string name;           // closest named color
};
Result<std::vector<DominantColor>> detect_dominant_colors(
    const img::Image& input, i32 num_colors = 5);

// Estimate image quality score (0-100)
f32 estimate_quality(const img::Image& input);

// Detect text regions in image
struct TextRegion {
    f32 x, y, w, h;             // pixel-space rectangle
    f32 confidence = 0;
    f32 angle = 0;              // text rotation
};
Result<std::vector<TextRegion>> detect_text_regions(const img::Image& input);

} // namespace hola::ai
