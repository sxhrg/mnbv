#pragma once

#include "hola/core/stable_id.h"
#include "hola/editing/edit_history.h"
#include "hola/editing/sequence_nesting.h"
#include "hola/editing/selection.h"
#include "hola/timeline/collection_ingress.h"
#include "hola/timeline/sequence.h"

#include <memory>
#include <vector>

namespace hola::editing {

struct EditToolClipRef {
    StableId clip_id;
    SelectionTrackDomain track_domain = SelectionTrackDomain::Video;
    i32 track_index = -1;
    i32 clip_index = -1;
    std::shared_ptr<::hola::ClipNode> clip;
};

struct EditToolResult {
    std::vector<SelectionItem> selection_items;
};

struct EditToolTrimClipRequest {
    EditToolClipRef clip;
    Rational boundary_time;
    bool trim_in = true;
    bool ripple = false;
};

struct EditToolMoveClipRequest {
    EditToolClipRef clip;
    SelectionTrackDomain destination_domain = SelectionTrackDomain::Video;
    i32 destination_track_index = -1;
    Rational new_position;
};

struct EditToolReplaceIngressClipRequest {
    EditToolClipRef clip;
    ::hola::timeline::PlacementItem item;
    std::string resolved_media_path;
    std::string sequence_version_id;
    std::string ingress_route;
};

struct EditToolSlipClipRequest {
    EditToolClipRef clip;
    Rational offset;
};

struct EditToolSlideClipRequest {
    EditToolClipRef clip;
    Rational offset;
};

struct EditToolExtendEditRequest {
    SelectionTrackDomain track_domain = SelectionTrackDomain::Video;
    i32 track_index = -1;
    Rational playhead_time;
};

struct EditToolNestSelectionRequest {
    ::hola::SequenceManager* manager = nullptr;
    SequenceNestingOptions options;
};

class EditTools {
public:
    explicit EditTools(::hola::Sequence& sequence,
                       ::hola::Selection* selection = nullptr,
                       ::hola::EditHistory* history = nullptr);

    ::hola::Sequence* sequence() { return sequence_; }
    const ::hola::Sequence* sequence() const { return sequence_; }

    Result<EditToolClipRef> resolve_primary_clip() const;
    Result<EditToolClipRef> resolve_clip(const SelectionItem& item) const;

    Result<EditToolResult> trim_clip(const EditToolTrimClipRequest& request);
    Result<EditToolResult> move_clip(const EditToolMoveClipRequest& request);
    Result<EditToolResult> replace_ingress_clip(const EditToolReplaceIngressClipRequest& request);
    Result<EditToolResult> slip_clip(const EditToolSlipClipRequest& request);
    Result<EditToolResult> slide_clip(const EditToolSlideClipRequest& request);
    Result<EditToolResult> extend_edit_to_playhead(const EditToolExtendEditRequest& request);
    Result<SequenceNestingResult> nest_selection(const EditToolNestSelectionRequest& request);

private:
    ::hola::Sequence* sequence_ = nullptr;
    ::hola::Selection* selection_ = nullptr;
    ::hola::EditHistory* history_ = nullptr;
};

} // namespace hola::editing
