#include "hola/editing/edit_history.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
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

class DeltaCommand final : public automation::Command {
public:
    DeltaCommand(i32* value, i32 delta, std::string label)
        : value_(value)
        , delta_(delta)
        , label_(std::move(label)) {}

    std::string name() const override { return label_; }

    std::string description() const override {
        return label_ + " delta=" + std::to_string(delta_);
    }

    Result<void> execute() override {
        if (!value_) {
            return Status::failed_precondition("DeltaCommand has no target",
                                              "editing.edit_history_smoke");
        }
        *value_ += delta_;
        return {};
    }

    Result<void> undo() override {
        if (!value_) {
            return Status::failed_precondition("DeltaCommand has no target",
                                              "editing.edit_history_smoke");
        }
        *value_ -= delta_;
        return {};
    }

private:
    i32* value_ = nullptr;
    i32 delta_ = 0;
    std::string label_;
};

void require_ok(const Result<void>& result, const std::string& context) {
    if (!result.ok()) {
        fail(context + ": " + result.error().to_string());
    }
}

void assert_command_history_flow() {
    EditHistory history(4);
    i32 value = 0;
    std::vector<i32> observed_indices;
    history.on_index_changed.connect([&observed_indices](i32 index) {
        observed_indices.push_back(index);
    });

    require_ok(history.execute(std::make_unique<DeltaCommand>(&value, 5, "lift")),
               "execute lift");
    require_ok(history.execute(std::make_unique<DeltaCommand>(&value, 3, "gain")),
               "execute gain");

    require(value == 8, "command execution should mutate the tracked value");
    require(history.count() == 2, "history should expose two snapshots");
    require(history.current_index() == 1, "current snapshot index mismatch after execute");

    const auto snapshots = history.snapshots();
    require(snapshots.size() == 2, "snapshot count mismatch");
    require(snapshots[0].action_name == "lift", "first snapshot action mismatch");
    require(snapshots[1].description == "gain delta=3", "second snapshot description mismatch");
    require(snapshots[0].timestamp > 0 && snapshots[1].timestamp > 0,
            "snapshots should record timestamps");

    require_ok(history.undo(), "undo gain");
    require(value == 5, "undo should revert the last command");
    require(history.current_index() == 0, "current snapshot index mismatch after undo");
    require(history.can_redo(), "redo should be available after undo");

    require_ok(history.goto_snapshot(-1), "goto empty state");
    require(value == 0, "goto_snapshot(-1) should undo all commands");
    require(history.current_index() == -1, "history should point to the empty state");

    require_ok(history.goto_snapshot(1), "goto latest state");
    require(value == 8, "goto latest state should replay all commands");
    require(history.current_index() == 1, "history should point to the latest snapshot");

    require(observed_indices == std::vector<i32>({0, 1, 0, -1, 0, 1}),
            "index change signal sequence mismatch");
}

void assert_branching_and_capacity() {
    EditHistory history(2);
    i32 value = 0;

    require_ok(history.execute(std::make_unique<DeltaCommand>(&value, 1, "base")),
               "execute base");
    require_ok(history.execute(std::make_unique<DeltaCommand>(&value, 2, "trim")),
               "execute trim");
    require_ok(history.undo(), "undo trim");
    require_ok(history.execute(std::make_unique<DeltaCommand>(&value, 4, "ripple")),
               "execute ripple");

    auto snapshots = history.snapshots();
    require(snapshots.size() == 2, "branching should keep two snapshots");
    require(snapshots[0].action_name == "base", "base command should remain after branching");
    require(snapshots[1].action_name == "ripple", "redo branch should be replaced");
    require(value == 5, "branching execution should preserve state");

    require_ok(history.execute(std::make_unique<DeltaCommand>(&value, 8, "roll")),
               "execute roll");
    snapshots = history.snapshots();
    require(snapshots.size() == 2, "capacity should cap snapshot count");
    require(snapshots[0].action_name == "ripple", "oldest retained snapshot mismatch");
    require(snapshots[1].action_name == "roll", "latest retained snapshot mismatch");
    require(history.current_index() == 1, "current index mismatch after capacity trim");

    require_ok(history.goto_snapshot(-1), "goto base state after capacity trim");
    require(value == 1, "evicted commands should remain baked into the document state");
}

void assert_annotation_recording() {
    EditHistory history;

    history.record("timeline_ingest", "Placed 2 item(s) into Sequence");
    require(history.count() == 1, "record should append one annotation snapshot");
    require(history.can_undo(), "annotation snapshots should participate in undo");

    require_ok(history.undo(), "undo annotation");
    require(history.current_index() == -1, "undoing an annotation should move to empty state");

    require_ok(history.redo(), "redo annotation");
    require(history.current_index() == 0, "redoing an annotation should restore the snapshot");
}

} // namespace

int main() {
    assert_command_history_flow();
    assert_branching_and_capacity();
    assert_annotation_recording();
    return 0;
}
