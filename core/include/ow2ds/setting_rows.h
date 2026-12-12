#pragma once

#include "ow2ds/config.h"
#include "ow2ds/settings.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ow2ds {

// A setting as a menu sees it: plain data with its current value. The DLL's
// own settings become rows through row_from_def; a game pack adds rows of its
// own at runtime with `define` (docs/architecture.md, "Settings a game pack
// defines"), so one menu serves every game without a line of it knowing any.
struct SettingRow {
    std::string section;
    std::string key;
    SettingType type = SettingType::Bool;
    double min = 0;
    double max = 0;
    std::vector<std::string> choices;
    std::string default_text;
    std::string description;
    SettingApply apply = SettingApply::Live;
    bool persisted = true;  // false: kept for the session only
    bool pack = false;      // defined by a game pack, not compiled in
    std::string value;      // the ini spelling
};

std::string row_id(const SettingRow& row);
SettingRow row_from_def(const SettingDef& def, const Config& config);
std::string row_range_text(const SettingRow& row);
// The value in the ini spelling, or nullopt with `why`.
std::optional<std::string> normalize_row_value(const SettingRow& row, std::string_view text,
                                               std::string* why = nullptr);
// The menu's left/right; nullopt for types edited as text.
std::optional<std::string> step_row(const SettingRow& row, int direction);

// The describe answer, one line per row:
//   row <id> <type> <apply> <origin> <range> <default> <description>
// type: bool, int, float, choice, color or list; apply: live, restart or
// session (never saved); origin: core or pack; range: min..max, a|b|c, or -;
// default: with '%' and ' ' written as %25 and %20. The value is not in it:
// `list` and `get` carry values.
std::string format_row_line(const SettingRow& row);
std::optional<SettingRow> parse_row_line(std::string_view line);

// The arguments of `define <section>.<key> <type> <range> <default>
// <description>`, as a game pack sends them. Sections are the pack's own:
// a compiled section is refused, so a pack cannot shadow or reshape the
// DLL's settings. Lists are refused (a pack's value must fit one token).
std::optional<SettingRow> parse_define(std::string_view args, std::string* why);

// The rows game packs have defined this session, and their values.
class PackSettings {
public:
    static constexpr std::size_t kMaxRows = 64;

    // The ini text a newly defined row takes its saved value from.
    void set_ini_text(std::string_view text);
    // Adds the row, or replaces one with the same id. A replaced row of the
    // same type and range keeps its value; otherwise the saved value, if
    // valid, else the default.
    bool define(SettingRow row, std::string* why);
    const SettingRow* find(std::string_view id) const;
    bool set(std::string_view id, std::string_view text, std::string* why);
    // After a reload: every row takes the file's value again, if valid.
    void reload(std::string_view ini_text);
    const std::vector<SettingRow>& rows() const { return rows_; }
    std::vector<IniValue> ini_values() const;

private:
    std::string ini_text_;
    std::vector<SettingRow> rows_;
};

}  // namespace ow2ds
