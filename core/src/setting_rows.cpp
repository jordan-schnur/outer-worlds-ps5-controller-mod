#include "ow2ds/setting_rows.h"

#include <algorithm>

namespace ow2ds {
namespace {

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
    return s;
}

std::string_view next_token(std::string_view& rest) {
    rest = trim(rest);
    const std::size_t sp = rest.find(' ');
    const std::string_view tok = rest.substr(0, sp);
    rest = sp == std::string_view::npos ? std::string_view{} : rest.substr(sp + 1);
    return tok;
}

// Pack names stay lower-case words, so they are safe as ini keys, as pipe
// tokens and as choice names (which the table matches in lower case).
bool is_name(std::string_view s) {
    if (s.empty() || s.size() > 32) return false;
    return std::all_of(s.begin(), s.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    });
}

constexpr std::string_view kTypeNames[] = {"bool", "int", "float", "choice", "color", "list"};

std::optional<SettingType> type_of(std::string_view name) {
    for (std::size_t i = 0; i < std::size(kTypeNames); ++i)
        if (kTypeNames[i] == name) return static_cast<SettingType>(i);
    return std::nullopt;
}

std::string encode(std::string_view s) {
    std::string out;
    for (char c : s) {
        if (c == '%') out += "%25";
        else if (c == ' ') out += "%20";
        else out += c;
    }
    return out.empty() ? "%" : out;  // a lone '%' stands for empty
}

std::string decode(std::string_view s) {
    if (s == "%") return {};
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s.compare(i, 3, "%25") == 0) { out += '%'; i += 2; }
        else if (s.compare(i, 3, "%20") == 0) { out += ' '; i += 2; }
        else out += s[i];
    }
    return out;
}

// A SettingDef that points into a row, so the table's parsing, formatting
// and stepping serve pack rows too. Lives no longer than the row.
class RowDef {
public:
    explicit RowDef(const SettingRow& row) {
        for (const std::string& c : row.choices) choices_.push_back(c);
        def_.section = row.section;
        def_.key = row.key;
        def_.type = row.type;
        def_.min = row.min;
        def_.max = row.max;
        def_.choices = choices_;
        def_.default_text = row.default_text;
        def_.description = row.description;
        def_.apply = row.apply;
        def_.persisted = row.persisted;
    }
    const SettingDef& def() const { return def_; }

private:
    std::vector<std::string_view> choices_;
    SettingDef def_{};
};

bool compiled_section(std::string_view section) {
    for (const SettingDef& d : all_settings())
        if (d.section == section) return true;
    return false;
}

bool same_shape(const SettingRow& a, const SettingRow& b) {
    return a.type == b.type && a.min == b.min && a.max == b.max && a.choices == b.choices;
}

}  // namespace

std::string row_id(const SettingRow& row) { return row.section + "." + row.key; }

SettingRow row_from_def(const SettingDef& def, const Config& config) {
    SettingRow r;
    r.section = std::string(def.section);
    r.key = std::string(def.key);
    r.type = def.type;
    r.min = def.min;
    r.max = def.max;
    for (std::string_view c : def.choices) r.choices.emplace_back(c);
    r.default_text = std::string(def.default_text);
    r.description = std::string(def.description);
    r.apply = def.apply;
    r.persisted = def.persisted;
    r.value = setting_text(def, config);
    return r;
}

std::string row_range_text(const SettingRow& row) { return setting_range_text(RowDef(row).def()); }

std::optional<std::string> normalize_row_value(const SettingRow& row, std::string_view text,
                                               std::string* why) {
    const RowDef rd(row);
    const auto v = parse_setting(rd.def(), text, why);
    if (!v) return std::nullopt;
    return format_setting(rd.def(), *v);
}

std::optional<std::string> step_row(const SettingRow& row, int direction) {
    const RowDef rd(row);
    const auto v = parse_setting(rd.def(), row.value);
    if (!v) return std::nullopt;
    const auto next = step_setting(rd.def(), *v, direction);
    if (!next) return std::nullopt;
    return format_setting(rd.def(), *next);
}

