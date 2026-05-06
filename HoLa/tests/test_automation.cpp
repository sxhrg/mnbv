// tests/test_automation.cpp - Tests for automation library
#include "test_framework.h"
#include "hola/automation/command.h"
#include "hola/automation/macro.h"
#include "hola/automation/task_queue.h"
#include <filesystem>
#include <cstdio>

using namespace hola;
using namespace hola::automation;

// ============================================================
// 1. LambdaCommand: execute, undo
// ============================================================

TEST(automation_lambda_command_execute_undo) {
    int value = 0;
    auto cmd = std::make_unique<LambdaCommand>(
        "increment",
        [&]() -> Result<void> { value += 10; return {}; },
        [&]() -> Result<void> { value -= 10; return {}; }
    );

    ASSERT_EQ(cmd->name(), "increment");
    ASSERT_EQ(cmd->description(), "increment");

    auto r1 = cmd->execute();
    ASSERT_TRUE(r1.ok());
    ASSERT_EQ(value, 10);

    auto r2 = cmd->undo();
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(value, 0);

    return true;
}

// ============================================================
// 2. CommandHistory: execute, undo, redo, can_undo/can_redo,
//    clear, max_size eviction, history() list
// ============================================================

TEST(automation_command_history_basic) {
    int value = 0;
    CommandHistory hist(100);

    ASSERT_TRUE(!hist.can_undo());
    ASSERT_TRUE(!hist.can_redo());
    ASSERT_EQ(hist.undo_count(), 0);
    ASSERT_EQ(hist.redo_count(), 0);

    // Execute a command
    auto r = hist.execute(std::make_unique<LambdaCommand>(
        "add5",
        [&]() -> Result<void> { value += 5; return {}; },
        [&]() -> Result<void> { value -= 5; return {}; }
    ));
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(value, 5);
    ASSERT_TRUE(hist.can_undo());
    ASSERT_TRUE(!hist.can_redo());
    ASSERT_EQ(hist.undo_count(), 1);
    ASSERT_EQ(hist.undo_description(), "add5");

    // Undo
    auto r2 = hist.undo();
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(value, 0);
    ASSERT_TRUE(!hist.can_undo());
    ASSERT_TRUE(hist.can_redo());
    ASSERT_EQ(hist.redo_count(), 1);
    ASSERT_EQ(hist.redo_description(), "add5");

    // Redo
    auto r3 = hist.redo();
    ASSERT_TRUE(r3.ok());
    ASSERT_EQ(value, 5);
    ASSERT_TRUE(hist.can_undo());
    ASSERT_TRUE(!hist.can_redo());

    return true;
}

TEST(automation_command_history_redo_cleared_on_new_execute) {
    int value = 0;
    CommandHistory hist;

    hist.execute(std::make_unique<LambdaCommand>(
        "a", [&]() -> Result<void> { value += 1; return {}; },
        [&]() -> Result<void> { value -= 1; return {}; }
    ));
    hist.undo();
    ASSERT_TRUE(hist.can_redo());

    // New execute should clear redo stack
    hist.execute(std::make_unique<LambdaCommand>(
        "b", [&]() -> Result<void> { value += 100; return {}; },
        [&]() -> Result<void> { value -= 100; return {}; }
    ));
    ASSERT_TRUE(!hist.can_redo());
    ASSERT_EQ(value, 100);

    return true;
}

TEST(automation_command_history_clear) {
    int value = 0;
    CommandHistory hist;

    hist.execute(std::make_unique<LambdaCommand>(
        "x", [&]() -> Result<void> { value++; return {}; },
        [&]() -> Result<void> { value--; return {}; }
    ));
    hist.execute(std::make_unique<LambdaCommand>(
        "y", [&]() -> Result<void> { value++; return {}; },
        [&]() -> Result<void> { value--; return {}; }
    ));
    ASSERT_EQ(hist.undo_count(), 2);

    hist.clear();
    ASSERT_EQ(hist.undo_count(), 0);
    ASSERT_EQ(hist.redo_count(), 0);
    ASSERT_TRUE(!hist.can_undo());
    ASSERT_TRUE(!hist.can_redo());

    return true;
}

