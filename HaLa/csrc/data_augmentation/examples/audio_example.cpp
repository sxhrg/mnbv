#include "../data_augmentation.hpp"
#include <iostream>
#include <iomanip>
#include <cmath>

using namespace hala::data_augmentation;

void print_audio_info(const AudioData& audio, const std::string& name) {
    std::cout << name << ": " << audio.samples.size() << " samples, "
              << audio.sample_rate << " Hz, " << audio.channels << " channel(s)" << std::endl;

    // Calculate RMS
    float rms = 0.0f;
    for (float sample : audio.samples) {
        rms += sample * sample;
    }
    rms = std::sqrt(rms / audio.samples.size());
    std::cout << "  RMS: " << std::fixed << std::setprecision(4) << rms << std::endl;
}

int main() {
    std::cout << "=== HaLa Data Augmentation Library - Audio Example ===" << std::endl;
    std::cout << std::endl;

    // Create a sample audio signal (1 second at 16kHz)
    AudioData audio(16000, 1);
    audio.samples.resize(16000);

    // Generate a simple sine wave (440 Hz - A4 note)
    float frequency = 440.0f;
    for (size_t i = 0; i < audio.samples.size(); ++i) {
        float t = static_cast<float>(i) / audio.sample_rate;
        audio.samples[i] = 0.5f * std::sin(2.0f * M_PI * frequency * t);
    }

    print_audio_info(audio, "Original Audio");
    std::cout << std::endl;

    // Example 1: Time stretching
    std::cout << "--- Example 1: Time Stretching ---" << std::endl;

    TimeStretch stretch(0.8f, 1.2f);
    stretch.set_seed(42);

    auto stretched = stretch.apply(audio);
    print_audio_info(stretched, "Time Stretched");

    std::cout << std::endl;

    // Example 2: Pitch shifting
    std::cout << "--- Example 2: Pitch Shifting ---" << std::endl;

    PitchShift pitch(-2.0f, 2.0f);
    pitch.set_seed(42);

    auto pitched = pitch.apply(audio);
    print_audio_info(pitched, "Pitch Shifted");

    std::cout << std::endl;

    // Example 3: Adding noise
    std::cout << "--- Example 3: Adding Noise ---" << std::endl;

    AddNoise noise(10.0f, 30.0f);
    noise.set_seed(42);

    auto noisy = noise.apply(audio);
    print_audio_info(noisy, "With Noise");

    std::cout << std::endl;

    // Example 4: Time masking
    std::cout << "--- Example 4: Time Masking ---" << std::endl;

    TimeMask time_mask(1000, 2);
    time_mask.set_seed(42);

    auto time_masked = time_mask.apply(audio);
    print_audio_info(time_masked, "Time Masked");

    // Count masked samples
    int masked_count = 0;
    for (float sample : time_masked.samples) {
        if (sample == 0.0f) masked_count++;
    }
    std::cout << "  Masked samples: " << masked_count << std::endl;

    std::cout << std::endl;

    // Example 5: Volume adjustment
    std::cout << "--- Example 5: Volume Adjustment ---" << std::endl;

    VolumeAdjustment volume(-6.0f, 6.0f);
    volume.set_seed(42);

    auto volume_adjusted = volume.apply(audio);
    print_audio_info(volume_adjusted, "Volume Adjusted");

    std::cout << std::endl;

    // Example 6: Polarity inversion
    std::cout << "--- Example 6: Polarity Inversion ---" << std::endl;

    PolarityInversion inversion;
    auto inverted = inversion.apply(audio);
    print_audio_info(inverted, "Polarity Inverted");

    std::cout << std::endl;

    // Example 7: Random gain
    std::cout << "--- Example 7: Random Gain ---" << std::endl;

    RandomGain gain(0.5f, 1.5f);
    gain.set_seed(42);

    auto gained = gain.apply(audio);
    print_audio_info(gained, "Random Gain");

    std::cout << std::endl;

    // Example 8: Clipping distortion
    std::cout << "--- Example 8: Clipping Distortion ---" << std::endl;

    ClippingDistortion clipping(0.5f, 0.8f);
    clipping.set_seed(42);

    auto clipped = clipping.apply(audio);
    print_audio_info(clipped, "Clipped");

    std::cout << std::endl;

    // Example 9: Simple reverb
    std::cout << "--- Example 9: Simple Reverb ---" << std::endl;

    SimpleReverb reverb(0.3f, 800);
    auto reverbed = reverb.apply(audio);
    print_audio_info(reverbed, "With Reverb");

    std::cout << std::endl;

    // Example 10: Audio augmentation pipeline
    std::cout << "--- Example 10: Audio Augmentation Pipeline ---" << std::endl;

    auto pipeline = create_basic_audio_training_pipeline();
    std::cout << "Pipeline size: " << pipeline->size() << " augmentations" << std::endl;

    for (int i = 0; i < 3; ++i) {
        auto augmented = pipeline->apply(audio);
        std::cout << "  Augmented audio " << (i + 1) << ": "
                  << augmented.samples.size() << " samples" << std::endl;
    }

    std::cout << std::endl;

    // Example 11: SpecAugment pipeline
    std::cout << "--- Example 11: SpecAugment Pipeline ---" << std::endl;

    auto specaug_pipeline = create_specaugment_pipeline();
    std::cout << "SpecAugment pipeline size: " << specaug_pipeline->size() << " augmentations" << std::endl;

    for (int i = 0; i < 3; ++i) {
        auto augmented = specaug_pipeline->apply(audio);
        print_audio_info(augmented, "  SpecAugment " + std::to_string(i + 1));
    }

    std::cout << std::endl;

    // Example 12: Multiple augmentations
    std::cout << "--- Example 12: Multiple Augmentations ---" << std::endl;

    auto multi_pipeline = create_audio_pipeline();
    multi_pipeline->add(std::make_shared<TimeStretch>(0.9f, 1.1f), 0.5f);
    multi_pipeline->add(std::make_shared<PitchShift>(-1.0f, 1.0f), 0.5f);
    multi_pipeline->add(std::make_shared<AddNoise>(15.0f, 25.0f), 0.3f);
    multi_pipeline->add(std::make_shared<TimeMask>(500, 1), 0.4f);

    auto final_augmented = multi_pipeline->apply(audio);
    print_audio_info(final_augmented, "Multiple Augmentations");

    std::cout << std::endl;
    std::cout << "=== Audio Augmentation Examples Complete ===" << std::endl;

    return 0;
}
