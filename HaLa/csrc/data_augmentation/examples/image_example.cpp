#include "../data_augmentation.hpp"
#include <iostream>
#include <iomanip>

using namespace hala::data_augmentation;

void print_image_info(const ImageData& img, const std::string& name) {
    std::cout << name << ": " << img.height << "x" << img.width
              << "x" << img.channels << std::endl;

    // Print first few pixels
    std::cout << "  First pixel values: ";
    for (int c = 0; c < std::min(3, img.channels); ++c) {
        std::cout << std::fixed << std::setprecision(3) << img.at(0, 0, c) << " ";
    }
    std::cout << std::endl;
}

int main() {
    std::cout << "=== HaLa Data Augmentation Library - Image Example ===" << std::endl;
    std::cout << "Version: " << VERSION_MAJOR << "." << VERSION_MINOR
              << "." << VERSION_PATCH << std::endl << std::endl;

    // Create a sample image (224x224x3)
    ImageData img(224, 224, 3);

    // Fill with gradient pattern
    for (int y = 0; y < img.height; ++y) {
        for (int x = 0; x < img.width; ++x) {
            img.at(y, x, 0) = static_cast<float>(x) / img.width;  // R
            img.at(y, x, 1) = static_cast<float>(y) / img.height; // G
            img.at(y, x, 2) = 0.5f;                                // B
        }
    }

    print_image_info(img, "Original Image");
    std::cout << std::endl;

    // Example 1: Basic transformations
    std::cout << "--- Example 1: Basic Transformations ---" << std::endl;

    RandomHorizontalFlip flip;
    auto flipped = flip.apply(img);
    print_image_info(flipped, "Horizontal Flip");

    RandomRotation rotation(-30.0f, 30.0f);
    rotation.set_seed(42);
    auto rotated = rotation.apply(img);
    print_image_info(rotated, "Random Rotation");

    RandomCrop crop(112, 112);
    crop.set_seed(42);
    auto cropped = crop.apply(img);
    print_image_info(cropped, "Random Crop");

    std::cout << std::endl;

    // Example 2: Color transformations
    std::cout << "--- Example 2: Color Transformations ---" << std::endl;

    RandomBrightness brightness(-0.2f, 0.2f);
    brightness.set_seed(42);
    auto brightened = brightness.apply(img);
    print_image_info(brightened, "Random Brightness");

    RandomContrast contrast(0.8f, 1.2f);
    contrast.set_seed(42);
    auto contrasted = contrast.apply(img);
    print_image_info(contrasted, "Random Contrast");

    ColorJitter jitter(0.2f, 0.2f, 0.2f, 0.1f);
    jitter.set_seed(42);
    auto jittered = jitter.apply(img);
    print_image_info(jittered, "Color Jitter");

    std::cout << std::endl;

    // Example 3: Noise and blur
    std::cout << "--- Example 3: Noise and Blur ---" << std::endl;

    GaussianNoise noise(0.0f, 0.05f);
    noise.set_seed(42);
    auto noisy = noise.apply(img);
    print_image_info(noisy, "Gaussian Noise");

    GaussianBlur blur(5, 1.0f);
    auto blurred = blur.apply(img);
    print_image_info(blurred, "Gaussian Blur");

    std::cout << std::endl;

    // Example 4: Advanced augmentations
    std::cout << "--- Example 4: Advanced Augmentations ---" << std::endl;

    Cutout cutout(2, 32);
    cutout.set_seed(42);
    auto cutout_img = cutout.apply(img);
    print_image_info(cutout_img, "Cutout");

    RandomErasing erasing(1.0f, 0.02f, 0.4f, 0.3f, 3.3f);
    erasing.set_seed(42);
    auto erased = erasing.apply(img);
    print_image_info(erased, "Random Erasing");

    std::cout << std::endl;

    // Example 5: Augmentation pipeline
    std::cout << "--- Example 5: Augmentation Pipeline ---" << std::endl;

    auto pipeline = create_basic_image_training_pipeline();
    pipeline->add(std::make_shared<GaussianNoise>(0.0f, 0.03f), 0.3f);

    std::cout << "Pipeline size: " << pipeline->size() << " augmentations" << std::endl;

    for (int i = 0; i < 3; ++i) {
        auto augmented = pipeline->apply(img);
        std::cout << "  Augmented image " << (i + 1) << ": "
                  << augmented.height << "x" << augmented.width << std::endl;
    }

    std::cout << std::endl;

    // Example 6: AutoAugment
    std::cout << "--- Example 6: AutoAugment ---" << std::endl;

    AutoAugment autoaug;
    autoaug.set_seed(42);
    auto autoaug_img = autoaug.apply(img);
    print_image_info(autoaug_img, "AutoAugment");

    std::cout << std::endl;

    // Example 7: RandAugment
    std::cout << "--- Example 7: RandAugment ---" << std::endl;

    RandAugment randaug(2, 9);
    randaug.set_seed(42);
    auto randaug_img = randaug.apply(img);
    print_image_info(randaug_img, "RandAugment");

    std::cout << std::endl;

    // Example 8: Mixup
    std::cout << "--- Example 8: Mixup ---" << std::endl;

    ImageData img2(224, 224, 3);
    for (int y = 0; y < img2.height; ++y) {
        for (int x = 0; x < img2.width; ++x) {
            img2.at(y, x, 0) = 0.8f;
            img2.at(y, x, 1) = 0.2f;
            img2.at(y, x, 2) = 0.5f;
        }
    }

    Mixup mixup(1.0f);
    std::mt19937 rng(42);
    float lambda = mixup.sample_lambda(rng);
    auto mixed = mixup.apply(img, img2, lambda);
    std::cout << "Lambda: " << lambda << std::endl;
    print_image_info(mixed, "Mixup Result");

    std::cout << std::endl;

    // Example 9: CutMix
    std::cout << "--- Example 9: CutMix ---" << std::endl;

    CutMix cutmix(1.0f);
    auto cutmixed = cutmix.apply(img, img2, rng);
    print_image_info(cutmixed, "CutMix Result");

    std::cout << std::endl;
    std::cout << "=== Image Augmentation Examples Complete ===" << std::endl;

    return 0;
}
