#pragma once

#include <cstdint>

namespace ow2ds {

// Allows `burst` events per `window` seconds and counts the rest, so a
// misbehaving pipe client is reported without flooding the log.
class RateLimit {
public:
    RateLimit(int burst, double window) noexcept : burst_(burst), window_(window) {}

    // True when this event may be reported; `suppressed` then holds how many
    // were swallowed since the last allowed one.
    bool allow(double now, std::uint64_t& suppressed) noexcept;

private:
    int burst_;
    double window_;
    double window_start_ = 0.0;
    bool started_ = false;
    int used_ = 0;
    std::uint64_t suppressed_ = 0;
};

}  // namespace ow2ds
