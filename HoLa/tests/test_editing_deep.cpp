// tests/test_editing_deep.cpp - Deep tests for editing module (selection, edit_history, audio_sync)
#include "test_framework.h"
#include "hola/editing/selection.h"
#include "hola/editing/edit_history.h"
#include "hola/editing/audio_sync.h"
#include "hola/dsp/audio_buffer.h"
#include "hola/core/stable_id.h"

#include <cmath>

using namespace hola;

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ============================================================================
// Selection tests
// ============================================================================

TEST(selection_select_replaces_current) {
    Selection sel;
    SelectionItem a;
    a.type = SelectionType::Clip;
    a.id = StableId(0, 1);
    a.description = "clip A";

    SelectionItem b;
    b.type = SelectionType::Clip;
    b.id = StableId(0, 2);
    b.description = "clip B";

    sel.select(a);
    ASSERT_EQ(sel.count(), 1);
    ASSERT_TRUE(sel.is_selected(StableId(0, 1)));

    sel.select(b);
    ASSERT_EQ(sel.count(), 1);
    ASSERT_FALSE(sel.is_selected(StableId(0, 1)));
    ASSERT_TRUE(sel.is_selected(StableId(0, 2)));
    return true;
}

TEST(selection_add_multi_select) {
    Selection sel;
    SelectionItem a;
    a.type = SelectionType::Clip;
    a.id = StableId(0, 10);

    SelectionItem b;
    b.type = SelectionType::Track;
    b.id = StableId(0, 20);

    sel.add(a);
    sel.add(b);
    ASSERT_EQ(sel.count(), 2);
    ASSERT_TRUE(sel.is_selected(StableId(0, 10)));
    ASSERT_TRUE(sel.is_selected(StableId(0, 20)));

    // Adding duplicate should not increase count
    sel.add(a);
    ASSERT_EQ(sel.count(), 2);
    return true;
}

TEST(selection_deselect) {
    Selection sel;
    SelectionItem a;
    a.type = SelectionType::Clip;
    a.id = StableId(0, 1);

    SelectionItem b;
    b.type = SelectionType::Clip;
    b.id = StableId(0, 2);

    sel.add(a);
    sel.add(b);
    ASSERT_EQ(sel.count(), 2);

    sel.deselect(StableId(0, 1));
    ASSERT_EQ(sel.count(), 1);
    ASSERT_FALSE(sel.is_selected(StableId(0, 1)));
    ASSERT_TRUE(sel.is_selected(StableId(0, 2)));

    // Deselecting non-existent id is a no-op
    sel.deselect(StableId(0, 999));
    ASSERT_EQ(sel.count(), 1);
    return true;
}

TEST(selection_toggle) {
    Selection sel;
    SelectionItem a;
    a.type = SelectionType::Effect;
    a.id = StableId(0, 5);

    sel.toggle(a);
    ASSERT_EQ(sel.count(), 1);
    ASSERT_TRUE(sel.is_selected(StableId(0, 5)));

    sel.toggle(a);
    ASSERT_EQ(sel.count(), 0);
    ASSERT_FALSE(sel.is_selected(StableId(0, 5)));
    return true;
}

TEST(selection_clear) {
    Selection sel;
    for (u64 i = 1; i <= 5; ++i) {
        SelectionItem item;
        item.type = SelectionType::Clip;
        item.id = StableId(0, i);
        sel.add(item);
    }
    ASSERT_EQ(sel.count(), 5);

    sel.clear();
    ASSERT_TRUE(sel.empty());
    ASSERT_EQ(sel.count(), 0);
    return true;
}

TEST(selection_is_selected) {
    Selection sel;
    SelectionItem a;
    a.type = SelectionType::Marker;
    a.id = StableId(0, 42);
    sel.add(a);

    ASSERT_TRUE(sel.is_selected(StableId(0, 42)));
    ASSERT_FALSE(sel.is_selected(StableId(0, 43)));
    ASSERT_FALSE(sel.is_selected(StableId(1, 42)));
    return true;
}

