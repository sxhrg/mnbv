#include "hola/ai/content_understanding.h"

#include "hola/img/convert.h"
#include "hola/img/image.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <string_view>

namespace hola::ai {

namespace {

constexpr const char* kDomain = "ai.content_understanding";
constexpr std::string_view kRuntimeName = "ai.content_understanding.heuristic";
constexpr std::string_view kWorkflowName = "ai.content_understanding.default";

constexpr std::string_view kImageInputName = "image_rgba";
constexpr std::string_view kOptionsInputName = "analysis_config";
constexpr std::string_view kMetricsOutputName = "metrics";
constexpr std::string_view kSceneTagsOutputName = "scene_tags";
constexpr std::string_view kObjectTagsOutputName = "object_tags";
constexpr std::string_view kMoodTagsOutputName = "mood_tags";
constexpr std::string_view kDominantColorsOutputName = "dominant_colors";
constexpr std::string_view kFacesOutputName = "faces";
constexpr std::string_view kObjectsOutputName = "objects";
constexpr std::string_view kTextRegionsOutputName = "text_regions";

constexpr std::size_t kMetricsSize = 8;
constexpr std::size_t kFaceValueCount = 15;
constexpr std::size_t kObjectValueCount = 6;
constexpr std::size_t kTextRegionValueCount = 6;
constexpr std::size_t kDominantColorValueCount = 5;

constexpr std::array<std::string_view, 4> kSceneTagVocabulary{
    "outdoor",
    "indoor",
    "night",
    "sunset",
};
constexpr std::array<std::string_view, 4> kObjectTagVocabulary{
    "person",
    "text",
    "sky",
    "plant",
};
constexpr std::array<std::string_view, 8> kMoodTagVocabulary{
    "bright",
    "dark",
    "warm",
    "cool",
    "vivid",
    "muted",
    "soft",
    "crisp",
};
constexpr std::array<std::string_view, 12> kColorNameVocabulary{
    "black",
    "white",
    "gray",
    "red",
    "brown",
    "orange",
    "yellow",
    "green",
    "cyan",
    "blue",
    "purple",
    "pink",
};
constexpr std::array<std::string_view, 4> kObjectDetectionVocabulary{
    "person",
    "text",
    "sky",
    "plant",
};

RuntimeTensorContract make_content_tensor_contract(std::string_view name,
                                                   std::vector<i32> shape,
                                                   std::string_view semantic_label) {
    RuntimeTensorContract contract;
    contract.name = std::string(name);
    contract.shape = std::move(shape);
    contract.dtype = DataType::Float32;
    contract.validate_dtype = true;
    contract.semantic_label = std::string(semantic_label);
    return contract;
}

std::vector<RuntimeTensorContract> content_understanding_input_contracts() {
    return {
        make_content_tensor_contract(kImageInputName, {1, -1, -1, 4}, "rgba_image_nhwc"),
        make_content_tensor_contract(kOptionsInputName, {3}, "analysis_thresholds"),
    };
}

std::vector<RuntimeTensorContract> content_understanding_output_contracts() {
    return {
        make_content_tensor_contract(kMetricsOutputName,
                                     {static_cast<i32>(kMetricsSize)},
                                     "quality_and_summary_metrics"),
        make_content_tensor_contract(kSceneTagsOutputName,
                                     {static_cast<i32>(kSceneTagVocabulary.size())},
                                     "scene_tag_multihot"),
        make_content_tensor_contract(kObjectTagsOutputName,
                                     {static_cast<i32>(kObjectTagVocabulary.size())},
                                     "object_tag_multihot"),
        make_content_tensor_contract(kMoodTagsOutputName,
                                     {static_cast<i32>(kMoodTagVocabulary.size())},
                                     "mood_tag_multihot"),
        make_content_tensor_contract(kDominantColorsOutputName,
                                     {-1, static_cast<i32>(kDominantColorValueCount)},
                                     "dominant_color_rows"),
        make_content_tensor_contract(kFacesOutputName,
                                     {-1, static_cast<i32>(kFaceValueCount)},
                                     "face_detection_rows"),
        make_content_tensor_contract(kObjectsOutputName,
                                     {-1, static_cast<i32>(kObjectValueCount)},
                                     "object_detection_rows"),
        make_content_tensor_contract(kTextRegionsOutputName,
                                     {-1, static_cast<i32>(kTextRegionValueCount)},
                                     "text_region_rows"),
    };
}

enum MetricsIndex : std::size_t {
    kBrightnessMetric = 0,
    kContrastMetric,
    kSaturationMetric,
    kSharpnessMetric,
    kIsBlurryMetric,
    kHasFacesMetric,
    kFaceCountMetric,
    kQualityMetric,
};

template <std::size_t N>
i32 vocabulary_index(const std::array<std::string_view, N>& vocabulary, std::string_view value) {
    for (std::size_t i = 0; i < vocabulary.size(); ++i) {
        if (vocabulary[i] == value) {
            return static_cast<i32>(i);
        }
    }
    return -1;
}

template <std::size_t N>
void decode_multi_hot_tensor(const ml::Tensor& tensor,
                             const std::array<std::string_view, N>& vocabulary,
                             std::vector<std::string>& output) {
    const i64 limit = std::min<i64>(tensor.numel(), static_cast<i64>(vocabulary.size()));
    for (i64 i = 0; i < limit; ++i) {
        if (tensor.flat(i) >= 0.5f) {
            output.emplace_back(vocabulary[static_cast<std::size_t>(i)]);
        }
    }
}

template <std::size_t N>
Result<ml::Tensor> encode_multi_hot_tensor(const std::vector<std::string>& tags,
                                           const std::array<std::string_view, N>& vocabulary) {
    auto tensor = ml::Tensor::create({static_cast<i32>(vocabulary.size())}, ml::DataType::Float32);
    if (!tensor.ok()) {
        return tensor.error();
    }

    tensor.value().fill(0.0f);
    for (const auto& tag : tags) {
        const i32 index = vocabulary_index(vocabulary, tag);
        if (index >= 0) {
            tensor.value().set_flat(index, 1.0f);
        }
    }
    return tensor.value();
}

Result<void> validate_cancel(const CancelTokenPtr& cancel) {
    if (cancel && cancel->is_cancelled()) {
        return Status::cancelled("content understanding cancelled", kDomain);
    }
    return {};
}

Result<const ml::Tensor*> require_input_tensor(
    const std::unordered_map<std::string, ml::Tensor>& inputs,
    std::string_view name) {
    const auto it = inputs.find(std::string(name));
    if (it == inputs.end()) {
        return Status::invalid_argument("Missing required input '" + std::string(name) + "'", kDomain);
    }
    return &it->second;
}

Result<std::shared_ptr<img::Image>> decode_image_tensor(const ml::Tensor& tensor) {
    const auto& shape = tensor.shape();
    i32 height = 0;
    i32 width = 0;

    if (shape.size() == 4) {
        if (shape[0] != 1 || shape[3] != 4) {
            return Status::invalid_argument(
                "Image tensor must have shape [1, H, W, 4]",
                kDomain);
        }
        height = shape[1];
        width = shape[2];
    } else if (shape.size() == 3) {
        if (shape[2] != 4) {
            return Status::invalid_argument(
                "Image tensor must have shape [H, W, 4]",
                kDomain);
        }
        height = shape[0];
        width = shape[1];
    } else {
        return Status::invalid_argument("Image tensor must be rank 3 or 4", kDomain);
    }

    if (width <= 0 || height <= 0) {
        return Status::invalid_argument("Image tensor dimensions must be positive", kDomain);
    }

    auto image = img::Image::create(width, height, PixelFormat::RGBA32F);
    if (!image.ok()) {
        return image.error();
    }

    for (i32 y = 0; y < height; ++y) {
        auto* row = reinterpret_cast<f32*>(image.value()->row(y));
        for (i32 x = 0; x < width; ++x) {
            const i64 pixel_index =
                (static_cast<i64>(y) * static_cast<i64>(width) + static_cast<i64>(x)) * 4;
            row[static_cast<std::size_t>(x) * 4 + 0] =
                std::clamp(tensor.flat(pixel_index + 0), 0.0f, 1.0f);
            row[static_cast<std::size_t>(x) * 4 + 1] =
                std::clamp(tensor.flat(pixel_index + 1), 0.0f, 1.0f);
            row[static_cast<std::size_t>(x) * 4 + 2] =
                std::clamp(tensor.flat(pixel_index + 2), 0.0f, 1.0f);
            row[static_cast<std::size_t>(x) * 4 + 3] =
                std::clamp(tensor.flat(pixel_index + 3), 0.0f, 1.0f);
        }
    }

    return image.value();
}

struct AnalysisConfig {
    f32 face_confidence = 0.45f;
    f32 object_confidence = 0.35f;
    i32 dominant_color_count = 5;
};

AnalysisConfig parse_config_tensor(const ml::Tensor& tensor) {
    AnalysisConfig config;
    if (tensor.numel() >= 1) {
        config.face_confidence = std::clamp(tensor.flat(0), 0.0f, 1.0f);
    }
    if (tensor.numel() >= 2) {
        config.object_confidence = std::clamp(tensor.flat(1), 0.0f, 1.0f);
    }
    if (tensor.numel() >= 3) {
        config.dominant_color_count = std::clamp(
            static_cast<i32>(std::lround(tensor.flat(2))),
            1,
            5);
    }
    return config;
}

Result<ml::Tensor> encode_metrics_tensor(const ContentTags& tags, f32 quality_score) {
    auto tensor = ml::Tensor::create({static_cast<i32>(kMetricsSize)}, ml::DataType::Float32);
    if (!tensor.ok()) {
        return tensor.error();
    }

    tensor.value().set_flat(kBrightnessMetric, tags.brightness);
    tensor.value().set_flat(kContrastMetric, tags.contrast);
    tensor.value().set_flat(kSaturationMetric, tags.saturation);
    tensor.value().set_flat(kSharpnessMetric, tags.sharpness);
    tensor.value().set_flat(kIsBlurryMetric, tags.is_blurry ? 1.0f : 0.0f);
    tensor.value().set_flat(kHasFacesMetric, tags.has_faces ? 1.0f : 0.0f);
    tensor.value().set_flat(kFaceCountMetric, static_cast<f32>(tags.face_count));
    tensor.value().set_flat(kQualityMetric, quality_score);
    return tensor.value();
}

Result<ml::Tensor> encode_faces_tensor(const std::vector<FaceDetection>& faces) {
    const i32 rows = std::max<i32>(1, static_cast<i32>(faces.size()));
    auto tensor = ml::Tensor::create({rows, static_cast<i32>(kFaceValueCount)}, ml::DataType::Float32);
    if (!tensor.ok()) {
        return tensor.error();
    }
    tensor.value().fill(0.0f);

    for (i32 row = 0; row < static_cast<i32>(faces.size()); ++row) {
        const auto& face = faces[static_cast<std::size_t>(row)];
        const i64 base = static_cast<i64>(row) * static_cast<i64>(kFaceValueCount);
        tensor.value().set_flat(base + 0, face.x);
        tensor.value().set_flat(base + 1, face.y);
        tensor.value().set_flat(base + 2, face.w);
        tensor.value().set_flat(base + 3, face.h);
        tensor.value().set_flat(base + 4, face.confidence);
        for (std::size_t i = 0; i < 10; ++i) {
            tensor.value().set_flat(base + 5 + static_cast<i64>(i), face.landmarks[i]);
        }
    }
    return tensor.value();
}

Result<ml::Tensor> encode_objects_tensor(const std::vector<ObjectDetection>& objects) {
    const i32 rows = std::max<i32>(1, static_cast<i32>(objects.size()));
    auto tensor = ml::Tensor::create({rows, static_cast<i32>(kObjectValueCount)}, ml::DataType::Float32);
    if (!tensor.ok()) {
        return tensor.error();
    }
    tensor.value().fill(0.0f);

    for (i32 row = 0; row < static_cast<i32>(objects.size()); ++row) {
        const auto& object = objects[static_cast<std::size_t>(row)];
        const i64 base = static_cast<i64>(row) * static_cast<i64>(kObjectValueCount);
        tensor.value().set_flat(
            base + 0,
            static_cast<f32>(vocabulary_index(kObjectDetectionVocabulary, object.label)));
        tensor.value().set_flat(base + 1, object.x);
        tensor.value().set_flat(base + 2, object.y);
        tensor.value().set_flat(base + 3, object.w);
        tensor.value().set_flat(base + 4, object.h);
        tensor.value().set_flat(base + 5, object.confidence);
    }
    return tensor.value();
}

Result<ml::Tensor> encode_text_regions_tensor(const std::vector<TextRegion>& regions) {
    const i32 rows = std::max<i32>(1, static_cast<i32>(regions.size()));
    auto tensor =
        ml::Tensor::create({rows, static_cast<i32>(kTextRegionValueCount)}, ml::DataType::Float32);
    if (!tensor.ok()) {
        return tensor.error();
    }
    tensor.value().fill(0.0f);

    for (i32 row = 0; row < static_cast<i32>(regions.size()); ++row) {
        const auto& region = regions[static_cast<std::size_t>(row)];
        const i64 base = static_cast<i64>(row) * static_cast<i64>(kTextRegionValueCount);
        tensor.value().set_flat(base + 0, region.x);
        tensor.value().set_flat(base + 1, region.y);
        tensor.value().set_flat(base + 2, region.w);
        tensor.value().set_flat(base + 3, region.h);
        tensor.value().set_flat(base + 4, region.confidence);
        tensor.value().set_flat(base + 5, region.angle);
    }
    return tensor.value();
}

Result<ml::Tensor> encode_dominant_colors_tensor(const std::vector<DominantColor>& colors,
                                                 i32 dominant_color_count) {
    const i32 rows = std::max<i32>(1, dominant_color_count);
    auto tensor =
        ml::Tensor::create({rows, static_cast<i32>(kDominantColorValueCount)}, ml::DataType::Float32);
    if (!tensor.ok()) {
        return tensor.error();
    }
    tensor.value().fill(0.0f);

    const i32 limit = std::min<i32>(rows, static_cast<i32>(colors.size()));
    for (i32 row = 0; row < limit; ++row) {
        const auto& color = colors[static_cast<std::size_t>(row)];
        const i64 base = static_cast<i64>(row) * static_cast<i64>(kDominantColorValueCount);
        tensor.value().set_flat(base + 0, color.r);
        tensor.value().set_flat(base + 1, color.g);
        tensor.value().set_flat(base + 2, color.b);
        tensor.value().set_flat(base + 3, color.percentage);
        tensor.value().set_flat(
            base + 4,
            static_cast<f32>(vocabulary_index(kColorNameVocabulary, color.name)));
    }
    return tensor.value();
}

std::unordered_map<std::string, RuntimeTensorId> collect_output_tensor_ids(
    const RuntimeWorkspace& workspace,
    const RuntimeExecutionObject& execution) {
    if (!execution.output_heads.empty()) {
        return execution.output_heads;
    }

    std::unordered_map<std::string, RuntimeTensorId> output_tensors;
    for (const auto& tensor_id : execution.output_tensor_ids) {
        auto tensor = workspace.find_tensor(tensor_id);
        if (!tensor.has_value()) {
            continue;
        }
        output_tensors.insert_or_assign(tensor->artifact.descriptor.name, tensor_id);
    }
    return output_tensors;
}

Result<ml::Tensor> require_output_tensor(const RuntimeWorkspace& workspace,
                                         const RuntimeExecutionObject& execution,
                                         std::string_view name) {
    const auto output_head = execution.output_heads.find(std::string(name));
    if (output_head != execution.output_heads.end()) {
        auto tensor = workspace.find_tensor(output_head->second);
        if (tensor.has_value()) {
            return tensor->artifact.tensor;
        }
    }

    for (const auto& tensor_id : execution.output_tensor_ids) {
        auto tensor = workspace.find_tensor(tensor_id);
        if (!tensor.has_value()) {
            continue;
        }
        if (tensor->artifact.descriptor.name == name) {
            return tensor->artifact.tensor;
        }
    }

    return Status::not_found("Execution is missing output tensor '" + std::string(name) + "'", kDomain);
}

template <std::size_t N>
std::string vocabulary_value(const std::array<std::string_view, N>& vocabulary, i32 index) {
    if (index < 0 || index >= static_cast<i32>(vocabulary.size())) {
        return {};
    }
    return std::string(vocabulary[static_cast<std::size_t>(index)]);
}

class HeuristicContentUnderstandingModel final : public ml::Model {
public:
    HeuristicContentUnderstandingModel() {
        info_.name = "Heuristic Content Understanding";
        info_.version = "1.0";
        info_.format = "hola.ai.heuristic";
        info_.input_names = {std::string(kImageInputName), std::string(kOptionsInputName)};
        info_.output_names = {
            std::string(kMetricsOutputName),
            std::string(kSceneTagsOutputName),
            std::string(kObjectTagsOutputName),
            std::string(kMoodTagsOutputName),
            std::string(kDominantColorsOutputName),
            std::string(kFacesOutputName),
            std::string(kObjectsOutputName),
            std::string(kTextRegionsOutputName),
        };
        info_.input_shapes[std::string(kImageInputName)] = {1, -1, -1, 4};
        info_.input_shapes[std::string(kOptionsInputName)] = {3};
        info_.output_shapes[std::string(kMetricsOutputName)] = {static_cast<i32>(kMetricsSize)};
        info_.output_shapes[std::string(kSceneTagsOutputName)] =
            {static_cast<i32>(kSceneTagVocabulary.size())};
        info_.output_shapes[std::string(kObjectTagsOutputName)] =
            {static_cast<i32>(kObjectTagVocabulary.size())};
        info_.output_shapes[std::string(kMoodTagsOutputName)] =
            {static_cast<i32>(kMoodTagVocabulary.size())};
        info_.output_shapes[std::string(kDominantColorsOutputName)] =
            {-1, static_cast<i32>(kDominantColorValueCount)};
        info_.output_shapes[std::string(kFacesOutputName)] =
            {-1, static_cast<i32>(kFaceValueCount)};
        info_.output_shapes[std::string(kObjectsOutputName)] =
            {-1, static_cast<i32>(kObjectValueCount)};
        info_.output_shapes[std::string(kTextRegionsOutputName)] =
            {-1, static_cast<i32>(kTextRegionValueCount)};
    }

