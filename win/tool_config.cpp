// ow2ds_tool config: lists, reads and changes the settings, and a full-screen
// console menu for them. With the game running (the DLL serves
// \\.\pipe\ow2ds-settings) every change applies at once and `save` writes
// ow2ds.ini; without it, the tool edits ow2ds.ini beside itself.

#include "tool_config.h"

#include "hid_transport.h"
#include "pipe_server.h"
#include "win_util.h"

#include "ow2ds/device.h"
#include "ow2ds/setting_rows.h"
#include "ow2ds/settings.h"
#include "ow2ds/settings_protocol.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

int haptics_test();  // tool.cpp

using namespace ow2ds;
using namespace ow2ds::win;

namespace {

constexpr DWORD kReplyTimeoutMs = 2000;
constexpr DWORD kSaveTimeoutMs = 10000;

// Where the settings live: the running game, or ow2ds.ini.
class Store {
public:
    virtual ~Store() = default;
    virtual bool live() const = 0;
    virtual std::string where() const = 0;
    // Every setting with its current value: the DLL's own and any a game
    // pack defined. False with `why` on failure.
    virtual bool load(std::vector<SettingRow>& rows, std::string& why) = 0;
    // One reply line: "ok <id> <value> live|restart" or "error ...".
    virtual std::string set(const SettingRow& row, const std::string& text) = 0;
    virtual std::string save() = 0;
    // The settings as the tool itself holds them, to feel a change on the
    // pad; nullptr while the game holds the pad.
    virtual const Config* local_config() const { return nullptr; }
};

// Whether the game's command pipe exists, which means the DLL is running.
// A pipe held by the Lua mod is busy, not missing. The timeout is 1 ms
// because 0 means "the pipe's default wait".
bool game_running() {
    if (WaitNamedPipeW(kPipeName, 1)) return true;
    return GetLastError() != ERROR_FILE_NOT_FOUND;
}

class PipeStore final : public Store {
public:
    ~PipeStore() override {
        if (pipe_ != INVALID_HANDLE_VALUE) CloseHandle(pipe_);
    }

    // nullptr when no game is serving the settings pipe; `why` says more
    // when it is there but unusable.
    static std::unique_ptr<PipeStore> connect(std::string& why) {
        HANDLE p = INVALID_HANDLE_VALUE;
        DWORD error = ERROR_SUCCESS;
        // The settings pipe has one instance, so for a moment after another
        // client leaves it is not there at all. While the game's command pipe
        // exists the game is running, so a missing settings pipe is that gap
        // (or a DLL in trouble), not "no game": wait it out rather than
        // quietly editing the file under a running game.
        for (int attempt = 0; attempt < 10; ++attempt) {
            p = CreateFileW(kSettingsPipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                            OPEN_EXISTING, 0, nullptr);
            if (p != INVALID_HANDLE_VALUE) break;
            error = GetLastError();
            if (error == ERROR_PIPE_BUSY) {
                WaitNamedPipeW(kSettingsPipeName, 2000);
            } else if (error == ERROR_FILE_NOT_FOUND && game_running()) {
                Sleep(300);
            } else {
                break;
            }
        }
        if (p == INVALID_HANDLE_VALUE) {
            if (error == ERROR_PIPE_BUSY)
                why = "the game's settings pipe is busy (another ow2ds_tool is connected)";
            else if (error == ERROR_FILE_NOT_FOUND && game_running())
                why = "the game is running but its settings pipe is not answering";
            else if (error != ERROR_FILE_NOT_FOUND)
                why = "cannot open the game's settings pipe (error " + std::to_string(error) + ")";
            return nullptr;
        }
        auto store = std::unique_ptr<PipeStore>(new PipeStore(p));
        const auto hello = store->request("hello 2");
        if (!hello || *hello != "hello 2") {
            why = "the game's DLL did not answer on the settings pipe";
            return nullptr;
        }
        return store;
    }

    bool live() const override { return true; }
    std::string where() const override { return "the running game (changes apply at once)"; }

