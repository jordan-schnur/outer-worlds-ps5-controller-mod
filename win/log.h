#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdint>
#include <string>

namespace ow2ds::win {

// ow2ds.log beside the DLL. Every call is safe from any thread and does
// nothing when the log is closed; nothing here throws.
class Log {
public:
    // Stops writing past this, so a chatty pipe client cannot fill the disk.
    static constexpr std::uint64_t kMaxBytes = 1024 * 1024;

    Log() noexcept;
    // Truncates the file.
    void open(const std::wstring& path) noexcept;
    void write(const char* format, ...) noexcept;

private:
    SRWLOCK lock_;
    HANDLE file_ = INVALID_HANDLE_VALUE;
    std::uint64_t written_ = 0;
    bool capped_ = false;
};

Log& log() noexcept;

}  // namespace ow2ds::win
