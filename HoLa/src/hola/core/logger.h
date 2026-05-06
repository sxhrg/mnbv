// hola/core/logger.h - simple logger
#pragma once

#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <string>

namespace hola {

enum class LogLevel : int {
    Trace = 0,
    Debug,
    Info,
    Warn,
    Error,
    Fatal,
    Off
};

class Logger {
public:
    static Logger& instance();

    void set_level(LogLevel level) { level_ = level; }
    LogLevel level() const { return level_; }

    void log(LogLevel level, const char* file, int line, const char* fmt, ...);

private:
    Logger() = default;
    LogLevel level_ = LogLevel::Info;
    std::mutex mutex_;
};

} // namespace hola

#define HOLA_LOG(level, ...) \
    ::hola::Logger::instance().log(level, __FILE__, __LINE__, __VA_ARGS__)

#define HOLA_TRACE(...) HOLA_LOG(::hola::LogLevel::Trace, __VA_ARGS__)
#define HOLA_DEBUG(...) HOLA_LOG(::hola::LogLevel::Debug, __VA_ARGS__)
#define HOLA_INFO(...)  HOLA_LOG(::hola::LogLevel::Info,  __VA_ARGS__)
#define HOLA_WARN(...)  HOLA_LOG(::hola::LogLevel::Warn,  __VA_ARGS__)
#define HOLA_ERROR(...) HOLA_LOG(::hola::LogLevel::Error, __VA_ARGS__)
#define HOLA_FATAL(...) HOLA_LOG(::hola::LogLevel::Fatal, __VA_ARGS__)
