// Bridge header: re-exports effects/audio_effects functionality into dsp/
// Migration path: effects/audio_effects -> dsp/ (Direction 06 - Audio)
// New code should #include "hola/dsp/effects_bridge.h" instead of the old path.
// Future: move actual implementation here and remove the forwarding include.
#pragma once

#include "hola/effects/audio_effects.h"

// All types are already in namespace hola:
//   GainNode, PanNode, ParametricEQNode, CompressorNode,
//   ReverbNode, DelayNode, LimiterNode
