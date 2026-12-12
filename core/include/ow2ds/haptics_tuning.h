#pragma once

namespace ow2ds {

// Every knob of the audio-to-haptics chain past the capture, read from the
// [haptics] section. "Research 6.2" is docs/research/haptics.md section 6.2,
// the recommended chain; the research itself marks most of its numbers as
// its own starting values rather than measurements, and says so per stage.
// Values marked OURS have no number in the research.
struct HapticsTuning {
    // off: the T14 chain, a plain filtered copy of the mix, with no onset
    // gate, ceiling, fatigue limit or ducking.
    bool gate = true;

    // Research 6.2 [3]: 25 Hz, 2nd order. 0 leaves only the 10 Hz DC blocker.
    float highpass_hz = 25.0f;
    // Research 6.2 [4]: 4th order (2 gives the T14 filter).
    int lowpass_order = 4;

    // The audio path never exceeds this share of full scale, so rumble keeps
    // the top of the range. Research 6.2 [8] starts at 0.6; we take 0.5
    // after the owner's first in-game run found the audio path too
    // prominent next to rumble.
    float ceiling = 0.5f;

    // Onset detection, research 6.2 [5] and [6]: the fast follower's 1 ms
    // and 80 ms are the DS5Dongle's published values [S37]; the slow
    // follower's 150 ms and 1.2 s and the ratio range 1.0 are the research's
    // own starting values.
    float fast_attack_ms = 1.0f;
    float fast_release_ms = 80.0f;
    float slow_attack_ms = 150.0f;
    float slow_release_ms = 1200.0f;
    float onset_range = 1.0f;  // gain = (fast/slow - 1) / onset_range
    // Floor for steady content while the gate is open. Research 6.2 [6]
    // suggests 0.3 so engines and rain stay felt; we default to 0 because
    // the owner's first run was "mostly just music". Raise it to bring
    // steady rumble-like sound back.
    float sustain = 0.0f;

    // Level gate, research 6.2 [7]: opens above -34 dBFS and above -20 dB
    // relative to the recent peak, closes 6 dB below that, holds 50 ms (the
    // hold is TI's example [S31]). The research asks for a 10 s rolling peak;
    // ours is a peak that decays with a 10 s time constant, so a loud hit
    // raises the relative floor for somewhat longer than 10 s.
    float gate_open_dbfs = -34.0f;
    float gate_relative_db = -20.0f;
    float gate_hysteresis_db = 6.0f;
    float gate_hold_ms = 50.0f;
    float peak_window_s = 10.0f;
    // OURS: gain smoothing so the gate never clicks. The attack matches the
    // fast follower's; the release matches its 80 ms.
    float gate_attack_ms = 1.0f;
    float gate_release_ms = 80.0f;

    // Beat lock, OURS (the research has no answer for rhythmic music): when
    // `beat_count` onset intervals in a row agree within `beat_tolerance`
    // and fall in a musical tempo range (0.25 to 1.5 s, 40 to 240 bpm), the
    // onsets are treated as a beat and scaled by 1 - beat_suppression. An
    // onset off that grid, or a gap of twice the beat, unlocks it. Faster
    // repeats (automatic fire) are outside the tempo range and pass.
    bool beat_lock = true;
    float beat_min_interval_s = 0.25f;
    float beat_max_interval_s = 1.5f;
    float beat_tolerance = 0.15f;
    int beat_count = 3;
    float beat_suppression = 1.0f;

    // Fatigue, research 6.2 [10] (numbers marked weak there): when the
    // audio path's 10 s RMS exceeds 0.35 of its ceiling, its gain falls by
    // 4 dB over about 1 s and recovers over about 5 s. (The research says
    // "of full scale"; measured against our lower ceiling it could never
    // trigger, so the share is of the ceiling.)
    float fatigue_threshold = 0.35f;
    float fatigue_db = 4.0f;
    float fatigue_window_s = 10.0f;
    float fatigue_attack_s = 1.0f;
    float fatigue_release_s = 5.0f;

    // Priority ducking while the game's rumble plays, research 6.1 R5 and
    // 6.2 [11]: 6 to 9 dB (we take 9, so the game's rumble reads clearly),
    // 5 ms attack, 150 ms release.
    float duck_db = 9.0f;
    float duck_attack_ms = 5.0f;
    float duck_release_ms = 150.0f;

    // `haptics pause` fades the audio path over 50 ms, research 6.2 [1].
    float pause_fade_ms = 50.0f;

    bool operator==(const HapticsTuning&) const = default;
};

}  // namespace ow2ds
