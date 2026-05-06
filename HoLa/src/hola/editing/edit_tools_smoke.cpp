#include "hola/editing/edit_tools.h"
#include "hola/editing/timeline_ingress.h"

#include "hola/timeline/sequence.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

using namespace hola;

namespace {

namespace fs = std::filesystem;

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

template <typename T>
T require_ok(const Result<T>& result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return result.value();
}

void require_ok(const Result<void>& result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

void write_text(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    require(out.is_open(), "failed to open file: " + path.string());
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    require(out.good(), "failed to write file: " + path.string());
}

AssetInfo make_video_asset(const fs::path& source_path, std::string name) {
    AssetInfo asset;
    asset.id = StableId::generate();
    asset.name = std::move(name);
    asset.source_path = source_path.string();
    asset.media_type = "video";
    asset.width = 1920;
    asset.height = 1080;
    asset.frame_rate = 24.0;
    asset.duration_seconds = 5.0;
    return asset;
}

std::unique_ptr<Sequence> make_sequence_with_video_tracks(i32 count = 2) {
    SequenceSettings settings;
    settings.name = "Edit Tools Smoke";

    auto sequence = std::make_unique<Sequence>(settings);
    for (i32 index = 0; index < count; ++index) {
        sequence->timeline()->add_video_track("V" + std::to_string(index + 1));
    }
    return sequence;
}

std::shared_ptr<ClipNode> make_clip(std::string label,
                                    Rational in_point,
                                    Rational out_point,
                                    Rational media_in = Rational()) {
    auto clip = std::make_shared<ClipNode>();
    clip->set_label(label);
    clip->set_media_path(label + ".mov");
    clip->set_in_point(in_point);
    clip->set_out_point(out_point);
    clip->set_media_in(media_in);
    return clip;
}

std::shared_ptr<ClipNode> add_clip(Sequence& sequence,
                                   i32 track_index,
                                   Rational in_point,
                                   Rational out_point,
                                   std::string media_path,
                                   Rational media_in = Rational(),
                                   std::string label = {}) {
    auto clip = std::make_shared<ClipNode>();
    clip->set_in_point(in_point);
    clip->set_out_point(out_point);
    clip->set_media_path(media_path);
    clip->set_media_in(media_in);
    if (!label.empty()) {
        clip->set_label(label);
    }

    sequence.timeline()->video_tracks()[static_cast<size_t>(track_index)]->add_clip(clip);
    return clip;
}

SelectionItem make_selection_item(const std::shared_ptr<ClipNode>& clip,
                                  SelectionTrackDomain domain,
                                  i32 track_index,
                                  i32 clip_index) {
    SelectionItem item;
    item.type = SelectionType::Clip;
    item.id = clip->stable_id();
    item.track_domain = domain;
    item.track_index = track_index;
    item.clip_index = clip_index;
    item.description = clip->name();
    return item;
}

const std::shared_ptr<ClipNode>& require_clip_at(const Sequence& sequence,
                                                 i32 track_index,
                                                 i32 clip_index,
                                                 const std::string& message) {
    const auto& clips =
        sequence.timeline()->video_tracks()[static_cast<size_t>(track_index)]->clips();
    if (clip_index < 0 || clip_index >= static_cast<i32>(clips.size())) {
        fail(message);
    }
    return clips[static_cast<size_t>(clip_index)];
}

const std::shared_ptr<ClipNode>& require_clip_with_id(const Sequence& sequence,
                                                      i32 track_index,
                                                      const StableId& clip_id,
                                                      const std::string& message) {
    const auto& clips =
        sequence.timeline()->video_tracks()[static_cast<size_t>(track_index)]->clips();
    for (const auto& clip : clips) {
        if (clip && clip->stable_id() == clip_id) {
            return clip;
        }
    }
    fail(message);
}

void assert_trim_and_history_roundtrip() {
    auto sequence = make_sequence_with_video_tracks(1);
    auto hero = add_clip(*sequence, 0, Rational(0), Rational(5), "hero.mov", Rational(10), "Hero");
    add_clip(*sequence, 0, Rational(5), Rational(8), "tail.mov", Rational(50), "Tail");

    Selection selection;
    selection.select(make_selection_item(hero, SelectionTrackDomain::Video, 0, 0));
    EditHistory history;
    editing::EditTools tools(*sequence, &selection, &history);

    editing::EditToolTrimClipRequest request;
    request.clip = require_ok(tools.resolve_primary_clip(), "resolve primary clip for trim");
    request.boundary_time = Rational(1);
    request.trim_in = true;

    auto result = require_ok(tools.trim_clip(request), "trim_clip should succeed");
    require(result.selection_items.size() == 1, "trim should keep one clip selected");
    require(hero->in_point() == Rational(1), "trim should move the in-point");
    require(hero->media_in() == Rational(11), "trim should advance the source offset");

    require_ok(history.undo(), "trim undo should succeed");
    const auto& restored = require_clip_at(*sequence, 0, 0, "trim undo should restore hero clip");
    require(restored->stable_id() == hero->stable_id(), "trim undo should preserve clip identity");
    require(restored->in_point() == Rational(0), "trim undo should restore the in-point");
    require(restored->media_in() == Rational(10), "trim undo should restore the source offset");

    require_ok(history.redo(), "trim redo should succeed");
    const auto& redone = require_clip_at(*sequence, 0, 0, "trim redo should restore hero clip");
    require(redone->stable_id() == hero->stable_id(), "trim redo should preserve clip identity");
    require(redone->in_point() == Rational(1), "trim redo should reapply the in-point");
    require(redone->media_in() == Rational(11), "trim redo should reapply the source offset");
}

void assert_move_updates_selection_and_history() {
    auto sequence = make_sequence_with_video_tracks(2);
    auto hero = add_clip(*sequence, 0, Rational(0), Rational(4), "hero.mov", Rational(0), "Hero");

    Selection selection;
    selection.select(make_selection_item(hero, SelectionTrackDomain::Video, 0, 0));
    EditHistory history;
    editing::EditTools tools(*sequence, &selection, &history);

    editing::EditToolMoveClipRequest request;
    request.clip = require_ok(tools.resolve_primary_clip(), "resolve primary clip for move");
    request.destination_domain = SelectionTrackDomain::Video;
    request.destination_track_index = 1;
    request.new_position = Rational(9);

    auto result = require_ok(tools.move_clip(request), "move_clip should succeed");
    require(result.selection_items.size() == 1, "move should keep one clip selected");
    require(result.selection_items.front().track_index == 1,
            "move should retarget the selection to the destination track");
    require(sequence->timeline()->video_tracks()[0]->clips().empty(),
            "move should remove the clip from the source track");
    const auto& moved = require_clip_with_id(*sequence, 1, hero->stable_id(),
                                             "move should place the clip on the destination track");
    require(moved->in_point() == Rational(9), "move should update the in-point");
    require(moved->out_point() == Rational(13), "move should preserve the clip duration");

    require_ok(history.undo(), "move undo should succeed");
    require(sequence->timeline()->video_tracks()[1]->clips().empty(),
            "move undo should clear the destination track");
    const auto& restored = require_clip_with_id(*sequence, 0, hero->stable_id(),
                                                "move undo should restore the source track");
    require(restored->in_point() == Rational(0), "move undo should restore the original in-point");

    require_ok(history.redo(), "move redo should succeed");
    const auto& redone = require_clip_with_id(*sequence, 1, hero->stable_id(),
                                              "move redo should restore destination placement");
    require(redone->in_point() == Rational(9), "move redo should restore the moved in-point");
}

void assert_slip_and_slide_preserve_primary_selection() {
    auto sequence = make_sequence_with_video_tracks(1);
    add_clip(*sequence, 0, Rational(0), Rational(5), "left.mov", Rational(0), "Left");
    auto middle =
        add_clip(*sequence, 0, Rational(5), Rational(10), "middle.mov", Rational(10), "Middle");
    add_clip(*sequence, 0, Rational(10), Rational(15), "right.mov", Rational(20), "Right");

    Selection selection;
    selection.select(make_selection_item(middle, SelectionTrackDomain::Video, 0, 1));
    editing::EditTools tools(*sequence, &selection, nullptr);

    editing::EditToolSlipClipRequest slip_request;
    slip_request.clip = require_ok(tools.resolve_primary_clip(), "resolve primary clip for slip");
    slip_request.offset = Rational(2);
    require_ok(tools.slip_clip(slip_request), "slip_clip should succeed");

    const auto* primary_after_slip = selection.primary();
    require(primary_after_slip != nullptr, "slip should keep a primary selection");
    require(primary_after_slip->id == middle->stable_id(), "slip should preserve selected clip id");
    require(middle->media_in() == Rational(12), "slip should advance the source offset");
    require(middle->in_point() == Rational(5), "slip should keep the timeline position");
    require(middle->out_point() == Rational(10), "slip should preserve the duration");

    editing::EditToolSlideClipRequest slide_request;
    slide_request.clip = require_ok(tools.resolve_primary_clip(), "resolve primary clip for slide");
    slide_request.offset = Rational(1);
    require_ok(tools.slide_clip(slide_request), "slide_clip should succeed");

    const auto& left = require_clip_at(*sequence, 0, 0, "slide should keep left clip");
    const auto& slid = require_clip_with_id(*sequence, 0, middle->stable_id(),
                                            "slide should keep middle clip selected");
    const auto& right = require_clip_at(*sequence, 0, 2, "slide should keep right clip");
    require(left->out_point() == Rational(6), "slide should extend the left neighbor");
    require(slid->in_point() == Rational(6), "slide should move the clip in-point");
    require(slid->out_point() == Rational(11), "slide should move the clip out-point");
    require(right->in_point() == Rational(11), "slide should push the right neighbor");
    require(right->media_in() == Rational(21), "slide should advance the right neighbor source");

    const auto* primary_after_slide = selection.primary();
    require(primary_after_slide != nullptr, "slide should keep a primary selection");
    require(primary_after_slide->id == middle->stable_id(),
            "slide should preserve the selected clip id");
}

void assert_extend_edit_selects_touched_boundary() {
    auto sequence = make_sequence_with_video_tracks(1);
    auto left = add_clip(*sequence, 0, Rational(0), Rational(5), "left.mov", Rational(0), "Left");
    auto right =
        add_clip(*sequence, 0, Rational(5), Rational(10), "right.mov", Rational(100), "Right");

    Selection selection;
    EditHistory history;
    editing::EditTools tools(*sequence, &selection, &history);

    editing::EditToolExtendEditRequest request;
    request.track_domain = SelectionTrackDomain::Video;
    request.track_index = 0;
    request.playhead_time = Rational(7);

    auto result =
        require_ok(tools.extend_edit_to_playhead(request), "extend_edit_to_playhead should succeed");
    require(result.selection_items.size() == 2,
            "extend edit should select both clips touching the new boundary");
    require(selection.count() == 2, "extend edit should update the shared selection model");
    require(sequence->timeline()->video_tracks()[0]->clips()[0]->out_point() == Rational(7),
            "extend edit should move the left boundary to the playhead");
    require(sequence->timeline()->video_tracks()[0]->clips()[1]->in_point() == Rational(7),
            "extend edit should move the right boundary to the playhead");
    require(sequence->timeline()->video_tracks()[0]->clips()[1]->media_in() == Rational(102),
            "extend edit should trim the right clip source to match");

    require_ok(history.undo(), "extend edit undo should succeed");
    const auto& restored_left =
        require_clip_with_id(*sequence, 0, left->stable_id(), "extend undo should restore left clip");
    const auto& restored_right = require_clip_with_id(*sequence,
                                                      0,
                                                      right->stable_id(),
                                                      "extend undo should restore right clip");
    require(restored_left->out_point() == Rational(5),
            "extend undo should restore the original left boundary");
    require(restored_right->in_point() == Rational(5),
            "extend undo should restore the original right boundary");
    require(selection.count() == 0, "extend undo should restore the original empty selection");
}

void assert_audio_move_updates_selection_and_history() {
    SequenceSettings settings;
    settings.name = "Audio Edit Tools Smoke";

    auto sequence = std::make_unique<Sequence>(settings);
    sequence->timeline()->add_audio_track("A1");
    sequence->timeline()->add_audio_track("A2");

    auto dialog = std::make_shared<ClipNode>();
    dialog->set_in_point(Rational(0));
    dialog->set_out_point(Rational(4));
    dialog->set_media_path("dialog.wav");
    dialog->set_media_in(Rational(32));
    dialog->set_label("Dialog");
    sequence->timeline()->audio_tracks()[0]->add_clip(dialog);

    const StableId dialog_id = dialog->stable_id();

    Selection selection;
    selection.select(make_selection_item(dialog, SelectionTrackDomain::Audio, 0, 0));
    EditHistory history;
    editing::EditTools tools(*sequence, &selection, &history);

    editing::EditToolMoveClipRequest request;
    request.clip = require_ok(tools.resolve_primary_clip(), "resolve primary audio clip for move");
    request.destination_domain = SelectionTrackDomain::Audio;
    request.destination_track_index = 1;
    request.new_position = Rational(6);

    auto result = require_ok(tools.move_clip(request), "audio move_clip should succeed");
    require(result.selection_items.size() == 1, "audio move should keep one clip selected");
    require(result.selection_items.front().track_domain == SelectionTrackDomain::Audio,
            "audio move should preserve the audio track domain");
    require(result.selection_items.front().track_index == 1,
            "audio move should retarget the selection to A2");
    require(sequence->timeline()->audio_tracks()[0]->clips().empty(),
            "audio move should clear the source track");
    require(sequence->timeline()->audio_tracks()[1]->clips().size() == 1,
            "audio move should populate the destination track");
    require(sequence->timeline()->audio_tracks()[1]->clips()[0]->stable_id() == dialog_id,
            "audio move should preserve clip identity");

    const auto* moved_primary = selection.primary();
    require(moved_primary != nullptr, "audio move should keep a primary selection");
    require(moved_primary->track_domain == SelectionTrackDomain::Audio,
            "audio move primary selection should stay in the audio domain");
    require(moved_primary->track_index == 1,
            "audio move primary selection should point at the destination track");

    require_ok(history.undo(), "audio move undo should succeed");
    require(sequence->timeline()->audio_tracks()[1]->clips().empty(),
            "audio move undo should clear A2");
    require(sequence->timeline()->audio_tracks()[0]->clips().size() == 1,
            "audio move undo should restore A1");
    require(sequence->timeline()->audio_tracks()[0]->clips()[0]->stable_id() == dialog_id,
            "audio move undo should restore clip identity");

    const auto* restored_primary = selection.primary();
    require(restored_primary != nullptr, "audio move undo should restore a primary selection");
    require(restored_primary->track_domain == SelectionTrackDomain::Audio,
            "audio move undo should restore the audio selection domain");
    require(restored_primary->track_index == 0,
            "audio move undo should restore the source track selection");
}

void assert_collection_replacement_refreshes_ingress_and_history() {
    const fs::path root =
        fs::temp_directory_path() / "hola_edit_tools_replace_ingress_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path original_path = root / "media" / "edit_tools_original.mov";
    const fs::path replacement_path =
        root / "media" / "edit_tools_replacement.mov";
    write_text(original_path, "edit-tools-original");
    write_text(replacement_path, "edit-tools-replacement");

    auto source_sequence = make_sequence_with_video_tracks(1);
    auto target_sequence = make_sequence_with_video_tracks(1);

    timeline::AssetIngress ingress;
    editing::TimelineCollectionIngressSession session(ingress);

    const AssetInfo original_asset =
        make_video_asset(original_path, "Edit Tools Original");
    const AssetInfo replacement_asset =
        make_video_asset(replacement_path, "Edit Tools Replacement");

    timeline::CollectionPlacementBuilder original_builder;
    original_builder.set_bin_collection("bin-edit-tools-replace",
                                        "Edit Tools Replace Bin");
    original_builder.set_version("v-original", 1);
    require(original_builder.add_asset(original_asset).ok(),
            "replace smoke original builder should accept the target asset");

    editing::TimelineCollectionPlacementBuildOptions original_options;
    original_options.sequence = target_sequence.get();
    original_options.mode = timeline::PlacementMode::Append;
    original_options.sequence_version_id = "cut-original";
    original_options.review_round_id = "review-original";
    const auto original_place =
        require_ok(session.place(original_builder, original_options),
                   "replace smoke original placement");
    require(original_place.placed.size() == 1,
            "replace smoke original placement should create one ingress clip");

    const StableId target_clip_id =
        require_clip_at(*target_sequence,
                        0,
                        0,
                        "replace smoke target placement should create a clip")
            ->stable_id();

    timeline::CollectionPlacementBuilder replacement_builder;
    replacement_builder.set_candidate_collection(
        "cand-edit-tools-replace",
        "Edit Tools Replace Candidates",
        "bin-edit-tools-replace");
    replacement_builder.set_version("v-replacement", 5);
    replacement_builder.set_source_range(Rational(2), Rational(6));
    require(replacement_builder.add_asset(replacement_asset).ok(),
            "replace smoke replacement builder should accept the source asset");

    editing::TimelineCollectionPlacementBuildOptions replacement_options;
    replacement_options.sequence = source_sequence.get();
    replacement_options.mode = timeline::PlacementMode::Append;
    replacement_options.sequence_version_id = "cut-replacement";
    replacement_options.review_round_id = "review-replacement";
    const auto replacement_place =
        require_ok(session.place(replacement_builder, replacement_options),
                   "replace smoke replacement placement");
    require(replacement_place.placed.size() == 1,
            "replace smoke replacement placement should create one source clip");

    editing::TimelineAssetReferenceQuery replacement_asset_query;
    replacement_asset_query.asset_id = replacement_asset.id;
    const auto replacement_summary =
        session.bin_asset_report("bin-edit-tools-replace",
                                 replacement_asset_query);
    require(replacement_summary.clip_count == 1,
            "replace smoke source summary should expose one replacement site");
    require(replacement_summary.sites.size() == 1,
            "replace smoke source summary should expose one replacement site record");

    Selection selection;
    selection.select(make_selection_item(require_clip_at(*target_sequence,
                                                         0,
                                                         0,
                                                         "replace smoke selection target"),
                                         SelectionTrackDomain::Video,
                                         0,
                                         0));

    EditHistory history;
    editing::EditTools tools(*target_sequence, &selection, &history);
    const auto clip_ref =
        require_ok(tools.resolve_primary_clip(),
                   "replace smoke should resolve the target ingress clip");

    const auto replace_request =
        require_ok(session.build_replace_request(clip_ref, replacement_summary),
                   "replace smoke should build a summary-driven replace request");
    require(replace_request.item.identity.asset_id == replacement_asset.id,
            "replace request should switch to the replacement asset");
    require(replace_request.item.grouping.collection.kind
                == timeline::CollectionKind::CandidateSet,
            "replace request should preserve the replacement collection kind");
    require(replace_request.item.grouping.collection.collection_key
                == "cand-edit-tools-replace",
            "replace request should preserve the candidate collection key");
    require(replace_request.item.source_in == Rational(2),
            "replace request should preserve the replacement source in");
    require(replace_request.item.source_out == Rational(6),
            "replace request should preserve the replacement source out");
    require(replace_request.resolved_media_path
                == replacement_summary.sites[0].resolved_media_path,
            "replace request should preserve the replacement resolved path");
    require(replace_request.sequence_version_id
                == replacement_summary.sites[0].sequence_version_id,
            "replace request should preserve the replacement sequence version");
    require(replace_request.ingress_route
                == replacement_summary.sites[0].ingress_route,
            "replace request should preserve the replacement ingress route");

    const auto replace_result =
        require_ok(session.replace_ingress_clip(
                       tools,
                       clip_ref,
                       editing::make_exact_collection_query(
                           editing::TimelineCollectionKind::CandidateSet,
                           "cand-edit-tools-replace",
                           "bin-edit-tools-replace"),
                       replacement_asset_query),
                   "replace smoke query-driven replacement");
    require(replace_result.selection_items.size() == 1,
            "replace smoke should keep one clip selected after replacement");
    require(selection.primary() != nullptr
                && selection.primary()->id == target_clip_id,
            "replace smoke should preserve the selected clip identity");

    const auto& replaced =
        require_clip_with_id(*target_sequence,
                             0,
                             target_clip_id,
                             "replace smoke should keep the target clip on track 0");
    const auto* replaced_asset_clip =
        dynamic_cast<const timeline::AssetEntryClipNode*>(replaced.get());
    require(replaced_asset_clip != nullptr,
            "replace smoke should keep the target clip ingress-aware");
    require(replaced_asset_clip->stable_id() == target_clip_id,
            "replace smoke should preserve the target stable id");
    require(replaced_asset_clip->asset_id() == replacement_asset.id,
            "replace smoke should refresh the clip asset id");
    require(replaced_asset_clip->source_path() == replacement_path.string(),
            "replace smoke should refresh the clip source path");
    require(replaced_asset_clip->sequence_version_id() == "cut-replacement",
            "replace smoke should refresh the clip sequence version");
    require(replaced_asset_clip->review_round_id() == "review-replacement",
            "replace smoke should refresh the clip review binding");
    require(replaced_asset_clip->lane() == timeline::TimelineLane::Candidate,
            "replace smoke should move the clip onto the candidate lane");

    editing::TimelineAssetReferenceQuery original_asset_query;
    original_asset_query.asset_id = original_asset.id;
    const auto original_report_after =
        session.bin_asset_report("bin-edit-tools-replace",
                                 original_asset_query);
    require(original_report_after.clip_count == 0,
            "replace smoke should retire the original asset from live references");

    const auto replacement_report_after =
        session.candidate_asset_report("cand-edit-tools-replace",
                                       "bin-edit-tools-replace",
                                       replacement_asset_query);
    require(replacement_report_after.clip_count == 2,
            "replace smoke should expose both replacement references");
    require(replacement_report_after.sequence_count == 2,
            "replace smoke should expose both replacement sequences");

    require_ok(history.undo(), "replace smoke undo should succeed");
    const auto& restored =
        require_clip_with_id(*target_sequence,
                             0,
                             target_clip_id,
                             "replace smoke undo should restore the target clip");
    const auto* restored_asset_clip =
        dynamic_cast<const timeline::AssetEntryClipNode*>(restored.get());
    require(restored_asset_clip != nullptr,
            "replace smoke undo should restore an ingress clip");
    require(restored_asset_clip->asset_id() == original_asset.id,
            "replace smoke undo should restore the original asset id");
    require(restored_asset_clip->source_path() == original_path.string(),
            "replace smoke undo should restore the original source path");
    require(selection.primary() != nullptr
                && selection.primary()->id == target_clip_id,
            "replace smoke undo should preserve the selected clip identity");

    const auto original_report_restored =
        session.bin_asset_report("bin-edit-tools-replace",
                                 original_asset_query);
    require(original_report_restored.clip_count == 1,
            "replace smoke undo should restore the original live reference");
    const auto replacement_report_restored =
        session.candidate_asset_report("cand-edit-tools-replace",
                                       "bin-edit-tools-replace",
                                       replacement_asset_query);
    require(replacement_report_restored.clip_count == 1,
            "replace smoke undo should remove the imported replacement site");

    require_ok(history.redo(), "replace smoke redo should succeed");
    const auto& redone =
        require_clip_with_id(*target_sequence,
                             0,
                             target_clip_id,
                             "replace smoke redo should restore the replacement clip");
    const auto* redone_asset_clip =
        dynamic_cast<const timeline::AssetEntryClipNode*>(redone.get());
    require(redone_asset_clip != nullptr,
            "replace smoke redo should restore an ingress clip");
    require(redone_asset_clip->asset_id() == replacement_asset.id,
            "replace smoke redo should restore the replacement asset id");
    require(selection.primary() != nullptr
                && selection.primary()->id == target_clip_id,
            "replace smoke redo should preserve the selected clip identity");

    fs::remove_all(root, ec);
}

void assert_collection_replacement_reresolves_proxy_branches() {
    const fs::path root =
        fs::temp_directory_path() / "hola_edit_tools_replace_proxy_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path original_path = root / "media" / "edit_tools_proxy_original.mov";
    const fs::path replacement_source_path =
        root / "media" / "edit_tools_proxy_replacement.mov";
    const fs::path replacement_proxy_path =
        root / "media" / "edit_tools_proxy_replacement_proxy.mov";
    write_text(original_path, "edit-tools-proxy-original");
    write_text(replacement_source_path, "edit-tools-proxy-replacement-source");
    write_text(replacement_proxy_path, "edit-tools-proxy-replacement-proxy");

    auto source_sequence = make_sequence_with_video_tracks(1);
    auto target_sequence = make_sequence_with_video_tracks(1);

    timeline::AssetIngress ingress;
    editing::TimelineCollectionIngressSession session(ingress);

    const AssetInfo original_asset =
        make_video_asset(original_path, "Edit Tools Proxy Original");
    AssetInfo replacement_asset =
        make_video_asset(replacement_source_path, "Edit Tools Proxy Replacement");
    replacement_asset.proxy_path = replacement_proxy_path.string();

    timeline::CollectionPlacementBuilder original_builder;
    original_builder.set_bin_collection("bin-edit-tools-replace-proxy",
                                        "Edit Tools Replace Proxy Bin");
    require(original_builder.add_asset(original_asset).ok(),
            "replace proxy smoke original builder should accept the target asset");

    editing::TimelineCollectionPlacementBuildOptions original_options;
    original_options.sequence = target_sequence.get();
    original_options.mode = timeline::PlacementMode::Append;
    const auto original_place =
        require_ok(session.place(original_builder, original_options),
                   "replace proxy smoke original placement");
    require(original_place.placed.size() == 1,
            "replace proxy smoke original placement should create one ingress clip");

    const StableId target_clip_id =
        require_clip_at(*target_sequence,
                        0,
                        0,
                        "replace proxy smoke target placement should create a clip")
            ->stable_id();

    timeline::CollectionPlacementBuilder replacement_builder;
    replacement_builder.set_bin_collection("bin-edit-tools-replace-proxy",
                                           "Edit Tools Replace Proxy Bin");
    require(replacement_builder.add_asset(replacement_asset).ok(),
            "replace proxy smoke replacement builder should accept the source asset");

    editing::TimelineCollectionPlacementBuildOptions replacement_options;
    replacement_options.sequence = source_sequence.get();
    replacement_options.mode = timeline::PlacementMode::Append;
    const auto replacement_place =
        require_ok(session.place(replacement_builder, replacement_options),
                   "replace proxy smoke replacement placement");
    require(replacement_place.placed.size() == 1,
            "replace proxy smoke replacement placement should create one source clip");

    editing::TimelineAssetReferenceQuery replacement_asset_query;
    replacement_asset_query.asset_id = replacement_asset.id;
    const auto replacement_summary =
        session.bin_asset_report("bin-edit-tools-replace-proxy",
                                 replacement_asset_query);
    require(replacement_summary.sites.size() == 1,
            "replace proxy smoke source summary should expose one site");
    require(replacement_summary.sites[0].resolved_media_path
                == replacement_source_path.string(),
            "replace proxy smoke source summary should initially resolve the source path");

    Selection selection;
    selection.select(make_selection_item(require_clip_at(*target_sequence,
                                                         0,
                                                         0,
                                                         "replace proxy smoke selection target"),
                                         SelectionTrackDomain::Video,
                                         0,
                                         0));

    EditHistory history;
    editing::EditTools tools(*target_sequence, &selection, &history);
    const auto clip_ref =
        require_ok(tools.resolve_primary_clip(),
                   "replace proxy smoke should resolve the target ingress clip");

    const auto replace_request =
        require_ok(session.build_replace_request(clip_ref, replacement_summary),
                   "replace proxy smoke should build a summary-driven replace request");
    require(replace_request.resolved_media_path == replacement_source_path.string(),
            "replace proxy smoke should begin with the source summary media path");

    fs::remove(replacement_source_path, ec);
    ec.clear();

    const auto replace_result =
        require_ok(session.replace_ingress_clip(tools,
                                                clip_ref,
                                                replacement_summary),
                   "replace proxy smoke summary-driven replacement");
    require(replace_result.selection_items.size() == 1,
            "replace proxy smoke should keep one clip selected after replacement");

    const auto& replaced =
        require_clip_with_id(*target_sequence,
                             0,
                             target_clip_id,
                             "replace proxy smoke should keep the target clip on track 0");
    const auto* replaced_asset_clip =
        dynamic_cast<const timeline::AssetEntryClipNode*>(replaced.get());
    require(replaced_asset_clip != nullptr,
            "replace proxy smoke should keep the target clip ingress-aware");
    require(replaced_asset_clip->asset_id() == replacement_asset.id,
            "replace proxy smoke should refresh the clip asset id");
    require(replaced_asset_clip->resolved_media_path() == replacement_proxy_path.string(),
            "replace proxy smoke should re-resolve onto the proxy branch");
    require(replaced_asset_clip->used_proxy(),
            "replace proxy smoke should mark the replacement clip as proxy-backed");
    require(!replaced_asset_clip->offline_placeholder(),
            "replace proxy smoke should avoid creating an offline placeholder");
    require(history.count() == 1,
            "replace proxy smoke should record one edit in history");

    fs::remove_all(root, ec);
}

void assert_collection_replacement_rejects_non_editable_reentry() {
    const fs::path root =
        fs::temp_directory_path() / "hola_edit_tools_replace_locked_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path original_path = root / "media" / "edit_tools_locked_original.mov";
    const fs::path replacement_path =
        root / "media" / "edit_tools_locked_replacement.mov";
    write_text(original_path, "edit-tools-locked-original");
    write_text(replacement_path, "edit-tools-locked-replacement");

    auto source_sequence = make_sequence_with_video_tracks(1);
    auto target_sequence = make_sequence_with_video_tracks(1);

    timeline::AssetIngress ingress;
    timeline::AssetIngressValidationProfile permissive_profile;
    permissive_profile.reject_locked_items = false;
    editing::TimelineCollectionIngressSession source_session(ingress,
                                                             nullptr,
                                                             permissive_profile);
    editing::TimelineCollectionIngressSession session(ingress);

    const AssetInfo original_asset =
        make_video_asset(original_path, "Edit Tools Locked Original");
    const AssetInfo replacement_asset =
        make_video_asset(replacement_path, "Edit Tools Locked Replacement");

    timeline::CollectionPlacementBuilder original_builder;
    original_builder.set_bin_collection("bin-edit-tools-replace-locked",
                                        "Edit Tools Replace Locked Bin");
    require(original_builder.add_asset(original_asset).ok(),
            "replace locked smoke original builder should accept the target asset");

    editing::TimelineCollectionPlacementBuildOptions original_options;
    original_options.sequence = target_sequence.get();
    original_options.mode = timeline::PlacementMode::Append;
    const auto original_place =
        require_ok(session.place(original_builder, original_options),
                   "replace locked smoke original placement");
    require(original_place.placed.size() == 1,
            "replace locked smoke original placement should create one ingress clip");

    const StableId target_clip_id =
        require_clip_at(*target_sequence,
                        0,
                        0,
                        "replace locked smoke target placement should create a clip")
            ->stable_id();

    timeline::CollectionPlacementBuilder replacement_builder;
    replacement_builder.set_reflux_collection("reflux-edit-tools-locked",
                                              "Edit Tools Locked Reentry",
                                              "bin-edit-tools-replace-locked");
    timeline::EditabilitySpec locked_spec;
    locked_spec.spec_name = "locked_cut";
    locked_spec.spec_revision = "r7";
    locked_spec.allow_timeline_edit = false;
    replacement_builder.set_spec_defaults(locked_spec);
    require(replacement_builder.add_asset(replacement_asset).ok(),
            "replace locked smoke replacement builder should accept the source asset");

    editing::TimelineCollectionPlacementBuildOptions replacement_options;
    replacement_options.sequence = source_sequence.get();
    replacement_options.mode = timeline::PlacementMode::Append;
    const auto replacement_place =
        require_ok(source_session.place(replacement_builder, replacement_options),
                   "replace locked smoke replacement placement");
    require(replacement_place.placed.size() == 1,
            "replace locked smoke replacement placement should create one source clip");

    editing::TimelineAssetReferenceQuery replacement_asset_query;
    replacement_asset_query.asset_id = replacement_asset.id;
    const auto replacement_summary =
        session.reflux_asset_report("reflux-edit-tools-locked",
                                    "bin-edit-tools-replace-locked",
                                    replacement_asset_query);
    require(replacement_summary.sites.size() == 1,
            "replace locked smoke source summary should expose one site");
    require(!replacement_summary.sites[0].editability_spec.allow_timeline_edit,
            "replace locked smoke source summary should preserve the non-editable flag");

    Selection selection;
    selection.select(make_selection_item(require_clip_at(*target_sequence,
                                                         0,
                                                         0,
                                                         "replace locked smoke selection target"),
                                         SelectionTrackDomain::Video,
                                         0,
                                         0));

    EditHistory history;
    editing::EditTools tools(*target_sequence, &selection, &history);
    const auto clip_ref =
        require_ok(tools.resolve_primary_clip(),
                   "replace locked smoke should resolve the target ingress clip");

    const auto replace_result =
        session.replace_ingress_clip(tools,
                                     clip_ref,
                                     replacement_summary);
    require(!replace_result.ok(),
            "replace locked smoke should reject non-editable reentry items");
    require(replace_result.error().code() == StatusCode::FailedPrecondition,
            "replace locked smoke should fail with a precondition error");
    require(history.count() == 0,
            "replace locked smoke should not record failed replacements in history");

    const auto& untouched =
        require_clip_with_id(*target_sequence,
                             0,
                             target_clip_id,
                             "replace locked smoke should keep the target clip on track 0");
    const auto* untouched_asset_clip =
        dynamic_cast<const timeline::AssetEntryClipNode*>(untouched.get());
    require(untouched_asset_clip != nullptr,
            "replace locked smoke should keep the target clip ingress-aware");
    require(untouched_asset_clip->asset_id() == original_asset.id,
            "replace locked smoke should leave the original asset in place");
    require(untouched_asset_clip->source_path() == original_path.string(),
            "replace locked smoke should leave the original source path in place");

    fs::remove_all(root, ec);
}

void assert_nest_selection_updates_selection_and_history() {
    SequenceManager manager;

    SequenceSettings settings;
    settings.name = "Edit Tools Nest Smoke";
    Sequence* master = manager.create_sequence(settings);
    require(master != nullptr, "nest smoke master sequence should be created");

    TrackNode* video_1 = master->timeline()->add_video_track("V1");
    TrackNode* video_2 = master->timeline()->add_video_track("V2");
    TrackNode* audio_1 = master->timeline()->add_audio_track("A1");

    auto hero = make_clip("hero", Rational(0), Rational(5), Rational(10));
    auto cutaway = make_clip("cutaway", Rational(1), Rational(4), Rational(20));
    auto dialog = make_clip("dialog", Rational(0), Rational(5), Rational(100));
    video_1->add_clip(hero);
    video_2->add_clip(cutaway);
    audio_1->add_clip(dialog);

    Selection selection;
    selection.select(make_selection_item(hero, SelectionTrackDomain::Video, 0, 0));
    selection.add(make_selection_item(cutaway, SelectionTrackDomain::Video, 1, 0));
    selection.add(make_selection_item(dialog, SelectionTrackDomain::Audio, 0, 0));

    EditHistory history;
    editing::EditTools tools(*master, &selection, &history);

    editing::EditToolNestSelectionRequest request;
    request.manager = &manager;
    request.options.nested_sequence_name = "Edit Tools Scene 01";
    request.options.nested_clip_label = "Edit Tools Compound";

    auto nesting =
        require_ok(tools.nest_selection(request), "edit tools nest_selection should succeed");

    require(manager.count() == 2, "edit tools nesting should create one child sequence");
    require(nesting.nested_sequence != nullptr,
            "edit tools nesting should return the created nested sequence");
    require(nesting.nested_sequence->name() == "Edit Tools Scene 01",
            "edit tools nesting should honor the requested sequence name");
    require(selection.count() == 2,
            "edit tools nesting should retarget selection to representative clips");
    require(selection.primary() != nullptr,
            "edit tools nesting should keep a primary selection");
    require(selection.primary()->track_domain == SelectionTrackDomain::Video,
            "edit tools nesting should prioritize the video representative clip");

    auto video_ref = require_ok(tools.resolve_primary_clip(),
                                "edit tools should resolve the nested video representative clip");
    require(video_ref.clip_id == nesting.nested_video_clip_id,
            "edit tools primary selection should point at the nested video clip");
    require(dynamic_cast<NestedSequenceNode*>(video_ref.clip.get()) != nullptr,
            "edit tools primary selection should resolve to a nested sequence clip");

    auto audio_ref = require_ok(tools.resolve_clip(selection.items()[1]),
                                "edit tools should resolve the nested audio representative clip");
    require(audio_ref.clip_id == nesting.nested_audio_clip_id,
            "edit tools secondary selection should point at the nested audio clip");
    require(dynamic_cast<NestedSequenceNode*>(audio_ref.clip.get()) != nullptr,
            "edit tools secondary selection should resolve to a nested sequence clip");

    require(video_1->clips().size() == 1,
            "edit tools nesting should leave one representative clip on V1");
    require(video_2->clips().empty(),
            "edit tools nesting should clear higher selected video tracks");
    require(audio_1->clips().size() == 1,
            "edit tools nesting should leave one representative clip on A1");

    require_ok(history.undo(), "edit tools nesting undo should succeed");
    require(manager.count() == 1,
            "edit tools nesting undo should remove the created nested sequence");
    require(selection.count() == 3,
            "edit tools nesting undo should restore the original multi-selection");
    require(selection.primary() != nullptr && selection.primary()->id == hero->stable_id(),
            "edit tools nesting undo should restore the original primary clip");
    require(video_1->clips().size() == 1 && video_1->clips().front()->stable_id() == hero->stable_id(),
            "edit tools nesting undo should restore the hero clip");
    require(video_2->clips().size() == 1
                && video_2->clips().front()->stable_id() == cutaway->stable_id(),
            "edit tools nesting undo should restore the cutaway clip");
    require(audio_1->clips().size() == 1
                && audio_1->clips().front()->stable_id() == dialog->stable_id(),
            "edit tools nesting undo should restore the dialog clip");

    require_ok(history.redo(), "edit tools nesting redo should succeed");
    require(manager.count() == 2,
            "edit tools nesting redo should recreate the nested sequence");
    require(selection.count() == 2,
            "edit tools nesting redo should restore the representative selection");
    require(selection.primary() != nullptr
                && selection.primary()->track_domain == SelectionTrackDomain::Video,
            "edit tools nesting redo should restore the video primary selection");
    require(dynamic_cast<NestedSequenceNode*>(video_1->clips().front().get()) != nullptr,
            "edit tools nesting redo should recreate the nested video clip");
    require(dynamic_cast<NestedSequenceNode*>(audio_1->clips().front().get()) != nullptr,
            "edit tools nesting redo should recreate the nested audio clip");
}

} // namespace

int main() {
    assert_trim_and_history_roundtrip();
    assert_move_updates_selection_and_history();
    assert_slip_and_slide_preserve_primary_selection();
    assert_extend_edit_selects_touched_boundary();
    assert_audio_move_updates_selection_and_history();
    assert_collection_replacement_refreshes_ingress_and_history();
    assert_collection_replacement_reresolves_proxy_branches();
    assert_collection_replacement_rejects_non_editable_reentry();
    assert_nest_selection_updates_selection_and_history();

    std::cout << "edit_tools_smoke_ok" << std::endl;
    return 0;
}