TEST(automation_command_history_max_size_eviction) {
    int value = 0;
    CommandHistory hist(3); // max 3

    for (int i = 0; i < 5; i++) {
        hist.execute(std::make_unique<LambdaCommand>(
            "cmd" + std::to_string(i),
            [&]() -> Result<void> { value++; return {}; },
            [&]() -> Result<void> { value--; return {}; }
        ));
    }
    // Should have evicted oldest, only 3 remain
    ASSERT_EQ(hist.undo_count(), 3);

    return true;
}

TEST(automation_command_history_list) {
    CommandHistory hist;

    hist.execute(std::make_unique<LambdaCommand>(
        "first", [&]() -> Result<void> { return {}; },
        [&]() -> Result<void> { return {}; }
    ));
    hist.execute(std::make_unique<LambdaCommand>(
        "second", [&]() -> Result<void> { return {}; },
        [&]() -> Result<void> { return {}; }
    ));

    auto entries = hist.history();
    ASSERT_EQ(static_cast<i32>(entries.size()), 2);
    ASSERT_EQ(entries[0].name, "first");
    ASSERT_EQ(entries[1].name, "second");

    return true;
}

TEST(automation_command_history_undo_empty_fails) {
    CommandHistory hist;
    auto r = hist.undo();
    ASSERT_TRUE(!r.ok());
    return true;
}

TEST(automation_command_history_redo_empty_fails) {
    CommandHistory hist;
    auto r = hist.redo();
    ASSERT_TRUE(!r.ok());
    return true;
}

// ============================================================
// 3. CommandRegistry: register, create, has, registered_commands
// ============================================================

TEST(automation_command_registry) {
    auto& reg = CommandRegistry::instance();

    // Clean slate: register a unique command name for this test
    reg.register_command("test_auto_reg_cmd", []() -> CommandPtr {
        return std::make_unique<LambdaCommand>(
            "test_auto_reg_cmd",
            []() -> Result<void> { return {}; },
            []() -> Result<void> { return {}; }
        );
    });

    ASSERT_TRUE(reg.has("test_auto_reg_cmd"));
    ASSERT_TRUE(!reg.has("nonexistent_cmd_xyz"));

    auto cmd = reg.create("test_auto_reg_cmd");
    ASSERT_TRUE(cmd != nullptr);
    ASSERT_EQ(cmd->name(), "test_auto_reg_cmd");

    auto cmd2 = reg.create("nonexistent_cmd_xyz");
    ASSERT_TRUE(cmd2 == nullptr);

    auto names = reg.registered_commands();
    bool found = false;
    for (auto& n : names) {
        if (n == "test_auto_reg_cmd") { found = true; break; }
    }
    ASSERT_TRUE(found);

    return true;
}

// ============================================================
// 4. Macro: add actions, to_json/from_json round-trip,
//    save/load file round-trip
// ============================================================

TEST(automation_macro_add_actions) {
    Macro m("test_macro");
    ASSERT_EQ(m.name(), "test_macro");
    ASSERT_EQ(m.action_count(), 0);

    MacroAction a1;
    a1.command_name = "cmd_a";
    a1.timestamp = 100;
    a1.parameters["key1"] = "val1";
    m.add_action(a1);

    MacroAction a2;
    a2.command_name = "cmd_b";
    a2.timestamp = 200;
    m.add_action(a2);

    ASSERT_EQ(m.action_count(), 2);
    ASSERT_EQ(m.actions()[0].command_name, "cmd_a");
    ASSERT_EQ(m.actions()[0].parameters.at("key1"), "val1");
    ASSERT_EQ(m.actions()[1].command_name, "cmd_b");
    ASSERT_EQ(m.actions()[1].timestamp, 200);

    m.clear();
    ASSERT_EQ(m.action_count(), 0);

    return true;
}

TEST(automation_macro_json_roundtrip) {
    Macro m("my_macro");

    MacroAction a1;
    a1.command_name = "do_thing";
    a1.timestamp = 42;
    a1.parameters["color"] = "red";
    a1.parameters["size"] = "10";
    m.add_action(a1);

    MacroAction a2;
    a2.command_name = "do_other";
    a2.timestamp = 99;
    m.add_action(a2);

    std::string json = m.to_json();
    auto result = Macro::from_json(json);
    ASSERT_TRUE(result.ok());

    auto& m2 = result.value();
    ASSERT_EQ(m2.name(), "my_macro");
    ASSERT_EQ(m2.action_count(), 2);
    ASSERT_EQ(m2.actions()[0].command_name, "do_thing");
    ASSERT_EQ(m2.actions()[0].timestamp, 42);
    ASSERT_EQ(m2.actions()[0].parameters.at("color"), "red");
    ASSERT_EQ(m2.actions()[0].parameters.at("size"), "10");
    ASSERT_EQ(m2.actions()[1].command_name, "do_other");
    ASSERT_EQ(m2.actions()[1].timestamp, 99);

    return true;
}

