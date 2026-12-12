#pragma once

namespace ow2ds::win {

class Runtime;

inline constexpr wchar_t kPipeName[] = L"\\\\.\\pipe\\ow2ds";

// Serves \\.\pipe\ow2ds forever on the calling thread: one local client at a
// time, lines parsed into commands and posted to the runtime, and a client
// disconnect posted as a reset. Never throws.
void serve_pipe(Runtime& runtime) noexcept;

}  // namespace ow2ds::win
