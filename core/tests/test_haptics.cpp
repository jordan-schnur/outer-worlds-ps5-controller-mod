#include "doctest.h"

#include <atomic>
#include <cmath>
#include <thread>
#include <vector>

#include "ow2ds/haptics_dsp.h"
#include "ow2ds/haptics_gate.h"
#include "ow2ds/haptics_tuning.h"
#include "ow2ds/haptics_pattern.h"
#include "ow2ds/haptics_ring.h"
#include "ow2ds/rumble_synth.h"

using namespace ow2ds;

namespace {

constexpr double kPi = 3.14159265358979323846;

// Steady-state peak of a filter's response to a unit sine.
template <class Filter>
double sine_gain(Filter f, double freq, double rate) {
    const int n = static_cast<int>(rate);  // one second
    double peak = 0.0;
    for (int i = 0; i < n; ++i) {
        const float y = f.process(static_cast<float>(std::sin(2.0 * kPi * freq * i / rate)));
        if (i > n / 2) peak = std::max(peak, std::fabs(static_cast<double>(y)));
    }
    return peak;
}

}  // namespace

TEST_CASE("haptics dsp: biquad low-pass passes DC, is -3 dB at the cutoff, rejects far above") {
    const Biquad lp = Biquad::lowpass(200.0, 48000.0);
    CHECK(sine_gain(lp, 10.0, 48000.0) == doctest::Approx(1.0).epsilon(0.02));
    CHECK(sine_gain(lp, 200.0, 48000.0) == doctest::Approx(0.7071).epsilon(0.02));
    CHECK(sine_gain(lp, 2000.0, 48000.0) < 0.012);  // 2nd order: about 1/100 a decade up

    Biquad dc = Biquad::lowpass(200.0, 48000.0);
    float y = 0.0f;
    for (int i = 0; i < 48000; ++i) y = dc.process(1.0f);
    CHECK(y == doctest::Approx(1.0f).epsilon(0.001));
}

TEST_CASE("haptics dsp: DC blocker removes an offset and passes the haptic band") {
    DcBlocker b(48000.0);
    float y = 1.0f;
    for (int i = 0; i < 48000; ++i) y = b.process(0.5f);
    CHECK(std::fabs(y) < 0.001f);
    CHECK(sine_gain(DcBlocker(48000.0), 60.0, 48000.0) > 0.95);
}

TEST_CASE("haptics dsp: mono mix and downmix") {
    CHECK(mono_mix(1.0f, 0.0f) == 0.5f);
    CHECK(mono_mix(-1.0f, -1.0f) == -1.0f);
    const float stereo[] = {0.25f, -0.25f};
    CHECK(downmix_to_stereo(stereo) == StereoFrame{0.25f, -0.25f});
    const float mono[] = {0.5f};
    CHECK(downmix_to_stereo(mono) == StereoFrame{0.5f, 0.5f});
    const float surround[] = {0.1f, 0.2f, 1.0f, 1.0f, 0.3f, 0.4f};  // FL FR FC LFE BL BR
    const StereoFrame s = downmix_to_stereo(surround);
    CHECK(s.left > 0.1f);  // centre and LFE are felt on both sides
    CHECK(s.right > 0.2f);
    // FC and LFE on both sides, each surround on its own side, at -3 dB.
    CHECK(s.left == doctest::Approx(0.1f + 0.7071f * (1.0f + 1.0f + 0.3f)));
    CHECK(s.right == doctest::Approx(0.2f + 0.7071f * (1.0f + 1.0f + 0.4f)));
}

TEST_CASE("haptics dsp: soft limit is transparent when small and never exceeds full scale") {
    CHECK(soft_limit(0.0f) == 0.0f);
    CHECK(soft_limit(0.3f) == 0.3f);
    CHECK(soft_limit(-0.5f) == -0.5f);
    float prev = 0.0f;
    for (int i = 1; i <= 1000; ++i) {
        const float x = i * 0.01f;
        const float y = soft_limit(x);
        CHECK(y <= 1.0f);
        CHECK(y >= prev);  // monotonic: no wrap or fold-back
        CHECK(soft_limit(-x) == -y);
        prev = y;
    }
    CHECK(soft_limit(1e30f) <= 1.0f);
    CHECK(soft_limit(std::nanf("")) == 0.0f);
    CHECK(soft_limit(INFINITY) == doctest::Approx(1.0f));
}