std::string format_row_line(const SettingRow& row) {
    std::string range = "-";
    if (row.type == SettingType::Int || row.type == SettingType::Float) {
        range = setting_number_text(row.min) + ".." + setting_number_text(row.max);
    } else if (row.type == SettingType::Choice) {
        range.clear();
        for (const std::string& c : row.choices) range += (range.empty() ? "" : "|") + c;
    }
    const char* apply = !row.persisted ? "session" : row.apply == SettingApply::Live ? "live" : "restart";
    std::string description = row.description;
    std::replace(description.begin(), description.end(), '\n', ' ');
    return "row " + row_id(row) + " " + std::string(kTypeNames[static_cast<std::size_t>(row.type)]) +
           " " + apply + " " + (row.pack ? "pack" : "core") + " " + range + " " +
           encode(row.default_text) + " " + description;
}

std::optional<SettingRow> parse_row_line(std::string_view line) {
    std::string_view rest = line;
    if (next_token(rest) != "row") return std::nullopt;
    const std::string_view id = next_token(rest);
    const auto type = type_of(next_token(rest));
    const std::string_view apply = next_token(rest);
    const std::string_view origin = next_token(rest);
    const std::string_view range = next_token(rest);
    const std::string_view def = next_token(rest);
    const std::size_t dot = id.find('.');
    if (dot == std::string_view::npos || dot == 0 || dot + 1 == id.size() || !type || def.empty())
        return std::nullopt;
    if (apply != "live" && apply != "restart" && apply != "session") return std::nullopt;
    if (origin != "core" && origin != "pack") return std::nullopt;
    SettingRow r;
    r.section = std::string(id.substr(0, dot));
    r.key = std::string(id.substr(dot + 1));
    r.type = *type;
    r.apply = apply == "restart" ? SettingApply::Restart : SettingApply::Live;
    r.persisted = apply != "session";
    r.pack = origin == "pack";
    if (*type == SettingType::Int || *type == SettingType::Float) {
        const std::size_t dd = range.find("..");
        if (dd == std::string_view::npos) return std::nullopt;
        const auto lo = parse_setting_number(range.substr(0, dd));
        const auto hi = parse_setting_number(range.substr(dd + 2));
        // A reversed range would reach std::clamp in step_setting.
        if (!lo || !hi || *lo > *hi) return std::nullopt;
        r.min = *lo;
        r.max = *hi;
    } else if (*type == SettingType::Choice) {
        std::string_view c = range;
        while (!c.empty()) {
            const std::size_t bar = c.find('|');
            r.choices.emplace_back(c.substr(0, bar));
            c = bar == std::string_view::npos ? std::string_view{} : c.substr(bar + 1);
        }
    }
    r.default_text = decode(def);
    r.description = std::string(trim(rest));
    return r;
}

