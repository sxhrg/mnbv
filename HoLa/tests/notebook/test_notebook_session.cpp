// tests/notebook/test_notebook_session.cpp
// 专题01 "交互式 Notebook 内核" 集成测试

#include "hola/notebook/notebook_session.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"

#include <cassert>
#include <iostream>
#include <string>

using namespace hola::notebook;
using namespace hola;

// ---------------------------------------------------------------------------
// 1. test_cell_creation
// ---------------------------------------------------------------------------
bool test_cell_creation() {
    Cell cell(CellType::Code, "print('hello')");

    if (cell.id().is_nil()) {
        std::cout << "FAIL test_cell_creation: id is null\n";
        return false;
    }
    if (cell.type() != CellType::Code) {
        std::cout << "FAIL test_cell_creation: wrong type\n";
        return false;
    }
    if (cell.state() != CellState::Idle) {
        std::cout << "FAIL test_cell_creation: state not Idle\n";
        return false;
    }
    if (cell.source() != "print('hello')") {
        std::cout << "FAIL test_cell_creation: wrong source\n";
        return false;
    }
    std::cout << "PASS test_cell_creation\n";
    return true;
}

// ---------------------------------------------------------------------------
// 2. test_cell_serialize_deserialize
// ---------------------------------------------------------------------------
bool test_cell_serialize_deserialize() {
    Cell cell(CellType::Markdown, "# Hello");
    cell.set_metadata("author", "tester");

    CellOutput out;
    out.mime_type = "text/plain";
    out.data      = "result";
    cell.append_output(out);

    JsonWriter w;
    Status s = cell.serialize(w);
    if (!s.ok()) {
        std::cout << "FAIL test_cell_serialize_deserialize: serialize failed: "
                  << s.message() << "\n";
        return false;
    }

    std::string json = w.to_string();
    JsonReader r(json);
    auto tok0 = r.next();
    if (tok0 != JsonReader::Token::ObjectBegin) {
        std::cout << "FAIL test_cell_serialize_deserialize: expected ObjectBegin\n";
        return false;
    }
    auto res = Cell::deserialize(r);
    if (!res.ok()) {
        std::cout << "FAIL test_cell_serialize_deserialize: deserialize failed: "
                  << res.error().message() << "\n";
        return false;
    }

    const Cell& c2 = res.value();
    if (c2.id()     != cell.id())     { std::cout << "FAIL test_cell_serialize_deserialize: id mismatch\n";     return false; }
    if (c2.type()   != cell.type())   { std::cout << "FAIL test_cell_serialize_deserialize: type mismatch\n";   return false; }
    if (c2.source() != cell.source()) { std::cout << "FAIL test_cell_serialize_deserialize: source mismatch\n"; return false; }
    if (c2.outputs().size() != 1)     { std::cout << "FAIL test_cell_serialize_deserialize: outputs size\n";    return false; }
    if (c2.outputs()[0].mime_type != "text/plain") {
        std::cout << "FAIL test_cell_serialize_deserialize: output mime_type\n";
        return false;
    }
    if (c2.get_metadata("author") != "tester") {
        std::cout << "FAIL test_cell_serialize_deserialize: metadata mismatch\n";
        return false;
    }

    std::cout << "PASS test_cell_serialize_deserialize\n";
    return true;
}

// ---------------------------------------------------------------------------
// 3. test_session_add_remove_cell
// ---------------------------------------------------------------------------
bool test_session_add_remove_cell() {
    NotebookSession session;

    auto r1 = session.add_cell(CellType::Code, "a = 1");
    auto r2 = session.add_cell(CellType::Code, "b = 2");
    if (!r1.ok() || !r2.ok()) {
        std::cout << "FAIL test_session_add_remove_cell: add_cell failed\n";
        return false;
    }
    if (session.cell_count() != 2) {
        std::cout << "FAIL test_session_add_remove_cell: expected 2, got "
                  << session.cell_count() << "\n";
        return false;
    }

    auto rm = session.remove_cell(r1.value());
    if (!rm.ok()) {
        std::cout << "FAIL test_session_add_remove_cell: remove_cell failed\n";
        return false;
    }
    if (session.cell_count() != 1) {
        std::cout << "FAIL test_session_add_remove_cell: expected 1 after remove, got "
                  << session.cell_count() << "\n";
        return false;
    }

    std::cout << "PASS test_session_add_remove_cell\n";
    return true;
}

