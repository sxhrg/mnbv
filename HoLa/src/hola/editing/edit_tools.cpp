#include "hola/editing/edit_tools.h"

#include "hola/automation/command.h"
#include "hola/timeline/clip_ops.h"

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace hola::editing {
namespace {

constexpr const char* kDomain = "editing.edit_tools";

using EditMutation = std::function<Result<EditToolResult>()>;

TrackNode::Type to_track_type(SelectionTrackDomain domain) {
    return domain == SelectionTrackDomain::Audio
        ? TrackNode::Type::Audio
        : TrackNode::Type::Video;
}

const auto& track_container(const ::hola::Sequence& sequence, SelectionTrackDomain domain) {
    return domain == SelectionTrackDomain::Audio
        ? sequence.timeline()->audio_tracks()
        : sequence.timeline()->video_tracks();
}

std::vector<SelectionItem> capture_selection_items(const ::hola::Selection* selection) {
    if (!selection) {
        return {};
    }
    return selection->items();
}

void restore_selection(::hola::Selection* selection,
                       const std::vector<SelectionItem>& items) {
    if (!selection) {
        return;
    }

    selection->clear();
    if (items.empty()) {
        return;
    }

    selection->select(items.front());
    for (size_t index = 1; index < items.size(); ++index) {
        selection->add(items[index]);
    }
}

Result<TrackNode*> resolve_track(::hola::Sequence& sequence,
                                 SelectionTrackDomain domain,
                                 i32 track_index) {
    if (track_index < 0) {
        return Status::invalid_argument("Track index cannot be negative", kDomain);
    }

    auto& tracks = track_container(sequence, domain);
    if (track_index >= static_cast<i32>(tracks.size()) || !tracks[static_cast<size_t>(track_index)]) {
        return Status::not_found("Track index is out of range", kDomain);
    }

    return tracks[static_cast<size_t>(track_index)].get();
}

SelectionItem make_selection_item(const EditToolClipRef& clip_ref) {
    SelectionItem item;
    item.type = SelectionType::Clip;
    item.id = clip_ref.clip_id;
    item.track_domain = clip_ref.track_domain;
    item.track_index = clip_ref.track_index;
    item.clip_index = clip_ref.clip_index;
    item.description = clip_ref.clip ? clip_ref.clip->name() : std::string();
    return item;
}

Result<EditToolClipRef> find_clip_by_id(::hola::Sequence& sequence,
                                        SelectionTrackDomain domain,
                                        const StableId& clip_id,
                                        i32 preferred_track_index = -1) {
    if (clip_id.is_nil()) {
        return Status::invalid_argument("Clip id cannot be nil", kDomain);
    }

    const auto& tracks = track_container(sequence, domain);
    auto try_track = [&](i32 track_index) -> std::optional<EditToolClipRef> {
        if (track_index < 0 || track_index >= static_cast<i32>(tracks.size())) {
            return std::nullopt;
        }
        const auto& track = tracks[static_cast<size_t>(track_index)];
        if (!track) {
            return std::nullopt;
        }

        const auto& clips = track->clips();
        for (i32 clip_index = 0; clip_index < static_cast<i32>(clips.size()); ++clip_index) {
            const auto& clip = clips[static_cast<size_t>(clip_index)];
            if (!clip || clip->stable_id() != clip_id) {
                continue;
            }

            EditToolClipRef ref;
            ref.clip_id = clip_id;
            ref.track_domain = domain;
            ref.track_index = track_index;
            ref.clip_index = clip_index;
            ref.clip = clip;
            return ref;
        }
        return std::nullopt;
    };

    if (auto preferred = try_track(preferred_track_index)) {
        return *preferred;
    }

    for (i32 track_index = 0; track_index < static_cast<i32>(tracks.size()); ++track_index) {
        if (track_index == preferred_track_index) {
            continue;
        }
        if (auto found = try_track(track_index)) {
            return *found;
        }
    }

    return Status::not_found("Selected clip was not found in the requested domain", kDomain);
}

Result<EditToolResult> resolve_boundary_selection(::hola::Sequence& sequence,
                                                  SelectionTrackDomain domain,
                                                  i32 track_index,
                                                  const Rational& boundary_time) {
    auto track = resolve_track(sequence, domain, track_index);
    if (!track.ok()) {
        return track.error();
    }

    const auto& clips = track.value()->clips();
    for (i32 index = 0; index + 1 < static_cast<i32>(clips.size()); ++index) {
        const auto& left = clips[static_cast<size_t>(index)];
        const auto& right = clips[static_cast<size_t>(index + 1)];
        if (!left || !right) {
            continue;
        }
        if (left->out_point() != boundary_time || right->in_point() != boundary_time) {
            continue;
        }

        EditToolResult result;
        result.selection_items.push_back(make_selection_item(
            EditToolClipRef{left->stable_id(), domain, track_index, index, left}));
        result.selection_items.push_back(make_selection_item(
            EditToolClipRef{right->stable_id(), domain, track_index, index + 1, right}));
        return result;
    }

    return Status::not_found("Failed to resolve the boundary clips after extending the edit",
                             kDomain);
}

Result<SequenceNestingResult> execute_nesting(::hola::SequenceManager& manager,
                                              ::hola::Sequence& sequence,
                                              const std::vector<SelectionItem>& source_items,
                                              const SequenceNestingOptions& options) {
    ::hola::Selection source_selection;
    restore_selection(&source_selection, source_items);
    return ::hola::editing::nest_selection_into_sequence(manager,
                                                         sequence,
                                                         source_selection,
                                                         options);
}

Result<std::vector<SelectionItem>> resolve_nesting_selection_items(
    ::hola::Sequence& sequence,
    const SequenceNestingResult& nesting) {
    std::vector<SelectionItem> items;

    const auto append_item = [&](SelectionTrackDomain domain,
                                 const StableId& clip_id) -> Result<void> {
        if (clip_id.is_nil()) {
            return {};
        }

        auto ref = find_clip_by_id(sequence, domain, clip_id);
        if (!ref.ok()) {
            return ref.error();
        }

        items.push_back(make_selection_item(ref.value()));
        return {};
    };

    HOLA_TRY(append_item(SelectionTrackDomain::Video, nesting.nested_video_clip_id));
    HOLA_TRY(append_item(SelectionTrackDomain::Audio, nesting.nested_audio_clip_id));

    if (items.empty()) {
        return Status::internal("Nested selection did not produce any representative clips",
                                kDomain);
    }

    return items;
}

class TimelineEditCommand final : public ::hola::automation::Command {
public:
    TimelineEditCommand(::hola::Sequence& sequence,
                        ::hola::Selection* selection,
                        std::string action_name,
                        std::string description,
                        EditMutation mutation)
        : sequence_(sequence)
        , selection_(selection)
        , action_name_(std::move(action_name))
        , description_(std::move(description))
        , before_sequence_(sequence.capture_snapshot())
        , before_selection_(capture_selection_items(selection))
        , mutation_(std::move(mutation)) {}

    std::string name() const override { return action_name_; }

    std::string description() const override {
        return description_.empty() ? action_name_ : description_;
    }

    Result<void> execute() override {
        if (has_after_state_) {
            sequence_.restore_snapshot(after_sequence_);
            restore_selection(selection_, after_selection_);
            last_result_.selection_items = after_selection_;
            return {};
        }

        auto result = mutation_();
        if (!result.ok()) {
            return result.error();
        }

        after_selection_ = result.value().selection_items;
        restore_selection(selection_, after_selection_);
        after_sequence_ = sequence_.capture_snapshot();
        last_result_ = result.value();
        has_after_state_ = true;
        return {};
    }

    Result<void> undo() override {
        sequence_.restore_snapshot(before_sequence_);
        restore_selection(selection_, before_selection_);
        return {};
    }

    const EditToolResult& last_result() const { return last_result_; }

private:
    ::hola::Sequence& sequence_;
    ::hola::Selection* selection_ = nullptr;
    std::string action_name_;
    std::string description_;
    ::hola::SequenceSnapshot before_sequence_;
    ::hola::SequenceSnapshot after_sequence_;
    std::vector<SelectionItem> before_selection_;
    std::vector<SelectionItem> after_selection_;
    EditMutation mutation_;
    EditToolResult last_result_;
    bool has_after_state_ = false;
};

class NestSelectionEditToolCommand final : public ::hola::automation::Command {
public:
    NestSelectionEditToolCommand(::hola::SequenceManager& manager,
                                 ::hola::Sequence& sequence,
                                 ::hola::Selection* selection,
                                 std::vector<SelectionItem> source_selection_items,
                                 SequenceNestingOptions options)
        : manager_(manager)
        , sequence_(sequence)
        , selection_(selection)
        , source_selection_items_(std::move(source_selection_items))
        , options_(std::move(options))
        , before_sequence_(sequence.capture_snapshot())
        , before_selection_(capture_selection_items(selection)) {}

    std::string name() const override { return "Nest Selection"; }

    std::string description() const override {
        if (!options_.nested_sequence_name.empty()) {
            return "Create nested sequence '" + options_.nested_sequence_name + "'";
        }
        return "Create nested sequence from " + std::to_string(source_selection_items_.size())
            + " selection items";
    }

    Result<void> execute() override {
        auto result = execute_nesting(manager_, sequence_, source_selection_items_, options_);
        if (!result.ok()) {
            return result.error();
        }

        auto selection_items = resolve_nesting_selection_items(sequence_, result.value());
        if (!selection_items.ok()) {
            sequence_.restore_snapshot(before_sequence_);
            if (result.value().nested_sequence) {
                manager_.remove_sequence(result.value().nested_sequence->uid());
            }
            return selection_items.error();
        }

        last_result_ = result.value();
        created_sequence_uid_ =
            last_result_.nested_sequence ? last_result_.nested_sequence->uid() : 0;
        restore_selection(selection_, selection_items.value());
        return {};
    }

    Result<void> undo() override {
        sequence_.restore_snapshot(before_sequence_);
        restore_selection(selection_, before_selection_);
        if (created_sequence_uid_ != 0) {
            manager_.remove_sequence(created_sequence_uid_);
            created_sequence_uid_ = 0;
        }
        last_result_ = {};
        return {};
    }

    const SequenceNestingResult& last_result() const { return last_result_; }

private:
    ::hola::SequenceManager& manager_;
    ::hola::Sequence& sequence_;
    ::hola::Selection* selection_ = nullptr;
    std::vector<SelectionItem> source_selection_items_;
    SequenceNestingOptions options_;
    ::hola::SequenceSnapshot before_sequence_;
    std::vector<SelectionItem> before_selection_;
    SequenceNestingResult last_result_;
    u64 created_sequence_uid_ = 0;
};

Result<EditToolResult> execute_edit(::hola::Sequence& sequence,
                                    ::hola::Selection* selection,
                                    ::hola::EditHistory* history,
                                    std::string action_name,
                                    std::string description,
                                    EditMutation mutation) {
    if (!history) {
        auto result = mutation();
        if (!result.ok()) {
            return result.error();
        }
        restore_selection(selection, result.value().selection_items);
        return result;
    }

    auto command = std::make_unique<TimelineEditCommand>(sequence,
                                                         selection,
                                                         std::move(action_name),
                                                         std::move(description),
                                                         std::move(mutation));
    auto* command_ptr = command.get();
    HOLA_TRY(history->execute(std::move(command)));
    return command_ptr->last_result();
}

std::string clip_description_prefix(const EditToolClipRef& clip_ref) {
    if (clip_ref.clip && !clip_ref.clip->name().empty()) {
        return clip_ref.clip->name();
    }
    return "clip";
}

} // namespace

EditTools::EditTools(::hola::Sequence& sequence,
                     ::hola::Selection* selection,
                     ::hola::EditHistory* history)
    : sequence_(&sequence)
    , selection_(selection)
    , history_(history) {}

Result<EditToolClipRef> EditTools::resolve_primary_clip() const {
    if (!selection_ || !selection_->primary()) {
        return Status::failed_precondition("A primary clip selection is required", kDomain);
    }

    return resolve_clip(*selection_->primary());
}

Result<EditToolClipRef> EditTools::resolve_clip(const SelectionItem& item) const {
    if (!sequence_) {
        return Status::failed_precondition("Edit tools require a live sequence", kDomain);
    }
    if (item.type != SelectionType::Clip) {
        return Status::invalid_argument("Selection item is not a clip", kDomain);
    }

    return find_clip_by_id(*sequence_, item.track_domain, item.id, item.track_index);
}

Result<EditToolResult> EditTools::trim_clip(const EditToolTrimClipRequest& request) {
    if (!sequence_) {
        return Status::failed_precondition("Edit tools require a live sequence", kDomain);
    }

    const EditToolClipRef clip_ref = request.clip;
    return execute_edit(*sequence_,
                        selection_,
                        history_,
                        "Trim Clip",
                        "Trim " + clip_description_prefix(clip_ref),
                        [this, request, clip_ref]() -> Result<EditToolResult> {
                            const TrackNode::Type track_type = to_track_type(clip_ref.track_domain);
                            if (request.trim_in) {
                                HOLA_TRY(::hola::trim_in(*sequence_,
                                                         track_type,
                                                         clip_ref.track_index,
                                                         clip_ref.clip_index,
                                                         request.boundary_time,
                                                         request.ripple));
                            } else {
                                HOLA_TRY(::hola::trim_out(*sequence_,
                                                          track_type,
                                                          clip_ref.track_index,
                                                          clip_ref.clip_index,
                                                          request.boundary_time,
                                                          request.ripple));
                            }

                            auto updated = find_clip_by_id(*sequence_,
                                                           clip_ref.track_domain,
                                                           clip_ref.clip_id,
                                                           clip_ref.track_index);
                            if (!updated.ok()) {
                                return updated.error();
                            }

                            EditToolResult result;
                            result.selection_items.push_back(make_selection_item(updated.value()));
                            return result;
                        });
}

Result<EditToolResult> EditTools::move_clip(const EditToolMoveClipRequest& request) {
    if (!sequence_) {
        return Status::failed_precondition("Edit tools require a live sequence", kDomain);
    }
    if (request.destination_domain != request.clip.track_domain) {
        return Status::unsupported("Cross-domain clip moves are not supported yet", kDomain);
    }

    const EditToolClipRef clip_ref = request.clip;
    return execute_edit(*sequence_,
                        selection_,
                        history_,
                        "Move Clip",
                        "Move " + clip_description_prefix(clip_ref),
                        [this, request, clip_ref]() -> Result<EditToolResult> {
                            const TrackNode::Type track_type = to_track_type(clip_ref.track_domain);
                            HOLA_TRY(::hola::move_clip(*sequence_,
                                                       track_type,
                                                       clip_ref.track_index,
                                                       clip_ref.clip_index,
                                                       request.destination_track_index,
                                                       request.new_position));

                            auto updated = find_clip_by_id(*sequence_,
                                                           request.destination_domain,
                                                           clip_ref.clip_id,
                                                           request.destination_track_index);
                            if (!updated.ok()) {
                                return updated.error();
                            }

                            EditToolResult result;
                            result.selection_items.push_back(make_selection_item(updated.value()));
                            return result;
                        });
}

Result<EditToolResult> EditTools::replace_ingress_clip(
    const EditToolReplaceIngressClipRequest& request) {
    if (!sequence_) {
        return Status::failed_precondition("Edit tools require a live sequence", kDomain);
    }

    const EditToolClipRef clip_ref = request.clip;
    return execute_edit(*sequence_,
                        selection_,
                        history_,
                        "Replace Ingress Clip",
                        "Replace ingress " + clip_description_prefix(clip_ref),
                        [this, request, clip_ref]() -> Result<EditToolResult> {
                            const TrackNode::Type track_type = to_track_type(clip_ref.track_domain);
                            HOLA_TRY(::hola::replace_ingress_clip(*sequence_,
                                                                  track_type,
                                                                  clip_ref.track_index,
                                                                  clip_ref.clip_index,
                                                                  request.item,
                                                                  request.resolved_media_path,
                                                                  request.sequence_version_id,
                                                                  request.ingress_route));

                            auto updated = find_clip_by_id(*sequence_,
                                                           clip_ref.track_domain,
                                                           clip_ref.clip_id,
                                                           clip_ref.track_index);
                            if (!updated.ok()) {
                                return updated.error();
                            }

                            EditToolResult result;
                            result.selection_items.push_back(make_selection_item(updated.value()));
                            return result;
                        });
}

Result<EditToolResult> EditTools::slip_clip(const EditToolSlipClipRequest& request) {
    if (!sequence_) {
        return Status::failed_precondition("Edit tools require a live sequence", kDomain);
    }

    const EditToolClipRef clip_ref = request.clip;
    return execute_edit(*sequence_,
                        selection_,
                        history_,
                        "Slip Clip",
                        "Slip " + clip_description_prefix(clip_ref),
                        [this, request, clip_ref]() -> Result<EditToolResult> {
                            HOLA_TRY(::hola::slip_clip(*sequence_,
                                                       to_track_type(clip_ref.track_domain),
                                                       clip_ref.track_index,
                                                       clip_ref.clip_index,
                                                       request.offset));

                            auto updated = find_clip_by_id(*sequence_,
                                                           clip_ref.track_domain,
                                                           clip_ref.clip_id,
                                                           clip_ref.track_index);
                            if (!updated.ok()) {
                                return updated.error();
                            }

                            EditToolResult result;
                            result.selection_items.push_back(make_selection_item(updated.value()));
                            return result;
                        });
}

Result<EditToolResult> EditTools::slide_clip(const EditToolSlideClipRequest& request) {
    if (!sequence_) {
        return Status::failed_precondition("Edit tools require a live sequence", kDomain);
    }

    const EditToolClipRef clip_ref = request.clip;
    return execute_edit(*sequence_,
                        selection_,
                        history_,
                        "Slide Clip",
                        "Slide " + clip_description_prefix(clip_ref),
                        [this, request, clip_ref]() -> Result<EditToolResult> {
                            HOLA_TRY(::hola::slide_clip(*sequence_,
                                                        to_track_type(clip_ref.track_domain),
                                                        clip_ref.track_index,
                                                        clip_ref.clip_index,
                                                        request.offset));

                            auto updated = find_clip_by_id(*sequence_,
                                                           clip_ref.track_domain,
                                                           clip_ref.clip_id,
                                                           clip_ref.track_index);
                            if (!updated.ok()) {
                                return updated.error();
                            }

                            EditToolResult result;
                            result.selection_items.push_back(make_selection_item(updated.value()));
                            return result;
                        });
}

Result<EditToolResult> EditTools::extend_edit_to_playhead(
    const EditToolExtendEditRequest& request) {
    if (!sequence_) {
        return Status::failed_precondition("Edit tools require a live sequence", kDomain);
    }

    return execute_edit(*sequence_,
                        selection_,
                        history_,
                        "Extend Edit",
                        "Extend edit to playhead",
                        [this, request]() -> Result<EditToolResult> {
                            HOLA_TRY(::hola::extend_edit_to_playhead(*sequence_,
                                                                     to_track_type(request.track_domain),
                                                                     request.track_index,
                                                                     request.playhead_time));
                            return resolve_boundary_selection(*sequence_,
                                                              request.track_domain,
                                                              request.track_index,
                                                              request.playhead_time);
                        });
}

Result<SequenceNestingResult> EditTools::nest_selection(
    const EditToolNestSelectionRequest& request) {
    if (!sequence_) {
        return Status::failed_precondition("Edit tools require a live sequence", kDomain);
    }
    if (!request.manager) {
        return Status::failed_precondition("Nest selection requires a live sequence manager",
                                           kDomain);
    }
    if (!selection_) {
        return Status::failed_precondition("Nest selection requires a bound selection model",
                                           kDomain);
    }
    if (selection_->empty()) {
        return Status::failed_precondition("Nest selection requires a non-empty selection",
                                           kDomain);
    }

    auto source_selection_items = capture_selection_items(selection_);
    if (!history_) {
        const ::hola::SequenceSnapshot before_sequence = sequence_->capture_snapshot();
        const auto before_selection = source_selection_items;
        auto result =
            execute_nesting(*request.manager, *sequence_, source_selection_items, request.options);
        if (!result.ok()) {
            return result.error();
        }

        auto selection_items = resolve_nesting_selection_items(*sequence_, result.value());
        if (!selection_items.ok()) {
            sequence_->restore_snapshot(before_sequence);
            restore_selection(selection_, before_selection);
            if (result.value().nested_sequence) {
                request.manager->remove_sequence(result.value().nested_sequence->uid());
            }
            return selection_items.error();
        }

        restore_selection(selection_, selection_items.value());
        return result.value();
    }

    auto command = std::make_unique<NestSelectionEditToolCommand>(*request.manager,
                                                                  *sequence_,
                                                                  selection_,
                                                                  std::move(source_selection_items),
                                                                  request.options);
    auto* command_ptr = command.get();
    HOLA_TRY(history_->execute(std::move(command)));
    return command_ptr->last_result();
}

} // namespace hola::editing