    const ml::ModelInfo& info() const override { return info_; }

    Result<std::unordered_map<std::string, ml::Tensor>> infer(
        const std::unordered_map<std::string, ml::Tensor>& inputs,
        CancelTokenPtr cancel = nullptr) override {
        HOLA_TRY(validate_cancel(cancel));

        auto image_tensor = require_input_tensor(inputs, kImageInputName);
        if (!image_tensor.ok()) {
            return image_tensor.error();
        }
        auto options_tensor = require_input_tensor(inputs, kOptionsInputName);
        if (!options_tensor.ok()) {
            return options_tensor.error();
        }

        auto image = decode_image_tensor(*image_tensor.value());
        if (!image.ok()) {
            return image.error();
        }
        const AnalysisConfig config = parse_config_tensor(*options_tensor.value());

        HOLA_TRY(validate_cancel(cancel));

        auto tags = analyze_content(*image.value());
        if (!tags.ok()) {
            return tags.error();
        }
        auto faces = detect_faces(*image.value(), config.face_confidence);
        if (!faces.ok()) {
            return faces.error();
        }
        auto objects = detect_objects(*image.value(), config.object_confidence);
        if (!objects.ok()) {
            return objects.error();
        }
        auto colors = detect_dominant_colors(*image.value(), config.dominant_color_count);
        if (!colors.ok()) {
            return colors.error();
        }
        auto text_regions = detect_text_regions(*image.value());
        if (!text_regions.ok()) {
            return text_regions.error();
        }
        const f32 quality_score = estimate_quality(*image.value());

        tags.value().has_faces = !faces.value().empty();
        tags.value().face_count = static_cast<i32>(faces.value().size());

        auto metrics_tensor = encode_metrics_tensor(tags.value(), quality_score);
        if (!metrics_tensor.ok()) {
            return metrics_tensor.error();
        }
        auto scene_tags_tensor = encode_multi_hot_tensor(tags.value().scene_tags, kSceneTagVocabulary);
        if (!scene_tags_tensor.ok()) {
            return scene_tags_tensor.error();
        }
        auto object_tags_tensor = encode_multi_hot_tensor(tags.value().object_tags, kObjectTagVocabulary);
        if (!object_tags_tensor.ok()) {
            return object_tags_tensor.error();
        }
        auto mood_tags_tensor = encode_multi_hot_tensor(tags.value().mood_tags, kMoodTagVocabulary);
        if (!mood_tags_tensor.ok()) {
            return mood_tags_tensor.error();
        }
        auto colors_tensor = encode_dominant_colors_tensor(colors.value(), config.dominant_color_count);
        if (!colors_tensor.ok()) {
            return colors_tensor.error();
        }
        auto faces_tensor = encode_faces_tensor(faces.value());
        if (!faces_tensor.ok()) {
            return faces_tensor.error();
        }
        auto objects_tensor = encode_objects_tensor(objects.value());
        if (!objects_tensor.ok()) {
            return objects_tensor.error();
        }
        auto text_regions_tensor = encode_text_regions_tensor(text_regions.value());
        if (!text_regions_tensor.ok()) {
            return text_regions_tensor.error();
        }

        std::unordered_map<std::string, ml::Tensor> outputs;
        outputs.emplace(std::string(kMetricsOutputName), std::move(metrics_tensor.value()));
        outputs.emplace(std::string(kSceneTagsOutputName), std::move(scene_tags_tensor.value()));
        outputs.emplace(std::string(kObjectTagsOutputName), std::move(object_tags_tensor.value()));
        outputs.emplace(std::string(kMoodTagsOutputName), std::move(mood_tags_tensor.value()));
        outputs.emplace(std::string(kDominantColorsOutputName), std::move(colors_tensor.value()));
        outputs.emplace(std::string(kFacesOutputName), std::move(faces_tensor.value()));
        outputs.emplace(std::string(kObjectsOutputName), std::move(objects_tensor.value()));
        outputs.emplace(std::string(kTextRegionsOutputName), std::move(text_regions_tensor.value()));
        return outputs;
    }

private:
    ml::ModelInfo info_;
};

struct ContentAnalysisRequestDefaults {
    node::ObjectLifecycleRoute route;
    std::vector<RuntimeBridgeRef> bridges;
    std::unordered_map<std::string, std::string> metadata;
    std::string actor;
    std::string summary;
};

std::unordered_map<std::string, std::string> build_analysis_metadata(
    const ContentAnalysisOptions& options,
    const std::unordered_map<std::string, std::string>& inherited_metadata = {}) {
    auto metadata = inherited_metadata;
    for (const auto& [key, value] : options.metadata) {
        metadata.insert_or_assign(key, value);
    }
    metadata.insert_or_assign("ai.subsystem", "content_understanding");
    metadata.insert_or_assign("ai.pipeline", "heuristic");
    if (!options.label.empty()) {
        metadata.insert_or_assign("ai.label", options.label);
    }
    return metadata;
}

std::unordered_map<std::string, std::string> build_batch_metadata(
    const ContentAnalysisBatchRequest& request) {
    auto metadata = request.metadata;
    metadata.insert_or_assign("ai.subsystem", "content_understanding");
    metadata.insert_or_assign("ai.pipeline", "heuristic");
    metadata.insert_or_assign("ai.batch_kind", "image_analysis");
    return metadata;
}

std::string resolve_actor(const ContentAnalysisOptions& options,
                          std::string_view fallback = "hola.ai") {
    return options.actor.empty() ? std::string(fallback) : options.actor;
}

std::string resolve_summary(const ContentAnalysisOptions& options,
                            std::string_view fallback) {
    return options.summary.empty() ? std::string(fallback) : options.summary;
}

Result<RuntimeWorkflowRunRequest> prepare_analysis_request(
    ContentRuntimeSystem& runtime,
    const ContentAnalysisPipelineIds& pipeline,
    const img::Image& image,
    const ContentAnalysisOptions& options,
    const ContentAnalysisRequestDefaults* defaults = nullptr) {
    if (image.width() <= 0 || image.height() <= 0) {
        return Status::invalid_argument("content analysis request requires a non-empty image",
                                        kDomain);
    }

    const auto metadata = build_analysis_metadata(
        options,
        defaults == nullptr ? std::unordered_map<std::string, std::string>{} : defaults->metadata);

    auto request_route = options.route;
    auto request_bridges = options.bridges;
    std::string actor_fallback = "hola.ai";
    std::string summary_fallback = "Analyze image content";
    if (defaults != nullptr) {
        request_route = request_route.inherit_missing(defaults->route);
        request_bridges = merge_runtime_bridges(defaults->bridges, request_bridges);
        if (!defaults->actor.empty()) {
            actor_fallback = defaults->actor;
        }
        if (!defaults->summary.empty()) {
            summary_fallback = defaults->summary;
        }
    }

    auto effective_route = request_route;
    auto effective_bridges = merge_runtime_bridges(effective_route, request_bridges);
    if (auto workflow = runtime.find_workflow(pipeline.workflow_id); workflow.has_value()) {
        effective_route = request_route.inherit_missing(workflow->route);
        effective_bridges =
            merge_runtime_bridges(workflow->bridges,
                                  merge_runtime_bridges(effective_route, request_bridges));
    }

    auto image_tensor = ContentUnderstandingSystem::encode_image_tensor(image);
    if (!image_tensor.ok()) {
        return image_tensor.error();
    }
    auto options_tensor = ContentUnderstandingSystem::encode_options_tensor(options);
    if (!options_tensor.ok()) {
        return options_tensor.error();
    }

    const std::string actor = resolve_actor(options, actor_fallback);

    RuntimeTensorStageInfo image_stage;
    image_stage.name = std::string(kImageInputName);
    image_stage.role = TensorArtifactRole::Input;
    image_stage.workflow_id = pipeline.workflow_id;
    image_stage.route = effective_route;
    image_stage.bridges = effective_bridges;
    image_stage.actor = actor;
    image_stage.summary = "Stage content understanding image input";
    image_stage.metadata = metadata;
    image_stage.metadata.insert_or_assign("ai.input", std::string(kImageInputName));

    auto image_tensor_id = runtime.stage_tensor(image_stage, image_tensor.value());
    if (!image_tensor_id.ok()) {
        return image_tensor_id.error();
    }

    RuntimeTensorStageInfo options_stage = image_stage;
    options_stage.name = std::string(kOptionsInputName);
    options_stage.summary = "Stage content understanding options input";
    options_stage.metadata.insert_or_assign("ai.input", std::string(kOptionsInputName));

    auto options_tensor_id = runtime.stage_tensor(options_stage, options_tensor.value());
    if (!options_tensor_id.ok()) {
        return options_tensor_id.error();
    }

    RuntimeWorkflowRunRequest request;
    request.workflow_id = pipeline.workflow_id;
    request.label = options.label.empty() ? "content-understanding" : options.label;
    request.inputs = {
        RuntimeInputBinding{std::string(kImageInputName), image_tensor_id.value(), false},
        RuntimeInputBinding{std::string(kOptionsInputName), options_tensor_id.value(), false},
    };
    request.route = effective_route;
    request.bridges = effective_bridges;
    request.actor = actor;
    request.summary = resolve_summary(options, summary_fallback);
    request.publish_outputs = true;
    request.metadata = metadata;
    request.metadata.insert_or_assign("ai.execution_kind", "image_analysis");
    return request;
}

Result<RuntimeBatchSubmitInfo> build_batch_submit_info(
    ContentUnderstandingSystem& system,
    ContentRuntimeSystem& runtime,
    const ContentAnalysisBatchRequest& request) {
    if (request.items.empty()) {
        return Status::invalid_argument("Content analysis batch requires at least one item",
                                        kDomain);
    }

    const auto batch_metadata = build_batch_metadata(request);
    auto pipeline = system.ensure_pipeline(request.route, request.bridges, batch_metadata);
    if (!pipeline.ok()) {
        return pipeline.error();
    }

    RuntimeBatchSubmitInfo info;
    info.name = request.name.empty() ? "content-understanding-batch" : request.name;
    info.route = request.route;
    info.bridges = request.bridges;
    info.actor = request.actor.empty() ? "hola.ai" : request.actor;
    info.summary = request.summary.empty() ? "Analyze image batch content" : request.summary;
    info.metadata = batch_metadata;
    info.requests.reserve(request.items.size());

    ContentAnalysisRequestDefaults defaults;
    defaults.route = info.route;
    defaults.bridges = info.bridges;
    defaults.metadata = info.metadata;
    defaults.actor = info.actor;
    defaults.summary = info.summary;

    for (const auto& item : request.items) {
        if (item.image == nullptr) {
            return Status::invalid_argument("Content analysis batch item is missing image",
                                            kDomain);
        }

        auto prepared =
            prepare_analysis_request(runtime, pipeline.value(), *item.image, item.options, &defaults);
        if (!prepared.ok()) {
            return prepared.error();
        }
        info.requests.push_back(std::move(prepared.value()));
    }

    return info;
}

Result<i32> tensor_row_count(const ml::Tensor& tensor,
                             std::size_t row_width,
                             std::string_view name) {
    if (row_width == 0) {
        return Status::internal("Tensor row width must be positive", kDomain);
    }

    const i64 width = static_cast<i64>(row_width);
    if (tensor.numel() % width != 0) {
        return Status::invalid_argument(
            "Tensor '" + std::string(name) + "' has invalid shape",
            kDomain);
    }
    return static_cast<i32>(tensor.numel() / width);
}

bool same_anchor(const node::LifecycleAnchor& lhs,
                 const node::LifecycleAnchor& rhs) {
    return lhs.kind == rhs.kind &&
           lhs.object_id == rhs.object_id &&
           lhs.interface_name == rhs.interface_name &&
           lhs.external_locator == rhs.external_locator;
}

bool same_route(const node::ObjectLifecycleRoute& lhs,
                const node::ObjectLifecycleRoute& rhs) {
    return same_anchor(lhs.project, rhs.project) &&
           same_anchor(lhs.timeline, rhs.timeline) &&
           same_anchor(lhs.history, rhs.history) &&
           same_anchor(lhs.delivery, rhs.delivery);
}

std::vector<std::string> sorted_bridge_keys(const std::vector<RuntimeBridgeRef>& bridges) {
    std::vector<std::string> keys;
    keys.reserve(bridges.size());
    for (const auto& bridge : bridges) {
        keys.push_back(bridge.dedupe_key());
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

bool same_bridge_set(const std::vector<RuntimeBridgeRef>& lhs,
                     const std::vector<RuntimeBridgeRef>& rhs) {
    return sorted_bridge_keys(lhs) == sorted_bridge_keys(rhs);
}

bool same_tensor_contract(const RuntimeTensorContract& lhs,
                          const RuntimeTensorContract& rhs) {
    return lhs.name == rhs.name &&
           lhs.shape == rhs.shape &&
           lhs.dtype == rhs.dtype &&
           lhs.optional == rhs.optional &&
           lhs.validate_dtype == rhs.validate_dtype &&
           lhs.semantic_label == rhs.semantic_label;
}

bool same_tensor_contracts(const std::vector<RuntimeTensorContract>& lhs,
                           const std::vector<RuntimeTensorContract>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }
    for (std::size_t index = 0; index < lhs.size(); ++index) {
        if (!same_tensor_contract(lhs[index], rhs[index])) {
            return false;
        }
    }
    return true;
}

Result<std::pair<ContentTags, f32>> decode_metrics_tensor(const ml::Tensor& tensor) {
    if (tensor.numel() < static_cast<i64>(kMetricsSize)) {
        return Status::invalid_argument("Metrics tensor is missing required values", kDomain);
    }

    ContentTags tags;
    tags.brightness = std::clamp(tensor.flat(kBrightnessMetric), 0.0f, 1.0f);
    tags.contrast = std::clamp(tensor.flat(kContrastMetric), 0.0f, 1.0f);
    tags.saturation = std::clamp(tensor.flat(kSaturationMetric), 0.0f, 1.0f);
    tags.sharpness = std::clamp(tensor.flat(kSharpnessMetric), 0.0f, 1.0f);
    tags.is_blurry = tensor.flat(kIsBlurryMetric) >= 0.5f;
    tags.has_faces = tensor.flat(kHasFacesMetric) >= 0.5f;
    tags.face_count = std::max<i32>(0, static_cast<i32>(std::lround(tensor.flat(kFaceCountMetric))));
    const f32 quality_score = std::clamp(tensor.flat(kQualityMetric), 0.0f, 100.0f);
    return std::pair<ContentTags, f32>{std::move(tags), quality_score};
}

Result<std::vector<FaceDetection>> decode_faces_tensor(const ml::Tensor& tensor) {
    auto rows = tensor_row_count(tensor, kFaceValueCount, kFacesOutputName);
    if (!rows.ok()) {
        return rows.error();
    }

    std::vector<FaceDetection> faces;
    faces.reserve(static_cast<std::size_t>(rows.value()));
    for (i32 row = 0; row < rows.value(); ++row) {
        const i64 base = static_cast<i64>(row) * static_cast<i64>(kFaceValueCount);

        FaceDetection face{};
        face.x = std::clamp(tensor.flat(base + 0), 0.0f, 1.0f);
        face.y = std::clamp(tensor.flat(base + 1), 0.0f, 1.0f);
        face.w = std::clamp(tensor.flat(base + 2), 0.0f, 1.0f);
        face.h = std::clamp(tensor.flat(base + 3), 0.0f, 1.0f);
        face.confidence = std::clamp(tensor.flat(base + 4), 0.0f, 1.0f);
        for (std::size_t i = 0; i < 10; ++i) {
            face.landmarks[i] = std::clamp(tensor.flat(base + 5 + static_cast<i64>(i)), 0.0f, 1.0f);
        }

        if (face.confidence <= 0.0f || face.w <= 0.0f || face.h <= 0.0f) {
            continue;
        }
        faces.push_back(face);
    }

    return faces;
}

Result<std::vector<ObjectDetection>> decode_objects_tensor(const ml::Tensor& tensor) {
    auto rows = tensor_row_count(tensor, kObjectValueCount, kObjectsOutputName);
    if (!rows.ok()) {
        return rows.error();
    }

    std::vector<ObjectDetection> objects;
    objects.reserve(static_cast<std::size_t>(rows.value()));
    for (i32 row = 0; row < rows.value(); ++row) {
        const i64 base = static_cast<i64>(row) * static_cast<i64>(kObjectValueCount);

        ObjectDetection object{};
        object.label = vocabulary_value(
            kObjectDetectionVocabulary,
            static_cast<i32>(std::lround(tensor.flat(base + 0))));
        object.x = std::clamp(tensor.flat(base + 1), 0.0f, 1.0f);
        object.y = std::clamp(tensor.flat(base + 2), 0.0f, 1.0f);
        object.w = std::clamp(tensor.flat(base + 3), 0.0f, 1.0f);
        object.h = std::clamp(tensor.flat(base + 4), 0.0f, 1.0f);
        object.confidence = std::clamp(tensor.flat(base + 5), 0.0f, 1.0f);

        if (object.label.empty() || object.confidence <= 0.0f || object.w <= 0.0f ||
            object.h <= 0.0f) {
            continue;
        }
        objects.push_back(std::move(object));
    }

    return objects;
}

Result<std::vector<TextRegion>> decode_text_regions_tensor(const ml::Tensor& tensor) {
    auto rows = tensor_row_count(tensor, kTextRegionValueCount, kTextRegionsOutputName);
    if (!rows.ok()) {
        return rows.error();
    }

    std::vector<TextRegion> regions;
    regions.reserve(static_cast<std::size_t>(rows.value()));
    for (i32 row = 0; row < rows.value(); ++row) {
        const i64 base = static_cast<i64>(row) * static_cast<i64>(kTextRegionValueCount);

        TextRegion region{};
        region.x = std::max(0.0f, tensor.flat(base + 0));
        region.y = std::max(0.0f, tensor.flat(base + 1));
        region.w = std::max(0.0f, tensor.flat(base + 2));
        region.h = std::max(0.0f, tensor.flat(base + 3));
        region.confidence = std::clamp(tensor.flat(base + 4), 0.0f, 1.0f);
        region.angle = tensor.flat(base + 5);

        if (region.confidence <= 0.0f || region.w <= 0.0f || region.h <= 0.0f) {
            continue;
        }
        regions.push_back(region);
    }

    return regions;
}

Result<std::vector<DominantColor>> decode_dominant_colors_tensor(const ml::Tensor& tensor) {
    auto rows = tensor_row_count(tensor, kDominantColorValueCount, kDominantColorsOutputName);
    if (!rows.ok()) {
        return rows.error();
    }

    std::vector<DominantColor> colors;
    colors.reserve(static_cast<std::size_t>(rows.value()));
    for (i32 row = 0; row < rows.value(); ++row) {
        const i64 base = static_cast<i64>(row) * static_cast<i64>(kDominantColorValueCount);

        DominantColor color{};
        color.r = std::clamp(tensor.flat(base + 0), 0.0f, 1.0f);
        color.g = std::clamp(tensor.flat(base + 1), 0.0f, 1.0f);
        color.b = std::clamp(tensor.flat(base + 2), 0.0f, 1.0f);
        color.percentage = std::max(0.0f, tensor.flat(base + 3));
        color.name = vocabulary_value(
            kColorNameVocabulary,
            static_cast<i32>(std::lround(tensor.flat(base + 4))));

        if (color.percentage <= 0.0f) {
            continue;
        }
        colors.push_back(std::move(color));
    }

    return colors;
}

RuntimeTensorId find_input_tensor_id(const RuntimeExecutionObject& execution,
                                     std::string_view name) {
    for (const auto& binding : execution.input_bindings) {
        if (binding.name == name) {
            return binding.tensor_id;
        }
    }
    return {};
}

TensorArtifactRole infer_tensor_role(const RuntimeExecutionObject& execution,
                                     RuntimeTensorId tensor_id) {
    if (tensor_id.is_nil()) {
        return TensorArtifactRole::Input;
    }

    if (std::find(execution.output_tensor_ids.begin(),
                  execution.output_tensor_ids.end(),
                  tensor_id) != execution.output_tensor_ids.end()) {
        return TensorArtifactRole::Output;
    }

    const auto output_head =
        std::find_if(execution.output_heads.begin(),
                     execution.output_heads.end(),
                     [tensor_id](const auto& entry) { return entry.second == tensor_id; });
    if (output_head != execution.output_heads.end()) {
        return TensorArtifactRole::Output;
    }

    return TensorArtifactRole::Input;
}

ContentAnalysisTensorRuntimeRef resolve_tensor_runtime_ref(
    const RuntimeWorkspace& workspace,
    const RuntimeExecutionObject& execution,
    RuntimeTensorId tensor_id) {
    ContentAnalysisTensorRuntimeRef ref;
    ref.tensor_id = tensor_id;
    ref.workflow_id = execution.workflow_id;
    ref.execution_id = execution.id;
    ref.role = infer_tensor_role(execution, tensor_id);
    ref.route = execution.route;
    ref.lifecycle = execution.lifecycle;
    ref.bridges = execution.bridges;
    ref.metadata = execution.metadata;

    if (ref.tensor_id.is_nil()) {
        return ref;
    }

    if (auto tensor = workspace.find_tensor(ref.tensor_id); tensor.has_value()) {
        ref.workflow_id = tensor->workflow_id;
        ref.execution_id = tensor->execution_id;
        ref.role = tensor->artifact.role;
        ref.descriptor = tensor->artifact.descriptor;
        ref.version_id = tensor->version.version_id;
        ref.version = tensor->version;
        ref.archived_versions = tensor->archived_versions;
        ref.route = tensor->route.inherit_missing(execution.route);
        ref.lifecycle = tensor->lifecycle;
        ref.bridges = merge_runtime_bridges(execution.bridges, tensor->bridges);
        ref.metadata = tensor->metadata;
    }

    return ref;
}

ContentAnalysisTensorRuntimeRef resolve_input_runtime_ref(
    const RuntimeWorkspace& workspace,
    const RuntimeExecutionObject& execution,
    std::string_view name) {
    return resolve_tensor_runtime_ref(workspace, execution, find_input_tensor_id(execution, name));
}

ContentAnalysisTensorRuntimeRef make_tensor_runtime_ref(const RuntimeTensorRuntimeRef& runtime_ref) {
    ContentAnalysisTensorRuntimeRef ref;
    ref.tensor_id = runtime_ref.id;
    ref.workflow_id = runtime_ref.workflow_id;
    ref.execution_id = runtime_ref.execution_id;
    ref.role = runtime_ref.role;
    ref.descriptor = runtime_ref.descriptor;
    ref.version_id = runtime_ref.version_id;
    ref.version = runtime_ref.version;
    ref.archived_versions = runtime_ref.archived_versions;
    ref.route = runtime_ref.route;
    ref.lifecycle = runtime_ref.lifecycle;
    ref.bridges = runtime_ref.bridges;
    ref.metadata = runtime_ref.metadata;
    return ref;
}

std::vector<ContentAnalysisTensorRuntimeRef> collect_tensor_runtime_refs(
    const std::vector<RuntimeTensorRuntimeRef>& runtime_refs) {
    std::vector<ContentAnalysisTensorRuntimeRef> refs;
    refs.reserve(runtime_refs.size());
    for (const auto& runtime_ref : runtime_refs) {
        refs.push_back(make_tensor_runtime_ref(runtime_ref));
    }
    return refs;
}

ContentAnalysisPipelineObjectRuntimeRef make_pipeline_object_runtime_ref(
    const node::ObjectLifecycleRoute& route,
    const std::vector<RuntimeBridgeRef>& bridges) {
    ContentAnalysisPipelineObjectRuntimeRef ref;
    ref.route = route;
    ref.bridges = bridges;
    return ref;
}

template <typename PipelineRecord>
void populate_pipeline_object_runtime_ref(ContentAnalysisPipelineObjectRuntimeRef& ref,
                                          const PipelineRecord& record) {
    ref.route = record.route;
    ref.bridges = record.bridges;
    ref.version_id = record.version.version_id;
    ref.version = record.version;
    ref.lifecycle = record.lifecycle;
    ref.metadata = record.metadata;
}

template <typename PipelineRecord>
void populate_pipeline_object_identity(ContentAnalysisPipelineObjectRuntimeRef&,
                                       const PipelineRecord&) {}

void populate_pipeline_object_identity(ContentAnalysisPipelineObjectRuntimeRef& ref,
                                       const RuntimeModelObject& object) {
    ref.runtime_name = object.artifact.runtime_name;
    ref.display_name = object.display_name;
    ref.model_info = object.artifact.info;
}

void populate_pipeline_object_identity(ContentAnalysisPipelineObjectRuntimeRef& ref,
                                       const RuntimeModelRevisionRecord& revision) {
    ref.runtime_name = revision.artifact.runtime_name;
    ref.display_name = revision.display_name;
    ref.model_info = revision.artifact.info;
}

void populate_pipeline_object_identity(ContentAnalysisPipelineObjectRuntimeRef& ref,
                                       const RuntimeWorkflowObject& object) {
    ref.name = object.name;
    ref.description = object.description;
    ref.input_contracts = object.input_contracts;
    ref.output_contracts = object.output_contracts;
}

void populate_pipeline_object_identity(ContentAnalysisPipelineObjectRuntimeRef& ref,
                                       const RuntimeWorkflowRevisionRecord& revision) {
    ref.name = revision.name;
    ref.description = revision.description;
    ref.input_contracts = revision.input_contracts;
    ref.output_contracts = revision.output_contracts;
}

template <typename PipelineRecord>
void populate_pipeline_object_linkage(ContentAnalysisPipelineObjectRuntimeRef&,
                                      const PipelineRecord&) {}

void populate_pipeline_object_linkage(ContentAnalysisPipelineObjectRuntimeRef& ref,
                                      const RuntimeModelObject& object) {
    ref.workflow_ids = object.workflow_ids;
}

void populate_pipeline_object_linkage(ContentAnalysisPipelineObjectRuntimeRef& ref,
                                      const RuntimeWorkflowObject& object) {
    ref.output_heads = object.output_heads;
    ref.last_execution_id = object.last_execution_id;
    ref.execution_ids = object.execution_ids;
}

template <typename PipelineObject>
ContentAnalysisPipelineObjectRuntimeRef make_pipeline_object_runtime_ref(
    const PipelineObject& object) {
    ContentAnalysisPipelineObjectRuntimeRef ref;
    populate_pipeline_object_runtime_ref(ref, object);
    populate_pipeline_object_identity(ref, object);
    populate_pipeline_object_linkage(ref, object);
    ref.archived_versions = object.archived_versions;
    return ref;
}

template <typename RevisionRecord>
std::optional<ContentAnalysisPipelineObjectRuntimeRef> find_pipeline_revision_runtime_ref(
    const std::optional<RevisionRecord>& revision) {
    if (!revision.has_value()) {
        return std::nullopt;
    }

    ContentAnalysisPipelineObjectRuntimeRef ref;
    populate_pipeline_object_runtime_ref(ref, *revision);
    populate_pipeline_object_identity(ref, *revision);
    ref.revision_id = revision->revision_id;
    ref.recorded_at_us = revision->recorded_at_us;
    ref.actor = revision->actor;
    ref.summary = revision->summary;
    return ref;
}

ContentAnalysisPipelineRuntimeRefs resolve_pipeline_runtime_refs(
    const ContentRuntimeSystem& runtime,
    const RuntimeExecutionObject& execution) {
    ContentAnalysisPipelineRuntimeRefs refs;
    refs.model_id = execution.model_id;
    refs.workflow_id = execution.workflow_id;
    refs.model_version_id = execution.model_version_id;
    refs.workflow_version_id = execution.workflow_version_id;

    if (auto model = runtime.find_model(execution.model_id); model.has_value()) {
        refs.model = make_pipeline_object_runtime_ref(*model);
    }
    if (auto workflow = runtime.find_workflow(execution.workflow_id); workflow.has_value()) {
        refs.workflow = make_pipeline_object_runtime_ref(*workflow);
    }
    if (auto model_revision =
            find_pipeline_revision_runtime_ref(
                runtime.find_model_revision(execution.model_id,
                                            execution.model_version_id));
        model_revision.has_value()) {
        refs.model_revision = *model_revision;
    }
    if (auto workflow_revision =
            find_pipeline_revision_runtime_ref(
                runtime.find_workflow_revision(execution.workflow_id,
                                               execution.workflow_version_id));
        workflow_revision.has_value()) {
        refs.workflow_revision = *workflow_revision;
    }

    return refs;
}

std::unordered_map<std::string, ContentAnalysisTensorRuntimeRef> collect_named_tensor_runtime_refs(
    const RuntimeWorkspace& workspace,
    const RuntimeExecutionObject& execution,
    const std::unordered_map<std::string, RuntimeTensorId>& named_tensor_ids) {
    std::unordered_map<std::string, ContentAnalysisTensorRuntimeRef> runtime_refs;
    runtime_refs.reserve(named_tensor_ids.size());
    for (const auto& [name, tensor_id] : named_tensor_ids) {
        runtime_refs.insert_or_assign(
            name,
            resolve_tensor_runtime_ref(workspace, execution, tensor_id));
    }
    return runtime_refs;
}

std::unordered_map<std::string, RuntimeTensorId> collect_output_heads(
    const RuntimeExecutionObject& execution) {
    return execution.output_heads;
}

} // namespace

ModelPtr create_heuristic_content_understanding_model() {
    return std::make_shared<HeuristicContentUnderstandingModel>();
}

ContentUnderstandingSystem::ContentUnderstandingSystem(ContentRuntimeSystem& runtime)
    : runtime_(runtime) {}

std::string_view ContentUnderstandingSystem::default_runtime_name() {
    return kRuntimeName;
}

std::string_view ContentUnderstandingSystem::default_workflow_name() {
    return kWorkflowName;
}

void ContentUnderstandingSystem::sync_pipeline_ids_locked() {
    model_id_ = {};
    workflow_id_ = {};

    if (const auto model = runtime_.find_model(kRuntimeName); model.has_value()) {
        model_id_ = model->id;
    }
    if (const auto workflow = runtime_.find_workflow(kWorkflowName); workflow.has_value()) {
        workflow_id_ = workflow->id;
    }
}

Result<void> ContentUnderstandingSystem::reattach_default_model_if_needed(std::string_view actor) {
    const auto existing_model = runtime_.find_model(kRuntimeName);
    if (!existing_model.has_value() ||
        runtime_.runtime().has_live_model(existing_model->id)) {
        return {};
    }

    return runtime_.reattach_model(kRuntimeName,
                                   create_heuristic_content_understanding_model(),
                                   nullptr,
                                   actor.empty() ? "hola.ai" : std::string(actor),
                                   "Reattach archived heuristic content understanding model");
}

Result<ContentAnalysisPipelineIds> ContentUnderstandingSystem::ensure_pipeline(
    const node::ObjectLifecycleRoute& route,
    const std::vector<RuntimeBridgeRef>& bridges,
    const std::unordered_map<std::string, std::string>& metadata) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto effective_bridges = merge_runtime_bridges(route, bridges);
    const auto input_contracts = content_understanding_input_contracts();
    const auto output_contracts = content_understanding_output_contracts();

