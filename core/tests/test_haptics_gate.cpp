#include "doctest.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "ow2ds/haptics_gate.h"

using namespace ow2ds;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kRate = kHapticsRate;

int samples(double seconds) { return static_cast<int>(seconds * kRate); }

float sine(double t, double hz, double amp) {
    return static_cast<float>(amp * std::sin(2.0 * kPi * hz * t));
}

// Deterministic white noise in -1..1.
struct Noise {
    std::uint32_t s = 12345;
    float next() {
        s = s * 1664525u + 1013904223u;
        return static_cast<float>(static_cast<double>(s) / 4294967296.0 * 2.0 - 1.0);
    }
};

HapticsTuning tuning(float sustain) {
    HapticsTuning t;
    t.sustain = sustain;
    return t;
}

double rms(const std::vector<float>& v, std::size_t from, std::size_t to) {
    double sum = 0.0;
    for (std::size_t i = from; i < to; ++i) sum += static_cast<double>(v[i]) * v[i];
    return std::sqrt(sum / static_cast<double>(to - from));
}

// Runs a mono signal through the gate and returns the output (left channel).
std::vector<float> gate_run(OnsetGate& g, const std::vector<float>& in) {
    std::vector<float> out;
    out.reserve(in.size());
    for (float x : in) out.push_back(g.process({x, x}).left);
    return out;
}

}  // namespace

TEST_CASE("gate: silence stays silent") {
    OnsetGate g(kRate, HapticsTuning{});
    for (int i = 0; i < samples(2.0); ++i) CHECK(g.process(StereoFrame{}) == StereoFrame{});
    CHECK_FALSE(g.open());
}

TEST_CASE("gate: a steady tone falls to the sustain floor after the hold") {
    for (float sustain : {0.0f, 0.3f}) {
        OnsetGate g(kRate, tuning(sustain));
        std::vector<float> in;
        for (int i = 0; i < samples(5.0); ++i) in.push_back(sine(i / kRate, 60.0, 0.5));
        const auto out = gate_run(g, in);
        const double ratio = rms(out, samples(4.0), samples(5.0)) / rms(in, samples(4.0), samples(5.0));
        CHECK(ratio < sustain + 0.12);
        CHECK(ratio >= sustain * 0.9);
    }
}

TEST_CASE("gate: steady noise falls to the sustain floor") {
    for (float sustain : {0.0f, 0.3f}) {
        OnsetGate g(kRate, tuning(sustain));
        Noise n;
        std::vector<float> in;
        for (int i = 0; i < samples(6.0); ++i) in.push_back(0.4f * n.next());
        const auto out = gate_run(g, in);
        const double ratio = rms(out, samples(4.0), samples(6.0)) / rms(in, samples(4.0), samples(6.0));
        CHECK(ratio < sustain + 0.2);
    }
}

TEST_CASE("gate: an isolated burst passes with its attack intact") {
    OnsetGate g(kRate, tuning(0.0f));
    std::vector<float> in(samples(1.0), 0.0f);
    for (int i = 0; i < samples(0.1); ++i) in.push_back(sine(i / kRate, 60.0, 0.6));
    in.resize(in.size() + samples(1.0), 0.0f);
    const auto out = gate_run(g, in);

    const std::size_t start = samples(1.0);
    float early = 0.0f;  // the first 20 ms of the burst
    for (std::size_t i = start; i < start + samples(0.02); ++i) early = std::max(early, std::fabs(out[i]));
    CHECK(early > 0.45f);
    CHECK(rms(out, start, start + samples(0.1)) > 0.7 * rms(in, start, start + samples(0.1)));
    // Gone again well after the burst.
    CHECK(rms(out, start + samples(0.6), start + samples(1.0)) < 1e-3);
}

