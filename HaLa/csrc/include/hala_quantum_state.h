#ifndef HALA_QUANTUM_STATE_PUBLIC_H
#define HALA_QUANTUM_STATE_PUBLIC_H

/*
 * Public shim for the quantum state foundation native header.
 *
 * Source-tree builds resolve this wrapper back to the legacy implementation
 * header, while installs ship the same relative layout via CMake.
 */

#include "../legacy/quantum/hala_quantum_state.h"

#endif /* HALA_QUANTUM_STATE_PUBLIC_H */
