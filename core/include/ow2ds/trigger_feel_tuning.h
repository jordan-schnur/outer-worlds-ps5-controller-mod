#pragma once

#include <cstdint>

// Every number of the trigger program (trigger_program.h), with its source.
// "Res. x.y" is docs/research/triggers-craft.md section x.y; R<n> and T<n>
// are the rules in docs/research/triggers.md section 5 and
// docs/dualsense-design-guide.md section 3. OURS: no source gives the value;
// set it by feel and record what was learned in docs/trigger-feel.md.
// Only the switch and one scale are in ow2ds.ini ([triggers] feel and
// feel_scale, applied in Device::refresh_feel); wiring more of these is a
// follow-up.
namespace ow2ds::feel {

// The device writes at most one output report this often (Device::kWriteInterval).
inline constexpr int kWriteIntervalMs = 17;

// A per-round kick: a short Vibration, then Off (no layering, res. 4.3, R3).
// 35 ms: a fingertip needs about 30 ms to feel a buzz rather than a tap
// [CR12]; native captures use 11 to 51 ms (res. 4.3). It must also span two
// write intervals, or a write may never carry it.
inline constexpr int kKickMs = 35;
static_assert(kKickMs >= 2 * kWriteIntervalMs, "a kick shorter than two writes may never be sent");
// Bounds on a per-weapon kick length (a feel table's kick_ms): at least two
// writes so one always lands inside it, never past the slack before the next
// round, and never longer than the parser accepts.
inline constexpr int kMinKickMs = 2 * kWriteIntervalMs;
inline constexpr unsigned kMaxKickMs = 100;
// After the trigger last carried something other than the armed click, the
// pad's status byte still describes that for up to a write interval plus the
// pad's own latency: the actuation judges by the raw rule until then.
inline constexpr int kStatusSettleMs = 2 * kWriteIntervalMs;
// The default kick (no per-weapon numbers): amplitude 5 at 40 Hz, the
// vibration values a shipped profile set carries unused (res. 7.1). The kick
// starts at the click's start zone, never below 1 (a vibration from zone 0
// runs at rest, res. 1.5).
inline constexpr std::uint8_t kKickAmplitude = 5;
inline constexpr std::uint8_t kKickFrequency = 40;
inline constexpr std::uint8_t kMinVibrationZone = 1;

// SemiAutomatic: no kick by default (docs/trigger-feel.md, "Why no
// semi-auto kick": Obsidian's single-shot pattern is squeeze then release
// [GP8]). Set to kKickMs to try one. OURS.
inline constexpr int kSemiKickMs = 0;

// Automatic with no per-weapon strength: the break at this share of the
// base's strength, never below 1.
// Light feedback at the break (T5, R2); fatigue scales with force times pulls
// (res. 4.11). The factor is OURS.
inline constexpr float kAutoBreakFactor = 0.5f;
// Rounds closer together than this get one continuous buzz instead of
// separate kicks. Res. 4.4 recommends switching at about 10 rounds a second,
// rated weak: nobody measured where pulses fuse. TUNE BY FEEL (res. 5 test E).
inline constexpr int kAutoPulseMinIntervalMs = 100;
// The continuous buzz: res. 7.3, automatic faster than 10 a second.
inline constexpr std::uint8_t kBuzzAmplitude = 3;
inline constexpr std::uint8_t kBuzzFrequency = 30;
// With no interval from the game: 600 rounds a minute, the middle of the
// automatic rows in res. 4.4. OURS.
inline constexpr int kDefaultAutoIntervalMs = 100;

// Burst: separate kicks need a kick plus one write interval of Off; below
// this interval a burst is one continuous buzz. A write-rate limit, not feel.
inline constexpr int kMinPulseIntervalMs = 60;
static_assert(kMinPulseIntervalMs >= kKickMs + kWriteIntervalMs, "pulses would merge in the writes");
// With no count or interval from the game. OURS.
inline constexpr int kDefaultBurstCount = 3;
inline constexpr int kDefaultBurstIntervalMs = 80;

// Charge: resistance rising from 1 to this over the charge time, from the
// click's end zone (T7, R4, res. 4.5). 4 is the cap res. 7.2 sets for any
// sustained R2 effect.
inline constexpr std::uint8_t kChargeMaxStrength = 4;
// No charge time from the game: a gentle 1 s ramp and no ready cue, since a
// cue at a guessed time would lie. OURS, flagged.
inline constexpr int kDefaultChargeMs = 1000;
// The ready cue at full charge: res. 7.3 says amplitude 8 for 35 ms; we cap
// at 6 (T12) and lengthen to 50 ms so it outlasts a write. 60 Hz, not the
// kick's 40, so it differs in kind from a shot (res. 4.9). OURS.
inline constexpr int kChargeCueMs = 50;
inline constexpr std::uint8_t kChargeCueAmplitude = 6;
inline constexpr std::uint8_t kChargeCueFrequency = 60;
// The release cue: res. 7.3 gives amplitude 7, 40 Hz, 50 ms; capped at 6.
// From zone 1 so it plays while the finger is still on its way out.
inline constexpr int kReleaseCueMs = 50;
inline constexpr std::uint8_t kReleaseCueAmplitude = 6;
inline constexpr std::uint8_t kReleaseCueFrequency = 40;

// Budget: every effect the program adds is capped here before the strength
// scale (T12, R13). The game's own base effect is not capped.
inline constexpr std::uint8_t kMaxAmplitude = 6;
inline constexpr std::uint8_t kMaxHeldStrength = 4;
// A program-added effect stops after this much continuous firing; the
// trigger goes Off until released. Fatigue complaints cluster on sustained
// fire (res. 4.11, guide principle 6). OURS.
inline constexpr int kMaxActiveMs = 5000;

// Accepted ranges of the triggerfeel line (docs/architecture.md).
inline constexpr unsigned kMaxIntervalMs = 10000;
inline constexpr unsigned kMaxBurstCount = 20;
inline constexpr unsigned kMaxChargeMs = 30000;

}  // namespace ow2ds::feel
