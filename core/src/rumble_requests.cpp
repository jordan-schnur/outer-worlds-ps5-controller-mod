#include "ow2ds/rumble_requests.h"

namespace ow2ds {

void RumbleRequests::request(Rumble rumble, double now) {
    requested_ = RumbleRequest{rumble, now};
    if (enabled_) pending_ = requested_;
}

void RumbleRequests::rescale(Rumble rumble) {
    requested_.rumble = rumble;
    if (enabled_) pending_ = requested_;
}

void RumbleRequests::set_enabled(bool enabled, double now) {
    if (enabled == enabled_) return;
    enabled_ = enabled;
    // The re-applied request takes effect now, so a rumble timeout counts
    // from the re-enable rather than from the original call.
    pending_ = RumbleRequest{enabled ? requested_.rumble : Rumble{0, 0}, now};
}

std::optional<RumbleRequest> RumbleRequests::take() {
    std::optional<RumbleRequest> r = pending_;
    pending_.reset();
    return r;
}

}  // namespace ow2ds