    // The rows come from the DLL, so a game pack's own settings show up
    // beside the DLL's without the tool knowing any of them.
    bool load(std::vector<SettingRow>& rows, std::string& why) override {
        std::vector<std::string> described, values;
        if (!fetch("describe", described, why) || !fetch("list", values, why)) return false;
        rows.clear();
        for (const std::string& l : described)
            if (auto r = parse_row_line(l)) rows.push_back(std::move(*r));
        if (rows.empty()) {
            why = "the game's DLL described no settings";
            return false;
        }
        for (const std::string& l : values) {
            // "value <id> <text>"; the text may hold spaces (a bus list).
            if (l.rfind("value ", 0) != 0) continue;
            const std::string rest = l.substr(6);
            const std::size_t sp = rest.find(' ');
            if (sp == std::string::npos) continue;
            for (SettingRow& r : rows)
                if (row_id(r) == rest.substr(0, sp)) r.value = rest.substr(sp + 1);
        }
        return true;
    }

    std::string set(const SettingRow& row, const std::string& text) override {
        return request("set " + row_id(row) + " " + text).value_or("error no answer from the game");
    }

    // Saving flushes the file to disk, which a slow or scanned disk can
    // stretch past the usual wait.
    std::string save() override {
        return request("save", kSaveTimeoutMs).value_or("error no answer from the game");
    }

    // Sends `verb` and collects the lines up to `end`.
    bool fetch(const char* verb, std::vector<std::string>& lines, std::string& why) {
        if (lost_ || !send(verb)) {
            why = "the game closed the settings pipe";
            return false;
        }
        for (;;) {
            const auto line = read_line(kReplyTimeoutMs);
            if (!line) {
                lost_ = true;
                why = "no answer from the game";
                return false;
            }
            if (*line == "end") return true;
            // The tool and the DLL ship together; a DLL without `describe`
            // is older than this tool.
            if (line->rfind("error ", 0) == 0) {
                why = "the game's DLL is older than this tool (" + *line + "); install both from one release";
                return false;
            }
            lines.push_back(*line);
        }
    }

    std::optional<std::string> request(const std::string& line, DWORD timeout_ms = kReplyTimeoutMs) {
        // After a reply timed out, a late answer may still arrive and would be
        // read as the answer to the next request; the connection is no longer
        // trusted.
        if (lost_ || !send(line)) return std::nullopt;
        auto reply = read_line(timeout_ms);
        if (!reply) lost_ = true;
        return reply;
    }

private:
    explicit PipeStore(HANDLE p) : pipe_(p) {}

    bool send(const std::string& line) {
        const std::string text = line + "\n";
        DWORD written = 0;
        return WriteFile(pipe_, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) &&
               written == text.size();
    }

    // Polls rather than blocks, so a DLL that stopped answering cannot hang
    // the tool.
    std::optional<std::string> read_line(DWORD timeout_ms) {
        const ULONGLONG deadline = GetTickCount64() + timeout_ms;
        for (;;) {
            const std::size_t nl = buffer_.find('\n');
            if (nl != std::string::npos) {
                std::string line = buffer_.substr(0, nl);
                buffer_.erase(0, nl + 1);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                return line;
            }
            DWORD available = 0;
            if (!PeekNamedPipe(pipe_, nullptr, 0, nullptr, &available, nullptr)) return std::nullopt;
            if (available == 0) {
                if (GetTickCount64() > deadline) return std::nullopt;
                Sleep(5);
                continue;
            }
            char chunk[1024];
            DWORD got = 0;
            const DWORD want = available < sizeof(chunk) ? available : static_cast<DWORD>(sizeof(chunk));
            if (!ReadFile(pipe_, chunk, want, &got, nullptr))
                return std::nullopt;
            buffer_.append(chunk, got);
        }
    }

    HANDLE pipe_;
    std::string buffer_;
    bool lost_ = false;
};

class FileStore final : public Store {
public:
    FileStore() : path_(module_dir(nullptr) + L"ow2ds.ini") {}

