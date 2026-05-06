// Bridge header: re-exports effects/color_effects functionality into colorscience/
// Migration path: effects/color_effects -> colorscience/ (Direction 08 - Color)
// New code should #include "hola/colorscience/effects_bridge.h" instead of the old path.
// Future: move actual implementation here and remove the forwarding include.
#pragma once

#include "hola/effects/color_effects.h"

// All types are already in namespace hola:
//   BrightnessContrastNode, LevelsNode, CurvesNode,
//   HueSaturationNode, ColorBalanceNode, ExposureNode,
//   WhiteBalanceNode, ChannelMixerNode, LUTNode
