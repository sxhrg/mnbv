#ifndef HALA_CONTRASTIVE_HPP
#define HALA_CONTRASTIVE_HPP

// Main header file for contrastive learning module

#include "contrastive_loss.hpp"
#include "simclr.hpp"
#include "moco.hpp"
#include "byol.hpp"
#include "simsiam.hpp"
#include "barlow_twins.hpp"
#include "augmentation.hpp"
#include "negative_sampling.hpp"
#include "multimodal.hpp"

namespace hala {
namespace contrastive {

// Version information
constexpr int VERSION_MAJOR = 1;
constexpr int VERSION_MINOR = 0;
constexpr int VERSION_PATCH = 0;

// Utility functions
inline std::string get_version() {
    return std::to_string(VERSION_MAJOR) + "." +
           std::to_string(VERSION_MINOR) + "." +
           std::to_string(VERSION_PATCH);
}

} // namespace contrastive
} // namespace hala

#endif // HALA_CONTRASTIVE_HPP
