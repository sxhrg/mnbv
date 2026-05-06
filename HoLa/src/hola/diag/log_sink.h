// hola/diag/log_sink.h - Pluggable log sink system
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <string>
#include <vector>
#include <memory>
#include <mutex>
#include <span>
#include <unordered_map>
#include <fstream>

namespace hola::diag {

enum class LogLevel2 : i32 {
    Trace = 0,
    Debug,
    Info,
    Warn,
    Error,
    Fatal
};

const char* log_level2_name(LogLevel2 level);

struct LogEntry {
    LogLevel2 level = LogLevel2::Info;
    i64 timestamp_ms = 0;
    std::string message;
    std::string source;
    std::string file;
    i32 line = 0;
};

// Abstract sink interface
class ILogSink {
public:
    virtual ~ILogSink() = default;
    virtual void write(const LogEntry& entry) = 0;
    virtual void flush() = 0;
};

// Console output with color formatting
class ConsoleLogSink : public ILogSink {
public:
    void write(const LogEntry& entry) override;
    void flush() override;
};

// File output with auto-flush
class FileLogSink : public ILogSink {
public:
    explicit FileLogSink(std::string path);
    ~FileLogSink() override;

    void write(const LogEntry& entry) override;
    void flush() override;

    bool is_open() const;

private:
    std::string path_;
    std::ofstream stream_;
};

// In-memory buffer for testing
class MemoryLogSink : public ILogSink {
public:
    void write(const LogEntry& entry) override;
    void flush() override;

    std::span<const LogEntry> entries() const;
    void clear();

private:
    std::vector<LogEntry> entries_;
};

// Filter wrapper that only forwards entries >= min_level
class FilteredSink : public ILogSink {
public:
    FilteredSink(std::shared_ptr<ILogSink> inner, LogLevel2 min_level);

    void write(const LogEntry& entry) override;
    void flush() override;

private:
    std::shared_ptr<ILogSink> inner_;
    LogLevel2 min_level_;
};

// Singleton dispatcher that fans out to all registered sinks
class LogDispatcher {
public:
    static LogDispatcher& instance();

    u64 add_sink(std::shared_ptr<ILogSink> sink);
    Status remove_sink(u64 id);
    void dispatch(LogEntry entry);
    void flush_all();
    void clear();

private:
    LogDispatcher() = default;
    std::mutex mutex_;
    std::unordered_map<u64, std::shared_ptr<ILogSink>> sinks_;
    u64 next_id_ = 1;
};

} // namespace hola::diag
