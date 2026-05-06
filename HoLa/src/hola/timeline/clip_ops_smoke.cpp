#include "hola/timeline/clip_ops.h"
#include "hola/timeline/collection_ingress.h"
#include "hola/timeline/sequence.h"

#include <cstdlib>
#include <iostream>
#include <string>

using namespace hola;
using namespace hola::timeline;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

void require_ok(const Result<void>& result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

template <typename T>
T require_value(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

std::unique_ptr<Sequence> make_sequence_with_track() {
    SequenceSettings settings;
    settings.name = "ClipOps Smoke";
    settings.frame_rate = Rational(24, 1);

    auto sequence = std::make_unique<Sequence>(settings);
    sequence->timeline()->add_video_track("V1");
    return sequence;
}

std::shared_ptr<ClipNode> add_clip(Sequence& sequence,
                                   const Rational& in_point,
                                   const Rational& out_point,
                                   std::string media_path,
                                   const Rational& media_in,
                                   std::string label = {}) {
    auto clip = std::make_shared<ClipNode>();
    clip->set_in_point(in_point);
    clip->set_out_point(out_point);
    clip->set_media_path(media_path);
    clip->set_media_in(media_in);
    if (!label.empty()) {
        clip->set_label(label);
    }
    sequence.timeline()->video_tracks()[0]->add_clip(clip);
    return clip;
}

std::shared_ptr<ClipNode> add_clip_to_track(Sequence& sequence,
                                            TrackNode::Type track_type,
                                            i32 track_index,
                                            const Rational& in_point,
                                            const Rational& out_point,
                                            std::string media_path,
                                            const Rational& media_in,
                                            std::string label = {}) {
    auto clip = std::make_shared<ClipNode>();
    clip->set_in_point(in_point);
    clip->set_out_point(out_point);
    clip->set_media_path(media_path);
    clip->set_media_in(media_in);
    if (!label.empty()) {
        clip->set_label(label);
    }
    if (track_type == TrackNode::Type::Audio) {
        sequence.timeline()->audio_tracks()[static_cast<size_t>(track_index)]->add_clip(clip);
    } else {
        sequence.timeline()->video_tracks()[static_cast<size_t>(track_index)]->add_clip(clip);
    }
    return clip;
}

AssetInfo make_video_asset(std::string source_path, std::string name) {
    AssetInfo asset;
    asset.id = StableId::generate();
    asset.name = std::move(name);
    asset.source_path = std::move(source_path);
    asset.media_type = "video";
    asset.width = 1920;
    asset.height = 1080;
    asset.frame_rate = 24.0;
    asset.duration_seconds = 5.0;
    return asset;
}

void assert_replace_clip_updates_default_name() {
    auto sequence = make_sequence_with_track();
    add_clip(*sequence, Rational(10), Rational(15), "old.mov", Rational(2), "old.mov");

    require_ok(replace_clip(*sequence, 0, 0, "new.mov", Rational(12)),
               "replace_clip should succeed");

    const auto& clip = sequence->timeline()->video_tracks()[0]->clips()[0];
    require(clip->in_point() == Rational(10), "replace should preserve in-point");
    require(clip->out_point() == Rational(15), "replace should preserve out-point");
    require(clip->media_path() == "new.mov", "replace should update media path");
    require(clip->media_in() == Rational(12), "replace should update media in-point");
    require(clip->name() == "new.mov", "replace should refresh auto-derived clip name");
}

void assert_replace_clip_preserves_custom_name() {
    auto sequence = make_sequence_with_track();
    add_clip(*sequence, Rational(0), Rational(4), "source-a.mov", Rational(0), "Hero Closeup");

    require_ok(replace_clip(*sequence, 0, 0, "source-b.mov", Rational(3)),
               "replace_clip with custom name should succeed");

    const auto& clip = sequence->timeline()->video_tracks()[0]->clips()[0];
    require(clip->media_path() == "source-b.mov", "replace should switch source");
    require(clip->media_in() == Rational(3), "replace should apply new media offset");
    require(clip->name() == "Hero Closeup", "replace should preserve custom clip label");
}

void assert_match_frame_replace_aligns_playhead() {
    auto sequence = make_sequence_with_track();
    add_clip(*sequence, Rational(10), Rational(15), "old.mov", Rational(0), "old.mov");

    require_ok(replace_clip_match_frame(*sequence, 0, 0, Rational(12), "match.mov", Rational(20)),
               "match-frame replace should succeed");

    const auto& clip = sequence->timeline()->video_tracks()[0]->clips()[0];
    require(clip->media_path() == "match.mov", "match-frame replace should switch source");
    require(clip->media_in() == Rational(18),
            "match-frame replace should align the requested source frame to the playhead");
    require(clip->in_point() == Rational(10), "match-frame replace should preserve in-point");
    require(clip->out_point() == Rational(15), "match-frame replace should preserve out-point");
}

void assert_extend_edit_to_playhead_moves_boundary_forward() {
    auto sequence = make_sequence_with_track();
    add_clip(*sequence, Rational(0), Rational(5), "left.mov", Rational(0), "left.mov");
    add_clip(*sequence, Rational(5), Rational(10), "right.mov", Rational(100), "right.mov");

    require_ok(extend_edit_to_playhead(*sequence, 0, Rational(7)),
               "extend_edit_to_playhead should roll boundary forward");

    const auto& clips = sequence->timeline()->video_tracks()[0]->clips();
    require(clips[0]->out_point() == Rational(7), "left clip should extend to playhead");
    require(clips[1]->in_point() == Rational(7), "right clip should trim to playhead");
    require(clips[1]->media_in() == Rational(102),
            "right clip source offset should advance with the trim");
}

void assert_extend_edit_to_playhead_moves_boundary_backward() {
    auto sequence = make_sequence_with_track();
    add_clip(*sequence, Rational(0), Rational(5), "left.mov", Rational(0), "left.mov");
    add_clip(*sequence, Rational(5), Rational(10), "right.mov", Rational(3), "right.mov");

    require_ok(extend_edit_to_playhead(*sequence, 0, Rational(3)),
               "extend_edit_to_playhead should roll boundary backward");

    const auto& clips = sequence->timeline()->video_tracks()[0]->clips();
    require(clips[0]->out_point() == Rational(3), "left clip should trim back to playhead");
    require(clips[1]->in_point() == Rational(3), "right clip should extend back to playhead");
    require(clips[1]->media_in() == Rational(1),
            "right clip source offset should rewind with the extension");
}

void assert_extend_edit_to_playhead_rejects_source_underflow() {
    auto sequence = make_sequence_with_track();
    add_clip(*sequence, Rational(0), Rational(5), "left.mov", Rational(0), "left.mov");
    add_clip(*sequence, Rational(5), Rational(10), "right.mov", Rational(1), "right.mov");

    const auto result = extend_edit_to_playhead(*sequence, 0, Rational(3));
    require(!result.ok(), "extend edit should reject source underflow");
}

void assert_audio_track_overloads_support_editing() {
    SequenceSettings settings;
    settings.name = "ClipOps Audio Smoke";
    settings.frame_rate = Rational(24, 1);

    auto sequence = std::make_unique<Sequence>(settings);
    sequence->timeline()->add_audio_track("A1");
    sequence->timeline()->add_audio_track("A2");

    auto boom = add_clip_to_track(*sequence,
                                  TrackNode::Type::Audio,
                                  0,
                                  Rational(0),
                                  Rational(4),
                                  "boom.wav",
                                  Rational(12),
                                  "boom.wav");
    add_clip_to_track(*sequence,
                      TrackNode::Type::Audio,
                      0,
                      Rational(4),
                      Rational(8),
                      "tail.wav",
                      Rational(40),
                      "tail.wav");

    require_ok(replace_clip(*sequence,
                            TrackNode::Type::Audio,
                            0,
                            0,
                            "boom_alt.wav",
                            Rational(5)),
               "audio replace_clip should succeed");

    const auto& audio_track_a1 = sequence->timeline()->audio_tracks()[0]->clips();
    require(audio_track_a1[0]->media_path() == "boom_alt.wav",
            "audio replace should update media path");
    require(audio_track_a1[0]->media_in() == Rational(5),
            "audio replace should update media in-point");
    require(find_clip_at(*sequence, TrackNode::Type::Audio, 0, Rational(1)) == 0,
            "audio find_clip_at should resolve the first clip");
    require(!has_overlaps(*sequence, TrackNode::Type::Audio, 0),
            "audio clips should start non-overlapping");

    require_ok(extend_edit_to_playhead(*sequence,
                                       TrackNode::Type::Audio,
                                       0,
                                       Rational(6)),
               "audio extend_edit_to_playhead should succeed");

    require(audio_track_a1[0]->out_point() == Rational(6),
            "audio extend edit should update the left boundary");
    require(audio_track_a1[1]->in_point() == Rational(6),
            "audio extend edit should update the right boundary");
    require(audio_track_a1[1]->media_in() == Rational(42),
            "audio extend edit should retime the right source offset");

    require_ok(move_clip(*sequence,
                         TrackNode::Type::Audio,
                         0,
                         0,
                         1,
                         Rational(10)),
               "audio move_clip should support audio tracks");

    require(sequence->timeline()->audio_tracks()[0]->clips().size() == 1,
            "audio move should remove the source clip from A1");
    const auto& moved_audio = sequence->timeline()->audio_tracks()[1]->clips();
    require(moved_audio.size() == 1, "audio move should place the clip on A2");
    require(moved_audio[0]->stable_id() == boom->stable_id(),
            "audio move should preserve clip identity");
    require(moved_audio[0]->in_point() == Rational(10),
            "audio move should update the destination position");
    require(moved_audio[0]->out_point() == Rational(16),
            "audio move should preserve duration after extend");
}

void assert_replace_ingress_clip_refreshes_reference_identity() {
    SequenceSettings settings;
    settings.name = "ClipOps Ingress Replace";
    settings.frame_rate = Rational(24, 1);

    Sequence sequence(settings);
    AssetIngress ingress;

    CollectionPlacementBuilder source_builder;
    source_builder.set_bin_collection("bin-clip-ops", "ClipOps Bin");
    source_builder.set_version("v-source", 1);
    auto source_add =
        source_builder.add_asset(make_video_asset("source-a.mov", "Source A"));
    require(source_add.ok(),
            "ingress replace source builder should accept the initial asset");

    CollectionPlacementBuildOptions source_options;
    source_options.sequence = &sequence;
    source_options.mode = PlacementMode::Append;
    source_options.sequence_version_id = "cut-source";

    const auto source_request =
        require_value(source_builder.build(source_options),
                      "ingress replace source build");
    const auto source_place =
        require_value(ingress.place(source_request),
                      "ingress replace source placement");
    require(source_place.placed.size() == 1,
            "ingress replace source placement should place one clip");

    auto* source_clip = dynamic_cast<AssetEntryClipNode*>(
        sequence.timeline()->video_tracks()[0]->clips()[0].get());
    require(source_clip != nullptr,
            "ingress replace source clip should be an asset entry clip");
    const StableId source_asset_id = source_clip->asset_id();
    require(source_clip->source_path() == "source-a.mov",
            "ingress replace source clip should preserve the original source path");
    require(source_clip->sequence_version_id() == "cut-source",
            "ingress replace source clip should preserve the original sequence version");

    CollectionPlacementBuilder replacement_builder;
    replacement_builder.set_shooting_day_collection("day-02",
                                                    "Day 02",
                                                    "bin-clip-ops");
    replacement_builder.set_camera_angle("B");
    replacement_builder.set_character("hero");
    replacement_builder.set_version("v-replacement", 2);
    replacement_builder.set_review_round("review-replacement");
    replacement_builder.set_tags({"pickup", "replacement"});
    auto replacement_add =
        replacement_builder.add_asset(
            make_video_asset("source-b.mov", "Replacement B"));
    require(replacement_add.ok(),
            "ingress replace builder should accept the replacement asset");
    require(replacement_builder.items().size() == 1,
            "ingress replace builder should stage one replacement item");

    PlacementItem replacement = replacement_builder.items()[0];
    replacement.source_in = Rational(12);
    require_ok(replace_ingress_clip(sequence,
                                    0,
                                    0,
                                    replacement,
                                    replacement.identity.source_path,
                                    "cut-replacement",
                                    "adopted/shooting_day:day-02/bin:bin-clip-ops"),
               "replace_ingress_clip should refresh ingress metadata");

    auto* replaced_clip = dynamic_cast<AssetEntryClipNode*>(
        sequence.timeline()->video_tracks()[0]->clips()[0].get());
    require(replaced_clip != nullptr,
            "replace_ingress_clip should keep the clip ingress-aware");
    require(replaced_clip->stable_id() == source_place.placed[0].clip_id,
            "replace_ingress_clip should preserve the original clip stable id");
    require(replaced_clip->asset_id() == replacement.identity.asset_id,
            "replace_ingress_clip should switch to the new asset identity");
    require(replaced_clip->source_path() == replacement.identity.source_path,
            "replace_ingress_clip should switch the tracked source path");
    require(replaced_clip->resolved_media_path() == replacement.identity.source_path,
            "replace_ingress_clip should refresh the resolved media path");
    require(replaced_clip->shooting_day_id() == "day-02",
            "replace_ingress_clip should refresh the grouped shooting-day id");
    require(replaced_clip->camera_angle_id() == "B",
            "replace_ingress_clip should refresh the grouped camera angle");
    require(replaced_clip->character_id() == "hero",
            "replace_ingress_clip should refresh the grouped character id");
    require(replaced_clip->version_id() == "v-replacement",
            "replace_ingress_clip should refresh the formal version id");
    require(replaced_clip->review_round_id() == "review-replacement",
            "replace_ingress_clip should refresh the review-round id");
    require(replaced_clip->sequence_version_id() == "cut-replacement",
            "replace_ingress_clip should refresh the sequence version binding");
    require(replaced_clip->media_in() == Rational(12),
            "replace_ingress_clip should refresh the source offset");
    require(replaced_clip->ingress_route()
                == "adopted/shooting_day:day-02/bin:bin-clip-ops",
            "replace_ingress_clip should refresh the ingress route");

    AssetReferenceQuery source_query;
    source_query.asset_id = source_asset_id;
    source_query.asset_key = source_asset_id.to_string();
    const auto source_summary = ingress.reference_summary(source_query);
    require(source_summary.clip_count == 0,
            "replace_ingress_clip should retire the old asset identity from live references");

    AssetReferenceQuery replacement_query;
    replacement_query.asset_id = replacement.identity.asset_id;
    replacement_query.asset_key = replacement.identity.asset_id.to_string();
    const auto replacement_summary = ingress.reference_summary(replacement_query);
    require(replacement_summary.clip_count == 1,
            "replace_ingress_clip should expose one live reference for the new asset");
    require(replacement_summary.sequence_count == 1,
            "replace_ingress_clip should keep the replacement inside the original sequence");
    require(replacement_summary.sites.size() == 1,
            "replace_ingress_clip should expose one replacement site");
    require(replacement_summary.sites[0].source_path == replacement.identity.source_path,
            "replace_ingress_clip reference summary should expose the new source path");
    require(replacement_summary.sites[0].resolved_media_path
                == replacement.identity.source_path,
            "replace_ingress_clip reference summary should expose the new resolved path");
    require(replacement_summary.sites[0].shooting_day_id == "day-02",
            "replace_ingress_clip reference summary should expose the new shooting day");
    require(replacement_summary.sites[0].sequence_version_id == "cut-replacement",
            "replace_ingress_clip reference summary should expose the new sequence version");
}

} // namespace

int main() {
    assert_replace_clip_updates_default_name();
    assert_replace_clip_preserves_custom_name();
    assert_match_frame_replace_aligns_playhead();
    assert_extend_edit_to_playhead_moves_boundary_forward();
    assert_extend_edit_to_playhead_moves_boundary_backward();
    assert_extend_edit_to_playhead_rejects_source_underflow();
    assert_audio_track_overloads_support_editing();
    assert_replace_ingress_clip_refreshes_reference_identity();

    std::cout << "clip_ops_smoke_ok" << std::endl;
    return 0;
}
