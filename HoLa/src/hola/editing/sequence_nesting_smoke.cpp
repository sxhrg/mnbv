#include "hola/editing/sequence_nesting.h"

#include "hola/timeline/sequence.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

using namespace hola;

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

void assert_nesting_with_history_roundtrip() {
    SequenceManager manager;
    SequenceSettings settings;
    settings.name = "Master";

    Sequence* master = manager.create_sequence(settings);
    require(master != nullptr, "master sequence should be created");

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
    selection.add(make_selection_item(hero, SelectionTrackDomain::Video, 0, 0));
    selection.add(make_selection_item(cutaway, SelectionTrackDomain::Video, 1, 0));
    selection.add(make_selection_item(dialog, SelectionTrackDomain::Audio, 0, 0));

    EditHistory history;
    editing::SequenceNestingOptions options;
    options.nested_sequence_name = "Scene 01";
    options.nested_clip_label = "Scene 01 Compound";

    auto nesting = require_ok(
        editing::nest_selection_into_sequence(manager, *master, selection, options, &history),
        "nest selection should succeed");

    require(manager.count() == 2, "nesting should create one child sequence");
    require(nesting.nested_sequence != nullptr, "nested sequence result should be populated");
    require(nesting.range_in == Rational(0), "nested range should start at earliest selected clip");
    require(nesting.range_out == Rational(5), "nested range should end at latest selected clip");
    require(video_1->clips().size() == 1, "video insertion track should contain one nested clip");
    require(video_2->clips().empty(), "higher selected video tracks should be cleared");
    require(audio_1->clips().size() == 1, "audio insertion track should contain one nested clip");

    auto* video_nested = dynamic_cast<NestedSequenceNode*>(video_1->clips().front().get());
    auto* audio_nested = dynamic_cast<NestedSequenceNode*>(audio_1->clips().front().get());
    require(video_nested != nullptr, "video representative clip should be nested");
    require(audio_nested != nullptr, "audio representative clip should be nested");
    require(video_nested->sequence() == nesting.nested_sequence,
            "video nested clip should reference created sequence");
    require(audio_nested->sequence() == nesting.nested_sequence,
            "audio nested clip should reference created sequence");
    require(video_nested->name() == "Scene 01 Compound",
            "nested clip should use custom label");

    const auto& nested_video_tracks = nesting.nested_sequence->timeline()->video_tracks();
    const auto& nested_audio_tracks = nesting.nested_sequence->timeline()->audio_tracks();
    require(nested_video_tracks.size() == 2, "nested sequence should contain selected video tracks");
    require(nested_audio_tracks.size() == 1, "nested sequence should contain selected audio tracks");
    require(nested_video_tracks[0]->clips().size() == 1, "nested V1 should contain the moved hero clip");
    require(nested_video_tracks[1]->clips().size() == 1, "nested V2 should contain the moved cutaway clip");
    require(nested_audio_tracks[0]->clips().size() == 1, "nested A1 should contain the moved dialog clip");
    require(nested_video_tracks[0]->clips().front()->stable_id() == hero->stable_id(),
            "moved hero clip should preserve its stable id");
    require(nested_video_tracks[1]->clips().front()->in_point() == Rational(1),
            "nested clip timing should stay relative to the selected range");
    require(nested_audio_tracks[0]->clips().front()->media_in() == Rational(100),
            "nested audio clip should preserve media offset");

    require_ok(history.undo(), "undo nesting should succeed");
    video_1 = master->timeline()->video_tracks()[0].get();
    video_2 = master->timeline()->video_tracks()[1].get();
    audio_1 = master->timeline()->audio_tracks()[0].get();
    require(manager.count() == 1, "undo should remove the created nested sequence");
    require(video_1->clips().size() == 1, "undo should restore original V1 clip");
    require(video_2->clips().size() == 1, "undo should restore original V2 clip");
    require(audio_1->clips().size() == 1, "undo should restore original A1 clip");
    require(video_1->clips().front()->stable_id() == hero->stable_id(),
            "undo should restore original hero clip identity");
    require(audio_1->clips().front()->stable_id() == dialog->stable_id(),
            "undo should restore original dialog clip identity");

    require_ok(history.redo(), "redo nesting should succeed");
    video_1 = master->timeline()->video_tracks()[0].get();
    audio_1 = master->timeline()->audio_tracks()[0].get();
    require(manager.count() == 2, "redo should recreate the nested sequence");
    require(video_1->clips().size() == 1, "redo should reinsert nested video clip");
    require(audio_1->clips().size() == 1, "redo should reinsert nested audio clip");
    require(dynamic_cast<NestedSequenceNode*>(video_1->clips().front().get()) != nullptr,
            "redo should restore nested clip type");
}