    auto existing_model = runtime_.find_model(kRuntimeName);
    if (existing_model.has_value()) {
        const auto effective_route = route.inherit_missing(existing_model->route);
        const auto refreshed_bridges =
            merge_runtime_bridges(existing_model->bridges, effective_bridges);
        const bool needs_route_refresh =
            !same_route(existing_model->route, effective_route) ||
            !same_bridge_set(existing_model->bridges, refreshed_bridges);
        const bool needs_live_reattach =
            !runtime_.runtime().has_live_model(existing_model->id);
        if (needs_route_refresh || needs_live_reattach) {
            RuntimeModelRegistration refresh;
            refresh.runtime_name = std::string(kRuntimeName);
            refresh.display_name = existing_model->display_name.empty()
                ? "Heuristic Content Understanding"
                : existing_model->display_name;
            refresh.route = effective_route;
            refresh.bridges = refreshed_bridges;
            refresh.approval_state = existing_model->lifecycle.approval_state;
            refresh.delivery_state = existing_model->lifecycle.delivery_state;
            refresh.actor = "hola.ai";
            if (needs_route_refresh && needs_live_reattach) {
                refresh.summary =
                    "Refresh content understanding model route bridges and reattach live model";
            } else if (needs_live_reattach) {
                refresh.summary = "Reattach content understanding live model";
            } else {
                refresh.summary = "Refresh content understanding model route bridges";
            }
            refresh.metadata = existing_model->metadata;
            refresh.metadata.insert_or_assign("ai.subsystem", "content_understanding");
            refresh.metadata.insert_or_assign("ai.pipeline", "heuristic");
            auto refreshed = runtime_.register_model(
                refresh,
                create_heuristic_content_understanding_model());
            if (!refreshed.ok()) {
                return refreshed.error();
            }
            model_id_ = refreshed.value();
        } else {
            model_id_ = existing_model->id;
        }
    } else {
        RuntimeModelRegistration registration;
        registration.runtime_name = std::string(kRuntimeName);
        registration.display_name = "Heuristic Content Understanding";
        registration.route = route;
        registration.bridges = effective_bridges;
        registration.actor = "hola.ai";
        registration.summary = "Create content understanding model";
        registration.metadata = metadata;
        registration.metadata.insert_or_assign("ai.subsystem", "content_understanding");
        registration.metadata.insert_or_assign("ai.pipeline", "heuristic");
        auto model_id =
            runtime_.register_model(registration, create_heuristic_content_understanding_model());
        if (!model_id.ok()) {
            return model_id.error();
        }
        model_id_ = model_id.value();
    }