TEST_CASE("gate: a burst over a steady bed passes while the bed stays down") {
    OnsetGate g(kRate, tuning(0.0f));
    std::vector<float> in;
    const int bed = samples(4.0);
    for (int i = 0; i < bed; ++i) in.push_back(sine(i / kRate, 80.0, 0.1));
    for (int i = 0; i < samples(0.1); ++i)
        in.push_back(sine((bed + i) / kRate, 80.0, 0.1) + sine(i / kRate, 45.0, 0.6));
    for (int i = 0; i < samples(3.0); ++i)
        in.push_back(sine((bed + samples(0.1) + i) / kRate, 80.0, 0.1));
    const auto out = gate_run(g, in);

    // Before the burst the bed is held down.
    CHECK(rms(out, samples(3.0), samples(4.0)) < 0.2 * rms(in, samples(3.0), samples(4.0)));
    // The burst comes through.
    CHECK(rms(out, bed, bed + samples(0.1)) > 0.6 * rms(in, bed, bed + samples(0.1)));
    // And the bed goes back down afterwards.
    const std::size_t after = bed + samples(2.0);
    CHECK(rms(out, after, after + samples(1.0)) < 0.2 * rms(in, after, after + samples(1.0)));
}

TEST_CASE("gate: speech-like 4 Hz amplitude modulation is mostly suppressed") {
    OnsetGate g(kRate, tuning(0.3f));
    std::vector<float> in;
    for (int i = 0; i < samples(8.0); ++i) {
        const double t = i / kRate;
        const double envelope = std::max(0.0, std::sin(2.0 * kPi * 4.0 * t));  // syllables
        in.push_back(static_cast<float>(envelope) * sine(t, 120.0, 0.5));
    }
    const auto out = gate_run(g, in);
    CHECK(rms(out, samples(3.0), samples(8.0)) < 0.5 * rms(in, samples(3.0), samples(8.0)));
}

TEST_CASE("gate: quiet content under the absolute threshold never opens it") {
    OnsetGate g(kRate, tuning(0.3f));
    for (int i = 0; i < samples(1.0); ++i) g.process(StereoFrame{});
    float peak = 0.0f;
    for (int i = 0; i < samples(1.0); ++i) {
        const float x = sine(i / kRate, 60.0, 0.01);  // -40 dBFS
        peak = std::max(peak, std::fabs(g.process({x, x}).left));
    }
    CHECK_FALSE(g.open());
    CHECK(peak < 1e-4f);
}

TEST_CASE("gate: output does not depend on block size and never jumps") {
    Noise n;
    std::vector<StereoFrame> in;
    for (int i = 0; i < samples(3.0); ++i) {
        const float burst = (i / samples(0.5)) % 2 == 0 ? 0.5f : 0.02f;
        in.push_back({burst * n.next(), burst * n.next()});
    }
    const auto run = [&](std::size_t chunk) {
        OnsetGate g(kRate, HapticsTuning{});
        std::vector<StereoFrame> frames = in;
        for (std::size_t pos = 0; pos < frames.size(); pos += chunk) {
            const std::size_t k = std::min(chunk, frames.size() - pos);
            g.process(std::span<StereoFrame>(frames.data() + pos, k));
        }
        return frames;
    };
    const auto whole = run(in.size());
    for (std::size_t chunk : {1u, 7u, 32u, 333u}) CHECK(run(chunk) == whole);

    // The gain moves smoothly: frame-to-frame gain change stays small.
    OnsetGate g(kRate, HapticsTuning{});
    float prev = 0.0f;
    float biggest = 0.0f;
    for (const StereoFrame& f : in) {
        g.process(f);
        biggest = std::max(biggest, std::fabs(g.gain() - prev));
        prev = g.gain();
    }
    CHECK(biggest < 0.3f);
}

TEST_CASE("gate: off passes everything unchanged") {
    HapticsTuning t;
    t.gate = false;
    OnsetGate g(kRate, t);
    for (int i = 0; i < 100; ++i) {
        const StereoFrame f{sine(i / kRate, 60.0, 0.4), 0.1f};
        CHECK(g.process(f) == f);
    }
}

