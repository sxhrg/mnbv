#ifndef HALA_PARALLEL_SCHEDULER_PUBLIC_H
#define HALA_PARALLEL_SCHEDULER_PUBLIC_H

/*
 * Public shim for the parallel scheduler foundation native header.
 *
 * Source-tree builds resolve this wrapper back to the accel implementation
 * header, while installs ship the same relative layout via CMake.
 */

#include "../accel/task_scheduler.h"

#endif /* HALA_PARALLEL_SCHEDULER_PUBLIC_H */
