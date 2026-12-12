#pragma once

#include <cstdint>

namespace ow2ds {

// When to tell the game that the DualSense came or went. A game that polls
// only the slots it believes connected (and re-checks the others only after
// a device-change notice) would otherwise never see a pad that attaches
// after its first look. The notice is repeated because the game window may
// not exist yet, and stops as soon as the game has answered for the new
// presence, or after a bounded burst. The first notice is always posted.
//
// `answers` is a running count of XInput calls the game made that were
// answered according to the new presence; any increase past the count at the
// change means the game has looked again.
class PresenceNotifier {
public:
    static constexpr double kInterval = 0.5;
    static constexpr int kMaxNotifications = 20;  // ten seconds' worth

    void changed(double now, std::uint64_t answers);
    // True when a notification should be posted now.
    bool due(double now, std::uint64_t answers);
    bool active() const { return active_; }
    // Notifications in the current burst.
    int sent() const { return sent_; }

private:
    bool active_ = false;
    std::uint64_t baseline_ = 0;
    double next_ = 0.0;
    int sent_ = 0;
};

}  // namespace ow2ds
