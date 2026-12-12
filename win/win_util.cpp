#include "win_util.h"

#include <vector>

namespace ow2ds::win {
namespace {

// An ini file larger than this is not ours to read.
constexpr DWORD kMaxConfigBytes = 64 * 1024;

std::optional<std::string> read_small_file(const std::wstring& path) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return std::nullopt;
    std::string text;
    LARGE_INTEGER size{};
    if (GetFileSizeEx(f, &size) && size.QuadPart >= 0 && size.QuadPart <= kMaxConfigBytes) {
        text.resize(static_cast<std::size_t>(size.QuadPart));
        DWORD got = 0;
        if (!text.empty() && !ReadFile(f, text.data(), static_cast<DWORD>(text.size()), &got, nullptr)) {
            got = 0;
        }
        text.resize(got);
    }
    CloseHandle(f);
    return text;
}

bool write_new_file(const std::wstring& path, const std::string& text) {
    // CREATE_NEW so two processes starting at once cannot clobber each other.
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const BOOL ok = WriteFile(f, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
    CloseHandle(f);
    return ok && written == text.size();
}

}  // namespace

std::wstring module_dir(HMODULE module) noexcept {
    try {
        std::vector<wchar_t> buf(MAX_PATH);
        for (;;) {
            const DWORD n = GetModuleFileNameW(module, buf.data(), static_cast<DWORD>(buf.size()));
            if (n == 0) return {};
            if (n < buf.size()) {
                std::wstring path(buf.data(), n);
                const auto slash = path.find_last_of(L"\\/");
                if (slash == std::wstring::npos) return {};
                return path.substr(0, slash + 1);
            }
            if (buf.size() >= 32768) return {};
            buf.resize(buf.size() * 2);
        }
    } catch (...) {
        return {};
    }
}

double now_seconds() noexcept {
    static const double frequency = [] {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return static_cast<double>(f.QuadPart);
    }();
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    return static_cast<double>(c.QuadPart) / frequency;
}

Config load_config(const std::wstring& dir, bool* created) noexcept {
    if (created != nullptr) *created = false;
    try {
        if (dir.empty()) return Config{};
        const std::wstring path = dir + L"ow2ds.ini";
        if (auto text = read_small_file(path)) return parse_config(*text);
        const std::string defaults = default_config_text();
        if (write_new_file(path, defaults) && created != nullptr) *created = true;
        return parse_config(defaults);
    } catch (...) {
        return Config{};
    }
}

std::optional<std::string> read_text_file(const std::wstring& path) noexcept {
    try {
        return read_small_file(path);
    } catch (...) {
        return std::nullopt;
    }
}

bool replace_text_file(const std::wstring& path, const std::string& text) noexcept {
    try {
        const std::wstring tmp = path + L".tmp";
        HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        const BOOL ok = WriteFile(f, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
        const BOOL flushed = ok && FlushFileBuffers(f);
        CloseHandle(f);
        if (!flushed || written != text.size()) {
            DeleteFileW(tmp.c_str());
            return false;
        }
        if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            const DWORD error = GetLastError();
            DeleteFileW(tmp.c_str());
            SetLastError(error);
            return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

std::uint64_t file_write_time(const std::wstring& path) noexcept {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) return 0;
    return (static_cast<std::uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32) |
           data.ftLastWriteTime.dwLowDateTime;
}

std::string narrow(const std::wstring& s) {
    if (s.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0,
                                      nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n, nullptr,
                        nullptr);
    return out;
}

}  // namespace ow2ds::win
