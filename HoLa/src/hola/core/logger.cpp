// hola/core/logger.cpp
#include "hola/core/logger.h"

#include <ctime>

namespace hola {

static const char* level_str(LogLevel l) {
    switch (l) {
        case LogLevel::Trace: return "TRACE";
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO ";
        case LogLevel::Warn:  return "WARN ";
        case LogLevel::Error: return "ERROR";
        case LogLevel::Fatal: return "FATAL";
        default: return "?????";
    }
}

Logger& Logger::instance() {
    static Logger s;
    return s;
}

void Logger::log(LogLevel level, const char* file, int line, const char* fmt, ...) {
    if (level < level_) return;

    char msg[2048];
    va_list args;
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);

    // Extract the basename from the source path for shorter log lines.
    const char* fname = file;
    for (const char* p = file; *p; ++p) {
        if (*p == '/' || *p == '\\') fname = p + 1;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    std::fprintf(stderr, "[%s] %s:%d  %s\n", level_str(level), fname, line, msg);

    if (level == LogLevel::Fatal) {
        std::fflush(stderr);
        std::abort();
    }
}

} // namespace hola