    auto existing_workflow = runtime_.find_workflow(kWorkflowName);
    if (existing_workflow.has_value()) {
        workflow_id_ = existing_workflow->id;
        const auto effective_route = route.inherit_missing(existing_workflow->route);
        const auto refreshed_bridges =
            merge_runtime_bridges(existing_workflow->bridges, effective_bridges);
        const bool needs_rebind = existing_workflow->model_id != model_id_;
        const bool needs_route_refresh =
            !same_route(existing_workflow->route, effective_route) ||
            !same_bridge_set(existing_workflow->bridges, refreshed_bridges);
        const bool needs_contract_refresh =
            !same_tensor_contracts(existing_workflow->input_contracts, input_contracts) ||
            !same_tensor_contracts(existing_workflow->output_contracts, output_contracts);
        if (needs_rebind || needs_route_refresh || needs_contract_refresh) {
            RuntimeWorkflowCreateInfo revision;
            revision.name = existing_workflow->name.empty()
                ? std::string(kWorkflowName)
                : existing_workflow->name;
            revision.description = existing_workflow->description.empty()
                ? "Heuristic content understanding workflow"
                : existing_workflow->description;
            revision.model_id = model_id_;
            revision.route = effective_route;
            revision.bridges = refreshed_bridges;
            revision.input_contracts = input_contracts;
            revision.output_contracts = output_contracts;
            revision.approval_state = existing_workflow->lifecycle.approval_state;
            revision.delivery_state = existing_workflow->lifecycle.delivery_state;
            revision.actor = "hola.ai";
            if (needs_rebind) {
                revision.summary = "Rebind content understanding workflow";
            } else if (needs_route_refresh && needs_contract_refresh) {
                revision.summary =
                    "Refresh content understanding workflow route bridges and tensor contracts";
            } else if (needs_contract_refresh) {
                revision.summary = "Refresh content understanding workflow tensor contracts";
            } else {
                revision.summary = "Refresh content understanding workflow route bridges";
            }
            revision.metadata = existing_workflow->metadata;
            revision.metadata.insert_or_assign("ai.subsystem", "content_understanding");
            revision.metadata.insert_or_assign("ai.tensor_contract", "content_understanding.v1");
            auto revised = runtime_.revise_workflow(workflow_id_, revision);
            if (!revised.ok()) {
                return revised.error();
            }
        }
    } else {
        RuntimeWorkflowCreateInfo create_info;
        create_info.name = std::string(kWorkflowName);
        create_info.description = "Heuristic content understanding workflow";
        create_info.model_id = model_id_;
        create_info.route = route;
        create_info.bridges = effective_bridges;
        create_info.input_contracts = input_contracts;
        create_info.output_contracts = output_contracts;
        create_info.actor = "hola.ai";
        create_info.summary = "Create content understanding workflow";
        create_info.metadata = metadata;
        create_info.metadata.insert_or_assign("ai.subsystem", "content_understanding");
        create_info.metadata.insert_or_assign("ai.pipeline", "heuristic");
        create_info.metadata.insert_or_assign("ai.tensor_contract", "content_understanding.v1");
        auto workflow_id = runtime_.create_workflow(create_info);
        if (!workflow_id.ok()) {
            return workflow_id.error();
        }
        workflow_id_ = workflow_id.value();
    }

