#ifndef HALA_TEXT_INTAKE_PUBLIC_H
#define HALA_TEXT_INTAKE_PUBLIC_H

/*
 * Public shim for the text intake foundation native header.
 *
 * Source-tree builds resolve this wrapper back to the legacy implementation
 * header, while installs ship the same relative layout via CMake.
 */

#include "../legacy/text/hala_text_intake.h"

#endif /* HALA_TEXT_INTAKE_PUBLIC_H */