TEST_CASE("haptics dsp: conversion to int8 and int16 clamps and rounds") {
    CHECK(to_int8(0.0f) == 0);
    CHECK(to_int8(1.0f) == 127);
    CHECK(to_int8(-1.0f) == -127);
    CHECK(to_int8(5.0f) == 127);
    CHECK(to_int8(-5.0f) == -127);
    CHECK(to_int8(0.5f) == 64);
    CHECK(to_int8(std::nanf("")) == 0);
    CHECK(to_int16(1.0f) == 32767);
    CHECK(to_int16(-2.0f) == -32767);
    CHECK(to_int16(0.5f) == 16384);
    CHECK(to_int16(std::nanf("")) == 0);
    CHECK(int16_to_float(32767) == doctest::Approx(1.0f).epsilon(0.001));
    CHECK(int16_to_float(-32768) == -1.0f);
}

TEST_CASE("haptics dsp: decimator averages blocks of 16 regardless of how input arrives") {
    std::vector<StereoFrame> input;
    for (int i = 0; i < 48 * 16 + 5; ++i)
        input.push_back({static_cast<float>(i % 7), -static_cast<float>(i % 5)});

    const auto run = [&](std::size_t chunk) {
        Decimator d(16);
        std::vector<StereoFrame> out;
        for (std::size_t pos = 0; pos < input.size(); pos += chunk) {
            const std::size_t n = std::min(chunk, input.size() - pos);
            d.process(std::span<const StereoFrame>(input.data() + pos, n), out);
        }
        return out;
    };
    const auto whole = run(input.size());
    REQUIRE(whole.size() == 48);
    float sum = 0.0f;
    for (int i = 0; i < 16; ++i) sum += input[i].left;
    CHECK(whole[0].left == doctest::Approx(sum / 16));
    for (std::size_t chunk : {1u, 3u, 15u, 16u, 17u, 100u}) CHECK(run(chunk) == whole);
}

namespace {
HapticsTuning ungated() {
    HapticsTuning t;
    t.gate = false;
    return t;
}

// Steady-state output level of the processor for a 48 kHz sine.
float processor_gain(AudioHapticsProcessor p, double hz) {
    std::vector<StereoFrame> in;
    for (int i = 0; i < 48000; ++i) {
        const float x = static_cast<float>(0.5 * std::sin(2.0 * kPi * hz * i / 48000.0));
        in.push_back({x, x});
    }
    std::vector<StereoFrame> out;
    p.process(in, out);
    float peak = 0.0f;
    for (std::size_t i = out.size() / 2; i < out.size(); ++i) peak = std::max(peak, std::fabs(out[i].left));
    return peak / 0.5f;
}
}  // namespace

TEST_CASE("haptics dsp: the audio processor turns 48 kHz audio into a 3 kHz haptic signal") {
    AudioHapticsProcessor p(48000, 200.0f, ungated());
    CHECK(p.output_rate() == 3000.0);
    std::vector<StereoFrame> in;
    for (int i = 0; i < 48000; ++i) {
        const float low = static_cast<float>(0.5 * std::sin(2.0 * kPi * 60.0 * i / 48000.0));
        const float high = static_cast<float>(0.5 * std::sin(2.0 * kPi * 5000.0 * i / 48000.0));
        in.push_back({low, high});
    }
    std::vector<StereoFrame> out;
    p.process(in, out);
    CHECK(out.size() == 3000);
    float left = 0.0f, right = 0.0f;
    for (std::size_t i = 1500; i < out.size(); ++i) {
        left = std::max(left, std::fabs(out[i].left));
        right = std::max(right, std::fabs(out[i].right));
    }
    CHECK(left > 0.4f);    // 60 Hz is felt
    CHECK(right < 0.01f);  // 5 kHz is not
}

