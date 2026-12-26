#pragma once

#include <cstdarg>
#include <cstdio>

namespace tl {

class Log {
public:
    static void Info(const char* fmt, ...) {
        std::va_list args;
        va_start(args, fmt);
        std::fprintf(stdout, "[INFO] ");
        std::vfprintf(stdout, fmt, args);
        std::fprintf(stdout, "\n");
        va_end(args);
    }

    static void Warn(const char* fmt, ...) {
        std::va_list args;
        va_start(args, fmt);
        std::fprintf(stderr, "[WARN] ");
        std::vfprintf(stderr, fmt, args);
        std::fprintf(stderr, "\n");
        va_end(args);
    }

    static void Error(const char* fmt, ...) {
        std::va_list args;
        va_start(args, fmt);
        std::fprintf(stderr, "[ERROR] ");
        std::vfprintf(stderr, fmt, args);
        std::fprintf(stderr, "\n");
        va_end(args);
    }
};

} // namespace tl
