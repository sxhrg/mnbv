// Bridge header: re-exports editing/subtitle functionality into text/
// Migration path: editing/subtitle -> text/ (Direction 05 - Text)
// New code should #include "hola/text/subtitle_bridge.h" instead of the old path.
// Future: move actual implementation here and remove the forwarding include.
#pragma once

#include "hola/editing/subtitle.h"

// All types are already in namespace hola:
//   SubColor, SubAlignment, BorderStyle, SubtitleStyle,
//   SubEffect, KaraokeSyllable, SubtitleEvent, SubtitleTrack,
//   SRTParser, ASSParser, VTTParser, TTMLParser,
//   SubtitleRenderer, SubtitleEditor, SubtitleNode
