#pragma once
#include "hola/cv/features.h"
#include "hola/img/image.h"
#include <vector>
#include <array>

namespace hola::cv {

// BRIEF-like binary descriptor (256 bits = 32 bytes)
struct Descriptor {
    std::array<u8, 32> data{};

    // Hamming distance between two descriptors
    i32 distance(const Descriptor& other) const;
};

// Compute descriptors for detected features
Result<std::vector<Descriptor>> compute_descriptors(
    const img::Image& grayscale,
    const std::vector<Feature>& features,
    i32 patch_size = 31);

// Feature match
struct Match {
    i32 query_idx = 0;
    i32 train_idx = 0;
    i32 distance = 0;
};

// Brute-force matching
std::vector<Match> match_brute_force(
    const std::vector<Descriptor>& query,
    const std::vector<Descriptor>& train);

// Ratio test matching (Lowe's ratio test)
std::vector<Match> match_ratio_test(
    const std::vector<Descriptor>& query,
    const std::vector<Descriptor>& train,
    f32 ratio_threshold = 0.75f);

// Filter matches using RANSAC homography
std::vector<Match> filter_matches_ransac(
    const std::vector<Match>& matches,
    const std::vector<Feature>& query_features,
    const std::vector<Feature>& train_features,
    f32 threshold = 3.0f);

} // namespace hola::cv
