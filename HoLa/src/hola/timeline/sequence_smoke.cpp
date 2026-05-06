#include "hola/timeline/sequence.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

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

SequenceSettings make_sequence_settings(std::string name) {
    SequenceSettings settings;
    settings.name = std::move(name);
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    return settings;
}

TrackNode* ensure_video_track(Sequence& sequence, std::string_view name) {
    const auto& tracks = sequence.timeline()->video_tracks();
    if (!tracks.empty() && tracks.front()) {
        return tracks.front().get();
    }
    return sequence.timeline()->add_video_track(std::string(name));
}

void add_nested_reference(Sequence& parent,
                          Sequence& child,
                          const Rational& in_point = Rational(0),
                          const Rational& out_point = Rational(5, 1)) {
    TrackNode* track = ensure_video_track(parent, parent.name() + " Track");
    auto nested = std::make_shared<NestedSequenceNode>();
    nested->set_sequence(&child);
    nested->set_in_point(in_point);
    nested->set_out_point(out_point);
    nested->set_media_in(Rational(0));
    nested->set_label(child.name());
    track->add_clip(nested);
}

i32 index_of(const std::vector<Sequence*>& sequences, u64 uid) {
    for (i32 index = 0; index < static_cast<i32>(sequences.size()); ++index) {
        if (sequences[index] && sequences[index]->uid() == uid) {
            return index;
        }
    }
    return -1;
}

void assert_sequence_dependency_graph() {
    SequenceManager manager;

    SequenceSettings settings;
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);

    settings.name = "Intro";
    Sequence* intro = manager.create_sequence(settings);
    settings.name = "Scene";
    Sequence* scene = manager.create_sequence(settings);
    settings.name = "Master";
    Sequence* master = manager.create_sequence(settings);
    settings.name = "Alt";
    Sequence* alt = manager.create_sequence(settings);

    add_nested_reference(*scene, *intro);
    add_nested_reference(*master, *scene);

    auto master_children = manager.child_sequences(master->uid());
    require(master_children.size() == 1 && master_children[0] == scene,
            "master should reference scene directly");

    auto scene_children = manager.child_sequences(scene->uid());
    require(scene_children.size() == 1 && scene_children[0] == intro,
            "scene should reference intro directly");

    auto intro_parents = manager.parent_sequences(intro->uid());
    require(intro_parents.size() == 1 && intro_parents[0] == scene,
            "intro should report scene as its direct parent");

    auto master_parents = manager.parent_sequences(master->uid());
    require(master_parents.empty(),
            "master should not report any direct parents before a cycle exists");

    auto affected_from_intro = manager.affected_sequences(intro->uid());
    require(affected_from_intro.size() == 3,
            "intro should affect itself plus scene/master");
    require(affected_from_intro[0] == intro,
            "affected sequence traversal should start from the changed sequence");
    require(std::find(affected_from_intro.begin(), affected_from_intro.end(), scene)
                != affected_from_intro.end(),
            "affected sequences should include the direct parent");
    require(std::find(affected_from_intro.begin(), affected_from_intro.end(), master)
                != affected_from_intro.end(),
            "affected sequences should include transitive parents");

    require(sequence_depends_on(*master, *scene),
            "master should depend on scene");
    require(sequence_depends_on(*master, *intro),
            "master should depend on intro transitively");
    require(!sequence_depends_on(*intro, *master),
            "intro should not depend on master before a cycle exists");

    require(!would_create_nested_sequence_cycle(*master, *intro),
            "adding intro into master should not create a cycle");
    require(would_create_nested_sequence_cycle(*master, *master),
            "a sequence should never be allowed to nest itself");
    require(would_create_nested_sequence_cycle(*intro, *master),
            "adding master into intro should be rejected as a cycle");
    require(manager.would_create_cycle(intro->uid(), master->uid()),
            "manager should surface cycle detection for intro -> master");
    require(!manager.would_create_cycle(master->uid(), intro->uid()),
            "manager should not reject a non-cyclic master -> intro edge");

    auto render_order = manager.render_order();
    if (!render_order.ok()) {
        fail("render_order failed unexpectedly: " + render_order.error().to_string());
    }
    const auto& order = render_order.value();
    require(order.size() == 4, "render order should include every managed sequence");

    const i32 intro_index = index_of(order, intro->uid());
    const i32 scene_index = index_of(order, scene->uid());
    const i32 master_index = index_of(order, master->uid());
    const i32 alt_index = index_of(order, alt->uid());
    require(intro_index >= 0 && scene_index >= 0 && master_index >= 0 && alt_index >= 0,
            "render order should include intro/scene/master/alt");
    require(intro_index < scene_index,
            "intro should render before scene");
    require(scene_index < master_index,
            "scene should render before master");

    add_nested_reference(*intro, *master);

    auto cycle_order = manager.render_order();
    require(!cycle_order.ok(),
            "render_order should reject an actual nested cycle");
}

