#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "ow2ds/config.h"

#include <cstdint>
#include <optional>
#include <string>

namespace ow2ds::win {

// The folder holding `module`, with a trailing backslash; empty on failure.
// From the module handle, not the working directory, because the game's
// working directory is not the folder the DLL sits in.
std::wstring module_dir(HMODULE module) noexcept;

// Seconds on the performance counter. GetTickCount's 16 ms steps are too
// coarse for a 60 Hz write cap.
double now_seconds() noexcept;

// Reads <dir>ow2ds.ini, writing the default file first when it is missing.
// Falls back to the defaults on any error; `created` reports a new file.
Config load_config(const std::wstring& dir, bool* created = nullptr) noexcept;

// The ini's text (at most 64 KiB); nullopt when missing or unreadable.
std::optional<std::string> read_text_file(const std::wstring& path) noexcept;
// Writes `text` to <path>.tmp, then moves it over <path>, so a crash
// mid-write never leaves a half-written ini. False on failure, with
// GetLastError set.
bool replace_text_file(const std::wstring& path, const std::string& text) noexcept;
// The file's last-write time (FILETIME ticks); 0 when it is missing.
std::uint64_t file_write_time(const std::wstring& path) noexcept;

std::string narrow(const std::wstring& s);

}  // namespace ow2ds::win
