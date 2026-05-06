// hola/diag/log_sink.cpp - Pluggable log sink implementation
#include "hola/diag/log_sink.h"

#include <chrono>
#include <cstdio>

#ifdef _WIN32
#include <windows.h>
#endif

namespace hola::diag {

const char* log_level2_name(LogLevel2 level) {
    switch (level) {
        case LogLevel2::Trace: return "TRACE";
        case LogLevel2::Debug: return "DEBUG";
        case LogLevel2::Info:  return "INFO";
        case LogLevel2::Warn:  return "WARN";
        case LogLevel2::Error: return "ERROR";
        case LogLevel2::Fatal: return "FATAL";
    }
    return "UNKNOWN";
}

// ---- ConsoleLogSink ----

void ConsoleLogSink::write(const LogEntry& entry) {
#ifdef _WIN32
    HANDLE hConsole = GetStdHandle(STD_ERROR_HANDLE);
    WORD color = 7; // default white
    switch (entry.level) {
        case LogLevel2::Trace: color = 8;  break; // dark gray
        case LogLevel2::Debug: color = 7;  break; // white
        case LogLevel2::Info:  color = 10; break; // green
        case LogLevel2::Warn:  color = 14; break; // yellow
        case LogLevel2::Error: color = 12; break; // red
        case LogLevel2::Fatal: color = 79; break; // white on red
    }
    SetConsoleTextAttribute(hConsole, color);
    std::fprintf(stderr, "[%s] %s", log_level2_name(entry.level), entry.message.c_str());
    if (!entry.source.empty())
        std::fprintf(stderr, " (%s)", entry.source.c_str());
    if (!entry.file.empty())
        std::fprintf(stderr, " [%s:%d]", entry.file.c_str(), entry.line);
    std::fprintf(stderr, "\n");
    SetConsoleTextAttribute(hConsole, 7);
#else
    const char* color_code = "\033[0m";
    switch (entry.level) {
        case LogLevel2::Trace: color_code = "\033[90m"; break;
        case LogLevel2::Debug: color_code = "\033[37m"; break;
        case LogLevel2::Info:  color_code = "\033[32m"; break;
        case LogLevel2::Warn:  color_code = "\033[33m"; break;
        case LogLevel2::Error: color_code = "\033[31m"; break;
        case LogLevel2::Fatal: color_code = "\033[41;37m"; break;
    }
    std::fprintf(stderr, "%s[%s] %s", color_code, log_level2_name(entry.level), entry.message.c_str());
    if (!entry.source.empty())
        std::fprintf(stderr, " (%s)", entry.source.c_str());
    if (!entry.file.empty())
        std::fprintf(stderr, " [%s:%d]", entry.file.c_str(), entry.line);
    std::fprintf(stderr, "\033[0m\n");
#endif
}

void ConsoleLogSink::flush() {
    std::fflush(stderr);
}

// ---- FileLogSink ----

FileLogSink::FileLogSink(std::string path)
    : path_(std::move(path))
    , stream_(path_, std::ios::out | std::ios::app) {}

FileLogSink::~FileLogSink() {
    if (stream_.is_open()) {
        stream_.flush();
        stream_.close();
    }
}

void FileLogSink::write(const LogEntry& entry) {
    if (!stream_.is_open()) return;
    stream_ << "[" << log_level2_name(entry.level) << "] "
            << entry.timestamp_ms << " " << entry.message;
    if (!entry.source.empty())
        stream_ << " (" << entry.source << ")";
    if (!entry.file.empty())
        stream_ << " [" << entry.file << ":" << entry.line << "]";
    stream_ << "\n";
    stream_.flush();
}

void FileLogSink::flush() {
    if (stream_.is_open()) stream_.flush();
}

bool FileLogSink::is_open() const {
    return stream_.is_open();
}

// ---- MemoryLogSink ----

void MemoryLogSink::write(const LogEntry& entry) {
    entries_.push_back(entry);
}

void MemoryLogSink::flush() {}

std::span<const LogEntry> MemoryLogSink::entries() const {
    return {entries_.data(), entries_.size()};
}

void MemoryLogSink::clear() {
    entries_.clear();
}

// ---- FilteredSink ----

FilteredSink::FilteredSink(std::shared_ptr<ILogSink> inner, LogLevel2 min_level)
    : inner_(std::move(inner))
    , min_level_(min_level) {}

void FilteredSink::write(const LogEntry& entry) {
    if (static_cast<i32>(entry.level) >= static_cast<i32>(min_level_)) {
        inner_->write(entry);
    }
}

void FilteredSink::flush() {
    inner_->flush();
}

// ---- LogDispatcher ----

LogDispatcher& LogDispatcher::instance() {
    static LogDispatcher inst;
    return inst;
}

u64 LogDispatcher::add_sink(std::shared_ptr<ILogSink> sink) {
    std::lock_guard lock(mutex_);
    u64 id = next_id_++;
    sinks_[id] = std::move(sink);
    return id;
}

Status LogDispatcher::remove_sink(u64 id) {
    std::lock_guard lock(mutex_);
    auto it = sinks_.find(id);
    if (it == sinks_.end()) {
        return Status::not_found("Sink ID not found", "log_dispatcher");
    }
    sinks_.erase(it);
    return {};
}

void LogDispatcher::dispatch(LogEntry entry) {
    std::lock_guard lock(mutex_);
    for (auto& [id, sink] : sinks_) {
        sink->write(entry);
    }
}

void LogDispatcher::flush_all() {
    std::lock_guard lock(mutex_);
    for (auto& [id, sink] : sinks_) {
        sink->flush();
    }
}

void LogDispatcher::clear() {
    std::lock_guard lock(mutex_);
    sinks_.clear();
}

} // namespace hola::diag