    return ContentAnalysisPipelineIds{model_id_, workflow_id_};
}

Result<ContentAnalysisPipelineIds> ContentUnderstandingSystem::resume_from_archive(
    const node::ObjectLifecycleRoute& route,
    const std::vector<RuntimeBridgeRef>& bridges,
    const std::unordered_map<std::string, std::string>& metadata,
    std::string actor,
    std::string summary) {
    if (actor.empty()) {
        actor = "hola.ai";
    }

    HOLA_TRY(reattach_default_model_if_needed(actor));

    auto pipeline = ensure_pipeline(route, bridges, metadata);
    if (!pipeline.ok()) {
        return pipeline.error();
    }

    HOLA_TRY(resume_background_tasks(std::move(actor), std::move(summary)));
    return pipeline.value();
}

Result<void> ContentUnderstandingSystem::save_archive(
    const RuntimeWorkspaceArchivePaths& paths) const {
    return runtime_.save_archive(paths);
}

Result<void> ContentUnderstandingSystem::load_archive(
    const RuntimeWorkspaceArchivePaths& paths) {
    HOLA_TRY(runtime_.load_archive(paths));
    std::lock_guard<std::mutex> lock(mutex_);
    sync_pipeline_ids_locked();
    return {};
}

Result<ContentAnalysisRecord> ContentUnderstandingSystem::analyze_image(
    const img::Image& image,
    const ContentAnalysisOptions& options,
    CancelTokenPtr cancel) {
    HOLA_TRY(validate_cancel(cancel));

    const auto metadata = build_analysis_metadata(options);
    auto pipeline = ensure_pipeline(options.route, options.bridges, metadata);
    if (!pipeline.ok()) {
        return pipeline.error();
    }

    auto request = prepare_analysis_request(runtime_, pipeline.value(), image, options);
    if (!request.ok()) {
        return request.error();
    }

    HOLA_TRY(validate_cancel(cancel));

    auto execution_id = runtime_.run_workflow(request.value(), std::move(cancel));
    if (!execution_id.ok()) {
        return execution_id.error();
    }

    return decode_execution(execution_id.value());
}

Result<RuntimeBackgroundTaskId> ContentUnderstandingSystem::enqueue_background_analysis(
    const img::Image& image,
    const ContentAnalysisOptions& options) {
    const auto metadata = build_analysis_metadata(options);
    auto pipeline = ensure_pipeline(options.route, options.bridges, metadata);
    if (!pipeline.ok()) {
        return pipeline.error();
    }

    auto request = prepare_analysis_request(runtime_, pipeline.value(), image, options);
    if (!request.ok()) {
        return request.error();
    }

    return runtime_.enqueue_background_run(request.value());
}

Result<void> ContentUnderstandingSystem::resume_background_tasks(std::string actor,
                                                                 std::string summary) {
    if (actor.empty()) {
        actor = "hola.ai";
    }
    if (summary.empty()) {
        summary = "Resume queued background content analysis";
    }
    return runtime_.resume_background_tasks(std::move(actor), std::move(summary));
}

Result<RuntimeBackgroundTaskRuntimeRef> ContentUnderstandingSystem::describe_background_task(
    RuntimeBackgroundTaskId id) const {
    return runtime_.describe_background_task(id);
}

Result<ContentAnalysisBackgroundTaskRecord> ContentUnderstandingSystem::decode_background_task(
    RuntimeBackgroundTaskId id) const {
    auto task = runtime_.describe_background_task_production(id);
    if (!task.ok()) {
        return task.error();
    }
    const auto& runtime_record = task.value();

    ContentAnalysisBackgroundTaskRecord record;
    record.workspace_id = runtime_record.workspace_id;
    record.project_id = runtime_record.project_id;
    record.project_name = runtime_record.project_name;
    record.governance = runtime_record.governance;
    record.workspace_diagnostics = runtime_record.workspace_diagnostics;
    record.task = runtime_record.task;
    record.pending_requests.reserve(runtime_record.pending_requests.size());
    for (const auto& pending_runtime_record : runtime_record.pending_requests) {
        auto pending = decode_pending_execution_record(pending_runtime_record);
        if (!pending.ok()) {
            return pending.error();
        }
        record.pending_requests.push_back(std::move(pending.value()));
    }
    record.audits = runtime_record.audits;
    record.lineage_edges = runtime_record.lineage_edges;

    switch (record.task.kind) {
    case RuntimeBackgroundTaskKind::WorkflowSubmission: {
        if (runtime_record.linked_execution_status_code != StatusCode::Ok) {
            record.analysis_status_code = runtime_record.linked_execution_status_code;
            record.analysis_error_message = runtime_record.linked_execution_error_message;
            break;
        }

        auto analysis = decode_execution(record.task.execution_id);
        if (!analysis.ok()) {
            record.analysis_status_code = analysis.error().code();
            record.analysis_error_message =
                (analysis.error().code() == StatusCode::NotFound &&
                 !record.task.pending_requests.empty())
                ? "Background workflow execution is queued and not materialized yet"
                : analysis.error().message();
        } else {
            record.analysis = std::move(analysis.value());
        }
        break;
    }
    case RuntimeBackgroundTaskKind::BatchSubmission: {
        if (runtime_record.linked_batch_status_code != StatusCode::Ok) {
            record.batch_status_code = runtime_record.linked_batch_status_code;
            record.batch_error_message = runtime_record.linked_batch_error_message;
            break;
        }

        if (!runtime_record.batch.has_value()) {
            record.batch_status_code = StatusCode::FailedPrecondition;
            record.batch_error_message =
                "Background batch task did not surface a batch production record";
            break;
        }

        auto batch = decode_batch_record(*runtime_record.batch);
        if (!batch.ok()) {
            record.batch_status_code = batch.error().code();
            record.batch_error_message = batch.error().message();
        } else {
            record.batch = std::move(batch.value());
        }
        break;
    }
    }

    return record;
}

Result<void> ContentUnderstandingSystem::process_background_queue(CancelTokenPtr cancel) {
    return runtime_.process_background_queue(std::move(cancel));
}

Result<RuntimeBackgroundTaskId> ContentUnderstandingSystem::enqueue_background_batch(
    const ContentAnalysisBatchRequest& request) {
    auto batch = build_batch_submit_info(*this, runtime_, request);
    if (!batch.ok()) {
        return batch.error();
    }

    return runtime_.enqueue_background_batch(batch.value());
}

Result<RuntimeBatchRecordId> ContentUnderstandingSystem::submit_batch(
    const ContentAnalysisBatchRequest& request,
    CancelTokenPtr cancel) {
    HOLA_TRY(validate_cancel(cancel));

    auto batch = build_batch_submit_info(*this, runtime_, request);
    if (!batch.ok()) {
        return batch.error();
    }

    HOLA_TRY(validate_cancel(cancel));
    return runtime_.submit_batch(batch.value(), std::move(cancel));
}

Result<RuntimeBatchRuntimeRef> ContentUnderstandingSystem::describe_batch(
    RuntimeBatchRecordId id) const {
    auto batch = runtime_.describe_batch(id);
    if (!batch.ok()) {
        return batch.error();
    }
    return batch.value().batch;
}

Result<RuntimeBatchHandoff> ContentUnderstandingSystem::create_batch_handoff(
    const ContentAnalysisBatchRequest& request) {
    auto batch = build_batch_submit_info(*this, runtime_, request);
    if (!batch.ok()) {
        return batch.error();
    }
    return runtime_.create_batch_handoff(batch.value());
}

Result<RuntimeBatchRecordId> ContentUnderstandingSystem::submit_batch_handoff(
    const RuntimeBatchHandoff& handoff,
    CancelTokenPtr cancel) {
    return runtime_.submit_batch_handoff(handoff, std::move(cancel));
}

Result<void> ContentUnderstandingSystem::wait_batch(RuntimeBatchRecordId id) {
    return runtime_.wait_batch(id);
}

Result<ContentAnalysisBatchRecord> ContentUnderstandingSystem::decode_batch_record(
    const RuntimeBatchProductionRecord& runtime_record) const {
    ContentAnalysisBatchRecord record;
    record.workspace_id = runtime_record.workspace_id;
    record.project_id = runtime_record.project_id;
    record.project_name = runtime_record.project_name;
    record.governance = runtime_record.governance;
    record.workspace_diagnostics = runtime_record.workspace_diagnostics;
    record.batch = runtime_record.batch;
    record.background_tasks = runtime_record.background_tasks;
    record.audits = runtime_record.audits;
    record.items.reserve(record.batch.items.size());

    for (const auto& runtime_item : record.batch.items) {
        ContentAnalysisBatchItemRecord item;
        item.runtime = runtime_item;

        if (runtime_item.execution_id.is_nil()) {
            item.analysis_status_code = runtime_item.status_code == StatusCode::Ok
                ? StatusCode::FailedPrecondition
                : runtime_item.status_code;
            item.analysis_error_message =
                runtime_item.pending.has_value()
                ? "Batch item execution is queued and not materialized yet"
                : (runtime_item.error_message.empty()
                    ? "Batch item execution has not been materialized"
                    : runtime_item.error_message);
        } else {
            auto analysis = decode_execution(runtime_item.execution_id);
            if (!analysis.ok()) {
                item.analysis_status_code = analysis.error().code();
                item.analysis_error_message =
                    (analysis.error().code() == StatusCode::NotFound &&
                     runtime_item.pending.has_value())
                    ? "Batch item execution is queued and not materialized yet"
                    : analysis.error().message();
            } else {
                item.analysis = std::move(analysis.value());
            }
        }

        record.items.push_back(std::move(item));
    }

    return record;
}

Result<ContentAnalysisBatchRecord> ContentUnderstandingSystem::decode_batch(
    RuntimeBatchRecordId id) const {
    auto batch = runtime_.describe_batch(id);
    if (!batch.ok()) {
        return batch.error();
    }

    return decode_batch_record(batch.value());
}

Result<RuntimePendingExecutionRuntimeRef> ContentUnderstandingSystem::describe_pending_execution(
    RuntimeExecutionObjectId execution_id) const {
    return runtime_.describe_pending_execution(execution_id);
}

Result<ContentAnalysisPendingExecutionRecord>
ContentUnderstandingSystem::decode_pending_execution_record(
    const RuntimePendingExecutionProductionRecord& runtime_record) const {
    ContentAnalysisPendingExecutionRecord record;
    record.workspace_id = runtime_record.workspace_id;
    record.project_id = runtime_record.project_id;
    record.project_name = runtime_record.project_name;
    record.governance = runtime_record.governance;
    record.workspace_diagnostics = runtime_record.workspace_diagnostics;
    record.pending = runtime_record.pending;
    record.background_tasks = runtime_record.background_tasks;
    record.audits = runtime_record.audits;

    if (runtime_record.linked_batch_status_code != StatusCode::Ok) {
        record.batch_status_code = runtime_record.linked_batch_status_code;
        record.batch_error_message = runtime_record.linked_batch_error_message;
        return record;
    }

    if (!runtime_record.batch.has_value()) {
        if (!record.pending.batch_id.is_nil()) {
            record.batch_status_code = StatusCode::FailedPrecondition;
            record.batch_error_message =
                "Pending execution references a batch but no batch production record was surfaced";
        }
        return record;
    }

    auto batch = decode_batch_record(*runtime_record.batch);
    if (!batch.ok()) {
        record.batch_status_code = batch.error().code();
        record.batch_error_message = batch.error().message();
    } else {
        record.batch = std::move(batch.value());
    }

    return record;
}

Result<ContentAnalysisPendingExecutionRecord> ContentUnderstandingSystem::decode_pending_execution(
    RuntimeExecutionObjectId execution_id) const {
    auto pending = runtime_.describe_pending_execution_production(execution_id);
    if (!pending.ok()) {
        return pending.error();
    }
    return decode_pending_execution_record(pending.value());
}

Result<ContentAnalysisRecord> ContentUnderstandingSystem::decode_execution(
    RuntimeExecutionObjectId execution_id) const {
    auto execution = runtime_.find_execution(execution_id);
    if (!execution.has_value()) {
        return Status::not_found(
            "Content analysis execution was not found: " + execution_id.to_string(),
            kDomain);
    }

    if (execution->state == RuntimeExecutionState::Cancelled) {
        return Status::cancelled(
            execution->error_message.empty()
                ? "Content analysis execution was cancelled"
                : execution->error_message,
            kDomain);
    }
    if (execution->state == RuntimeExecutionState::Failed) {
        const StatusCode code =
            execution->status_code == StatusCode::Ok ? StatusCode::Internal : execution->status_code;
        return Status(
            code,
            execution->error_message.empty()
                ? "Content analysis execution failed"
                : execution->error_message,
            kDomain);
    }
    if (execution->state != RuntimeExecutionState::Completed) {
        return Status::failed_precondition(
            "Content analysis execution is not complete",
            kDomain);
    }

    const RuntimeWorkspace& workspace = runtime_.workspace();
    auto production = runtime_.describe_execution(execution_id);
    if (!production.ok()) {
        return production.error();
    }
    const auto& execution_production = production.value();
    const auto& execution_runtime = execution_production.execution;

    auto metrics_tensor = require_output_tensor(workspace, *execution, kMetricsOutputName);
    if (!metrics_tensor.ok()) {
        return metrics_tensor.error();
    }
    auto scene_tags_tensor = require_output_tensor(workspace, *execution, kSceneTagsOutputName);
    if (!scene_tags_tensor.ok()) {
        return scene_tags_tensor.error();
    }
    auto object_tags_tensor = require_output_tensor(workspace, *execution, kObjectTagsOutputName);
    if (!object_tags_tensor.ok()) {
        return object_tags_tensor.error();
    }
    auto mood_tags_tensor = require_output_tensor(workspace, *execution, kMoodTagsOutputName);
    if (!mood_tags_tensor.ok()) {
        return mood_tags_tensor.error();
    }
    auto dominant_colors_tensor =
        require_output_tensor(workspace, *execution, kDominantColorsOutputName);
    if (!dominant_colors_tensor.ok()) {
        return dominant_colors_tensor.error();
    }
    auto faces_tensor = require_output_tensor(workspace, *execution, kFacesOutputName);
    if (!faces_tensor.ok()) {
        return faces_tensor.error();
    }
    auto objects_tensor = require_output_tensor(workspace, *execution, kObjectsOutputName);
    if (!objects_tensor.ok()) {
        return objects_tensor.error();
    }
    auto text_regions_tensor = require_output_tensor(workspace, *execution, kTextRegionsOutputName);
    if (!text_regions_tensor.ok()) {
        return text_regions_tensor.error();
    }

    auto metrics = decode_metrics_tensor(metrics_tensor.value());
    if (!metrics.ok()) {
        return metrics.error();
    }
    auto faces = decode_faces_tensor(faces_tensor.value());
    if (!faces.ok()) {
        return faces.error();
    }
    auto objects = decode_objects_tensor(objects_tensor.value());
    if (!objects.ok()) {
        return objects.error();
    }
    auto dominant_colors = decode_dominant_colors_tensor(dominant_colors_tensor.value());
    if (!dominant_colors.ok()) {
        return dominant_colors.error();
    }
    auto text_regions = decode_text_regions_tensor(text_regions_tensor.value());
    if (!text_regions.ok()) {
        return text_regions.error();
    }

    ContentAnalysisRecord record;
    record.tags = std::move(metrics.value().first);
    record.quality_score = metrics.value().second;
    decode_multi_hot_tensor(scene_tags_tensor.value(), kSceneTagVocabulary, record.tags.scene_tags);
    decode_multi_hot_tensor(object_tags_tensor.value(), kObjectTagVocabulary, record.tags.object_tags);
    decode_multi_hot_tensor(mood_tags_tensor.value(), kMoodTagVocabulary, record.tags.mood_tags);
    record.faces = std::move(faces.value());
    record.objects = std::move(objects.value());
    record.dominant_colors = std::move(dominant_colors.value());
    record.text_regions = std::move(text_regions.value());
    record.tags.has_faces = !record.faces.empty();
    record.tags.face_count = static_cast<i32>(record.faces.size());
    record.runtime.pipeline = resolve_pipeline_runtime_refs(runtime_, *execution);
    record.runtime.workspace_id = execution_production.workspace_id;
    record.runtime.project_id = execution_production.project_id;
    record.runtime.project_name = execution_production.project_name;
    record.runtime.governance = execution_production.governance;
    record.runtime.workspace_diagnostics = execution_production.workspace_diagnostics;
    record.runtime.input_bindings = execution_runtime.input_bindings;
    record.runtime.input_tensor_ids = execution_runtime.input_tensor_ids;
    record.runtime.inputs = collect_tensor_runtime_refs(execution_production.inputs);
    record.runtime.image_input =
        resolve_input_runtime_ref(workspace, *execution, kImageInputName);
    record.runtime.options_input =
        resolve_input_runtime_ref(workspace, *execution, kOptionsInputName);
    record.runtime.image_tensor_id = record.runtime.image_input.tensor_id;
    record.runtime.options_tensor_id = record.runtime.options_input.tensor_id;
    record.runtime.execution = execution_runtime;
    record.runtime.execution_id = execution_runtime.id;
    record.runtime.execution_version_id = execution_runtime.version_id;
    record.runtime.execution_version = execution_runtime.version;
    record.runtime.execution_archived_versions = execution_runtime.archived_versions;
    record.runtime.publish_outputs = execution_runtime.publish_outputs;
    record.runtime.workflow_name = execution_runtime.workflow_name;
    record.runtime.label = execution_runtime.label;
    record.runtime.actor = execution_runtime.actor;
    record.runtime.summary = execution_runtime.summary;
    record.runtime.lifecycle = execution_runtime.lifecycle;
    record.runtime.execution_state = execution_runtime.state;
    record.runtime.execution_status_code = execution_runtime.status_code;
    record.runtime.error_message = execution_runtime.error_message;
    record.runtime.diagnostics = execution_runtime.diagnostics;
    record.runtime.recovery_id = execution_runtime.recovery_id;
    record.runtime.audit_ids = execution_runtime.audit_ids;
    record.runtime.batch = execution_production.batch;
    record.runtime.recovery = execution_production.recovery;
    record.runtime.background_tasks = execution_production.background_tasks;
    record.runtime.audits = execution_production.audits;
    record.runtime.metadata = execution_runtime.metadata;
    record.runtime.created_at_us = execution_runtime.created_at_us;
    record.runtime.started_at_us = execution_runtime.started_at_us;
    record.runtime.finished_at_us = execution_runtime.finished_at_us;
    record.runtime.inference_time_ms = execution_runtime.inference_time_ms;
    record.runtime.route = execution_runtime.route;
    record.runtime.bridges = execution_runtime.bridges;
    if (auto workflow = workspace.find_workflow(execution->workflow_id); workflow.has_value()) {
        record.runtime.workflow_last_execution_id = workflow->last_execution_id;
        record.runtime.is_workflow_last_execution =
            workflow->last_execution_id == execution->id;
    }
    record.runtime.output_tensor_ids = execution_runtime.output_tensor_ids;
    record.runtime.outputs = collect_tensor_runtime_refs(execution_production.outputs);
    record.runtime.output_tensors = collect_output_tensor_ids(workspace, *execution);
    record.runtime.output_runtime_refs =
        collect_named_tensor_runtime_refs(workspace, *execution, record.runtime.output_tensors);
    record.runtime.output_heads = execution_runtime.output_heads;
    record.runtime.output_head_runtime_refs =
        collect_named_tensor_runtime_refs(workspace, *execution, record.runtime.output_heads);
    return record;
}

Result<Tensor> ContentUnderstandingSystem::encode_image_tensor(const img::Image& image) {
    if (image.width() <= 0 || image.height() <= 0) {
        return Status::invalid_argument("encode_image_tensor: empty image", kDomain);
    }

    auto tensor = ml::Tensor::create({1, image.height(), image.width(), 4}, ml::DataType::Float32);
    if (!tensor.ok()) {
        return tensor.error();
    }

    auto& encoded = tensor.value();
    f32* output = encoded.data_f32();
    const i32 bytes_per_pixel = image.format_info().bytes_per_pixel;

    for (i32 y = 0; y < image.height(); ++y) {
        const u8* row = image.row(y);
        for (i32 x = 0; x < image.width(); ++x) {
            f32 r = 0.0f;
            f32 g = 0.0f;
            f32 b = 0.0f;
            f32 a = 1.0f;
            img::unpack_pixel(row + static_cast<std::size_t>(x) * bytes_per_pixel,
                              image.format(),
                              r,
                              g,
                              b,
                              a);

            const i64 base =
                (static_cast<i64>(y) * static_cast<i64>(image.width()) + static_cast<i64>(x)) * 4;
            output[base + 0] = std::clamp(r, 0.0f, 1.0f);
            output[base + 1] = std::clamp(g, 0.0f, 1.0f);
            output[base + 2] = std::clamp(b, 0.0f, 1.0f);
            output[base + 3] = std::clamp(a, 0.0f, 1.0f);
        }
    }

    return encoded;
}

Result<Tensor> ContentUnderstandingSystem::encode_options_tensor(
    const ContentAnalysisOptions& options) {
    auto tensor = ml::Tensor::create({3}, ml::DataType::Float32);
    if (!tensor.ok()) {
        return tensor.error();
    }

    auto& encoded = tensor.value();
    encoded.set_flat(0, std::clamp(options.face_confidence, 0.0f, 1.0f));
    encoded.set_flat(1, std::clamp(options.object_confidence, 0.0f, 1.0f));
    encoded.set_flat(
        2,
        static_cast<f32>(std::clamp(options.dominant_color_count, 1, 5)));
    return encoded;
}

} // namespace hola::ai
