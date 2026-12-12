#include "ow2ds/trigger_line_log.h"

#include "ow2ds/trigger_program.h"

namespace ow2ds {

namespace {

const char* side_name(TriggerSide side) {
    return side == TriggerSide::Left ? "left" : side == TriggerSide::Right ? "right" : "both";
}

// True when `text` is new for the side (for Both, for either side); records it.
bool changed(std::optional<std::string> (&last)[2], TriggerSide side, const std::string& text) {
    bool news = false;
    for (int i = 0; i < 2; ++i) {
        const bool applies = side == TriggerSide::Both || (i == 0) == (side == TriggerSide::Left);
        if (!applies || last[i] == text) continue;
        last[i] = text;
        news = true;
    }
    return news;
}

}  // namespace

std::optional<std::string> TriggerLineLog::note(const Command& command) {
    if (const auto* t = std::get_if<TriggerCommand>(&command)) {
        const std::string effect = describe_trigger(t->args);
        if (!changed(trigger_, t->side, effect)) return std::nullopt;
        return std::string("pipe: ") + side_name(t->side) + " trigger " + effect;
    }
    if (const auto* f = std::get_if<TriggerFeelCommand>(&command)) {
        const std::string feel = f->spec ? describe_feel(*f->spec) : "off";
        if (!changed(feel_, f->side, feel)) return std::nullopt;
        return std::string("pipe: ") + side_name(f->side) + " trigger feel: " + feel;
    }
    if (const auto* h = std::get_if<HapticsPauseCommand>(&command)) {
        if (haptics_paused_ == h->paused) return std::nullopt;
        haptics_paused_ = h->paused;
        return std::string(h->paused ? "pipe: haptics pause" : "pipe: haptics resume");
    }
    if (std::holds_alternative<ResetCommand>(command)) {
        forget();
        return std::string("pipe: reset");
    }
    return std::nullopt;
}

void TriggerLineLog::forget() {
    trigger_[0].reset();
    trigger_[1].reset();
    feel_[0].reset();
    feel_[1].reset();
    haptics_paused_.reset();
}

}  // namespace ow2ds