TEST_CASE("haptics dsp: the high-pass removes sub-audible thump, the 4th-order low-pass is steeper") {
    HapticsTuning t = ungated();
    t.highpass_hz = 25.0f;
    CHECK(processor_gain(AudioHapticsProcessor(48000, 150.0f, t), 8.0) < 0.15f);
    CHECK(processor_gain(AudioHapticsProcessor(48000, 150.0f, t), 60.0) > 0.85f);

    HapticsTuning second = ungated();
    second.lowpass_order = 2;
    HapticsTuning fourth = ungated();
    fourth.lowpass_order = 4;
    const float g2 = processor_gain(AudioHapticsProcessor(48000, 150.0f, second), 450.0);
    const float g4 = processor_gain(AudioHapticsProcessor(48000, 150.0f, fourth), 450.0);
    CHECK(g4 < g2 * 0.25f);
    // Both are -3 dB at the cutoff (Butterworth).
    CHECK(processor_gain(AudioHapticsProcessor(48000, 150.0f, fourth), 150.0) ==
          doctest::Approx(0.707f).epsilon(0.05));
}

TEST_CASE("haptics dsp: the processor gates and reports what it did") {
    AudioHapticsProcessor p(48000, 150.0f, HapticsTuning{});
    std::vector<StereoFrame> in(48000, StereoFrame{});
    for (int i = 0; i < 4800; ++i) {
        const float x = static_cast<float>(0.5 * std::sin(2.0 * kPi * 60.0 * i / 48000.0));
        in[24000 + i] = {x, x};
    }
    std::vector<StereoFrame> out;
    p.process(in, out);
    const HapticsGateStats s = p.take_stats();
    CHECK(s.frames == 3000);
    CHECK(s.open_frames > 0);
    CHECK(s.open_frames < 1500);
    CHECK(s.raw_peak > 0.4f);
    CHECK(s.gated_peak > 0.3f);
    CHECK(s.gated_peak <= s.raw_peak);
    CHECK(p.take_stats().frames == 0);  // taking resets
}

TEST_CASE("haptics dsp: mixing adds rumble and limits") {
    const StereoFrame m = mix_haptics({0.2f, -0.2f}, {0.1f, 0.1f}, 1.0f);
    CHECK(m.left == doctest::Approx(0.3f));
    CHECK(m.right == doctest::Approx(-0.1f));
    CHECK(mix_haptics({0.2f, 0.0f}, {0.5f, 0.0f}, 0.0f).left == doctest::Approx(0.2f));
    const StereoFrame big = mix_haptics({0.9f, -0.9f}, {0.9f, -0.9f}, 2.0f);
    CHECK(big.left <= 1.0f);
    CHECK(big.right >= -1.0f);
    CHECK(big.left > 0.9f);
}

TEST_CASE("rumble synth: silent at rest, heavy motor on the left, light on the right") {
    RumbleSynth s(3000.0, 70.0f, 180.0f);
    for (int i = 0; i < 100; ++i) CHECK(s.next() == StereoFrame{});

    s.set(Rumble{255, 0});
    float left = 0.0f, right = 0.0f;
    for (int i = 0; i < 3000; ++i) {
        const StereoFrame f = s.next();
        if (i > 300) {
            left = std::max(left, std::fabs(f.left));
            right = std::max(right, std::fabs(f.right));
        }
    }
    CHECK(left > 0.9f);
    CHECK(right == 0.0f);
}

