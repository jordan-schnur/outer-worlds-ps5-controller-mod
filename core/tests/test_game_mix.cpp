#include "doctest.h"

// MSVC needs the complete stream type when a std::string is compared in a
// CHECK; doctest only forward-declares it, and gcc and clang let that pass.
#include <ostream>
#include <string>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "ow2ds/config.h"
#include "ow2ds/game_mix.h"
#include "ow2ds/settings.h"

using namespace ow2ds;

namespace {

constexpr std::size_t kBlock = 32;  // one Bluetooth report

std::vector<StereoFrame> sine_block(double& phase, float level, double hz) {
    std::vector<StereoFrame> v(kBlock);
    for (StereoFrame& f : v) {
        const float x = level * static_cast<float>(std::sin(phase));
        f = {x, x};
        phase += 2.0 * 3.14159265358979323846 * hz / kHapticsRate;
    }
    return v;
}

float peak(std::span<const StereoFrame> v) {
    float p = 0.0f;
    for (const StereoFrame& f : v) p = std::max({p, std::fabs(f.left), std::fabs(f.right)});
    return p;
}

ShotTrain one_kick(double start, float amplitude = 0.375f) {
    ShotTrain t;
    t.id = 1;
    t.count = 1;
    t.start = start;
    t.hz = 40.0f;
    t.amplitude = amplitude;
    t.length_ms = 35.0f;
    t.duck_tail_ms = 150.0f;
    t.duck_db = 9.0f;
    return t;
}

// The sender's mix as it was before GameMix (T21, d56d5ff), for the check
// that the defaults still give the same frames.
class OldMix {
public:
    explicit OldMix(const Config& c)
        : synth_(kHapticsRate, c.haptics_rumble_low_hz, c.haptics_rumble_high_hz),
          mixer_(kHapticsRate, c.haptics, c.haptics_gain, c.haptics_rumble_mix),
          tick_(kHapticsRate, c.haptics_ui_ticks) {}
    ShotPlayer shot;
    TickSynth& tick() { return tick_; }
    void fill(std::span<const StereoFrame> audio, std::span<StereoFrame> out, double now,
              Rumble rumble, bool paused, bool muted, bool ticks_allowed) {
        synth_.set(rumble);
        const bool rumble_active = rumble.low != 0 || rumble.high != 0;
        mixer_.set_paused(paused);
        const bool kicks_allowed = ticks_allowed && !paused;
        for (std::size_t i = 0; i < out.size(); ++i) {
            const double t = now + static_cast<double>(i) / kHapticsRate;
            const float k = kicks_allowed ? shot.sample(t) : 0.0f;
            StereoFrame r = synth_.next();
            r = {r.left + k, r.right + k};
            const bool duck = rumble_active || shot.duck(t);
            StereoFrame f = mixer_.process(audio[i], r, duck);
            const float tick = tick_.next();
            if (tick != 0.0f && ticks_allowed)
                f = {soft_limit(f.left + tick), soft_limit(f.right + tick)};
            out[i] = muted ? StereoFrame{} : f;
        }
    }

private:
    RumbleSynth synth_;
    AudioPathMixer mixer_;
    TickSynth tick_;
};

GameMixInputs plain(const Config& c) {
    GameMixInputs in;
    in.gain = c.haptics_gain;
    return in;
}

}  // namespace

TEST_CASE("game mix: the T40 shot tuning gives the frames the sender gave before") {
    // The mix itself is unchanged; T43 only changed the shot kick's
    // defaults, so this runs the T21 kick (gain 0.6, no floor, 9 dB, the
    // game's rumble untouched) through both.
    const Config c;
    OldMix old(c);
    GameMix mix(kHapticsRate, c);
    ShotKickTuning tuning;
    tuning.enabled = true;
    tuning.gain = 0.6f;
    tuning.floor = 0.0f;
    tuning.duck_tail_ms = 150.0f;
    tuning.duck_db = 9.0f;
    tuning.rumble_duck_db = 0.0f;
    FeelSpec burst;
    burst.mode = FeelMode::Burst;
    burst.shot_interval_ms = 60;
    burst.burst_count = 4;
    const ShotTrain train = *shot_train(burst, ShotEdge::Press, 0.1, tuning);
    double phase = 0.0;
    std::vector<StereoFrame> a(kBlock), b(kBlock);
    float worst = 0.0f;
    for (int block = 0; block < 120; ++block) {
        const double now = block * kBlock / kHapticsRate;
        const auto audio = sine_block(phase, 0.6f, 55.0);
        const Rumble rumble = block >= 30 && block < 50 ? Rumble{200, 90} : Rumble{0, 0};
        const bool paused = block >= 90 && block < 100;
        const bool muted = block >= 105 && block < 108;
        if (block == 10) {
            old.shot.offer(train, now);
            mix.offer_shot(train, now);
        }
        if (block == 60 || block == 95) {
            old.tick().trigger();
            mix.trigger_tick();
        }
        old.fill(audio, a, now, rumble, paused, muted, true);
        GameMixInputs in = plain(c);
        in.rumble = rumble;
        in.paused = paused;
        in.muted = muted;
        mix.mix(audio, b, now, in);
        for (std::size_t i = 0; i < kBlock; ++i)
            worst = std::max({worst, std::fabs(a[i].left - b[i].left), std::fabs(a[i].right - b[i].right)});
    }
    CHECK(worst < 1e-6f);
}

