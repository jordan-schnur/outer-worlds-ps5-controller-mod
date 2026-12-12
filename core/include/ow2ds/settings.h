#pragma once

#include "ow2ds/config.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace ow2ds {

// The one table of user-facing settings. The ini parser, the default ini
// text, validation, the pipe's set/get/list, the tool's menu and the table in
// docs/install.md are all driven from it, so a setting cannot exist in one of
// them and not the others.

enum class SettingType : std::uint8_t {
    Bool,    // yes/no
    Int,     // whole number in [min, max]
    Float,   // decimal in [min, max]
    Choice,  // one of `choices`, case-insensitive
    Color,   // r,g,b
    List,    // comma-separated names
};

// Live: applied the moment it changes. Restart: stored (and saved) at once,
// applied the next time the game starts.
enum class SettingApply : std::uint8_t { Live, Restart };

// Choice settings carry the index into `choices`.
using SettingValue = std::variant<bool, int, float, Rgb, std::vector<std::string>>;

struct SettingDef {
    std::string_view section;
    std::string_view key;
    SettingType type;
    double min = 0;
    double max = 0;
    std::span<const std::string_view> choices = {};
    std::string_view default_text;  // as written in ow2ds.ini
    std::string_view description;   // one line, plain text
    SettingApply apply = SettingApply::Live;
    // False for the [game] mirror of the game's own toggles: set over the
    // pipe only, never read from or written to ow2ds.ini.
    bool persisted = true;
    // Extra comment lines printed above the key in the default ini, each
    // ending in '\n' (a group heading); may be empty.
    std::string_view ini_heading = {};
    SettingValue (*read)(const Config&) = nullptr;
    void (*write)(Config&, const SettingValue&) = nullptr;
};

std::span<const SettingDef> all_settings();
// "section.key" or the two parts; case-insensitive. nullptr when unknown.
const SettingDef* find_setting(std::string_view id);
const SettingDef* find_setting(std::string_view section, std::string_view key);
std::string setting_id(const SettingDef& def);  // "section.key"

// Never throws on bad input. On failure `why` (when given) says what was
// expected, in words a player can act on.
std::optional<SettingValue> parse_setting(const SettingDef& def, std::string_view text,
                                          std::string* why = nullptr);
// The ini spelling: yes/no, the choice name, "r,g,b", decimals without a
// locale and without trailing zeros.
std::string format_setting(const SettingDef& def, const SettingValue& value);
std::string setting_text(const SettingDef& def, const Config& config);
// "0 to 2", "yes or no", "audio, classic or off".
std::string setting_range_text(const SettingDef& def);
// Parses and stores; false (with `why`) and nothing changed when the value
// or the id is bad.
bool assign_setting(Config& config, const SettingDef& def, std::string_view text,
                    std::string* why = nullptr);
bool assign_setting(Config& config, std::string_view id, std::string_view text,
                    std::string* why = nullptr);

// The next value for a menu's left/right: numbers move by a step and stop at
// the ends, yes/no flips, choices wrap. nullopt for types a menu edits as
// text (colour, list).
std::optional<SettingValue> step_setting(const SettingDef& def, const SettingValue& value,
                                         int direction);

// The settings whose values differ, in table order.
std::vector<const SettingDef*> changed_settings(const Config& before, const Config& after);

struct ConfigProblem {
    int line;  // 1-based
    std::string message;
};
// What parse_config silently ignored: bad values, unknown keys and sections,
// runtime-only keys. For the log, so a typo in ow2ds.ini is visible.
std::vector<ConfigProblem> validate_config_text(std::string_view text);

// The ini text with every saved setting at the value in `config`: existing
// lines keep their spacing, key spelling and trailing comments; comments and
// lines we do not know are kept as they are; missing keys are added to the
// end of their section, and missing sections at the end of the file.
std::string update_ini_text(std::string_view text, const Config& config);

// A value the compiled table does not know, saved beside the table's own:
// a game pack's setting (setting_rows.h).
struct IniValue {
    std::string section;
    std::string key;
    std::string value;
    std::string comment;  // one line, written above a key that is added
};
std::string update_ini_text(std::string_view text, const Config& config,
                            std::span<const IniValue> extra);

// The trimmed value of `key` in `section`, case-insensitive; the last one
// wins, as in parse_config. nullopt when the file has no such line.
std::optional<std::string> ini_value(std::string_view text, std::string_view section,
                                     std::string_view key);

// The table's number spelling (four decimals, no locale) and its inverse.
std::string setting_number_text(double value);
std::optional<double> parse_setting_number(std::string_view text);

// The settings table of docs/install.md.
std::string settings_markdown();

}  // namespace ow2ds