TEST_CASE("fatigue: a long strong stretch pulls the gain down, quiet restores it") {
    FatigueLimiter f(kRate, HapticsTuning{});
    CHECK(f.gain() == 1.0f);
    for (int i = 0; i < samples(30.0); ++i) {
        const float x = sine(i / kRate, 60.0, 0.9);
        f.process({x, x});
    }
    const float tired = f.gain();
    CHECK(tired == doctest::Approx(std::pow(10.0f, -4.0f / 20.0f)).epsilon(0.03));
    for (int i = 0; i < samples(40.0); ++i) f.process(StereoFrame{});
    CHECK(f.gain() > 0.97f);
}

TEST_CASE("fatigue: short strong bursts do not trigger it") {
    FatigueLimiter f(kRate, HapticsTuning{});
    for (int i = 0; i < samples(1.0); ++i) {
        const float x = sine(i / kRate, 60.0, 0.9);
        f.process({x, x});
    }
    CHECK(f.gain() > 0.99f);
}

TEST_CASE("ducker: ducks smoothly by the configured amount while rumble plays") {
    Ducker d(kRate, HapticsTuning{});
    const StereoFrame one{1.0f, 1.0f};
    CHECK(d.process(one, false).left == 1.0f);
    for (int i = 0; i < samples(0.1); ++i) d.process(one, true);
    CHECK(d.gain() == doctest::Approx(std::pow(10.0f, -9.0f / 20.0f)).epsilon(0.02));
    float prev = d.gain();
    float biggest = 0.0f;
    for (int i = 0; i < samples(1.0); ++i) {
        d.process(one, false);
        biggest = std::max(biggest, std::fabs(d.gain() - prev));
        prev = d.gain();
    }
    CHECK(d.gain() > 0.99f);
    CHECK(biggest < 0.01f);  // a 150 ms release, not a step
}

TEST_CASE("mixer: strength, ceiling, rumble and pause") {
    HapticsTuning t;
    AudioPathMixer m(kRate, t, 0.5f, 1.0f);
    // Strength scales the audio path below the ceiling's knee.
    CHECK(m.process({0.2f, 0.2f}, {}, false).left == doctest::Approx(0.1f).epsilon(0.01));
    // The audio path never exceeds the ceiling, however hot.
    m.set_gain(4.0f);
    for (int i = 0; i < 100; ++i) CHECK(m.process({1.0f, -1.0f}, {}, false).left <= 0.6f);

    // Pause fades the audio path out but leaves rumble alone.
    AudioPathMixer p(kRate, t, 1.0f, 1.0f);
    p.set_paused(true);
    StereoFrame last{};
    for (int i = 0; i < samples(0.2); ++i) last = p.process({0.3f, 0.3f}, {0.2f, 0.0f}, true);
    CHECK(last.left == doctest::Approx(0.2f).epsilon(0.02));
    CHECK(last.right == doctest::Approx(0.0f));
    // And comes back on resume (once the duck from the rumble above has
    // released too).
    p.set_paused(false);
    for (int i = 0; i < samples(1.0); ++i) last = p.process({0.3f, 0.3f}, {}, false);
    CHECK(last.left == doctest::Approx(0.3f).epsilon(0.03));
}

TEST_CASE("mixer: gate off skips fatigue and ducking") {
    HapticsTuning t;
    t.gate = false;
    t.ceiling = 1.0f;
    AudioPathMixer m(kRate, t, 1.0f, 1.0f);
    StereoFrame last{};
    for (int i = 0; i < samples(0.5); ++i) last = m.process({0.3f, 0.3f}, {}, true);
    CHECK(last.left == doctest::Approx(0.3f).epsilon(0.01));
}