TEST(automation_macro_save_load_roundtrip) {
    Macro m("file_macro");
    MacroAction a;
    a.command_name = "file_cmd";
    a.timestamp = 77;
    a.parameters["path"] = "/tmp/test";
    m.add_action(a);

    // Use a temp file path
    auto tmp_path = std::filesystem::temp_directory_path() / "hola_test_macro.json";
    std::string path_str = tmp_path.string();

    auto save_r = m.save(path_str);
    ASSERT_TRUE(save_r.ok());

    auto load_r = Macro::load(path_str);
    ASSERT_TRUE(load_r.ok());

    auto& m2 = load_r.value();
    ASSERT_EQ(m2.name(), "file_macro");
    ASSERT_EQ(m2.action_count(), 1);
    ASSERT_EQ(m2.actions()[0].command_name, "file_cmd");
    ASSERT_EQ(m2.actions()[0].timestamp, 77);
    ASSERT_EQ(m2.actions()[0].parameters.at("path"), "/tmp/test");

    // Cleanup
    std::filesystem::remove(tmp_path);

    return true;
}

// ============================================================
// 5. MacroRecorder: start/stop recording, record_action, take_macro
// ============================================================

TEST(automation_macro_recorder) {
    MacroRecorder recorder;
    ASSERT_TRUE(!recorder.is_recording());

    recorder.start_recording("rec_test");
    ASSERT_TRUE(recorder.is_recording());

    MacroAction a1;
    a1.command_name = "action1";
    a1.timestamp = 10;
    recorder.record_action(a1);

    MacroAction a2;
    a2.command_name = "action2";
    a2.timestamp = 20;
    recorder.record_action(a2);

    ASSERT_EQ(recorder.current_macro().action_count(), 2);
    ASSERT_EQ(recorder.current_macro().name(), "rec_test");

    recorder.stop_recording();
    ASSERT_TRUE(!recorder.is_recording());

    // Actions recorded while not recording should be ignored
    MacroAction a3;
    a3.command_name = "ignored";
    recorder.record_action(a3);
    ASSERT_EQ(recorder.current_macro().action_count(), 2);

    // take_macro transfers ownership
    Macro taken = recorder.take_macro();
    ASSERT_EQ(taken.name(), "rec_test");
    ASSERT_EQ(taken.action_count(), 2);
    ASSERT_EQ(taken.actions()[0].command_name, "action1");
    ASSERT_EQ(taken.actions()[1].command_name, "action2");

    return true;
}

// ============================================================
// 6. LambdaTask: run, state transitions
// ============================================================

TEST(automation_lambda_task_run) {
    bool ran = false;
    auto task = std::make_shared<LambdaTask>(
        "simple_task",
        [&](CancelTokenPtr) -> Result<void> { ran = true; return {}; }
    );

    ASSERT_EQ(task->name(), "simple_task");
    ASSERT_EQ(task->state(), AutoTask::State::Pending);

    auto r = task->run(nullptr);
    ASSERT_TRUE(r.ok());
    ASSERT_TRUE(ran);

    return true;
}

TEST(automation_lambda_task_failure) {
    auto task = std::make_shared<LambdaTask>(
        "fail_task",
        [](CancelTokenPtr) -> Result<void> {
            return Status::internal("something broke", "test");
        }
    );

    auto r = task->run(nullptr);
    ASSERT_TRUE(!r.ok());
    ASSERT_EQ(r.error().code(), StatusCode::Internal);

    return true;
}

// ============================================================
// 7. TaskQueue: enqueue, process_next, process_all,
//    pending/completed/failed counts, signals fire
// ============================================================

