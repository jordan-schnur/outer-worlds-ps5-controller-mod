#pragma once

namespace ow2ds::win {

class Runtime;

inline constexpr wchar_t kPipeName[] = L"\\\\.\\pipe\\ow2ds";
// The settings pipe: duplex, for ow2ds_tool's config commands and menu, so
// they work while the Lua mod holds the command pipe.
inline constexpr wchar_t kSettingsPipeName[] = L"\\\\.\\pipe\\ow2ds-settings";

// Serves \\.\pipe\ow2ds forever on the calling thread: one local client at a
// time, lines parsed into commands and posted to the runtime, settings lines
// applied without an answer, and a client disconnect posted as a reset.
// Never throws.
void serve_pipe(Runtime& runtime) noexcept;

// Serves \\.\pipe\ow2ds-settings forever: one local client at a time,
// settings lines (set, get, list, save, reload) answered line for line, and
// `hello <n>` answered `hello 2`. Device commands are refused, and a
// disconnect changes nothing. Never throws.
void serve_settings_pipe(Runtime& runtime) noexcept;

}  // namespace ow2ds::win
