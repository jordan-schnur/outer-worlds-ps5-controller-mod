#include "pipe_server.h"

#include "log.h"
#include "runtime.h"
#include "win_util.h"

#include "ow2ds/command.h"
#include "ow2ds/line_buffer.h"
#include "ow2ds/rate_limit.h"

#include <string>

namespace ow2ds::win {
namespace {

constexpr DWORD kReadChunk = 512;
constexpr DWORD kPipeBuffer = 4096;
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

void serve_client(HANDLE pipe, Runtime& runtime, RejectLog& reporter) {
    LineBuffer lines;
    char chunk[kReadChunk];
    for (;;) {
        DWORD got = 0;
        if (!ReadFile(pipe, chunk, kReadChunk, &got, nullptr)) return;  // client gone
        for (const std::string& line : lines.feed(std::string_view(chunk, got))) {
            if (const auto command = parse_command(line)) {
                runtime.post_command(*command);
            } else {
                reporter.rejected(line);
            }
        }
        if (const std::size_t dropped = lines.take_dropped()) reporter.overlong(dropped);
    }
}

void serve(Runtime& runtime) {
    RejectLog reporter;
    bool reported_failure = false;
    for (;;) {
        // Inbound only and local only: the pipe accepts commands from this
        // machine and sends nothing back.
        HANDLE pipe = CreateNamedPipeW(
            kPipeName, PIPE_ACCESS_INBOUND,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 0,
            kPipeBuffer, 0, nullptr);
        if (pipe == INVALID_HANDLE_VALUE) {
            if (!reported_failure) {
                log().write("cannot create the pipe (error %lu); retrying every %lu s",
                            GetLastError(), kRetryMs / 1000);
                reported_failure = true;
            }
            Sleep(kRetryMs);
            continue;
        }
        reported_failure = false;

        const bool connected =
            ConnectNamedPipe(pipe, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED;
        if (connected) {
            log().write("pipe client connected");
            serve_client(pipe, runtime, reporter);
            runtime.post_client_gone();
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
        serve(runtime);
    } catch (...) {
        log().write("pipe server stopped after an unexpected error");
    }
}

}  // namespace ow2ds::win
