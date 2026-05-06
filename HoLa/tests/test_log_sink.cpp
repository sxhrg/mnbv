// tests/test_log_sink.cpp - Tests for hola::diag log sink system
#include "test_framework.h"
#include "hola/diag/log_sink.h"

using namespace hola;
using namespace hola::diag;

// ============================================================
// ConsoleLogSink tests
// ============================================================

TEST(log_sink_console_write_does_not_crash) {
    ConsoleLogSink sink;
    LogEntry entry;
    entry.level = LogLevel2::Info;
    entry.timestamp_ms = 1000;
    entry.message = "console test";
    entry.source = "unit_test";
    entry.file = "test.cpp";
    entry.line = 42;
    sink.write(entry);
    sink.flush();
    return true;
}

TEST(log_sink_console_all_levels) {
    ConsoleLogSink sink;
    LogLevel2 levels[] = {
        LogLevel2::Trace, LogLevel2::Debug, LogLevel2::Info,
        LogLevel2::Warn, LogLevel2::Error, LogLevel2::Fatal
    };
    for (auto lvl : levels) {
        LogEntry entry;
        entry.level = lvl;
        entry.message = std::string("level ") + log_level2_name(lvl);
        sink.write(entry);
    }
    sink.flush();
    return true;
}

// ============================================================
// MemoryLogSink tests
// ============================================================

TEST(log_sink_memory_write_and_read) {
    MemoryLogSink sink;
    ASSERT_TRUE(sink.entries().empty());

    LogEntry e1;
    e1.level = LogLevel2::Info;
    e1.message = "first";
    sink.write(e1);

    LogEntry e2;
    e2.level = LogLevel2::Error;
    e2.message = "second";
    sink.write(e2);

    auto entries = sink.entries();
    ASSERT_EQ(static_cast<i32>(entries.size()), 2);
    ASSERT_TRUE(entries[0].message == "first");
    ASSERT_TRUE(entries[0].level == LogLevel2::Info);
    ASSERT_TRUE(entries[1].message == "second");
    ASSERT_TRUE(entries[1].level == LogLevel2::Error);
    return true;
}

TEST(log_sink_memory_clear) {
    MemoryLogSink sink;
    LogEntry e;
    e.message = "temp";
    sink.write(e);
    ASSERT_EQ(static_cast<i32>(sink.entries().size()), 1);
    sink.clear();
    ASSERT_TRUE(sink.entries().empty());
    return true;
}

// ============================================================
// FilteredSink tests
// ============================================================

TEST(log_sink_filtered_blocks_below_min) {
    auto mem = std::make_shared<MemoryLogSink>();
    FilteredSink filtered(mem, LogLevel2::Warn);

    LogEntry trace_entry;
    trace_entry.level = LogLevel2::Trace;
    trace_entry.message = "should be blocked";
    filtered.write(trace_entry);

    LogEntry debug_entry;
    debug_entry.level = LogLevel2::Debug;
    debug_entry.message = "should be blocked";
    filtered.write(debug_entry);

    LogEntry info_entry;
    info_entry.level = LogLevel2::Info;
    info_entry.message = "should be blocked";
    filtered.write(info_entry);

    ASSERT_TRUE(mem->entries().empty());
    return true;
}

TEST(log_sink_filtered_passes_at_and_above_min) {
    auto mem = std::make_shared<MemoryLogSink>();
    FilteredSink filtered(mem, LogLevel2::Warn);

    LogEntry warn_entry;
    warn_entry.level = LogLevel2::Warn;
    warn_entry.message = "warning";
    filtered.write(warn_entry);

    LogEntry error_entry;
    error_entry.level = LogLevel2::Error;
    error_entry.message = "error";
    filtered.write(error_entry);

    LogEntry fatal_entry;
    fatal_entry.level = LogLevel2::Fatal;
    fatal_entry.message = "fatal";
    filtered.write(fatal_entry);

    ASSERT_EQ(static_cast<i32>(mem->entries().size()), 3);
    ASSERT_TRUE(mem->entries()[0].message == "warning");
    ASSERT_TRUE(mem->entries()[1].message == "error");
    ASSERT_TRUE(mem->entries()[2].message == "fatal");
    return true;
}