void assert_sequence_manager_rejects_removing_referenced_sequences() {
    SequenceManager manager;

    SequenceSettings settings;
    settings.name = "Leaf";
    Sequence* leaf = manager.create_sequence(settings);
    settings.name = "Parent";
    Sequence* parent = manager.create_sequence(settings);
    settings.name = "Standalone";
    Sequence* standalone = manager.create_sequence(settings);

    require(manager.count() == 3,
            "manager count should track created sequences");

    add_nested_reference(*parent, *leaf);

    require(!manager.remove_sequence(leaf->uid()),
            "manager should reject removing a sequence that is still nested");
    require(manager.count() == 3,
            "failed removal should leave the manager count unchanged");
    require(manager.find(leaf->uid()) == leaf,
            "failed removal should keep the referenced sequence registered");
    require(manager.child_sequences(parent->uid()).size() == 1 &&
                manager.child_sequences(parent->uid()).front() == leaf,
            "failed removal should preserve the parent nested reference");

    require(manager.remove_sequence(standalone->uid()),
            "manager should remove an unreferenced sequence");
    require(manager.count() == 2,
            "successful removal should decrement the manager count");
    require(manager.find(standalone->uid()) == nullptr,
            "successful removal should erase the standalone sequence");
}

void assert_sequence_manager_rejects_removing_externally_referenced_sequences() {
    SequenceManager manager;

    Sequence* leaf =
        manager.create_sequence(make_sequence_settings("External Reference Leaf"));
    require(leaf != nullptr,
            "external reference removal coverage should create a managed leaf");

    Sequence external_parent(make_sequence_settings("External Reference Parent"));
    add_nested_reference(external_parent, *leaf);

    require(!manager.remove_sequence(leaf->uid()),
            "manager should reject removing a sequence referenced by any live nested clip");
    require(manager.count() == 1,
            "external reference failed removal should keep the manager count unchanged");
    require(manager.find(leaf->uid()) == leaf,
            "external reference failed removal should keep the managed sequence registered");

    external_parent.timeline()->video_tracks().clear();
    require(manager.remove_sequence(leaf->uid()),
            "manager should remove the sequence after the external nested reference is cleared");
    require(manager.empty(),
            "external reference cleanup should leave the manager empty");
}