TEST(automation_task_queue_enqueue_process_next) {
    TaskQueue queue;
    ASSERT_TRUE(queue.empty());
    ASSERT_EQ(queue.pending_count(), 0);

    int counter = 0;
    queue.enqueue(std::make_shared<LambdaTask>(
        "t1", [&](CancelTokenPtr) -> Result<void> { counter++; return {}; }
    ));
    queue.enqueue(std::make_shared<LambdaTask>(
        "t2", [&](CancelTokenPtr) -> Result<void> { counter += 10; return {}; }
    ));

    ASSERT_EQ(queue.pending_count(), 2);
    ASSERT_TRUE(!queue.empty());

    auto r1 = queue.process_next();
    ASSERT_TRUE(r1.ok());
    ASSERT_EQ(counter, 1);
    ASSERT_EQ(queue.pending_count(), 1);
    ASSERT_EQ(queue.completed_count(), 1);

    auto r2 = queue.process_next();
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(counter, 11);
    ASSERT_EQ(queue.pending_count(), 0);
    ASSERT_EQ(queue.completed_count(), 2);

    // No more tasks
    auto r3 = queue.process_next();
    ASSERT_TRUE(!r3.ok());

    return true;
}

TEST(automation_task_queue_process_all) {
    TaskQueue queue;
    int counter = 0;

    queue.enqueue(std::make_shared<LambdaTask>(
        "a", [&](CancelTokenPtr) -> Result<void> { counter++; return {}; }
    ));
    queue.enqueue(std::make_shared<LambdaTask>(
        "b", [&](CancelTokenPtr) -> Result<void> { counter++; return {}; }
    ));
    queue.enqueue(std::make_shared<LambdaTask>(
        "c", [&](CancelTokenPtr) -> Result<void> { counter++; return {}; }
    ));

    auto r = queue.process_all();
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(counter, 3);
    ASSERT_EQ(queue.completed_count(), 3);
    ASSERT_EQ(queue.pending_count(), 0);

    return true;
}

TEST(automation_task_queue_failed_count) {
    TaskQueue queue;

    queue.enqueue(std::make_shared<LambdaTask>(
        "ok_task", [](CancelTokenPtr) -> Result<void> { return {}; }
    ));
    queue.enqueue(std::make_shared<LambdaTask>(
        "bad_task", [](CancelTokenPtr) -> Result<void> {
            return Status::internal("fail", "test");
        }
    ));
    queue.enqueue(std::make_shared<LambdaTask>(
        "ok_task2", [](CancelTokenPtr) -> Result<void> { return {}; }
    ));

    queue.process_all();

    ASSERT_EQ(queue.completed_count(), 2);
    ASSERT_EQ(queue.failed_count(), 1);
    ASSERT_EQ(queue.pending_count(), 0);

    return true;
}

TEST(automation_task_queue_signals) {
    TaskQueue queue;
    int started = 0, completed = 0, failed = 0;

    queue.on_task_started.connect([&](AutoTaskPtr) { started++; });
    queue.on_task_completed.connect([&](AutoTaskPtr) { completed++; });
    queue.on_task_failed.connect([&](AutoTaskPtr) { failed++; });

    queue.enqueue(std::make_shared<LambdaTask>(
        "good", [](CancelTokenPtr) -> Result<void> { return {}; }
    ));
    queue.enqueue(std::make_shared<LambdaTask>(
        "bad", [](CancelTokenPtr) -> Result<void> {
            return Status::internal("oops", "test");
        }
    ));

    queue.process_all();

    ASSERT_EQ(started, 2);
    ASSERT_EQ(completed, 1);
    ASSERT_EQ(failed, 1);

    return true;
}

TEST(automation_task_queue_clear) {
    TaskQueue queue;
    queue.enqueue(std::make_shared<LambdaTask>(
        "t", [](CancelTokenPtr) -> Result<void> { return {}; }
    ));
    queue.process_next();
    ASSERT_EQ(queue.completed_count(), 1);

    queue.clear();
    ASSERT_EQ(queue.completed_count(), 0);
    ASSERT_EQ(queue.failed_count(), 0);
    ASSERT_EQ(queue.pending_count(), 0);
    ASSERT_TRUE(queue.empty());

    return true;
}

TEST(automation_task_queue_all_tasks) {
    TaskQueue queue;
    queue.enqueue(std::make_shared<LambdaTask>(
        "done", [](CancelTokenPtr) -> Result<void> { return {}; }
    ));
    queue.enqueue(std::make_shared<LambdaTask>(
        "pending_one", [](CancelTokenPtr) -> Result<void> { return {}; }
    ));

    queue.process_next(); // completes "done"

    auto all = queue.all_tasks();
    ASSERT_EQ(static_cast<i32>(all.size()), 2);

    return true;
}