    bool live() const override { return false; }
    std::string where() const override { return narrow(path_) + " (the game is not running)"; }

    // Without the game there is no game pack, so only the DLL's own
    // settings are known; a pack's saved lines stay in the file untouched.
    bool load(std::vector<SettingRow>& rows, std::string& why) override {
        if (module_dir(nullptr).empty()) {
            why = "cannot find the tool's own folder";
            return false;
        }
        const auto text = read_text_file(path_);
        config_ = parse_config(text.value_or(std::string{}));
        rows.clear();
        for (const SettingDef& d : all_settings()) rows.push_back(row_from_def(d, config_));
        return true;
    }

    std::string set(const SettingRow& row, const std::string& text) override {
        const SettingDef* def = find_setting(row_id(row));
        if (def == nullptr) return "error " + row_id(row) + " unknown setting";
        std::string why;
        if (!assign_setting(config_, *def, text, &why)) return "error " + setting_id(*def) + " " + why;
        return "ok " + setting_id(*def) + " " + setting_text(*def, config_) +
               (def->apply == SettingApply::Live ? " live" : " restart");
    }

    const Config* local_config() const override { return &config_; }

    std::string save() override {
        const std::string before = read_text_file(path_).value_or(std::string{});
        const std::string after = update_ini_text(before, config_);
        if (after != before && !replace_text_file(path_, after))
            return "error save cannot write " + narrow(path_) + " (error " +
                   std::to_string(GetLastError()) + ")";
        return "ok save";
    }

private:
    std::wstring path_;
    Config config_;
};

std::unique_ptr<Store> open_store() {
    std::string why;
    if (auto pipe = PipeStore::connect(why)) return pipe;
    if (!why.empty()) std::fprintf(stderr, "%s; editing ow2ds.ini instead\n", why.c_str());
    return std::make_unique<FileStore>();
}

const char* apply_word(const SettingRow& r) {
    if (!r.persisted) return "live, not saved";
    return r.apply == SettingApply::Live ? "live" : "restart";
}

// Ids are matched without regard to case, as the ini does.
SettingRow* find_row(std::vector<SettingRow>& rows, std::string_view id) {
    const auto lower = [](std::string_view v) {
        std::string out(v);
        for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return out;
    };
    const std::string want = lower(id);
    for (SettingRow& r : rows)
        if (lower(row_id(r)) == want) return &r;
    return nullptr;
}

// The value in "ok <id> <value> live|restart"; the value may hold spaces.
std::string reply_value(const std::string& reply) {
    const std::size_t id_end = reply.find(' ', 3);
    const std::size_t last = reply.rfind(' ');
    if (id_end == std::string::npos || last <= id_end) return {};
    return reply.substr(id_end + 1, last - id_end - 1);
}

int config_list(Store& store, bool verbose) {
    std::vector<SettingRow> rows;
    std::string why;
    if (!store.load(rows, why)) {
        std::fprintf(stderr, "%s\n", why.c_str());
        return 1;
    }
    std::printf("settings from %s\n", store.where().c_str());
    std::string section;
    for (const SettingRow& r : rows) {
        if (r.section != section) {
            section = r.section;
            std::printf("\n[%s]%s\n", section.c_str(), r.pack ? "  (from the game pack)" : "");
        }
        std::printf("  %-22s = %s\n", r.key.c_str(), r.value.c_str());
        if (verbose)
            std::printf("      %s Range: %s; %s.\n", r.description.c_str(), row_range_text(r).c_str(),
                        apply_word(r));
    }
    return 0;
}

int config_get(Store& store, const char* id) {
    std::vector<SettingRow> rows;
    std::string why;
    if (!store.load(rows, why)) {
        std::fprintf(stderr, "%s\n", why.c_str());
        return 1;
    }
    const SettingRow* r = find_row(rows, id);
    if (r == nullptr) {
        std::fprintf(stderr, "unknown setting %s (ow2ds_tool config list shows them)\n", id);
        return 2;
    }
    std::printf("%s = %s\n", row_id(*r).c_str(), r->value.c_str());
    return 0;
}

int config_set(Store& store, const char* id, const std::string& value) {
    std::vector<SettingRow> rows;
    std::string why;
    if (!store.load(rows, why)) {
        std::fprintf(stderr, "%s\n", why.c_str());
        return 1;
    }
    const SettingRow* r = find_row(rows, id);
    if (r == nullptr) {
        std::fprintf(stderr, "unknown setting %s (ow2ds_tool config list shows them)\n", id);
        return 2;
    }
    const std::string reply = store.set(*r, value);
    if (reply.rfind("ok ", 0) != 0) {
        std::fprintf(stderr, "%s\n", reply.c_str());
        return 1;
    }
    const std::string saved = r->persisted ? store.save() : "ok save";
    if (saved != "ok save") {
        std::fprintf(stderr, "changed but not saved: %s\n", saved.c_str());
        return 1;
    }
    const bool restart = reply.size() > 8 && reply.compare(reply.size() - 8, 8, " restart") == 0;
    std::printf("%s = %s%s\n", row_id(*r).c_str(), reply_value(reply).c_str(),
                !r->persisted ? " (until the game restarts; not saved)"
                : restart      ? " (saved; applies the next time the game starts)"
                : store.live() ? " (applied and saved)"
                               : " (saved; applies when the game starts)");
    return 0;
}

// The menu -----------------------------------------------------------------

class Console {
public:
    Console() {
        in_ = GetStdHandle(STD_INPUT_HANDLE);
        out_ = GetStdHandle(STD_OUTPUT_HANDLE);
        GetConsoleMode(in_, &in_mode_);
        GetConsoleMode(out_, &out_mode_);
        ok_ = SetConsoleMode(out_, out_mode_ | ENABLE_VIRTUAL_TERMINAL_PROCESSING |
                                       ENABLE_PROCESSED_OUTPUT) != FALSE &&
              SetConsoleMode(in_, ENABLE_EXTENDED_FLAGS) != FALSE;
        // Alternate screen, hidden cursor: the player's scrollback survives.
        if (ok_) write("\x1b[?1049h\x1b[?25l");
    }
    ~Console() {
        if (ok_) write("\x1b[?25h\x1b[?1049l");
        SetConsoleMode(in_, in_mode_);
        SetConsoleMode(out_, out_mode_);
    }
    bool ok() const { return ok_; }
    // The console stopped giving input; nothing more can be asked.
    bool dead() const { return dead_; }