TEST(log_sink_filtered_flush_propagates) {
    auto mem = std::make_shared<MemoryLogSink>();
    FilteredSink filtered(mem, LogLevel2::Info);
    filtered.flush(); // should not crash
    return true;
}

// ============================================================
// LogDispatcher tests
// ============================================================

TEST(log_dispatcher_add_and_dispatch) {
    auto& disp = LogDispatcher::instance();
    disp.clear();

    auto mem = std::make_shared<MemoryLogSink>();
    u64 id = disp.add_sink(mem);
    ASSERT_TRUE(id > 0);

    LogEntry entry;
    entry.level = LogLevel2::Info;
    entry.message = "dispatched";
    disp.dispatch(entry);

    ASSERT_EQ(static_cast<i32>(mem->entries().size()), 1);
    ASSERT_TRUE(mem->entries()[0].message == "dispatched");

    disp.clear();
    return true;
}

TEST(log_dispatcher_multiple_sinks) {
    auto& disp = LogDispatcher::instance();
    disp.clear();

    auto mem1 = std::make_shared<MemoryLogSink>();
    auto mem2 = std::make_shared<MemoryLogSink>();
    disp.add_sink(mem1);
    disp.add_sink(mem2);

    LogEntry entry;
    entry.level = LogLevel2::Warn;
    entry.message = "broadcast";
    disp.dispatch(entry);

    ASSERT_EQ(static_cast<i32>(mem1->entries().size()), 1);
    ASSERT_EQ(static_cast<i32>(mem2->entries().size()), 1);
    ASSERT_TRUE(mem1->entries()[0].message == "broadcast");
    ASSERT_TRUE(mem2->entries()[0].message == "broadcast");

    disp.clear();
    return true;
}

TEST(log_dispatcher_remove_sink) {
    auto& disp = LogDispatcher::instance();
    disp.clear();

    auto mem = std::make_shared<MemoryLogSink>();
    u64 id = disp.add_sink(mem);

    auto status = disp.remove_sink(id);
    ASSERT_TRUE(status.ok());

    LogEntry entry;
    entry.level = LogLevel2::Info;
    entry.message = "after remove";
    disp.dispatch(entry);

    ASSERT_TRUE(mem->entries().empty());

    disp.clear();
    return true;
}

TEST(log_dispatcher_remove_nonexistent) {
    auto& disp = LogDispatcher::instance();
    disp.clear();

    auto status = disp.remove_sink(99999);
    ASSERT_TRUE(!status.ok());
    ASSERT_TRUE(status.code() == StatusCode::NotFound);

    disp.clear();
    return true;
}

TEST(log_dispatcher_flush_all) {
    auto& disp = LogDispatcher::instance();
    disp.clear();

    auto mem = std::make_shared<MemoryLogSink>();
    disp.add_sink(mem);
    disp.flush_all(); // should not crash

    disp.clear();
    return true;
}

TEST(log_dispatcher_clear_removes_all) {
    auto& disp = LogDispatcher::instance();
    disp.clear();

    auto mem = std::make_shared<MemoryLogSink>();
    disp.add_sink(mem);
    disp.clear();

    LogEntry entry;
    entry.level = LogLevel2::Info;
    entry.message = "after clear";
    disp.dispatch(entry);

    ASSERT_TRUE(mem->entries().empty());
    return true;
}

// ============================================================
// LogLevel2 name tests
// ============================================================

TEST(log_level2_name_strings) {
    ASSERT_TRUE(std::string(log_level2_name(LogLevel2::Trace)) == "TRACE");
    ASSERT_TRUE(std::string(log_level2_name(LogLevel2::Debug)) == "DEBUG");
    ASSERT_TRUE(std::string(log_level2_name(LogLevel2::Info))  == "INFO");
    ASSERT_TRUE(std::string(log_level2_name(LogLevel2::Warn))  == "WARN");
    ASSERT_TRUE(std::string(log_level2_name(LogLevel2::Error)) == "ERROR");
    ASSERT_TRUE(std::string(log_level2_name(LogLevel2::Fatal)) == "FATAL");
    return true;
}
