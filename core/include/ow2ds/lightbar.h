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
    // Back to the default colour, which then follows set_default.
    void reset(double now_seconds);
    // A new resting colour; shown at once if the bar is resting.
    void set_default(Rgb color);
    // Off: a cycle holds its first colour and a rainbow shows the default
    // (design guide L10), without forgetting the mode, so turning flashing
    // back on resumes it.
    void set_flashing(bool on) { flashing_ = on; }
    Rgb color_at(double now_seconds) const;
    // False for solid: the caller need not re-send an unchanging colour.
    bool animated() const;

private:
    Rgb default_;
    LightbarMode mode_;
    double start_ = 0.0;
    bool resting_ = true;
    bool flashing_ = true;
};

}  // namespace ow2ds