// Music-like material, with the shipped defaults: the owner's first in-game
// run found music was most of what came through.
namespace {

// A kick: a 50 Hz thump decaying over about 60 ms.
float kick(double since) {
    if (since < 0.0 || since > 0.3) return 0.0f;
    return static_cast<float>(0.6 * std::exp(-since / 0.06) * std::sin(2.0 * kPi * 50.0 * since));
}

std::vector<float> with_defaults(const std::vector<float>& in) {
    OnsetGate g(kRate, HapticsTuning{});
    return gate_run(g, in);
}

}  // namespace

TEST_CASE("gate music: a sustained bass line stays down") {
    std::vector<float> in;
    const double notes[] = {55.0, 65.4, 73.4, 49.0};
    double phase = 0.0;
    for (int i = 0; i < samples(8.0); ++i) {
        const double t = i / kRate;
        const double hz = notes[static_cast<int>(t / 0.5) % 4];
        phase += 2.0 * kPi * hz / kRate;
        in.push_back(static_cast<float>(0.4 * std::sin(phase)));
    }
    const auto out = with_defaults(in);
    CHECK(rms(out, samples(3.0), samples(8.0)) < 0.1 * rms(in, samples(3.0), samples(8.0)));
}

TEST_CASE("gate music: a slow swell stays down") {
    std::vector<float> in;
    for (int i = 0; i < samples(6.0); ++i) {
        const double t = i / kRate;
        const double level = 0.5 * std::min(1.0, t / 3.0);
        in.push_back(static_cast<float>(level * std::sin(2.0 * kPi * 45.0 * t)));
    }
    const auto out = with_defaults(in);
    CHECK(rms(out, samples(1.0), samples(6.0)) < 0.15 * rms(in, samples(1.0), samples(6.0)));
}

TEST_CASE("gate music: a steady kick at 120 bpm stops passing after a few beats") {
    std::vector<float> in;
    for (int i = 0; i < samples(12.0); ++i) {
        const double t = i / kRate;
        const double beat = std::fmod(t, 0.5);
        in.push_back(kick(beat) + sine(t, 70.0, 0.05));  // over a quiet bass pad
    }
    const auto out = with_defaults(in);
    // The first beat is an onset like any other.
    CHECK(rms(out, 0, samples(0.1)) > 0.5 * rms(in, 0, samples(0.1)));
    // Once the tempo is plain it is held down.
    CHECK(rms(out, samples(6.0), samples(12.0)) < 0.1 * rms(in, samples(6.0), samples(12.0)));
}

TEST_CASE("gate music: a kick that speeds up stays locked out") {
    std::vector<float> in;
    double next = 0.0, interval = 0.6;
    for (int i = 0; i < samples(12.0); ++i) {
        const double t = i / kRate;
        if (t >= next + interval) {
            next += interval;
            interval = std::max(0.4, interval * 0.99);  // a gentle accelerando
        }
        in.push_back(kick(t - next));
    }
    const auto out = with_defaults(in);
    CHECK(rms(out, samples(6.0), samples(12.0)) < 0.15 * rms(in, samples(6.0), samples(12.0)));
}

TEST_CASE("gate music: isolated hits at irregular times all pass") {
    const double hits[] = {0.7, 1.9, 2.3, 4.0, 4.4, 6.1, 7.5, 7.9};
    std::vector<float> in;
    for (int i = 0; i < samples(9.0); ++i) {
        const double t = i / kRate;
        float x = 0.0f;
        for (double h : hits) x += kick(t - h);
        in.push_back(x);
    }
    const auto out = with_defaults(in);
    for (double h : hits) {
        const std::size_t from = samples(h), to = samples(h + 0.1);
        CHECK(rms(out, from, to) > 0.6 * rms(in, from, to));
    }
}

