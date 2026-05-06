#ifndef HALA_BIO_IO_INDEX_PUBLIC_H
#define HALA_BIO_IO_INDEX_PUBLIC_H

/*
 * Public shim for the bio IO/index native header.
 *
 * Source-tree builds resolve this wrapper back to the legacy implementation
 * header, while installs ship the same relative layout via CMake.
 */

#include "../legacy/bio/hala_bio_io_index.h"

#endif /* HALA_BIO_IO_INDEX_PUBLIC_H */