// ---------------------------------------------------------------------------
// 4. test_session_execute_cell
// ---------------------------------------------------------------------------
bool test_session_execute_cell() {
    NotebookSession session;

    auto ra = session.add_cell(CellType::Code, "x = 1 + 2");
    if (!ra.ok()) {
        std::cout << "FAIL test_session_execute_cell: add_cell failed\n";
        return false;
    }

    auto re = session.execute_cell(ra.value());
    if (!re.ok()) {
        std::cout << "FAIL test_session_execute_cell: execute_cell failed: "
                  << re.error().message() << "\n";
        return false;
    }

    const CellExecutionTrace& trace = re.value();
    if (trace.final_state != CellState::Success) {
        std::cout << "FAIL test_session_execute_cell: final_state not Success\n";
        return false;
    }
    if (trace.outputs.empty()) {
        std::cout << "FAIL test_session_execute_cell: outputs is empty\n";
        return false;
    }
    if (trace.execution_count != 1) {
        std::cout << "FAIL test_session_execute_cell: execution_count expected 1, got "
                  << trace.execution_count << "\n";
        return false;
    }

    std::cout << "PASS test_session_execute_cell\n";
    return true;
}

// ---------------------------------------------------------------------------
// 5. test_session_move_cell
// ---------------------------------------------------------------------------
bool test_session_move_cell() {
    NotebookSession session;

    auto r0 = session.add_cell(CellType::Code, "cell0");
    auto r1 = session.add_cell(CellType::Code, "cell1");
    auto r2 = session.add_cell(CellType::Code, "cell2");
    if (!r0.ok() || !r1.ok() || !r2.ok()) {
        std::cout << "FAIL test_session_move_cell: add_cell failed\n";
        return false;
    }

    CellId id0 = r0.value();
    CellId id1 = r1.value();
    CellId id2 = r2.value();

    // move cell2 (index 2) to index 0
    auto mv = session.move_cell(id2, 0);
    if (!mv.ok()) {
        std::cout << "FAIL test_session_move_cell: move_cell failed: "
                  << mv.error().message() << "\n";
        return false;
    }

    // expected order: id2, id0, id1
    const auto& order = session.cell_order();
    if (order.size() != 3) {
        std::cout << "FAIL test_session_move_cell: order size != 3\n";
        return false;
    }
    if (order[0] != id2 || order[1] != id0 || order[2] != id1) {
        std::cout << "FAIL test_session_move_cell: order incorrect\n";
        return false;
    }

    std::cout << "PASS test_session_move_cell\n";
    return true;
}

// ---------------------------------------------------------------------------
// 6. test_variable_snapshot
// ---------------------------------------------------------------------------
bool test_variable_snapshot() {
    NotebookSession session;

    auto r0 = session.add_cell(CellType::Code, "a = 42");
    auto r1 = session.add_cell(CellType::Code, "b = 'hello'");
    if (!r0.ok() || !r1.ok()) {
        std::cout << "FAIL test_variable_snapshot: add_cell failed\n";
        return false;
    }

    auto e0 = session.execute_cell(r0.value());
    auto e1 = session.execute_cell(r1.value());
    if (!e0.ok() || !e1.ok()) {
        std::cout << "FAIL test_variable_snapshot: execute_cell failed\n";
        return false;
    }

    auto snap = session.capture_snapshot();
    if (!snap.ok()) {
        std::cout << "FAIL test_variable_snapshot: capture_snapshot failed: "
                  << snap.error().message() << "\n";
        return false;
    }

    if (snap.value().variable_count() < 2) {
        std::cout << "FAIL test_variable_snapshot: expected >= 2 variables, got "
                  << snap.value().variable_count() << "\n";
        return false;
    }

    std::cout << "PASS test_variable_snapshot\n";
    return true;
}

// ---------------------------------------------------------------------------
// 7. test_recovery_record
// ---------------------------------------------------------------------------
bool test_recovery_record() {
    NotebookSession session;

    auto r0 = session.add_cell(CellType::Code, "x = 1");
    auto r1 = session.add_cell(CellType::Code, "y = 2");
    if (!r0.ok() || !r1.ok()) {
        std::cout << "FAIL test_recovery_record: add_cell failed\n";
        return false;
    }

    session.execute_cell(r0.value());
    session.execute_cell(r1.value());

    auto rec = session.create_recovery(RecoveryReason::AutoSave);
    if (!rec.ok()) {
        std::cout << "FAIL test_recovery_record: create_recovery failed: "
                  << rec.error().message() << "\n";
        return false;
    }

    const RecoveryRecord& rr = rec.value();
    if (rr.cell_count() != 2) {
        std::cout << "FAIL test_recovery_record: cell_count expected 2, got "
                  << rr.cell_count() << "\n";
        return false;
    }
    if (rr.state() != RecoveryState::Committed) {
        std::cout << "FAIL test_recovery_record: state not Committed\n";
        return false;
    }

    std::cout << "PASS test_recovery_record\n";
    return true;
}

