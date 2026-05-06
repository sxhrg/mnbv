#pragma once

#include <vector>
#include <memory>
#include <string>
#include <map>
#include <functional>

namespace hala {
namespace medical {

// 医学影像数据结构
struct MedicalImage {
    std::vector<float> data;
    std::vector<int> shape;  // [depth, height, width, channels]
    std::string modality;    // CT, MRI, X-ray, etc.
    std::map<std::string, float> metadata;
    float spacing[3];        // 体素间距
    float origin[3];         // 原点坐标
};

// 病灶检测结果
struct LesionDetection {
    std::vector<float> bbox;  // [x, y, z, w, h, d]
    float confidence;
    std::string type;
    std::map<std::string, float> features;
};

// 分割结果
struct SegmentationMask {
    std::vector<int> mask;
    std::vector<int> shape;
    std::vector<std::string> labels;
    std::map<int, float> class_probabilities;
};

// CT/MRI/X-ray分析器
class MedicalImageAnalyzer {
public:
    MedicalImageAnalyzer();
    ~MedicalImageAnalyzer();

    // 图像预处理
    MedicalImage preprocess(const MedicalImage& image);
    MedicalImage normalize(const MedicalImage& image);
    MedicalImage resample(const MedicalImage& image, const float* new_spacing);
    MedicalImage window_level(const MedicalImage& image, float window, float level);

    // 图像增强
    MedicalImage denoise(const MedicalImage& image);
    MedicalImage enhance_contrast(const MedicalImage& image);
    MedicalImage sharpen(const MedicalImage& image);

    // 特征提取
    std::vector<float> extract_radiomics_features(const MedicalImage& image);
    std::vector<float> extract_texture_features(const MedicalImage& image);
    std::vector<float> extract_shape_features(const SegmentationMask& mask);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 病灶检测器
class LesionDetector {
public:
    LesionDetector();
    ~LesionDetector();

    // 加载模型
    void load_model(const std::string& model_path);

    // 检测病灶
    std::vector<LesionDetection> detect(const MedicalImage& image);
    std::vector<LesionDetection> detect_nodules(const MedicalImage& ct_image);
    std::vector<LesionDetection> detect_tumors(const MedicalImage& mri_image);
    std::vector<LesionDetection> detect_fractures(const MedicalImage& xray_image);

    // 病灶分类
    std::string classify_lesion(const MedicalImage& image, const LesionDetection& lesion);
    float estimate_malignancy(const MedicalImage& image, const LesionDetection& lesion);

    // 非极大值抑制
    std::vector<LesionDetection> nms(const std::vector<LesionDetection>& detections, float iou_threshold);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 器官分割器
class OrganSegmenter {
public:
    OrganSegmenter();
    ~OrganSegmenter();

    // 加载模型
    void load_model(const std::string& model_path);

    // 器官分割
    SegmentationMask segment(const MedicalImage& image);
    SegmentationMask segment_multi_organ(const MedicalImage& ct_image);
    SegmentationMask segment_brain(const MedicalImage& mri_image);
    SegmentationMask segment_cardiac(const MedicalImage& ct_image);
    SegmentationMask segment_liver(const MedicalImage& ct_image);
    SegmentationMask segment_lung(const MedicalImage& ct_image);

    // 后处理
    SegmentationMask refine_segmentation(const SegmentationMask& mask);
    SegmentationMask remove_small_components(const SegmentationMask& mask, int min_size);
    SegmentationMask fill_holes(const SegmentationMask& mask);

    // 体积计算
    float calculate_volume(const SegmentationMask& mask, const float* spacing);
    std::map<std::string, float> calculate_organ_volumes(const SegmentationMask& mask, const float* spacing);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 病理图像分析器
class PathologyAnalyzer {
public:
    PathologyAnalyzer();
    ~PathologyAnalyzer();

    // 加载模型
    void load_model(const std::string& model_path);

    // 组织分类
    std::string classify_tissue(const MedicalImage& patch);
    std::map<std::string, float> classify_tissue_multi_class(const MedicalImage& patch);

    // 细胞检测
    std::vector<LesionDetection> detect_cells(const MedicalImage& image);
    std::vector<LesionDetection> detect_mitosis(const MedicalImage& image);

    // 肿瘤分级
    int grade_tumor(const MedicalImage& image);
    std::map<std::string, float> analyze_tumor_microenvironment(const MedicalImage& image);

    // 免疫组化分析
    float quantify_ihc_staining(const MedicalImage& image);
    std::map<std::string, float> analyze_biomarkers(const MedicalImage& image);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 影像配准器
class ImageRegistration {
public:
    ImageRegistration();
    ~ImageRegistration();

    // 刚性配准
    MedicalImage rigid_registration(const MedicalImage& fixed, const MedicalImage& moving);

    // 仿射配准
    MedicalImage affine_registration(const MedicalImage& fixed, const MedicalImage& moving);

    // 可变形配准
    MedicalImage deformable_registration(const MedicalImage& fixed, const MedicalImage& moving);

    // 多模态配准
    MedicalImage multimodal_registration(const MedicalImage& fixed, const MedicalImage& moving);

    // 获取变换矩阵
    std::vector<float> get_transform_matrix();
    std::vector<float> get_deformation_field();

    // 相似性度量
    float mutual_information(const MedicalImage& img1, const MedicalImage& img2);
    float normalized_cross_correlation(const MedicalImage& img1, const MedicalImage& img2);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 3D可视化
class MedicalImageVisualizer {
public:
    MedicalImageVisualizer();
    ~MedicalImageVisualizer();

    // 体绘制
    std::vector<uint8_t> volume_rendering(const MedicalImage& image);

    // 最大密度投影
    std::vector<uint8_t> maximum_intensity_projection(const MedicalImage& image);

    // 多平面重建
    std::vector<uint8_t> multiplanar_reconstruction(const MedicalImage& image, int axis, int slice);

    // 表面重建
    std::vector<float> surface_reconstruction(const SegmentationMask& mask);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace medical
} // namespace hala