    void write(const std::string& s) {
        DWORD written = 0;
        WriteConsoleA(out_, s.data(), static_cast<DWORD>(s.size()), &written, nullptr);
    }

    void size(int& cols, int& rows) const {
        CONSOLE_SCREEN_BUFFER_INFO info{};
        cols = 80;
        rows = 25;
        if (GetConsoleScreenBufferInfo(out_, &info)) {
            cols = info.srWindow.Right - info.srWindow.Left + 1;
            rows = info.srWindow.Bottom - info.srWindow.Top + 1;
        }
    }

    struct Key {
        WORD vk = 0;
        wchar_t ch = 0;
    };
    Key read_key() {
        for (;;) {
            INPUT_RECORD rec{};
            DWORD got = 0;
            if (!ReadConsoleInputW(in_, &rec, 1, &got) || got == 0) {
                dead_ = true;
                return Key{VK_ESCAPE, 0};
            }
            if (rec.EventType == WINDOW_BUFFER_SIZE_EVENT) return Key{};
            if (rec.EventType != KEY_EVENT || !rec.Event.KeyEvent.bKeyDown) continue;
            return Key{rec.Event.KeyEvent.wVirtualKeyCode, rec.Event.KeyEvent.uChar.UnicodeChar};
        }
    }

    // A line typed at the bottom of the screen, with echo; nullopt on Esc.
    std::optional<std::string> read_line(const std::string& prompt, int row) {
        write("\x1b[" + std::to_string(row) + ";1H\x1b[2K" + prompt + "\x1b[?25h");
        std::string text;
        for (;;) {
            const Key k = read_key();
            if (k.vk == VK_ESCAPE) {
                write("\x1b[?25l");
                return std::nullopt;
            }
            if (k.vk == VK_RETURN) {
                write("\x1b[?25l");
                return text;
            }
            if (k.vk == VK_BACK) {
                if (!text.empty()) {
                    text.pop_back();
                    write("\b \b");
                }
                continue;
            }
            if (k.ch >= 0x20 && k.ch < 0x7F && text.size() < 400) {
                text.push_back(static_cast<char>(k.ch));
                write(std::string(1, static_cast<char>(k.ch)));
            }
        }
    }

private:
    HANDLE in_;
    HANDLE out_;
    DWORD in_mode_ = 0;
    DWORD out_mode_ = 0;
    bool ok_ = false;
    bool dead_ = false;
};

std::vector<std::string> wrap(std::string_view text, int width) {
    std::vector<std::string> lines;
    std::string line;
    while (!text.empty()) {
        const std::size_t sp = text.find(' ');
        const std::string_view word = text.substr(0, sp);
        text = sp == std::string_view::npos ? std::string_view{} : text.substr(sp + 1);
        if (!line.empty() && static_cast<int>(line.size() + 1 + word.size()) > width) {
            lines.push_back(line);
            line.clear();
        }
        if (!line.empty()) line += ' ';
        line += word;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

// Runs the pad with `config` for a few seconds, through the same Device the
// DLL uses, so the player feels the setting as the game would apply it.
std::string feel(const SettingRow& d, const Config& config, Console& console) {
    if (d.section == "haptics") {
        console.write("\x1b[2J\x1b[H");
        haptics_test();
        std::printf("(the haptics test uses ow2ds.ini as saved; press a key)\n");
        std::fflush(stdout);
        console.read_key();
        return "played the haptics test pattern";
    }
    auto transport = open_first_dualsense();
    if (!transport) return "no DualSense could be opened";
    Device device(config);
    double now = now_seconds();
    device.attach(*transport, now);
    double seconds = 3.0;
    std::string what;
    if (d.section == "triggers" || d.section == "general") {
        const bool vibration = d.key == "vibration_scale";
        device.apply(TriggerCommand{TriggerSide::Right, vibration ? TriggerArgs{TriggerVibration{2, 8, 30}}
                                                                  : TriggerArgs{TriggerWeapon{2, 5, 8}}},
                     now);
        device.apply(TriggerCommand{TriggerSide::Left, TriggerFeedback{2, 6}}, now);
        seconds = 6.0;
        what = vibration ? "right trigger vibrating, left resisting: pull them"
                         : "right trigger has a weapon click, left resists: pull them";
    } else if (d.section == "lightbar") {
        if (d.key == "flashing") device.apply(LightbarCycle{Rgb{255, 0, 0}, Rgb{0, 0, 255}, 1.0f}, now);
        what = "showing the light bar as configured";
    } else if (d.section == "rumble") {
        device.set_rumble(to_rumble(XInputVibration{40000, 40000}, config), now);
        seconds = 1.5;
        what = "rumbling at 60% of full, as the game would ask";
    } else {
        return "nothing to feel for this setting";
    }
    console.write("\x1b[2J\x1b[H" + what + " for " + std::to_string(static_cast<int>(seconds)) +
                  " seconds...\r\n");
    const double end = now + seconds;
    while (device.connected() && now_seconds() < end) {
        device.poll(4);
        device.update(now_seconds());
    }
    device.apply(ResetCommand{}, now_seconds());
    device.set_rumble(Rumble{0, 0}, now_seconds());
    const double settle = now_seconds() + 0.2;
    while (device.connected() && now_seconds() < settle) {
        device.poll(4);
        device.update(now_seconds());
    }
    device.shutdown();
    return "done: " + what;
}

// Every row comes from the store: the DLL's table, plus any rows the game
// pack defined. Nothing here is laid out per setting.
int config_menu(Store& store) {
    std::vector<SettingRow> all;
    std::string why;
    if (!store.load(all, why)) {
        std::fprintf(stderr, "%s\n", why.c_str());
        return 1;
    }
    // Session-only rows (the game's own toggles, mirrored by the game pack)
    // are the pack's to set; they would only confuse here.
    std::vector<SettingRow> rows;
    for (SettingRow& r : all)
        if (r.persisted) rows.push_back(std::move(r));
    if (rows.empty()) {
        std::fprintf(stderr, "no settings to show\n");
        return 1;
    }

    Console console;
    if (!console.ok()) {
        std::fprintf(stderr, "this console cannot show the menu (Windows 10 or later is needed); "
                             "use ow2ds_tool config list and config set\n");
        return 1;
    }
    std::size_t selected = 0;
    std::size_t top = 0;
    bool unsaved = false;
    std::string status = store.live() ? "Connected to the running game: changes apply at once."
                                      : "The game is not running: changes are written to ow2ds.ini when you save.";

    for (;;) {
        int cols = 80, rows_on_screen = 25;
        console.size(cols, rows_on_screen);
        const int footer = 8;
        const int list_rows = std::max(3, rows_on_screen - 2 - footer);
        if (selected < top) top = selected;
        if (selected >= top + static_cast<std::size_t>(list_rows)) top = selected - list_rows + 1;

        std::string screen = "\x1b[H\x1b[2J";
        screen += "\x1b[1mDualSense settings\x1b[0m  " + store.where() + "\r\n";
        screen += std::string(static_cast<std::size_t>(std::max(10, cols - 1)), '-') + "\r\n";
        for (std::size_t i = top; i < rows.size() && i < top + static_cast<std::size_t>(list_rows); ++i) {
            const SettingRow& d = rows[i];
            const bool first_of_section = i == 0 || rows[i - 1].section != d.section;
            const std::string name = (first_of_section ? "[" + d.section + "] "
                                                       : std::string(d.section.size() + 3, ' ')) +
                                     d.key;
            std::string value = d.value;
            if (static_cast<int>(value.size()) > cols - 40) value = value.substr(0, std::max(10, cols - 43)) + "...";
            char line[512];
            std::snprintf(line, sizeof(line), "%s %-34s %s%s", i == selected ? "\x1b[7m>" : " ",
                          name.c_str(), value.c_str(), i == selected ? "\x1b[0m" : "");
            screen += line;
            screen += "\r\n";
        }
        // Footer: the selected setting's help.
        SettingRow& cur = rows[selected];
        screen += "\x1b[" + std::to_string(rows_on_screen - footer + 1) + ";1H";
        screen += std::string(static_cast<std::size_t>(std::max(10, cols - 1)), '-') + "\r\n";
        screen += "\x1b[1m" + row_id(cur) + "\x1b[0m  (" + row_range_text(cur) + "; " +
                  apply_word(cur) + (cur.pack ? "; from the game pack" : "") + "; default " +
                  cur.default_text.substr(0, 40) + ")\r\n";
        const auto help = wrap(cur.description, std::max(20, cols - 2));
        for (std::size_t i = 0; i < 3; ++i) screen += (i < help.size() ? help[i] : "") + "\r\n";
        screen += status.substr(0, static_cast<std::size_t>(std::max(10, cols - 1))) + "\r\n";
        screen += "Up/Down choose  Left/Right change  Enter type  D default  T test  S save  Q quit";
        console.write(screen);

        const Console::Key k = console.read_key();
        const auto apply = [&](const std::string& text) {
            const std::string reply = store.set(cur, text);
            if (reply.rfind("ok ", 0) == 0) {
                cur.value = reply_value(reply);
                unsaved = true;
                const bool restart = reply.size() > 8 && reply.compare(reply.size() - 8, 8, " restart") == 0;
                status = row_id(cur) + " = " + cur.value +
                         (restart ? ": saved values apply the next time the game starts"
                          : store.live() ? ": applied" : ": changed (S saves)");
            } else {
                status = reply;
            }
        };
        if (k.vk == VK_UP && selected > 0) --selected;
        else if (k.vk == VK_DOWN && selected + 1 < rows.size()) ++selected;
        else if (k.vk == VK_PRIOR) selected = selected > static_cast<std::size_t>(list_rows) ? selected - list_rows : 0;
        else if (k.vk == VK_NEXT) selected = std::min(rows.size() - 1, selected + list_rows);
        else if (k.vk == VK_HOME) selected = 0;
        else if (k.vk == VK_END) selected = rows.size() - 1;
        else if (k.vk == VK_LEFT || k.vk == VK_RIGHT) {
            if (const auto next = step_row(cur, k.vk == VK_LEFT ? -1 : +1))
                apply(*next);
            else
                status = "Press Enter to type a value for " + row_id(cur) + ".";
        } else if (k.vk == VK_RETURN) {
            if (const auto text = console.read_line(row_id(cur) + " = ", rows_on_screen))
                if (!text->empty()) apply(*text);
        } else if (k.ch == L'd' || k.ch == L'D') {
            apply(cur.default_text);
        } else if (k.ch == L't' || k.ch == L'T') {
            const Config* local = store.local_config();
            status = local == nullptr ? "The game holds the controller: feel the change in the game."
                     : cur.pack       ? "Nothing to feel for a game pack's setting here."
                                      : feel(cur, *local, console);
        } else if (k.ch == L's' || k.ch == L'S') {
            const std::string reply = store.save();
            if (reply == "ok save") {
                unsaved = false;
                status = "Saved to ow2ds.ini.";
            } else {
                status = reply;
            }
        } else if (k.vk == VK_ESCAPE || k.ch == L'q' || k.ch == L'Q') {
            if (!unsaved) return 0;
            if (console.dead()) return 1;
            const auto answer = console.read_line("Save your changes to ow2ds.ini? (y/n, Esc to stay) ",
                                                  rows_on_screen);
            if (!answer) continue;
            if (!answer->empty() && (answer->front() == 'y' || answer->front() == 'Y')) {
                const std::string reply = store.save();
                if (reply != "ok save") {
                    status = reply;
                    continue;
                }
            }
            return 0;
        }
    }
}

int config_usage() {
    std::fprintf(stderr,
                 "usage:\n"
                 "  ow2ds_tool config list [-v]          every setting and its value (-v: with help)\n"
                 "  ow2ds_tool config get <section.key>\n"
                 "  ow2ds_tool config set <section.key> <value>\n"
                 "                                       change and save it; live when the game runs\n"
                 "  ow2ds_tool config menu               full-screen menu\n"
                 "With the game running these talk to it; otherwise they edit ow2ds.ini beside the tool.\n");
    return 2;
}

}  // namespace

int config_main(int argc, char** argv) {
    if (argc < 3) return config_usage();
    const std::string sub = argv[2];
    if (sub == "list" && (argc == 3 || (argc == 4 && std::strcmp(argv[3], "-v") == 0))) {
        auto store = open_store();
        return config_list(*store, argc == 4);
    }
    if (sub == "get" && argc == 4) {
        auto store = open_store();
        return config_get(*store, argv[3]);
    }
    if (sub == "set" && argc >= 5) {
        // A value with spaces (a bus list) may come as several arguments.
        std::string value = argv[4];
        for (int i = 5; i < argc; ++i) value += std::string(" ") + argv[i];
        auto store = open_store();
        return config_set(*store, argv[3], value);
    }
    if (sub == "menu" && argc == 3) {
        auto store = open_store();
        return config_menu(*store);
    }
    return config_usage();
}
