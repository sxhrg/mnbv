#ifndef HALA_PHYSICS_FINITE_VOLUME_PUBLIC_H
#define HALA_PHYSICS_FINITE_VOLUME_PUBLIC_H

/*
 * Public shim for the finite-volume foundation native header.
 *
 * Source-tree builds resolve this wrapper back to the legacy implementation
 * header, while installs ship the same relative layout via CMake.
 */

#include "../legacy/physics/hala_physics_finite_volume.h"

#endif /* HALA_PHYSICS_FINITE_VOLUME_PUBLIC_H */