// ---------------------------------------------------------------------------
// 8. test_session_serialize_deserialize
// ---------------------------------------------------------------------------
bool test_session_serialize_deserialize() {
    NotebookSession session;
    session.set_title("My Notebook");

    auto r0 = session.add_cell(CellType::Code, "a = 1");
    auto r1 = session.add_cell(CellType::Markdown, "## Section");
    if (!r0.ok() || !r1.ok()) {
        std::cout << "FAIL test_session_serialize_deserialize: add_cell failed\n";
        return false;
    }

    session.execute_cell(r0.value());

    JsonWriter w;
    Status s = session.serialize(w);
    if (!s.ok()) {
        std::cout << "FAIL test_session_serialize_deserialize: serialize failed: "
                  << s.message() << "\n";
        return false;
    }

    std::string json = w.to_string();
    JsonReader r(json);
    auto tok1 = r.next();
    if (tok1 != JsonReader::Token::ObjectBegin) {
        std::cout << "FAIL test_session_serialize_deserialize: expected ObjectBegin\n";
        return false;
    }
    auto res = NotebookSession::deserialize(r);
    if (!res.ok()) {
        std::cout << "FAIL test_session_serialize_deserialize: deserialize failed: "
                  << res.error().message() << "\n";
        return false;
    }

    const NotebookSession& s2 = res.value();
    if (s2.cell_count() != 2) {
        std::cout << "FAIL test_session_serialize_deserialize: cell_count expected 2, got "
                  << s2.cell_count() << "\n";
        return false;
    }
    if (s2.execution_count() != session.execution_count()) {
        std::cout << "FAIL test_session_serialize_deserialize: execution_count mismatch\n";
        return false;
    }
    if (s2.title() != "My Notebook") {
        std::cout << "FAIL test_session_serialize_deserialize: title mismatch\n";
        return false;
    }

    std::cout << "PASS test_session_serialize_deserialize\n";
    return true;
}

// ---------------------------------------------------------------------------
// 9. test_apply_recovery
// ---------------------------------------------------------------------------
bool test_apply_recovery() {
    NotebookSession session;

    auto r0 = session.add_cell(CellType::Code, "a = 1");
    auto r1 = session.add_cell(CellType::Code, "b = 2");
    auto r2 = session.add_cell(CellType::Code, "c = 3");
    if (!r0.ok() || !r1.ok() || !r2.ok()) {
        std::cout << "FAIL test_apply_recovery: add_cell failed\n";
        return false;
    }

    auto rec = session.create_recovery(RecoveryReason::Checkpoint);
    if (!rec.ok()) {
        std::cout << "FAIL test_apply_recovery: create_recovery failed: "
                  << rec.error().message() << "\n";
        return false;
    }
    RecoveryId rid = rec.value().id();

    // remove all cells
    session.remove_cell(r0.value());
    session.remove_cell(r1.value());
    session.remove_cell(r2.value());

    if (session.cell_count() != 0) {
        std::cout << "FAIL test_apply_recovery: expected 0 cells after removal\n";
        return false;
    }

    auto ap = session.apply_recovery(rid);
    if (!ap.ok()) {
        std::cout << "FAIL test_apply_recovery: apply_recovery failed: "
                  << ap.error().message() << "\n";
        return false;
    }

    if (session.cell_count() != 3) {
        std::cout << "FAIL test_apply_recovery: expected 3 cells after recovery, got "
                  << session.cell_count() << "\n";
        return false;
    }

    std::cout << "PASS test_apply_recovery\n";
    return true;
}

// ---------------------------------------------------------------------------
// main
// ---------------------------------------------------------------------------
int main() {
    std::cout << "=== Notebook Session Integration Tests ===\n\n";

    int passed = 0;
    int failed = 0;

    auto run = [&](bool (*fn)(), const char* name) {
        (void)name;
        if (fn()) ++passed;
        else       ++failed;
    };

    run(test_cell_creation,                "test_cell_creation");
    run(test_cell_serialize_deserialize,   "test_cell_serialize_deserialize");
    run(test_session_add_remove_cell,      "test_session_add_remove_cell");
    run(test_session_execute_cell,         "test_session_execute_cell");
    run(test_session_move_cell,            "test_session_move_cell");
    run(test_variable_snapshot,            "test_variable_snapshot");
    run(test_recovery_record,              "test_recovery_record");
    run(test_session_serialize_deserialize,"test_session_serialize_deserialize");
    run(test_apply_recovery,               "test_apply_recovery");

    std::cout << "\n=== Results: " << passed << " passed, " << failed << " failed ===\n";
    return failed == 0 ? 0 : 1;
}