TEST_CASE("rumble synth: level changes never jump") {
    RumbleSynth s(48000.0, 70.0f, 180.0f);
    s.set(Rumble{255, 255});
    StereoFrame prev = s.next();
    float biggest_step = 0.0f;
    for (int i = 0; i < 48000; ++i) {
        if (i == 10000) s.set(Rumble{0, 0});
        if (i == 20000) s.set(Rumble{128, 255});
        const StereoFrame f = s.next();
        biggest_step = std::max(biggest_step, std::fabs(f.left - prev.left));
        biggest_step = std::max(biggest_step, std::fabs(f.right - prev.right));
        prev = f;
    }
    // A full-scale 180 Hz sine at 48 kHz moves at most 2*pi*180/48000 per sample.
    CHECK(biggest_step < 0.03f);
}

TEST_CASE("rumble synth: carrier frequency matches the configuration") {
    RumbleSynth s(3000.0, 75.0f, 180.0f);
    s.set(Rumble{255, 0});
    for (int i = 0; i < 3000; ++i) s.next();  // settle
    int crossings = 0;
    float prev = s.next().left;
    for (int i = 0; i < 3000; ++i) {
        const float x = s.next().left;
        if (prev < 0.0f && x >= 0.0f) ++crossings;
        prev = x;
    }
    CHECK(crossings == doctest::Approx(75).epsilon(0.02));
}

TEST_CASE("haptics ring: frames come out in order and a full ring drops the newest") {
    HapticsRing<8> r;
    std::vector<StereoFrame> in;
    for (int i = 0; i < 10; ++i) in.push_back({static_cast<float>(i), 0.0f});
    CHECK(r.push(in) == 8);
    CHECK(r.available() == 8);
    std::vector<StereoFrame> out(5);
    r.read(out);
    for (int i = 0; i < 5; ++i) CHECK(out[i].left == static_cast<float>(i));
    CHECK(r.underruns() == 0);
}

TEST_CASE("haptics ring: underrun decays from the last frame to silence without repeating") {
    HapticsRing<64> r;
    std::vector<StereoFrame> in(4, StereoFrame{0.8f, -0.8f});
    r.push(in);
    std::vector<StereoFrame> out(200);
    r.read(out);
    CHECK(r.underruns() == 1);
    CHECK(out[3] == StereoFrame{0.8f, -0.8f});
    float prev = 0.8f;
    for (std::size_t i = 4; i < out.size(); ++i) {
        CHECK(out[i].left < prev);  // strictly shrinking: never a repeat of old data
        CHECK(out[i].left >= 0.0f);
        CHECK(out[i].right == -out[i].left);
        prev = out[i].left;
    }
    CHECK(out.back().left < 0.01f);

    // A later read with nothing queued stays silent.
    for (int i = 0; i < 20; ++i) r.read(out);
    CHECK(out.back() == StereoFrame{});
}

TEST_CASE("haptics ring: trim drops the backlog down to the target latency") {
    HapticsRing<256> r;
    std::vector<StereoFrame> in;
    for (int i = 0; i < 200; ++i) in.push_back({static_cast<float>(i), 0.0f});
    r.push(in);
    r.trim(100, 32);
    CHECK(r.available() == 32);
    std::vector<StereoFrame> out(1);
    r.read(out);
    CHECK(out[0].left == 168.0f);
    r.trim(100, 32);  // under the limit: nothing dropped
    CHECK(r.available() == 31);
}

TEST_CASE("haptics ring: one producer and one consumer thread see every frame in order") {
    HapticsRing<1024> r;
    constexpr int kTotal = 200000;
    std::atomic<bool> ok{true};
    std::thread consumer([&] {
        int expect = 0;
        std::vector<StereoFrame> out(37);
        while (expect < kTotal) {
            const std::size_t n = std::min<std::size_t>(r.available(), out.size());
            if (n == 0) continue;
            std::span<StereoFrame> part(out.data(), n);
            r.read(part);
            for (const StereoFrame& f : part)
                if (f.left != static_cast<float>(expect++)) ok = false;
        }
    });
    int next = 0;
    while (next < kTotal) {
        StereoFrame batch[13];
        int k = 0;
        for (; k < 13 && next + k < kTotal; ++k) batch[k] = {static_cast<float>(next + k), 0.0f};
        next += static_cast<int>(r.push(std::span<const StereoFrame>(batch, k)));
    }
    consumer.join();
    CHECK(ok.load());
    CHECK(r.underruns() == 0);
}