TEST_CASE("gate music: a hit off the beat still passes while a beat plays") {
    std::vector<float> in;
    for (int i = 0; i < samples(10.0); ++i) {
        const double t = i / kRate;
        float x = kick(std::fmod(t, 0.5)) * 0.5f;
        x += static_cast<float>(1.2) * kick(t - 7.23);  // a louder event between beats
        in.push_back(x);
    }
    const auto out = with_defaults(in);
    const std::size_t from = samples(7.23), to = samples(7.33);
    CHECK(rms(out, from, to) > 0.5 * rms(in, from, to));
}

TEST_CASE("gate music: rapid fire is not mistaken for a beat") {
    // Ten shots a second, faster than any musical tempo the lock accepts.
    std::vector<float> in;
    for (int i = 0; i < samples(4.0); ++i) {
        const double t = i / kRate;
        in.push_back(kick(std::fmod(t, 0.1)) * (t > 1.0 && t < 3.0 ? 1.0f : 0.0f));
    }
    OnsetGate g(kRate, HapticsTuning{});
    gate_run(g, in);
    CHECK_FALSE(g.beat_locked());
}

TEST_CASE("gate music: an off-beat hit does not let the beat back in") {
    std::vector<float> in;
    for (int i = 0; i < samples(14.0); ++i) {
        const double t = i / kRate;
        float x = kick(std::fmod(t, 0.5));
        x += 1.2f * kick(t - 7.23);
        in.push_back(x);
    }
    OnsetGate g(kRate, HapticsTuning{});
    const auto out = gate_run(g, in);
    // The event passes...
    CHECK(rms(out, samples(7.23), samples(7.33)) > 0.5 * rms(in, samples(7.23), samples(7.33)));
    // ...and the beats right after it stay down.
    CHECK(rms(out, samples(7.5), samples(9.0)) < 0.1 * rms(in, samples(7.5), samples(9.0)));
    CHECK(g.beat_locked());
}

TEST_CASE("gate music: the lock releases when the music stops") {
    std::vector<float> in;
    for (int i = 0; i < samples(8.0); ++i) in.push_back(kick(std::fmod(i / kRate, 0.5)));
    for (int i = 0; i < samples(3.0); ++i) in.push_back(0.0f);
    in.push_back(0.0f);
    OnsetGate g(kRate, HapticsTuning{});
    gate_run(g, in);
    CHECK_FALSE(g.beat_locked());
}

TEST_CASE("mixer: fatigue engages on a sustained strong stream at the default ceiling") {
    AudioPathMixer m(kRate, HapticsTuning{}, 0.5f, 1.0f);
    for (int i = 0; i < samples(30.0); ++i) {
        const float x = sine(i / kRate, 60.0, 1.0);
        m.process({x, x}, {}, false);
    }
    CHECK(m.fatigue_gain() < 0.7f);
}

TEST_CASE("mixer: gate off applies no ceiling") {
    HapticsTuning t;
    t.gate = false;
    AudioPathMixer m(kRate, t, 1.0f, 1.0f);
    CHECK(m.process({0.45f, 0.45f}, {}, false).left == doctest::Approx(0.45f));
}

TEST_CASE("haptics processor: output does not depend on how input is chunked") {
    std::vector<StereoFrame> in;
    for (int i = 0; i < 48000 * 2; ++i) {
        const double t = i / 48000.0;
        const float x = static_cast<float>((std::fmod(t, 0.7) < 0.05 ? 0.6 : 0.02) * std::sin(2.0 * kPi * 55.0 * t));
        in.push_back({x, -x});
    }
    const auto run = [&](std::size_t chunk) {
        AudioHapticsProcessor p(48000, 150.0f, HapticsTuning{});
        std::vector<StereoFrame> out;
        for (std::size_t pos = 0; pos < in.size(); pos += chunk)
            p.process(std::span<const StereoFrame>(in.data() + pos, std::min(chunk, in.size() - pos)), out);
        return out;
    };
    const auto whole = run(in.size());
    for (std::size_t chunk : {1u, 441u, 480u, 4096u}) CHECK(run(chunk) == whole);
}
