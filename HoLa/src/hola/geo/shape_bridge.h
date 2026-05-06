// Bridge header: re-exports compositing/shape_layer functionality into geo/
// Migration path: compositing/shape_layer -> geo/ (Direction 05 - Vector)
// New code should #include "hola/geo/shape_bridge.h" instead of the old path.
// Future: move actual implementation here and remove the forwarding include.
#pragma once

#include "hola/compositing/shape_layer.h"

// All types are already in namespace hola:
//   Vec2, PathPoint, BezierPath,
//   ShapeType, Shape, RectangleShape, EllipseShape, PolygonShape, StarShape, PathShape,
//   BooleanOp, ShapeBoolean,
//   FillType, GradientStop, FillStyle,
//   StrokeCap, StrokeJoin, StrokeStyle, ShapeRenderer,
//   MaskMode, Mask, MaskStack, ShapeLayerNode