TEST_CASE("haptics pattern: left, right, both, sweep, then silence") {
    const auto peak = [](double from, double to, bool left) {
        float p = 0.0f;
        for (double t = from; t < to; t += 1.0 / 3000.0) {
            const StereoFrame f = haptics_test_pattern(t);
            p = std::max(p, std::fabs(left ? f.left : f.right));
        }
        return p;
    };
    CHECK(peak(0.05, 0.95, true) > 0.5f);
    CHECK(peak(0.05, 0.95, false) == 0.0f);
    CHECK(peak(1.05, 1.95, true) == 0.0f);
    CHECK(peak(1.05, 1.95, false) > 0.5f);
    CHECK(peak(2.05, 2.95, true) > 0.5f);
    CHECK(peak(2.05, 2.95, false) > 0.5f);
    CHECK(peak(3.05, 4.95, true) > 0.5f);
    CHECK(peak(kHapticsTestSeconds, kHapticsTestSeconds + 1.0, true) == 0.0f);
}

TEST_CASE("haptics dsp: upsampler interpolates linearly and keeps its place across calls") {
    Upsampler u(4);
    std::vector<StereoFrame> out;
    const StereoFrame a[] = {{1.0f, -1.0f}, {2.0f, 1.0f}};
    u.process(std::span<const StereoFrame>(a, 1), out);
    u.process(std::span<const StereoFrame>(a + 1, 1), out);
    REQUIRE(out.size() == 8);
    // Starts from silence, so the first input ramps in over one period.
    CHECK(out[0].left == doctest::Approx(0.25f));
    CHECK(out[3].left == doctest::Approx(1.0f));
    CHECK(out[4].left == doctest::Approx(1.25f));
    CHECK(out[7].left == doctest::Approx(2.0f));
    CHECK(out[5].right == doctest::Approx(0.0f));
}

TEST_CASE("haptics dsp: a non-finite input sample does not poison the processor") {
    AudioHapticsProcessor p(48000, 200.0f, ungated());
    std::vector<StereoFrame> in(480, StereoFrame{0.1f, 0.1f});
    in[10] = {std::nanf(""), INFINITY};
    std::vector<StereoFrame> out;
    p.process(in, out);
    std::vector<StereoFrame> more(4800, StereoFrame{0.0f, 0.0f});
    for (std::size_t i = 0; i < more.size(); ++i)
        more[i].left = more[i].right = static_cast<float>(0.3 * std::sin(2.0 * kPi * 50.0 * i / 48000.0));
    out.clear();
    p.process(more, out);
    float peak = 0.0f;
    for (const StereoFrame& f : out) {
        REQUIRE(std::isfinite(f.left));
        REQUIRE(std::isfinite(f.right));
        peak = std::max(peak, std::fabs(f.left));
    }
    CHECK(peak > 0.2f);
}

TEST_CASE("haptics dsp: the processor accepts only rates that divide into 3 kHz frames") {
    CHECK(haptics_input_rate_supported(48000.0));
    CHECK(haptics_input_rate_supported(96000.0));
    CHECK_FALSE(haptics_input_rate_supported(44100.0));
    CHECK_FALSE(haptics_input_rate_supported(0.0));
}

TEST_CASE("haptics ring: fade_out decays from the last frame without consuming or counting") {
    HapticsRing<64> r;
    std::vector<StereoFrame> in(8, StereoFrame{0.5f, 0.5f});
    r.push(in);
    std::vector<StereoFrame> out(8);
    r.read(out);
    r.push(in);
    std::vector<StereoFrame> faded(4);
    r.fade_out(faded);
    CHECK(faded[0].left < 0.5f);
    CHECK(faded[3].left < faded[0].left);
    CHECK(r.available() == 8);  // nothing taken
    CHECK(r.underruns() == 0);
}
