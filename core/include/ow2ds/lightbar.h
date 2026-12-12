#pragma once

#include "ow2ds/command.h"
#include "ow2ds/output_state.h"

namespace ow2ds {

// Turns a light bar mode into a colour for any point in time. The caller
// supplies the clock so the animation is deterministic in tests.
class LightbarAnimator {
public:
    explicit LightbarAnimator(Rgb default_color);

    // Restarts the animation at now_seconds.
    void set(const LightbarMode& mode, double now_seconds);
    // Back to solid default_color.
    void reset(double now_seconds);
    Rgb color_at(double now_seconds) const;
    // False for solid: the caller need not re-send an unchanging colour.
    bool animated() const;

private:
    Rgb default_;
    LightbarMode mode_;
    double start_ = 0.0;
};

}  // namespace ow2ds
