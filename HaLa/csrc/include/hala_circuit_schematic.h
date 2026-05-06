#ifndef HALA_CIRCUIT_SCHEMATIC_PUBLIC_H
#define HALA_CIRCUIT_SCHEMATIC_PUBLIC_H

/*
 * Public shim for the circuit schematic foundation native header.
 *
 * Source-tree builds resolve this wrapper back to the legacy implementation
 * header, while installs ship the same relative layout via CMake.
 */

#include "../legacy/circuit/hala_circuit_schematic.h"

#endif /* HALA_CIRCUIT_SCHEMATIC_PUBLIC_H */
