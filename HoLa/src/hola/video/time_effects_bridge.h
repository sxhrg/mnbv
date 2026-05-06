// Bridge header: re-exports effects/time_effects functionality into video/
// Migration path: effects/time_effects -> video/ (Direction 03 - Timeline)
// New code should #include "hola/video/time_effects_bridge.h" instead of the old path.
// Future: move actual implementation here and remove the forwarding include.
#pragma once

#include "hola/effects/time_effects.h"

// All types are already in namespace hola:
//   RetimeInterp, SpeedPoint, SpeedRamp,
//   OpticalFlowField, OpticalFlowEngine,
//   TimeRemapNode, SpeedEffectNode, FreezeFrameNode, StrobeNode
