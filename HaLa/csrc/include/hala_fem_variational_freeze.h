#ifndef HALA_FEM_VARIATIONAL_FREEZE_PUBLIC_H
#define HALA_FEM_VARIATIONAL_FREEZE_PUBLIC_H

/*
 * Public shim for the FEM variational freeze native header.
 *
 * Source-tree builds resolve this wrapper back to the legacy implementation
 * header, while installs ship the same relative layout via CMake.
 */

#include "../legacy/fem/hala_fem_variational_freeze.h"

#endif /* HALA_FEM_VARIATIONAL_FREEZE_PUBLIC_H */
