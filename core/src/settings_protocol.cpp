#include "ow2ds/settings_protocol.h"

#include "ow2ds/settings.h"

namespace ow2ds {
namespace {

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
    return s;
}

std::string_view next_token(std::string_view& rest) {
    const std::size_t sp = rest.find(' ');
    const std::string_view tok = rest.substr(0, sp);
    rest = sp == std::string_view::npos ? std::string_view{} : rest.substr(sp + 1);
    return tok;
}

}  // namespace

std::optional<SettingsRequest> parse_settings_request(std::string_view line) {
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    std::string_view rest = line;
    const std::string_view verb = next_token(rest);

    SettingsRequest r{};
    if (verb == "list" || verb == "save" || verb == "reload" || verb == "describe") {
        r.verb = verb == "list"     ? SettingsVerb::List
               : verb == "save"     ? SettingsVerb::Save
               : verb == "describe" ? SettingsVerb::Describe
                                    : SettingsVerb::Reload;
        if (!line.substr(verb.size()).empty()) r.error = "error " + std::string(verb) + " takes no arguments";
        return r;
    }
    if (verb == "get") {
        r.verb = SettingsVerb::Get;
        const std::string_view key = next_token(rest);
        if (key.empty() || !rest.empty() || line.size() == verb.size())
            r.error = "error get expected: get <section>.<key>";
        r.key = std::string(key);
        return r;
    }
    if (verb == "define") {
        r.verb = SettingsVerb::Define;
        r.value = std::string(trim(rest));
        if (r.value.empty())
            r.error = "error define expected: define <section>.<key> <type> <range> <default> <description>";
        return r;
    }
    if (verb == "set") {
        r.verb = SettingsVerb::Set;
        const std::string_view key = next_token(rest);
        const std::string_view value = trim(rest);
        if (key.empty() || value.empty()) r.error = "error set expected: set <section>.<key> <value>";
        r.key = std::string(key);
        r.value = std::string(value);
        return r;
    }
    return std::nullopt;
}

SettingsOutcome handle_settings_request(Config& config, const SettingsRequest& request) {
    PackSettings none;
    return handle_settings_request(config, none, request);
}

SettingsOutcome handle_settings_request(Config& config, PackSettings& pack,
                                        const SettingsRequest& request) {
    SettingsOutcome out;
    if (!request.error.empty()) {
        out.replies.push_back(request.error);
        return out;
    }
    switch (request.verb) {
        case SettingsVerb::Save: out.save = true; return out;
        case SettingsVerb::Reload: out.reload = true; return out;
        case SettingsVerb::List:
            for (const SettingDef& d : all_settings())
                out.replies.push_back("value " + setting_id(d) + " " + setting_text(d, config));
            for (const SettingRow& r : pack.rows())
                out.replies.push_back("value " + row_id(r) + " " + r.value);
            out.replies.push_back("end");
            return out;
        case SettingsVerb::Describe:
            for (const SettingDef& d : all_settings())
                out.replies.push_back(format_row_line(row_from_def(d, config)));
            for (const SettingRow& r : pack.rows()) out.replies.push_back(format_row_line(r));
            out.replies.push_back("end");
            return out;
        case SettingsVerb::Define: {
            std::string why;
            auto row = parse_define(request.value, &why);
            if (!row || !pack.define(*row, &why)) {
                out.replies.push_back("error define " + why);
                return out;
            }
            out.replies.push_back("ok define " + row_id(*row));
            return out;
        }
        case SettingsVerb::Get:
        case SettingsVerb::Set: break;
    }
    const SettingDef* d = find_setting(request.key);
    if (d == nullptr) {
        // A game pack's row; ids are compared as written (pack names are lower case).
        if (const SettingRow* r = pack.find(request.key)) {
            const std::string id = row_id(*r);
            if (request.verb == SettingsVerb::Get) {
                out.replies.push_back("value " + id + " " + r->value);
                return out;
            }
            const std::string before = r->value;
            std::string why;
            if (!pack.set(id, request.value, &why)) {
                out.replies.push_back("error " + id + " " + why);
                return out;
            }
            const SettingRow* after = pack.find(id);
            out.pack_changed = after->value != before;
            out.replies.push_back("ok " + id + " " + after->value + " live");
            return out;
        }
        out.replies.push_back("error " + request.key + " unknown setting");
        return out;
    }
    const std::string id = setting_id(*d);
    if (request.verb == SettingsVerb::Get) {
        out.replies.push_back("value " + id + " " + setting_text(*d, config));
        return out;
    }
    std::string why;
    const auto value = parse_setting(*d, request.value, &why);
    if (!value) {
        out.replies.push_back("error " + id + " " + why);
        return out;
    }
    const std::string before = setting_text(*d, config);
    d->write(config, *value);
    const std::string after = setting_text(*d, config);
    out.changed = before != after;
    out.replies.push_back("ok " + id + " " + after +
                          (d->apply == SettingApply::Live ? " live" : " restart"));
    return out;
}

Config reloaded_config(const Config& current, std::string_view ini_text) {
    Config fresh = parse_config(ini_text);
    for (const SettingDef& d : all_settings())
        if (!d.persisted) d.write(fresh, d.read(current));
    return fresh;
}

}  // namespace ow2ds