void assert_nested_sequence_uid_retargeting_preserves_stable_identity() {
    SequenceManager manager;

    Sequence* first = manager.create_sequence(make_sequence_settings("Retarget First"));
    Sequence* second = manager.create_sequence(make_sequence_settings("Retarget Second"));
    require(first != nullptr && second != nullptr,
            "nested sequence retarget coverage should create target sequences");

    NestedSequenceNode nested;
    nested.set_sequence(first);
    require(nested.sequence_uid() == first->uid(),
            "setting a nested sequence pointer should seed the uid");
    require(nested.sequence() == first,
            "setting a nested sequence pointer should resolve the first target");

    nested.set_sequence_uid(second->uid());
    require(nested.sequence_uid() == second->uid(),
            "retargeting by uid should update the stored uid");
    require(nested.sequence() == second,
            "retargeting by uid should resolve the new live target");

    const u64 unknown_uid = second->uid() + 100000;
    nested.set_sequence_uid(unknown_uid);
    require(nested.sequence_uid() == unknown_uid,
            "unknown uid retarget should keep the serialized identity");
    require(nested.sequence() == nullptr,
            "unknown uid retarget should clear the stale resolved pointer");

    auto copied_node = std::dynamic_pointer_cast<NestedSequenceNode>(nested.copy());
    require(copied_node != nullptr,
            "nested copy should preserve the nested node type");
    require(copied_node->sequence_uid() == unknown_uid,
            "nested copy should preserve unresolved serialized uid");
    require(copied_node->sequence() == nullptr,
            "nested copy should not resurrect a stale unresolved pointer");

    copied_node->set_sequence_uid(first->uid());
    require(copied_node->sequence() == first,
            "copied unresolved nested node should rebind when the uid becomes live");

    copied_node->set_sequence(nullptr);
    require(copied_node->sequence_uid() == first->uid(),
            "clearing only the resolved pointer should preserve the serialized uid");
    require(copied_node->sequence() == first,
            "a uid-backed nested node should recover from a cleared resolved pointer");

    copied_node->set_sequence_uid(0);
    require(copied_node->sequence_uid() == 0,
            "clearing the uid should clear the serialized identity");
    require(copied_node->sequence() == nullptr,
            "clearing the uid should leave no resolved nested sequence");
}

void assert_sequence_manager_live_queries_ignore_render_cycles() {
    SequenceManager manager;
    require(manager.empty(),
            "sequence manager should start empty");

    Sequence* first = manager.create_sequence(make_sequence_settings("Cycle Query First"));
    Sequence* second = manager.create_sequence(make_sequence_settings("Cycle Query Second"));
    Sequence* standalone = manager.create_sequence(make_sequence_settings("Cycle Query Standalone"));

    require(first && second && standalone,
            "sequence manager live query coverage should create three sequences");
    require(!manager.empty(),
            "sequence manager should stop reporting empty after creation");
    require(manager.contains(first->uid()) && manager.contains(second->uid())
                && manager.contains(standalone->uid()),
            "sequence manager should report created uids as present");
    require(!manager.contains(999999),
            "sequence manager should reject unknown uids");
    require(manager.find_by_name("Cycle Query Second") == second,
            "sequence manager should keep name lookup available alongside uid lookup");

    const auto all_before_cycle = manager.all();
    require(all_before_cycle.size() == 3,
            "sequence manager all() should expose every managed sequence");
    require(all_before_cycle[0] == first && all_before_cycle[1] == second
                && all_before_cycle[2] == standalone,
            "sequence manager all() should preserve creation order");

    add_nested_reference(*first, *second);
    add_nested_reference(*second, *first);
    require(!manager.render_order().ok(),
            "render_order should still fail when a nested cycle exists");

    const auto all_with_cycle = manager.all();
    require(all_with_cycle.size() == 3,
            "sequence manager all() should remain available even when render_order fails");
    require(all_with_cycle[0] == first && all_with_cycle[1] == second
                && all_with_cycle[2] == standalone,
            "sequence manager all() should remain stable across cycle detection failures");

    require(manager.remove_sequence(standalone->uid()),
            "sequence manager should still remove unrelated standalone sequences");
    require(!manager.contains(standalone->uid()),
            "sequence manager should clear contains() after removal");
    require(manager.all().size() == 2,
            "sequence manager all() should shrink after removal");
}

} // namespace

int main() {
    assert_sequence_dependency_graph();
    assert_sequence_manager_rejects_removing_referenced_sequences();
    assert_sequence_manager_rejects_removing_externally_referenced_sequences();
    assert_nested_sequence_uid_retargeting_preserves_stable_identity();
    assert_sequence_manager_live_queries_ignore_render_cycles();
    std::cout << "sequence_smoke_ok" << std::endl;
    return 0;
}