TEST(selection_items_of_type) {
    Selection sel;

    SelectionItem clip1;
    clip1.type = SelectionType::Clip;
    clip1.id = StableId(0, 1);

    SelectionItem clip2;
    clip2.type = SelectionType::Clip;
    clip2.id = StableId(0, 2);

    SelectionItem track1;
    track1.type = SelectionType::Track;
    track1.id = StableId(0, 3);

    SelectionItem effect1;
    effect1.type = SelectionType::Effect;
    effect1.id = StableId(0, 4);

    sel.add(clip1);
    sel.add(clip2);
    sel.add(track1);
    sel.add(effect1);

    auto clips = sel.items_of_type(SelectionType::Clip);
    ASSERT_EQ(static_cast<i32>(clips.size()), 2);

    auto tracks = sel.items_of_type(SelectionType::Track);
    ASSERT_EQ(static_cast<i32>(tracks.size()), 1);

    auto markers = sel.items_of_type(SelectionType::Marker);
    ASSERT_EQ(static_cast<i32>(markers.size()), 0);
    return true;
}

TEST(selection_primary) {
    Selection sel;
    ASSERT_TRUE(sel.primary() == nullptr);

    SelectionItem a;
    a.type = SelectionType::Clip;
    a.id = StableId(0, 100);
    a.description = "first";

    SelectionItem b;
    b.type = SelectionType::Clip;
    b.id = StableId(0, 200);
    b.description = "second";

    sel.add(a);
    sel.add(b);

    auto* p = sel.primary();
    ASSERT_TRUE(p != nullptr);
    ASSERT_TRUE(p->id == StableId(0, 100));
    ASSERT_EQ(p->description, std::string("first"));
    return true;
}

TEST(selection_signal_on_changed) {
    Selection sel;
    i32 signal_count = 0;
    sel.on_changed.connect([&]() { ++signal_count; });

    SelectionItem a;
    a.type = SelectionType::Clip;
    a.id = StableId(0, 1);

    sel.select(a);
    ASSERT_EQ(signal_count, 1);

    sel.add(a); // duplicate, no change
    ASSERT_EQ(signal_count, 1);

    SelectionItem b;
    b.type = SelectionType::Clip;
    b.id = StableId(0, 2);
    sel.add(b);
    ASSERT_EQ(signal_count, 2);

    sel.deselect(StableId(0, 1));
    ASSERT_EQ(signal_count, 3);

    sel.clear();
    ASSERT_EQ(signal_count, 4);

    // Clear on empty should not fire
    sel.clear();
    ASSERT_EQ(signal_count, 4);
    return true;
}

// ============================================================================
// Clipboard tests
// ============================================================================

TEST(clipboard_copy) {
    auto& cb = Clipboard::instance();
    cb.clear();

    std::vector<Clipboard::ClipboardEntry> entries;
    entries.push_back({SelectionType::Clip, "{\"id\":1}", "clip 1"});
    entries.push_back({SelectionType::Clip, "{\"id\":2}", "clip 2"});

    cb.copy(entries);
    ASSERT_FALSE(cb.empty());
    ASSERT_EQ(static_cast<i32>(cb.contents().size()), 2);
    ASSERT_FALSE(cb.was_cut());
    ASSERT_EQ(cb.contents()[0].serialized_data, std::string("{\"id\":1}"));
    return true;
}

TEST(clipboard_cut) {
    auto& cb = Clipboard::instance();
    cb.clear();

    std::vector<Clipboard::ClipboardEntry> entries;
    entries.push_back({SelectionType::Effect, "{\"fx\":\"blur\"}", "blur effect"});

    cb.cut(std::move(entries));
    ASSERT_FALSE(cb.empty());
    ASSERT_TRUE(cb.was_cut());
    ASSERT_EQ(static_cast<i32>(cb.contents().size()), 1);
    return true;
}

TEST(clipboard_clear) {
    auto& cb = Clipboard::instance();
    std::vector<Clipboard::ClipboardEntry> entries;
    entries.push_back({SelectionType::Clip, "{}", "test"});
    cb.copy(entries);
    ASSERT_FALSE(cb.empty());

    cb.clear();
    ASSERT_TRUE(cb.empty());
    ASSERT_FALSE(cb.was_cut());
    return true;
}

// ============================================================================
// EditHistory tests
// ============================================================================