std::optional<SettingRow> parse_define(std::string_view args, std::string* why) {
    const auto fail = [&](std::string reason) -> std::optional<SettingRow> {
        if (why != nullptr) *why = std::move(reason);
        return std::nullopt;
    };
    std::string_view rest = args;
    const std::string_view id = next_token(rest);
    const std::string_view type_name = next_token(rest);
    const std::string_view range = next_token(rest);
    const std::string_view def = next_token(rest);
    const std::string_view description = trim(rest);
    if (description.empty())
        return fail("expected: define <section>.<key> <type> <range> <default> <description>");
    const std::size_t dot = id.find('.');
    if (dot == std::string_view::npos)
        return fail("the id must be <section>.<key>");
    SettingRow r;
    r.section = std::string(id.substr(0, dot));
    r.key = std::string(id.substr(dot + 1));
    if (!is_name(r.section) || !is_name(r.key))
        return fail("section and key must be 1 to 32 of a-z, 0-9 and _");
    if (compiled_section(r.section))
        return fail("[" + r.section + "] belongs to the DLL; a game pack uses a section of its own");
    const auto type = type_of(type_name);
    if (!type) return fail("the type must be bool, int, float, choice or color");
    if (*type == SettingType::List) return fail("a game pack cannot define a list");
    r.type = *type;
    if (*type == SettingType::Int || *type == SettingType::Float) {
        const std::size_t dd = range.find("..");
        const auto lo = dd == std::string_view::npos ? std::nullopt : parse_setting_number(range.substr(0, dd));
        const auto hi = dd == std::string_view::npos ? std::nullopt : parse_setting_number(range.substr(dd + 2));
        if (!lo || !hi || !(*lo < *hi)) return fail("the range must be <min>..<max> with min below max");
        // The table's int parser takes up to four digits and no sign.
        if (*type == SettingType::Int &&
            (*lo != static_cast<int>(*lo) || *hi != static_cast<int>(*hi) || *lo < 0 || *hi > 9999))
            return fail("an int range must be whole numbers from 0 to 9999");
        r.min = *lo;
        r.max = *hi;
    } else if (*type == SettingType::Choice) {
        std::string_view c = range;
        while (!c.empty()) {
            const std::size_t bar = c.find('|');
            const std::string_view name = c.substr(0, bar);
            if (!is_name(name)) return fail("choices must be a|b|c, each 1 to 32 of a-z, 0-9 and _");
            if (std::find(r.choices.begin(), r.choices.end(), name) != r.choices.end())
                return fail("choice " + std::string(name) + " is given twice");
            r.choices.emplace_back(name);
            if (bar != std::string_view::npos && bar + 1 == c.size())
                return fail("choices must be a|b|c, each 1 to 32 of a-z, 0-9 and _");
            c = bar == std::string_view::npos ? std::string_view{} : c.substr(bar + 1);
        }
        if (r.choices.size() < 2 || r.choices.size() > 16) return fail("a choice needs 2 to 16 choices");
    } else if (range != "-") {
        return fail("a bool or color has no range: write -");
    }
    if (description.size() > 200) return fail("the description is longer than 200 characters");
    r.description = std::string(description);
    r.default_text = std::string(def);
    r.pack = true;
    std::string bad;
    const auto value = normalize_row_value(r, def, &bad);
    if (!value) return fail("the default " + std::string(def) + " is not valid: " + bad);
    r.value = *value;
    return r;
}

void PackSettings::set_ini_text(std::string_view text) { ini_text_ = std::string(text); }

bool PackSettings::define(SettingRow row, std::string* why) {
    const std::string id = row_id(row);
    auto it = std::find_if(rows_.begin(), rows_.end(), [&](const SettingRow& r) { return row_id(r) == id; });
    if (it == rows_.end() && rows_.size() >= kMaxRows) {
        if (why != nullptr) *why = "a game pack may define at most " + std::to_string(kMaxRows) + " settings";
        return false;
    }
    if (it != rows_.end() && same_shape(*it, row)) {
        row.value = it->value;
    } else if (const auto saved = ini_value(ini_text_, row.section, row.key)) {
        if (const auto v = normalize_row_value(row, *saved)) row.value = *v;
    }
    if (it != rows_.end()) *it = std::move(row);
    else rows_.push_back(std::move(row));
    return true;
}

const SettingRow* PackSettings::find(std::string_view id) const {
    for (const SettingRow& r : rows_)
        if (row_id(r) == id) return &r;
    return nullptr;
}

bool PackSettings::set(std::string_view id, std::string_view text, std::string* why) {
    for (SettingRow& r : rows_) {
        if (row_id(r) != id) continue;
        const auto v = normalize_row_value(r, text, why);
        if (!v) return false;
        r.value = *v;
        return true;
    }
    if (why != nullptr) *why = "unknown setting";
    return false;
}

void PackSettings::reload(std::string_view ini_text) {
    ini_text_ = std::string(ini_text);
    for (SettingRow& r : rows_)
        if (const auto saved = ini_value(ini_text_, r.section, r.key))
            if (const auto v = normalize_row_value(r, *saved)) r.value = *v;
}

std::vector<IniValue> PackSettings::ini_values() const {
    std::vector<IniValue> out;
    for (const SettingRow& r : rows_)
        if (r.persisted) out.push_back({r.section, r.key, r.value, r.description + " (" + row_range_text(r) + ")"});
    return out;
}

}  // namespace ow2ds
