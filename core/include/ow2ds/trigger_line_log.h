#pragma once

#include <optional>
#include <string>

#include "ow2ds/command.h"

namespace ow2ds {

// Which pipe lines are worth a log line: the ones that change what a trigger
// does (an effect, a firing description), the haptics pause and a reset, each
// only when it differs from the last one seen for the same side. A session in
// which the triggers went quiet then shows which line made them so. The
// caller rate-limits. Pure; not thread-safe.
class TriggerLineLog {
public:
    // The log text for this command, or nullopt when it changes nothing logged.
    std::optional<std::string> note(const Command& command);
    // The client went away: whatever it sends next is news.
    void forget();

private:
    std::optional<std::string> trigger_[2];  // left, right
    std::optional<std::string> feel_[2];
    std::optional<bool> haptics_paused_;
};

}  // namespace ow2ds