TEST(edit_history_record_and_snapshots) {
    EditHistory history(50);
    ASSERT_EQ(history.count(), 0);
    ASSERT_EQ(history.current_index(), -1);

    history.record("Add Clip", "Added clip to track 1");
    ASSERT_EQ(history.count(), 1);
    ASSERT_EQ(history.current_index(), 0);

    history.record("Trim", "Trimmed clip out point");
    ASSERT_EQ(history.count(), 2);
    ASSERT_EQ(history.current_index(), 1);

    auto snaps = history.snapshots();
    ASSERT_EQ(static_cast<i32>(snaps.size()), 2);
    ASSERT_EQ(snaps[0].action_name, std::string("Add Clip"));
    ASSERT_EQ(snaps[1].action_name, std::string("Trim"));
    ASSERT_EQ(snaps[0].index, 0);
    ASSERT_EQ(snaps[1].index, 1);
    return true;
}

TEST(edit_history_undo_redo) {
    EditHistory history;
    history.record("Action 1", "desc 1");
    history.record("Action 2", "desc 2");
    history.record("Action 3", "desc 3");

    ASSERT_EQ(history.current_index(), 2);
    ASSERT_TRUE(history.can_undo());
    ASSERT_FALSE(history.can_redo());

    auto r1 = history.undo();
    ASSERT_TRUE(r1.ok());
    ASSERT_EQ(history.current_index(), 1);
    ASSERT_TRUE(history.can_undo());
    ASSERT_TRUE(history.can_redo());

    auto r2 = history.undo();
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(history.current_index(), 0);

    auto r3 = history.undo();
    ASSERT_TRUE(r3.ok());
    ASSERT_EQ(history.current_index(), -1);
    ASSERT_FALSE(history.can_undo());

    // Undo past beginning should fail
    auto r4 = history.undo();
    ASSERT_FALSE(r4.ok());

    // Redo back
    auto r5 = history.redo();
    ASSERT_TRUE(r5.ok());
    ASSERT_EQ(history.current_index(), 0);

    auto r6 = history.redo();
    ASSERT_TRUE(r6.ok());
    ASSERT_EQ(history.current_index(), 1);

    auto r7 = history.redo();
    ASSERT_TRUE(r7.ok());
    ASSERT_EQ(history.current_index(), 2);

    // Redo past end should fail
    auto r8 = history.redo();
    ASSERT_FALSE(r8.ok());
    return true;
}

TEST(edit_history_record_after_undo_discards_future) {
    EditHistory history;
    history.record("A", "a");
    history.record("B", "b");
    history.record("C", "c");

    history.undo(); // current = 1 (B)
    history.undo(); // current = 0 (A)

    // Recording new action should discard B and C
    history.record("D", "d");
    ASSERT_EQ(history.count(), 2); // A and D
    ASSERT_EQ(history.current_index(), 1);
    ASSERT_FALSE(history.can_redo());

    auto snaps = history.snapshots();
    ASSERT_EQ(snaps[0].action_name, std::string("A"));
    ASSERT_EQ(snaps[1].action_name, std::string("D"));
    return true;
}

TEST(edit_history_goto_snapshot) {
    EditHistory history;
    history.record("A", "a");
    history.record("B", "b");
    history.record("C", "c");
    history.record("D", "d");

    auto r1 = history.goto_snapshot(1);
    ASSERT_TRUE(r1.ok());
    ASSERT_EQ(history.current_index(), 1);

    auto r2 = history.goto_snapshot(3);
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(history.current_index(), 3);

    // goto -1 means "before any action"
    auto r3 = history.goto_snapshot(-1);
    ASSERT_TRUE(r3.ok());
    ASSERT_EQ(history.current_index(), -1);

    // Out of range
    auto r4 = history.goto_snapshot(10);
    ASSERT_FALSE(r4.ok());

    auto r5 = history.goto_snapshot(-2);
    ASSERT_FALSE(r5.ok());
    return true;
}

TEST(edit_history_max_entries_eviction) {
    EditHistory history(5);

    for (i32 i = 0; i < 8; ++i) {
        history.record("Action " + std::to_string(i), "desc");
    }

    // Should have at most 5 entries
    ASSERT_TRUE(history.count() <= 5);

    // The latest action should still be present
    auto snaps = history.snapshots();
    ASSERT_TRUE(!snaps.empty());
    ASSERT_EQ(snaps.back().action_name, std::string("Action 7"));
    return true;
}

