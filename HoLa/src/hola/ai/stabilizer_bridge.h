// Bridge header: re-exports effects/stabilizer functionality into ai/
// Migration path: effects/stabilizer -> ai/ (Direction 11 - AI)
// New code should #include "hola/ai/stabilizer_bridge.h" instead of the old path.
// Future: move actual implementation here and remove the forwarding include.
#pragma once

#include "hola/effects/stabilizer.h"

// All types are already in namespace hola:
//   FeaturePoint, FrameMotion,
//   MotionAnalyzer, MotionSmoother,
//   RollingShutterCorrector, StabilizerNode
