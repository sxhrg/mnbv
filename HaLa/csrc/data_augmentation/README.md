# HaLa Data Augmentation Library

A comprehensive C++ library for data augmentation and preprocessing, supporting images, text, and audio data.

## Features

### Image Augmentation
- **Geometric Transformations**: Rotation, flipping, cropping, scaling, affine, perspective
- **Color Transformations**: Brightness, contrast, saturation, hue, color jitter
- **Noise and Blur**: Gaussian noise, salt-pepper noise, Gaussian blur, motion blur
- **Advanced Augmentations**: Cutout, CutMix, Mixup, GridMask, RandomErasing
- **AutoAugment**: AutoAugment, RandAugment, TrivialAugment

### Text Augmentation
- Synonym replacement
- Random insertion/deletion/swap
- Back translation support
- EDA (Easy Data Augmentation)
- Context-aware augmentation

### Audio Augmentation
- Time stretching
- Pitch shifting
- Noise addition
- Time masking (SpecAugment)
- Frequency masking
- Volume adjustment
- Reverb effects

### Data Preprocessing
- **Normalization**: Z-score, Min-Max, Robust scaling
- **Data Cleaning**: Outlier removal, missing value imputation
- **Feature Engineering**: Polynomial features, binning/discretization
- **Sampling**: Random, stratified, weighted sampling
- **Imbalanced Data**: Oversampling, undersampling, SMOTE

### Batch Processing
- Batch generator with shuffling
- Data loader with augmentation pipeline
- Parallel data loading
- Train/test/validation splitting
- K-fold cross-validation

## Architecture

```
data_augmentation/
├── augmentation_base.hpp           # Base classes and data structures
├── image_augmentation.hpp          # Basic image augmentations
├── image_augmentation_advanced.hpp # Advanced image augmentations
├── text_augmentation.hpp           # Text augmentation methods
├── audio_augmentation.hpp          # Audio augmentation methods
├── auto_augment.hpp                # AutoAugment policies
├── preprocessing.hpp               # Data preprocessing utilities
├── sampling.hpp                    # Sampling strategies
├── batch_processing.hpp            # Batch generation and data loading
├── data_augmentation.hpp           # Main header with convenience functions
└── examples/                       # Usage examples
```

## Usage

### Basic Image Augmentation

```cpp
#include "data_augmentation.hpp"

using namespace hala::data_augmentation;

// Create an image
ImageData img(224, 224, 3);

// Apply single augmentation
RandomRotation rotation(-30.0f, 30.0f);
auto rotated = rotation.apply(img);

// Create augmentation pipeline
auto pipeline = create_basic_image_training_pipeline();
auto augmented = pipeline->apply(img);
```

### Text Augmentation

```cpp
TextData text("The quick brown fox jumps over the lazy dog");

// Create synonym dictionary
std::map<std::string, std::vector<std::string>> synonyms = {
    {"quick", {"fast", "rapid"}},
    {"lazy", {"idle", "sluggish"}}
};

// Apply EDA
std::vector<std::string> word_pool = {"very", "really"};
EDA eda(0.1f, synonyms, word_pool);
auto augmented = eda.apply(text);
```

### Audio Augmentation

```cpp
AudioData audio(16000, 1);  // 16kHz, mono
// ... fill audio samples ...

// Create pipeline
auto pipeline = create_basic_audio_training_pipeline();
auto augmented = pipeline->apply(audio);
```

### Data Loading with Augmentation

```cpp
std::vector<ImageData> images;
std::vector<int> labels;
// ... load your data ...

// Create data loader with augmentation
auto aug_pipeline = create_advanced_image_training_pipeline();
DataLoader<ImageData, int> loader(images, labels, 32, true, aug_pipeline);

// Training loop
while (loader.has_next()) {
    auto [batch_data, batch_labels] = loader.next_batch();
    // ... train your model ...
}
```

### Preprocessing Pipeline

```cpp
std::vector<float> data = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};

// Normalize
ZScoreNormalization<float> normalizer;
normalizer.fit(data);
auto normalized = normalizer.transform(data);

// Handle imbalanced data with SMOTE
SMOTE smote(5);
auto [balanced_data, balanced_labels] = smote.oversample(data, labels);
```

## Building

### As a standalone library

```bash
mkdir build && cd build
cmake .. -DBUILD_DATA_AUGMENTATION_EXAMPLES=ON
cmake --build .
```

### As part of HaLa project

The library is automatically included when building the HaLa project.

## Examples

Build and run the examples:

```bash
cd build
./examples/image_example
./examples/text_example
./examples/audio_example
./examples/preprocessing_example
./examples/dataloader_example
./examples/sampling_example
```

## Design Principles

1. **Header-only**: Easy integration, no linking required
2. **Template-based**: Generic and reusable for different data types
3. **Composable**: Build complex pipelines from simple operations
4. **Efficient**: Optimized C++ implementation
5. **Extensible**: Easy to add custom augmentations

## Preset Pipelines

The library provides several preset pipelines for common use cases:

- `create_basic_image_training_pipeline()`: Basic image augmentation
- `create_advanced_image_training_pipeline()`: Advanced with Cutout and RandomErasing
- `create_autoaugment_pipeline()`: AutoAugment policy
- `create_randaugment_pipeline(n_ops, magnitude)`: RandAugment
- `create_basic_text_training_pipeline()`: Basic text augmentation
- `create_eda_pipeline()`: EDA text augmentation
- `create_basic_audio_training_pipeline()`: Basic audio augmentation
- `create_specaugment_pipeline()`: SpecAugment for audio

## Performance Considerations

- All augmentations are applied on-the-fly during data loading
- Use parallel data loader for better throughput
- Adjust augmentation probabilities based on your needs
- Consider caching preprocessed data for faster training

## Integration with HaLa

This library integrates seamlessly with other HaLa components:

- Use with HaLa's neural network training loops
- Compatible with HaLa's tensor operations
- Works with HaLa's distributed training framework

## Version

Current version: 1.0.0

## License

Part of the HaLa project.
