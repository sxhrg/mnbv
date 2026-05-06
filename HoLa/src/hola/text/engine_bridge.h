// Bridge header: re-exports effects/text_engine functionality into text/
// Migration path: effects/text_engine -> text/ (Direction 05 - Text)
// New code should #include "hola/text/engine_bridge.h" instead of the old path.
// Future: move actual implementation here and remove the forwarding include.
#pragma once

#include "hola/effects/text_engine.h"

// All types are already in namespace hola:
//   TextAlign, TextVAlign, TextDecoration, TextCase,
//   FontStyle, TextSpan, GlyphInfo, TextLine, TextLayout,
//   TextOnPath, TextAnimator, SubtitleEntry, SubtitleIO,
//   TextTemplate, TextTemplateManager, TextRasterizer, TextNode