TEST(edit_history_signal) {
    EditHistory history;
    i32 last_index = -999;
    history.on_index_changed.connect([&](i32 idx) { last_index = idx; });

    history.record("A", "a");
    ASSERT_EQ(last_index, 0);

    history.record("B", "b");
    ASSERT_EQ(last_index, 1);

    history.undo();
    ASSERT_EQ(last_index, 0);

    history.redo();
    ASSERT_EQ(last_index, 1);

    history.clear();
    ASSERT_EQ(last_index, -1);
    return true;
}

// ============================================================================
// AudioSync tests
// ============================================================================

TEST(audio_sync_detect_sync_points_spike) {
    // Create audio with a clear spike (transient)
    auto buf = dsp::AudioBuffer::create(1, 48000, 48000); // 1 channel, 1 second
    buf->clear();

    // Insert a spike at 0.5 seconds (sample 24000)
    for (i32 i = 0; i < 100; ++i) {
        f32 val = std::exp(-static_cast<f32>(i) / 10.0f);
        buf->set_sample(0, 24000 + i, val);
    }

    auto result = detect_sync_points(*buf, 0.3f, 0.2f);
    ASSERT_TRUE(result.ok());

    auto& points = result.value();
    ASSERT_TRUE(!points.empty());

    // The detected sync point should be near sample 24000 (0.5s)
    bool found_near_half = false;
    for (const auto& sp : points) {
        if (std::abs(sp.time_seconds - 0.5) < 0.05) {
            found_near_half = true;
            ASSERT_TRUE(sp.confidence > 0.0f);
        }
    }
    ASSERT_TRUE(found_near_half);
    return true;
}

TEST(audio_sync_compute_offset_identical) {
    // Two identical buffers should have offset = 0
    auto buf = dsp::AudioBuffer::create(1, 4096, 48000);
    for (i32 i = 0; i < 4096; ++i) {
        f32 val = static_cast<f32>(std::sin(2.0 * M_PI * 440.0 * i / 48000.0));
        buf->set_sample(0, i, val);
    }

    auto result = compute_audio_offset(*buf, *buf, 1000);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value(), 0);
    return true;
}

TEST(audio_sync_auto_sync_identical) {
    auto buf = dsp::AudioBuffer::create(1, 4096, 48000);
    for (i32 i = 0; i < 4096; ++i) {
        f32 val = static_cast<f32>(std::sin(2.0 * M_PI * 440.0 * i / 48000.0));
        buf->set_sample(0, i, val);
    }

    auto result = auto_sync_audio(*buf, *buf, 1000);
    ASSERT_TRUE(result.ok());

    auto& sync = result.value();
    ASSERT_EQ(sync.offset_samples, 0);
    ASSERT_NEAR(sync.offset_seconds, 0.0, 1e-6);
    ASSERT_TRUE(sync.correlation > 0.5f);
    return true;
}

TEST(audio_sync_detect_beats_rhythmic) {
    // Generate a click track at 120 BPM (beat every 0.5s) for 4 seconds
    const i32 sr = 44100;
    const i32 total = sr * 4;
    auto buf = dsp::AudioBuffer::create(1, total, sr);
    buf->clear();

    const i32 beat_interval = sr / 2; // 0.5s = 120 BPM
    for (i32 beat = 0; beat * beat_interval < total; ++beat) {
        i32 start = beat * beat_interval;
        for (i32 j = 0; j < 200 && (start + j) < total; ++j) {
            buf->set_sample(0, start + j,
                static_cast<f32>(std::exp(-static_cast<f64>(j) / 20.0)));
        }
    }

    auto result = detect_beats(*buf, 60.0, 200.0);
    ASSERT_TRUE(result.ok());

    auto& grid = result.value();
    // Tempo should be in the ballpark of 120 BPM
    ASSERT_TRUE(grid.tempo_bpm > 80.0 && grid.tempo_bpm < 160.0);
    ASSERT_TRUE(grid.confidence > 0.0f);
    ASSERT_TRUE(!grid.beat_times.empty());
    return true;
}

TEST(audio_sync_empty_buffer_error) {
    auto empty = dsp::AudioBuffer::create(1, 0, 48000);

    auto r1 = detect_sync_points(*empty);
    ASSERT_FALSE(r1.ok());

    auto r2 = detect_beats(*empty);
    ASSERT_FALSE(r2.ok());
    return true;
}
