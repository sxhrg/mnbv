#pragma once

// Main header file for data augmentation library

#include "augmentation_base.hpp"
#include "image_augmentation.hpp"
#include "image_augmentation_advanced.hpp"
#include "text_augmentation.hpp"
#include "audio_augmentation.hpp"
#include "auto_augment.hpp"
#include "preprocessing.hpp"
#include "sampling.hpp"
#include "batch_processing.hpp"

namespace hala {
namespace data_augmentation {

// Version information
constexpr int VERSION_MAJOR = 1;
constexpr int VERSION_MINOR = 0;
constexpr int VERSION_PATCH = 0;

// Convenience function to create image augmentation pipeline
inline std::shared_ptr<AugmentationPipeline<ImageData>> create_image_pipeline() {
    return std::make_shared<AugmentationPipeline<ImageData>>();
}

// Convenience function to create text augmentation pipeline
inline std::shared_ptr<AugmentationPipeline<TextData>> create_text_pipeline() {
    return std::make_shared<AugmentationPipeline<TextData>>();
}

// Convenience function to create audio augmentation pipeline
inline std::shared_ptr<AugmentationPipeline<AudioData>> create_audio_pipeline() {
    return std::make_shared<AugmentationPipeline<AudioData>>();
}

// Preset pipelines for common use cases

// Basic image augmentation for training
inline std::shared_ptr<AugmentationPipeline<ImageData>> create_basic_image_training_pipeline() {
    auto pipeline = create_image_pipeline();

    pipeline->add(std::make_shared<RandomHorizontalFlip>(), 0.5f);
    pipeline->add(std::make_shared<RandomRotation>(-15.0f, 15.0f), 0.3f);
    pipeline->add(std::make_shared<ColorJitter>(0.2f, 0.2f, 0.2f, 0.1f), 0.5f);
    pipeline->add(std::make_shared<RandomBrightness>(-0.2f, 0.2f), 0.3f);

    return pipeline;
}

// Advanced image augmentation with cutout
inline std::shared_ptr<AugmentationPipeline<ImageData>> create_advanced_image_training_pipeline() {
    auto pipeline = create_image_pipeline();

    pipeline->add(std::make_shared<RandomHorizontalFlip>(), 0.5f);
    pipeline->add(std::make_shared<RandomRotation>(-20.0f, 20.0f), 0.4f);
    pipeline->add(std::make_shared<ColorJitter>(0.3f, 0.3f, 0.3f, 0.15f), 0.6f);
    pipeline->add(std::make_shared<GaussianBlur>(5, 1.0f), 0.2f);
    pipeline->add(std::make_shared<Cutout>(1, 16), 0.3f);
    pipeline->add(std::make_shared<RandomErasing>(0.5f, 0.02f, 0.4f, 0.3f, 3.3f), 0.3f);

    return pipeline;
}

// AutoAugment pipeline
inline std::shared_ptr<AugmentationPipeline<ImageData>> create_autoaugment_pipeline() {
    auto pipeline = create_image_pipeline();
    pipeline->add(std::make_shared<AutoAugment>(), 1.0f);
    return pipeline;
}

// RandAugment pipeline
inline std::shared_ptr<AugmentationPipeline<ImageData>> create_randaugment_pipeline(int n_ops = 2, int magnitude = 9) {
    auto pipeline = create_image_pipeline();
    pipeline->add(std::make_shared<RandAugment>(n_ops, magnitude), 1.0f);
    return pipeline;
}

// Basic text augmentation
inline std::shared_ptr<AugmentationPipeline<TextData>> create_basic_text_training_pipeline(
    const std::map<std::string, std::vector<std::string>>& synonym_dict,
    const std::vector<std::string>& word_pool) {

    auto pipeline = create_text_pipeline();

    pipeline->add(std::make_shared<SynonymReplacement>(2, synonym_dict), 0.3f);
    pipeline->add(std::make_shared<RandomInsertion>(1, word_pool), 0.2f);
    pipeline->add(std::make_shared<RandomSwap>(1), 0.2f);
    pipeline->add(std::make_shared<RandomDeletion>(0.1f), 0.2f);

    return pipeline;
}

// EDA text augmentation
inline std::shared_ptr<AugmentationPipeline<TextData>> create_eda_pipeline(
    const std::map<std::string, std::vector<std::string>>& synonym_dict,
    const std::vector<std::string>& word_pool,
    float alpha = 0.1f) {

    auto pipeline = create_text_pipeline();
    pipeline->add(std::make_shared<EDA>(alpha, synonym_dict, word_pool), 1.0f);
    return pipeline;
}

// Basic audio augmentation
inline std::shared_ptr<AugmentationPipeline<AudioData>> create_basic_audio_training_pipeline() {
    auto pipeline = create_audio_pipeline();

    pipeline->add(std::make_shared<TimeStretch>(0.8f, 1.2f), 0.3f);
    pipeline->add(std::make_shared<PitchShift>(-2.0f, 2.0f), 0.3f);
    pipeline->add(std::make_shared<AddNoise>(10.0f, 30.0f), 0.4f);
    pipeline->add(std::make_shared<VolumeAdjustment>(-6.0f, 6.0f), 0.3f);

    return pipeline;
}

// SpecAugment for audio
inline std::shared_ptr<AugmentationPipeline<AudioData>> create_specaugment_pipeline() {
    auto pipeline = create_audio_pipeline();

    pipeline->add(std::make_shared<TimeMask>(100, 2), 0.8f);
    pipeline->add(std::make_shared<FrequencyMask>(27, 2), 0.8f);

    return pipeline;
}

} // namespace data_augmentation
} // namespace hala