TEST_CASE("game mix: muted is silence, kick and tick included") {
    const Config c;
    GameMix mix(kHapticsRate, c);
    mix.offer_shot(one_kick(0.0), 0.0);
    mix.trigger_tick();
    double phase = 0.0;
    std::vector<StereoFrame> out(kBlock);
    GameMixInputs in = plain(c);
    in.muted = true;
    in.rumble = {255, 255};
    mix.mix(sine_block(phase, 0.6f, 55.0), out, 0.0, in);
    CHECK(peak(out) == 0.0f);
}

TEST_CASE("game mix: pause and the switches stop a kick; the pause leaves the tick") {
    const Config c;
    const std::vector<StereoFrame> quiet(kBlock);
    std::vector<StereoFrame> out(kBlock);
    {
        GameMix mix(kHapticsRate, c);
        mix.offer_shot(one_kick(0.0), 0.0);
        mix.mix(quiet, out, 0.0, plain(c));
        CHECK(peak(out) > 0.2f);  // the kick on its own
    }
    {
        GameMix mix(kHapticsRate, c);
        mix.offer_shot(one_kick(0.0), 0.0);
        GameMixInputs in = plain(c);
        in.paused = true;
        mix.mix(quiet, out, 0.0, in);
        CHECK(peak(out) == 0.0f);
        mix.trigger_tick();
        mix.mix(quiet, out, kBlock / kHapticsRate, in);
        CHECK(peak(out) > 0.1f);  // a menu click is felt in a paused menu
    }
    {
        GameMix mix(kHapticsRate, c);
        mix.offer_shot(one_kick(0.0), 0.0);
        mix.trigger_tick();
        GameMixInputs in = plain(c);
        in.ticks_allowed = false;  // effects off or the game's vibration off
        mix.mix(quiet, out, 0.0, in);
        CHECK(peak(out) == 0.0f);
    }
}

TEST_CASE("game mix: the shot's duck depth comes from the train") {
    const Config c;
    // The sound arrives 60 ms after the kick, well inside the window.
    auto sound_peak = [&](float duck_db) {
        GameMix mix(kHapticsRate, c);
        ShotTrain t = one_kick(0.0);
        t.duck_db = duck_db;
        mix.offer_shot(t, 0.0);
        double phase = 0.0;
        std::vector<StereoFrame> out(kBlock);
        float p = 0.0f;
        for (int block = 0; block < 12; ++block) {
            const double now = block * kBlock / kHapticsRate;
            const auto audio = sine_block(phase, block >= 6 ? 0.4f : 0.0f, 55.0);
            mix.mix(audio, out, now, plain(c));
            if (block >= 6) p = std::max(p, peak(out));
        }
        return p;
    };
    const float none = sound_peak(0.0f);
    const float nine = sound_peak(9.0f);
    const float total = sound_peak(60.0f);
    CHECK(none > 0.15f);  // 0.4 at the default strength of 0.5
    CHECK(nine == doctest::Approx(none * std::pow(10.0f, -9.0f / 20.0f)).epsilon(0.05));
    CHECK(total < 0.001f);
}

TEST_CASE("game mix: the game's rumble is held down in the shot window only when asked") {
    const Config c;
    auto rumble_peaks = [&](float rumble_duck_db) {
        GameMix mix(kHapticsRate, c);
        ShotTrain t = one_kick(0.0, 0.0f);  // a silent kick, so only the rumble shows
        t.rumble_duck_db = rumble_duck_db;
        mix.offer_shot(t, 0.0);
        const std::vector<StereoFrame> quiet(kBlock);
        std::vector<StereoFrame> out(kBlock);
        GameMixInputs in = plain(c);
        in.rumble = {255, 255};
        float inside = 0.0f;
        float after = 0.0f;
        for (int block = 0; block < 90; ++block) {
            const double now = block * kBlock / kHapticsRate;
            mix.mix(quiet, out, now, in);
            if (now >= 0.05 && now < 0.15) inside = std::max(inside, peak(out));
            if (now >= 0.85) after = std::max(after, peak(out));
        }
        return std::pair{inside, after};
    };
    const auto off = rumble_peaks(0.0f);
    const auto on = rumble_peaks(60.0f);
    CHECK(off.first > 0.5f);
    CHECK(on.first < 0.01f);
    CHECK(on.second == doctest::Approx(off.second).epsilon(0.02));  // back once the window ends
}

