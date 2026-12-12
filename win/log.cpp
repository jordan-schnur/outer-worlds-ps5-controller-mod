#include "log.h"

#include <cstdarg>
#include <cstdio>

namespace ow2ds::win {

Log::Log() noexcept { InitializeSRWLock(&lock_); }

void Log::open(const std::wstring& path) noexcept {
    AcquireSRWLockExclusive(&lock_);
    if (file_ == INVALID_HANDLE_VALUE) {
        file_ = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, nullptr);
    }
    ReleaseSRWLockExclusive(&lock_);
}

void Log::write(const char* format, ...) noexcept {
    char line[1024];
    SYSTEMTIME t{};
    GetLocalTime(&t);
    int n = std::snprintf(line, sizeof(line), "%02u:%02u:%02u.%03u ", t.wHour, t.wMinute,
                          t.wSecond, t.wMilliseconds);
    if (n < 0) return;
    va_list args;
    va_start(args, format);
    const int m = std::vsnprintf(line + n, sizeof(line) - n - 2, format, args);
    va_end(args);
    if (m < 0) return;
    n += m;
    if (n > static_cast<int>(sizeof(line)) - 3) n = static_cast<int>(sizeof(line)) - 3;
    line[n++] = '\r';
    line[n++] = '\n';

    AcquireSRWLockExclusive(&lock_);
    if (file_ != INVALID_HANDLE_VALUE && !capped_) {
        static const char kCapped[] = "log size limit reached; further messages dropped\r\n";
        const bool last = written_ + n > kMaxBytes;
        const char* data = last ? kCapped : line;
        const DWORD size = last ? static_cast<DWORD>(sizeof(kCapped) - 1) : static_cast<DWORD>(n);
        DWORD done = 0;
        WriteFile(file_, data, size, &done, nullptr);
        written_ += done;
        capped_ = last;
    }
    ReleaseSRWLockExclusive(&lock_);
}

Log& log() noexcept {
    static Log instance;
    return instance;
}

}  // namespace ow2ds::win
