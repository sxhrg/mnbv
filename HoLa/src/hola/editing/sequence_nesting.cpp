#include "hola/editing/sequence_nesting.h"

#include "hola/automation/command.h"
#include "hola/timeline/sequence.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace hola::editing {
namespace {

constexpr const char* kDomain = "editing.sequence_nesting";

::hola::timeline::SequenceNestingTrackDomain to_nesting_track_domain(
    ::hola::SelectionTrackDomain domain) {
    return domain == ::hola::SelectionTrackDomain::Audio
        ? ::hola::timeline::SequenceNestingTrackDomain::Audio
        : ::hola::timeline::SequenceNestingTrackDomain::Video;
}

class NestSelectionCommand final : public ::hola::automation::Command {
public:
    NestSelectionCommand(::hola::SequenceManager& manager,
                         ::hola::Sequence& source_sequence,
                         std::vector<SequenceNestingClipRef> clip_refs,
                         SequenceNestingOptions options)
        : manager_(manager)
        , source_sequence_(source_sequence)
        , clip_refs_(std::move(clip_refs))
        , options_(std::move(options))
        , source_snapshot_(source_sequence.capture_snapshot()) {}

    std::string name() const override { return "Nest Selection"; }

    std::string description() const override {
        if (!options_.nested_sequence_name.empty()) {
            return "Create nested sequence '" + options_.nested_sequence_name + "'";
        }
        return "Create nested sequence from " + std::to_string(clip_refs_.size()) + " clips";
    }

    Result<void> execute() override {
        auto result = ::hola::timeline::nest_clips_into_sequence(manager_,
                                                                 source_sequence_,
                                                                 clip_refs_,
                                                                 options_);
        if (!result.ok()) {
            return result.error();
        }

        last_result_ = result.value();
        created_sequence_uid_ =
            last_result_.nested_sequence ? last_result_.nested_sequence->uid() : 0;
        return {};
    }

    Result<void> undo() override {
        source_sequence_.restore_snapshot(source_snapshot_);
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
    ::hola::Sequence& source_sequence_;
    std::vector<SequenceNestingClipRef> clip_refs_;
    SequenceNestingOptions options_;
    ::hola::SequenceSnapshot source_snapshot_;
    SequenceNestingResult last_result_;
    u64 created_sequence_uid_ = 0;
};

} // namespace

Result<std::vector<SequenceNestingClipRef>> build_sequence_nesting_clip_refs(
    const ::hola::Selection& selection) {
    std::vector<SequenceNestingClipRef> refs;
    for (const auto& item : selection.items()) {
        if (item.type != ::hola::SelectionType::Clip) {
            continue;
        }
        if (item.id.is_nil()) {
            return Status::invalid_argument("Selected clip ids must be stable and non-nil",
                                            kDomain);
        }

        refs.push_back(SequenceNestingClipRef{
            to_nesting_track_domain(item.track_domain),
            item.id,
            item.track_index,
            item.clip_index,
        });
    }

    if (refs.empty()) {
        return Status::invalid_argument("Selection does not contain any clips to nest", kDomain);
    }

    return refs;
}

Result<SequenceNestingResult> nest_selection_into_sequence(
    ::hola::SequenceManager& manager,
    ::hola::Sequence& source_sequence,
    const ::hola::Selection& selection,
    const SequenceNestingOptions& options,
    ::hola::EditHistory* history) {
    auto clip_refs = build_sequence_nesting_clip_refs(selection);
    if (!clip_refs.ok()) {
        return clip_refs.error();
    }

    if (!history) {
        return ::hola::timeline::nest_clips_into_sequence(manager,
                                                          source_sequence,
                                                          clip_refs.value(),
                                                          options);
    }

    auto command = std::make_unique<NestSelectionCommand>(manager,
                                                          source_sequence,
                                                          clip_refs.value(),
                                                          options);
    auto* command_ptr = command.get();
    HOLA_TRY(history->execute(std::move(command)));
    return command_ptr->last_result();
}

} // namespace hola::editing
