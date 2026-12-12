#include "ow2ds/presence_notifier.h"

namespace ow2ds {

void PresenceNotifier::changed(double now, std::uint64_t answers) {
    active_ = true;
    baseline_ = answers;
    next_ = now;
    sent_ = 0;
}

bool PresenceNotifier::due(double now, std::uint64_t answers) {
    if (!active_) return false;
    // The first notice always goes out: an answer counted before it may have
    // been given while the game still held the old presence in its own state.
    if ((sent_ > 0 && answers > baseline_) || sent_ >= kMaxNotifications) {
        active_ = false;
        return false;
    }
    if (now < next_) return false;
    ++sent_;
    next_ = now + kInterval;
    if (sent_ >= kMaxNotifications) active_ = false;
    return true;
}

}  // namespace ow2ds
