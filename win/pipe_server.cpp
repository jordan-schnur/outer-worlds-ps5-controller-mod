#include "pipe_server.h"

#include "log.h"
#include "runtime.h"
#include "win_util.h"

#include "ow2ds/command.h"
#include "ow2ds/line_buffer.h"
#include "ow2ds/rate_limit.h"
#include "ow2ds/settings_protocol.h"

#include <string>

namespace ow2ds::win {
namespace {

constexpr DWORD kReadChunk = 512;
constexpr DWORD kPipeBuffer = 4096;
// A `list` answer is about 80 lines of under 60 bytes.
constexpr DWORD kReplyBuffer = 16384;

enum class Role { Commands, Settings };
// Another copy of the game (or a stale one) can hold the pipe name; retry
// slowly rather than spinning.
constexpr DWORD kRetryMs = 5000;
constexpr std::size_t kLoggedLineChars = 80;

std::string printable(const std::string& line) {
    std::string out;
    for (const char c : line.substr(0, kLoggedLineChars)) {
        out.push_back(c >= 0x20 && c < 0x7F ? c : '?');
    }
    if (line.size() > kLoggedLineChars) out += "...";
    return out;
}

class RejectLog {
public:
    void rejected(const std::string& line) {
        if (allow()) log().write("rejected pipe line: \"%s\"", printable(line).c_str());
    }
    void overlong(std::size_t count) {
        if (allow()) {
            log().write("dropped %llu overlong pipe line(s)", static_cast<unsigned long long>(count));
        }
    }

private:
    bool allow() {
        std::uint64_t suppressed = 0;
        if (!limit_.allow(now_seconds(), suppressed)) return false;
        if (suppressed != 0) {
            log().write("%llu rejected pipe lines not shown",
                        static_cast<unsigned long long>(suppressed));
        }
        return true;
    }

    RateLimit limit_{10, 60.0};
};

// Blocks only this thread, and only while the client leaves its answers
// unread; a client that disconnects ends the wait with an error.
bool write_line(HANDLE pipe, const std::string& line) {
    const std::string text = line + "\n";
    DWORD written = 0;
    return WriteFile(pipe, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) &&
           written == text.size();
}

void serve_client(HANDLE pipe, Runtime& runtime, RejectLog& reporter, Role role) {
    LineBuffer lines;
    char chunk[kReadChunk];
    for (;;) {
        DWORD got = 0;
        if (!ReadFile(pipe, chunk, kReadChunk, &got, nullptr)) return;  // client gone
        for (const std::string& line : lines.feed(std::string_view(chunk, got))) {
            if (const auto request = parse_settings_request(line)) {
                // The command pipe's client (the Lua mod) never reads, so it
                // gets no answers; errors are logged by the runtime.
                const std::vector<std::string> answer = runtime.settings_request(*request);
                if (role == Role::Settings)
                    for (const std::string& a : answer)
                        if (!write_line(pipe, a)) return;
            } else if (const auto command = parse_command(line)) {
                if (role == Role::Commands) {
                    runtime.post_command(*command);
                } else if (std::holds_alternative<HelloCommand>(*command)) {
                    if (!write_line(pipe, "hello 2")) return;
                } else {
                    reporter.rejected(line);
                    if (!write_line(pipe, "error device commands go to \\\\.\\pipe\\ow2ds")) return;
                }
            } else {
                reporter.rejected(line);
                if (role == Role::Settings && !write_line(pipe, "error not a line of the protocol"))
                    return;
            }
        }
        if (const std::size_t dropped = lines.take_dropped()) reporter.overlong(dropped);
    }
}

void serve(Runtime& runtime, Role role) {
    const wchar_t* name = role == Role::Commands ? kPipeName : kSettingsPipeName;
    const DWORD access = role == Role::Commands ? PIPE_ACCESS_INBOUND : PIPE_ACCESS_DUPLEX;
    const DWORD out_buffer = role == Role::Commands ? 0 : kReplyBuffer;
    const char* label = role == Role::Commands ? "pipe" : "settings pipe";
    RejectLog reporter;
    bool reported_failure = false;
    for (;;) {
        // Local only. The command pipe is inbound only: it accepts commands
        // from this machine and sends nothing back. The settings pipe answers
        // settings lines and nothing else. FIRST_PIPE_INSTANCE makes creation
        // fail if another process already owns the name, so a client can
        // never be talking to an impostor while we also serve. Our own
        // previous instance is always closed before this runs.
        HANDLE pipe = CreateNamedPipeW(
            name, access | FILE_FLAG_FIRST_PIPE_INSTANCE,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1,
            out_buffer, kPipeBuffer, 0, nullptr);
        if (pipe == INVALID_HANDLE_VALUE) {
            const DWORD error = GetLastError();
            if (!reported_failure) {
                if (error == ERROR_ACCESS_DENIED) {
                    log().write("%s name in use (another process, or a client still closing); retrying every %lu s",
                                label, kRetryMs / 1000);
                } else {
                    log().write("cannot create the %s (error %lu); retrying every %lu s", label, error,
                                kRetryMs / 1000);
                }
                reported_failure = true;
            }
            Sleep(kRetryMs);
            continue;
        }
        reported_failure = false;

        const bool connected =
            ConnectNamedPipe(pipe, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED;
        if (connected) {
            if (role == Role::Commands) {
                log().write("pipe client connected");
                serve_client(pipe, runtime, reporter, role);
                runtime.post_client_gone();
            } else {
                serve_client(pipe, runtime, reporter, role);
                FlushFileBuffers(pipe);  // the client may not have read the last answer yet
            }
            DisconnectNamedPipe(pipe);
        }
        CloseHandle(pipe);
    }
}

}  // namespace

void serve_pipe(Runtime& runtime) noexcept {
    // The pipe is an optional extra: if it fails for good the pad itself
    // keeps working, so the thread just ends.
    try {
        serve(runtime, Role::Commands);
    } catch (...) {
        log().write("pipe server stopped after an unexpected error");
    }
}

void serve_settings_pipe(Runtime& runtime) noexcept {
    try {
        serve(runtime, Role::Settings);
    } catch (...) {
        log().write("settings pipe stopped after an unexpected error");
    }
}

}  // namespace ow2ds::win
