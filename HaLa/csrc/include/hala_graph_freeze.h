#ifndef HALA_GRAPH_FREEZE_PUBLIC_H
#define HALA_GRAPH_FREEZE_PUBLIC_H

/*
 * Public shim for the graph freeze native header.
 *
 * Source-tree builds resolve this wrapper back to the legacy implementation
 * header, while installs ship the same relative layout via CMake.
 */

#include "../legacy/graph/hala_graph_freeze.h"

#endif /* HALA_GRAPH_FREEZE_PUBLIC_H */
