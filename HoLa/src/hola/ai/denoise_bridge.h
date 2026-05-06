// Bridge header: re-exports effects/denoise functionality into ai/
// Migration path: effects/denoise -> ai/ (Direction 11 - AI)
// New code should #include "hola/ai/denoise_bridge.h" instead of the old path.
// Future: move actual implementation here and remove the forwarding include.
#pragma once

#include "hola/effects/denoise.h"

// All types are already in namespace hola:
//   NoiseProfile, NoiseAnalyzer,
//   NLMDenoiser, WaveletDenoiser, TemporalDenoiser,
//   DenoiseNode
