#pragma once

#include "hola/editing/edit_history.h"
#include "hola/editing/selection.h"
#include "hola/timeline/sequence_nesting.h"

#include <vector>

namespace hola {
class Sequence;
class SequenceManager;
}

namespace hola::editing {

using SequenceNestingClipRef = ::hola::timeline::SequenceNestingClipRef;
using SequenceNestingOptions = ::hola::timeline::SequenceNestingOptions;
using SequenceNestingResult = ::hola::timeline::SequenceNestingResult;

Result<std::vector<SequenceNestingClipRef>> build_sequence_nesting_clip_refs(
    const ::hola::Selection& selection);

Result<SequenceNestingResult> nest_selection_into_sequence(
    ::hola::SequenceManager& manager,
    ::hola::Sequence& source_sequence,
    const ::hola::Selection& selection,
    const SequenceNestingOptions& options = {},
    ::hola::EditHistory* history = nullptr);

} // namespace hola::editing
