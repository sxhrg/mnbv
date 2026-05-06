// hola/colorscience/transfer.h - Transfer functions (OETF/EOTF)
#pragma once

#include "hola/core/types.h"

namespace hola::color {

// Apply forward transfer function (linear -> encoded)
f32 apply_oetf(f32 linear, TransferFunction tf);

// Apply inverse transfer function (encoded -> linear)
f32 apply_eotf(f32 encoded, TransferFunction tf);

// Batch versions (process array in-place)
void apply_oetf_batch(f32* data, i32 count, TransferFunction tf);
void apply_eotf_batch(f32* data, i32 count, TransferFunction tf);

} // namespace hola::color
