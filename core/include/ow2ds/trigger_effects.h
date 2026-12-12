#pragma once

#include "ow2ds/output_state.h"
#include "ow2ds/trigger_args.h"

#include <optional>

namespace ow2ds {

TriggerEffect trigger_off();

// nullopt when any argument is outside the ranges documented in trigger_args.h.
// A zero strength or amplitude (or zero vibration frequency) is valid and
// encodes to the Off effect, as in the reference.
std::optional<TriggerEffect> encode_trigger(const TriggerArgs& args);

// Scales strengths and amplitudes by factor (clamped to 0.0-1.0; NaN counts as
// 0.0), rounding to nearest, never below 1 for a value that was above 0 unless
// factor is 0. Positions and frequencies are untouched. A Slope at factor 0
// becomes TriggerOff because a zero slope strength is not encodable.
TriggerArgs scale_trigger(const TriggerArgs& args, float factor);

}  // namespace ow2ds
