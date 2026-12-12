#pragma once

#include "ow2ds/config.h"
#include "ow2ds/setting_rows.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ow2ds {

// The pipe's settings lines (docs/architecture.md, "Settings over the
// pipe"): set, get, list, save, reload, and describe and define for rows a
// game pack adds (setting_rows.h). Kept apart from parse_command: they
// carry text values and the pipe server answers them itself, while device
// commands go to the worker.
enum class SettingsVerb : std::uint8_t { Get, Set, List, Save, Reload, Describe, Define };

struct SettingsRequest {
    SettingsVerb verb;
    std::string key;    // "section.key" for get and set
    std::string value;  // set: the value; define: everything after the verb
    // Non-empty for a settings verb with the wrong arguments; the request
    // must then only be answered with this error.
    std::string error;
};

// nullopt when the line is not a settings line at all. A single trailing
// '\r' is tolerated. Never throws on bad input.
std::optional<SettingsRequest> parse_settings_request(std::string_view line);

struct SettingsOutcome {
    std::vector<std::string> replies;  // lines without '\n'
    bool changed = false;              // `config` was modified
    bool pack_changed = false;         // a game pack's value was modified
    bool save = false;                 // the caller writes ow2ds.ini, then replies
    bool reload = false;               // the caller re-reads ow2ds.ini, then replies
};

// Answers get, set and list against `config`, changing it only for a valid
// set. Replies: `value <id> <text>`, `ok <id> <text> live|restart`,
// `error <id> <reason>`, and for list one `value` line per setting then `end`.
SettingsOutcome handle_settings_request(Config& config, const SettingsRequest& request);
// The same, with the rows game packs defined: get, set and list cover them
// too; `describe` answers one `row` line per setting (format_row_line) then
// `end`; `define` answers `ok define <id>` or `error define <reason>`.
SettingsOutcome handle_settings_request(Config& config, PackSettings& pack,
                                        const SettingsRequest& request);

// The settings after re-reading the ini: everything from `ini_text`, except
// the runtime-only [game] values, which keep what `current` holds.
Config reloaded_config(const Config& current, std::string_view ini_text);

}  // namespace ow2ds
