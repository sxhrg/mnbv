#ifndef HALA_EM_FREEZE_PUBLIC_H
#define HALA_EM_FREEZE_PUBLIC_H

/*
 * Public shim for the EM freeze native header.
 *
 * Source-tree builds resolve this wrapper back to the legacy implementation
 * header, while installs ship the same relative layout via CMake.
 */

#include "../legacy/em/hala_em_freeze.h"

#endif /* HALA_EM_FREEZE_PUBLIC_H */