void assert_snapshot_roundtrip_rebinds_nested_sequence_reference() {
    SequenceManager manager;
    SequenceSettings settings;
    settings.name = "Snapshot Master";

    Sequence* master = manager.create_sequence(settings);
    require(master != nullptr, "snapshot master sequence should be created");

    TrackNode* video_1 = master->timeline()->add_video_track("V1");
    TrackNode* audio_1 = master->timeline()->add_audio_track("A1");

    auto hero = make_clip("hero", Rational(0), Rational(5), Rational(10));
    auto dialog = make_clip("dialog", Rational(0), Rational(5), Rational(100));
    video_1->add_clip(hero);
    audio_1->add_clip(dialog);

    Selection selection;
    selection.select(make_selection_item(hero, SelectionTrackDomain::Video, 0, 0));
    selection.add(make_selection_item(dialog, SelectionTrackDomain::Audio, 0, 0));

    editing::SequenceNestingOptions options;
    options.nested_sequence_name = "Snapshot Scene";
    options.nested_clip_label = "Snapshot Compound";

    auto nesting = require_ok(editing::nest_selection_into_sequence(manager,
                                                                    *master,
                                                                    selection,
                                                                    options),
                              "snapshot nesting should succeed");
    require(nesting.nested_sequence != nullptr,
            "snapshot nesting should create a child sequence");

    SequenceSnapshot snapshot = master->capture_snapshot();
    require(snapshot.video_tracks.size() == 1,
            "snapshot should capture one video track");
    require(snapshot.audio_tracks.size() == 1,
            "snapshot should capture one audio track");
    require(snapshot.video_tracks[0].clips.size() == 1,
            "snapshot should capture one nested video clip");
    require(snapshot.audio_tracks[0].clips.size() == 1,
            "snapshot should capture one nested audio clip");

    auto* snapshot_video_nested =
        dynamic_cast<NestedSequenceNode*>(snapshot.video_tracks[0].clips.front().get());
    auto* snapshot_audio_nested =
        dynamic_cast<NestedSequenceNode*>(snapshot.audio_tracks[0].clips.front().get());
    require(snapshot_video_nested != nullptr,
            "snapshot should persist the nested video clip type");
    require(snapshot_audio_nested != nullptr,
            "snapshot should persist the nested audio clip type");

    snapshot_video_nested->set_sequence(nullptr);
    snapshot_audio_nested->set_sequence(nullptr);

    master->timeline()->video_tracks().clear();
    master->timeline()->audio_tracks().clear();

    master->restore_snapshot(snapshot);

    require(sequence_depends_on(*master, *nesting.nested_sequence),
            "snapshot restore should rebuild the nested sequence dependency");
    require(master->timeline()->video_tracks().size() == 1,
            "snapshot restore should recreate one video track");
    require(master->timeline()->audio_tracks().size() == 1,
            "snapshot restore should recreate one audio track");
    require(master->timeline()->video_tracks()[0]->clips().size() == 1,
            "snapshot restore should recreate the nested video clip");
    require(master->timeline()->audio_tracks()[0]->clips().size() == 1,
            "snapshot restore should recreate the nested audio clip");

    auto* restored_video_nested = dynamic_cast<NestedSequenceNode*>(
        master->timeline()->video_tracks()[0]->clips().front().get());
    auto* restored_audio_nested = dynamic_cast<NestedSequenceNode*>(
        master->timeline()->audio_tracks()[0]->clips().front().get());
    require(restored_video_nested != nullptr,
            "snapshot restore should preserve nested video clip type");
    require(restored_audio_nested != nullptr,
            "snapshot restore should preserve nested audio clip type");
    require(restored_video_nested->sequence() == nesting.nested_sequence,
            "snapshot restore should rebind the nested video clip");
    require(restored_audio_nested->sequence() == nesting.nested_sequence,
            "snapshot restore should rebind the nested audio clip");
}

void assert_nesting_rejects_interleaved_unselected_tracks() {
    SequenceManager manager;
    Sequence* master = manager.create_sequence();
    require(master != nullptr, "master sequence should be created");

    TrackNode* video_1 = master->timeline()->add_video_track("V1");
    TrackNode* video_2 = master->timeline()->add_video_track("V2");
    TrackNode* video_3 = master->timeline()->add_video_track("V3");

    auto lower = make_clip("lower", Rational(0), Rational(5));
    auto blocker = make_clip("blocker", Rational(0), Rational(5));
    auto upper = make_clip("upper", Rational(0), Rational(5));
    video_1->add_clip(lower);
    video_2->add_clip(blocker);
    video_3->add_clip(upper);

    Selection selection;
    selection.add(make_selection_item(lower, SelectionTrackDomain::Video, 0, 0));
    selection.add(make_selection_item(upper, SelectionTrackDomain::Video, 2, 0));

    auto result = editing::nest_selection_into_sequence(manager, *master, selection);
    require(!result.ok(), "nesting should reject interleaved unselected video clips");
    require(manager.count() == 1, "failed nesting should not create child sequences");
    require(video_1->clips().size() == 1, "failed nesting should leave source clips intact");
    require(video_2->clips().size() == 1, "failed nesting should leave blocker clip intact");
    require(video_3->clips().size() == 1, "failed nesting should leave upper clip intact");
}

} // namespace

int main() {
    assert_nesting_with_history_roundtrip();
    assert_snapshot_roundtrip_rebinds_nested_sequence_reference();
    assert_nesting_rejects_interleaved_unselected_tracks();
    std::cout << "sequence_nesting_smoke_ok" << std::endl;
    return 0;
}
