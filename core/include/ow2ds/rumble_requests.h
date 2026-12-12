#pragma once

#include "ow2ds/xinput_map.h"

#include <optional>

namespace ow2ds {

struct RumbleRequest {
    Rumble rumble;
    double time;  // when it takes effect, for the device's rumble timeout
};

// XInput's rumble contract between the game's calls and the device:
// XInputEnable(FALSE) stops the motors, a XInputSetState made while disabled
// is remembered, and re-enabling applies the latest request. Not thread-safe;
// the owner serialises access.
class RumbleRequests {
public:
    void request(Rumble rumble, double now);
    void set_enabled(bool enabled, double now);
    // Replaces the latest request's motor values but keeps its time: for a
    // settings change that re-maps what the game already asked for.
    void rescale(Rumble rumble);
    bool enabled() const { return enabled_; }

    // What the motors should run now, once per change.
    std::optional<RumbleRequest> take();

private:
    bool enabled_ = true;
    RumbleRequest requested_{Rumble{0, 0}, 0.0};
    std::optional<RumbleRequest> pending_;
};

}  // namespace ow2ds