TEST_CASE("game mix: the ring target") {
    const RingTarget d = ring_target(Config{}.haptics_ring_ms, kHapticsRate);
    // The sender's old constants: trim over 192 to 96, prime at 64.
    CHECK(d.max_backlog == 192);
    CHECK(d.keep == 96);
    CHECK(d.prime == 64);
    const RingTarget low = ring_target(16.0f, kHapticsRate);
    CHECK(low.keep == 48);
    CHECK(low.max_backlog == 96);
    CHECK(low.prime == 32);  // never under one report
    CHECK(ring_target(1.0f, kHapticsRate).keep == 48);    // clamped to 16 ms
    CHECK(ring_target(500.0f, kHapticsRate).keep == 192);  // and to 64 ms
}

TEST_CASE("game mix: the ring reader primes, trims and re-primes after an underrun") {
    HapticsRing<1024> ring;
    RingReader reader(ring_target(32.0f, kHapticsRate));
    std::vector<StereoFrame> in(40, StereoFrame{0.5f, 0.5f});
    std::vector<StereoFrame> out(kBlock);
    ring.push(in);
    RingReader::Result r = reader.read(ring, out);
    CHECK_FALSE(r.read);  // 40 waiting, under the 64 it primes to
    CHECK(ring.available() == 40);
    ring.push(in);
    r = reader.read(ring, out);
    CHECK(r.read);
    CHECK(r.waiting == 80);
    CHECK(ring.available() == 48);
    // Too much waiting: trimmed to the target before the read.
    std::vector<StereoFrame> lots(200, StereoFrame{0.5f, 0.5f});
    ring.push(lots);
    r = reader.read(ring, out);
    CHECK(r.waiting == 96);
    CHECK(ring.available() == 64);
    out.assign(100, StereoFrame{});
    r = reader.read(ring, out);
    CHECK(r.underrun);
    out.assign(kBlock, StereoFrame{});
    ring.push(in);
    r = reader.read(ring, out);
    CHECK_FALSE(r.read);  // priming again
}

TEST_CASE("game mix: the ring target setting") {
    Config c;
    CHECK(c.haptics_ring_ms == doctest::Approx(32.0f));
    CHECK(assign_setting(c, "haptics.ring_ms", "21"));
    CHECK(c.haptics_ring_ms == doctest::Approx(21.0f));
    CHECK_FALSE(assign_setting(c, "haptics.ring_ms", "8"));
}

TEST_CASE("rehearsal: each kick brings a late sound and, if asked, a late rumble") {
    RehearsalTuning r;
    r.audio_delay_ms = 70.0f;
    r.audio_level = 0.7f;
    r.rumble_delay_ms = 40.0f;
    r.rumble_level = 0.5f;
    r.rumble_ms = 100.0f;
    ShotRehearsal reh(r);
    ShotPlayer p;
    FeelSpec burst;
    burst.mode = FeelMode::Burst;
    burst.shot_interval_ms = 60;
    burst.burst_count = 3;
    ShotKickTuning t;
    t.enabled = true;
    p.offer(*shot_train(burst, ShotEdge::Press, 1.0, t), 1.0);
    float sound_before = 0.0f;
    float sound_first = 0.0f;
    int rumble_frames = 0;
    for (int block = 0; block < 60; ++block) {
        const double now = 1.0 + block * kBlock / kHapticsRate;
        reh.schedule(p, now, kBlock, kHapticsRate);
        for (std::size_t i = 0; i < kBlock; ++i) {
            const double s = now + i / kHapticsRate;
            const float a = std::fabs(reh.audio_at(s));
            if (s < 1.07) sound_before = std::max(sound_before, a);
            if (s >= 1.07 && s < 1.12) sound_first = std::max(sound_first, a);
            if (reh.rumble_at(s).low != 0) ++rumble_frames;
        }
    }
    CHECK(reh.kicks() == 3);
    CHECK(sound_before == 0.0f);
    CHECK(sound_first > 0.5f);
    // Three rumbles of 100 ms from 40 ms after each kick, overlapping: from
    // 1.04 to 1.26 s.
    CHECK(rumble_frames == doctest::Approx(0.22 * kHapticsRate).epsilon(0.03));
}

TEST_CASE("rehearsal: no rumble unless a level is given") {
    RehearsalTuning r;
    ShotRehearsal reh(r);
    ShotPlayer p;
    ShotKickTuning t;
    t.enabled = true;
    FeelSpec semi;
    p.offer(*shot_train(semi, ShotEdge::Press, 0.0, t), 0.0);
    for (int block = 0; block < 30; ++block) {
        const double now = block * kBlock / kHapticsRate;
        reh.schedule(p, now, kBlock, kHapticsRate);
        for (std::size_t i = 0; i < kBlock; ++i) CHECK(reh.rumble_at(now + i / kHapticsRate).low == 0);
    }
    CHECK(reh.kicks() == 1);
}
