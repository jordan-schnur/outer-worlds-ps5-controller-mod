#include "ow2ds/rate_limit.h"

namespace ow2ds {

bool RateLimit::allow(double now, std::uint64_t& suppressed) noexcept {
    if (!started_ || now - window_start_ >= window_ || now < window_start_) {
        started_ = true;
        window_start_ = now;
        used_ = 0;
    }
    if (used_ >= burst_) {
        ++suppressed_;
        return false;
    }
    ++used_;
    suppressed = suppressed_;
    suppressed_ = 0;
    return true;
}

}  // namespace ow2ds
