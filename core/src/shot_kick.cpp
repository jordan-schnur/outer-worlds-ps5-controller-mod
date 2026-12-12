#include "ow2ds/shot_kick.h"

#include "ow2ds/trigger_feel_tuning.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>

namespace ow2ds {
namespace {

// Ours: 1 ms to full, so the kick is felt at once without a click; decay to
// about 5% by the end of the kick, then a 2 ms taper to zero.
constexpr double kAttackS = 0.001;
constexpr double kTaperS = 0.002;
// Ours: kicks shorter than this are not felt as a kick; longer is a rumble.
constexpr float kMinLengthMs = 10.0f;
constexpr float kMaxLengthMs = 100.0f;
// Ours: a kick leaves at least a fifth of the round interval quiet, so
// rounds stay separate.
constexpr float kMaxDutyCycle = 0.8f;
constexpr int kMinIntervalMs = 20;

float kick_amplitude(const FeelSpec& s, const ShotKickTuning& t) {
    const int a = s.kick_amplitude > 0 ? s.kick_amplitude : feel::kKickAmplitude;
    const float floor = std::clamp(t.floor, 0.0f, 1.0f);
    const float share = static_cast<float>(std::clamp(a, 1, 8)) / 8.0f;
    return std::clamp(t.gain, 0.0f, 1.0f) * (floor + (1.0f - floor) * share);
}

// The kick's start, in seconds from the train's start.
double kick_start(const ShotTrain& t, int k) { return k * t.interval_ms / 1000.0; }

// The index of the last kick that starts, or -1 when that is still open
// (an automatic held, inside its 5 s).
int last_kick(const ShotTrain& t) {
    int last = t.count - 1;
    if (t.count < 0) {
        const double limit_s = feel::kMaxActiveMs / 1000.0;
        last = static_cast<int>(std::ceil(limit_s * 1000.0 / t.interval_ms)) - 1;
    }
    if (!std::isfinite(t.stop)) return last;
    // A kick that starts before the stop plays; the first always does.
    const double held_s = std::max(0.0, t.stop - t.start);
    const int by_stop = t.interval_ms > 0
                            ? static_cast<int>(std::ceil(held_s * 1000.0 / t.interval_ms)) - 1
                            : 0;
    return std::max(0, std::min(by_stop, last));
}

// Ours: a train found this long after its start is history.
constexpr double kStaleS = 0.25;

}  // namespace

std::optional<ShotTrain> shot_train(const FeelSpec& spec, ShotEdge edge, double at,
                                    const ShotKickTuning& tuning) {
    ShotTrain t;
    t.start = at;
    const int interval = spec.shot_interval_ms > 0 ? spec.shot_interval_ms : 0;
    const int burst_count = spec.burst_count > 0 ? spec.burst_count : feel::kDefaultBurstCount;
    const int burst_interval = interval > 0 ? interval : feel::kDefaultBurstIntervalMs;
    const bool press = edge == ShotEdge::Press;
    switch (spec.mode) {
    case FeelMode::SemiAutomatic:
        if (!press) return std::nullopt;
        t.count = 1;
        break;
    case FeelMode::Automatic:
        if (!press) return std::nullopt;
        t.count = -1;
        t.interval_ms = interval > 0 ? interval : feel::kDefaultAutoIntervalMs;
        break;
    case FeelMode::Burst:
        if (!press) return std::nullopt;
        t.count = burst_count;
        t.interval_ms = burst_interval;
        break;
    case FeelMode::Charge:
        if (press) return std::nullopt;
        t.count = 1;
        break;
    case FeelMode::BurstCharge:
        if (press) return std::nullopt;
        t.count = burst_count;
        t.interval_ms = burst_interval;
        break;
    case FeelMode::Melee:
        return std::nullopt;
    }
    if (t.count != 1) t.interval_ms = std::max(t.interval_ms, kMinIntervalMs);
    t.amplitude = kick_amplitude(spec, tuning);
    t.duck_tail_ms = std::max(0.0f, tuning.duck_tail_ms);
    t.duck_db = std::max(0.0f, tuning.duck_db);
    t.rumble_duck_db = std::max(0.0f, tuning.rumble_duck_db);
    const int hz = spec.kick_frequency > 0 ? spec.kick_frequency : feel::kKickFrequency;
    t.hz = std::clamp(std::max(static_cast<float>(hz), tuning.min_hz), 20.0f, 300.0f);
    const int ms = spec.kick_ms > 0 ? spec.kick_ms : feel::kKickMs;
    t.length_ms = std::clamp(static_cast<float>(ms), kMinLengthMs, kMaxLengthMs);
    if (t.count != 1)
        t.length_ms = std::min(t.length_ms, kMaxDutyCycle * static_cast<float>(t.interval_ms));
    return t;
}

int kick_index_at(const ShotTrain& t, double s) {
    if (t.count == 0) return -1;
    const double dt = s - t.start;
    if (!(dt >= 0.0)) return -1;
    const int k = t.count == 1 ? 0 : static_cast<int>(std::floor(dt * 1000.0 / t.interval_ms));
    if (k > last_kick(t)) return -1;
    const double u = dt - kick_start(t, k);
    if (u * 1000.0 >= t.length_ms) return -1;
    return k;
}

float shot_kick_sample(const ShotTrain& t, double s) {
    const int k = kick_index_at(t, s);
    if (k < 0) return 0.0f;
    const double u = s - t.start - kick_start(t, k);
    const double length = t.length_ms / 1000.0;
    const double attack = std::min(1.0, u / kAttackS);
    const double decay = std::exp(-3.0 * u / length);
    const double taper = std::min(1.0, (length - u) / kTaperS);
    const double carrier = std::sin(2.0 * std::numbers::pi * t.hz * u);
    return static_cast<float>(t.amplitude * attack * decay * taper * carrier);
}

bool shot_duck_window(const ShotTrain& t, double s) {
    if (t.count == 0 || s < t.start) return false;
    // A held automatic ducks until released (and its 5 s are up).
    if (t.count < 0 && !std::isfinite(t.stop) && s - t.start < feel::kMaxActiveMs / 1000.0)
        return true;
    const double end = t.start + kick_start(t, last_kick(t)) + t.length_ms / 1000.0;
    return s < end + t.duck_tail_ms / 1000.0;
}

ShotInputs shot_inputs(const TriggerProgram& p, bool allowed, double now) {
    ShotInputs in;
    in.presses = p.presses();
    in.releases = p.releases();
    in.pressed_at = p.pressed_at();
    in.released_at = p.released_at();
    in.firing = p.phase() == TriggerProgram::Phase::Firing;
    in.feel = p.feel();
    in.has_feel = p.has_feel();
    in.allowed = allowed;
    in.now = now;
    return in;
}

std::optional<ShotTrain> ShotTracker::update(const ShotInputs& in) {
    // The counters move while off too, so edges from then never kick later.
    const bool new_press = primed_ && in.presses != presses_;
    const bool new_release = primed_ && in.releases != releases_;
    primed_ = true;
    presses_ = in.presses;
    releases_ = in.releases;
    const bool allowed = in.allowed && tuning_.enabled;
    bool changed = false;
    const bool running = train_.count != 0 && !std::isfinite(train_.stop);
    if (running && !allowed) {
        train_.stop = in.now;
        changed = true;
    } else if (running && train_.count < 0 && (new_release || !in.firing)) {
        train_.stop = new_release ? in.released_at : in.now;
        changed = true;
    }
    if (allowed && in.has_feel) {
        std::optional<ShotTrain> next;
        if (new_press) next = shot_train(in.feel, ShotEdge::Press, in.pressed_at, tuning_);
        if (new_release && !next)
            next = shot_train(in.feel, ShotEdge::Release, in.released_at, tuning_);
        if (next) {
            // The release already came in the same tick.
            if (next->count < 0 && new_release && in.released_at >= next->start)
                next->stop = in.released_at;
            next->id = ++next_id_;
            train_ = *next;
            changed = true;
        }
    }
    if (!changed) return std::nullopt;
    return train_;
}

double ShotPlayer::offer(const ShotTrain& t, double now) {
    if (t == train_) return -1.0;
    if (t.id == train_.id) {
        train_ = t;  // a stop, applied at once
        return -1.0;
    }
    if (kick_index_at(train_, now - shift_) >= 0) return -1.0;  // let it finish
    const double age = now - t.start;
    if (t.count == 0 || age > kStaleS) {
        train_ = t;
        shift_ = 0.0;
        return -1.0;
    }
    train_ = t;
    shift_ = std::max(0.0, age);
    return shift_;
}

void ShotTrainBox::store(const ShotTrain& t) noexcept {
    std::array<std::uint64_t, kWords> w{};
    auto pack2 = [](std::uint32_t a, std::uint32_t b) {
        return static_cast<std::uint64_t>(a) | static_cast<std::uint64_t>(b) << 32;
    };
    auto bits32 = [](auto v) {
        std::uint32_t u = 0;
        std::memcpy(&u, &v, sizeof(u));
        return u;
    };
    std::memcpy(&w[0], &t.start, sizeof(double));
    std::memcpy(&w[1], &t.stop, sizeof(double));
    w[2] = pack2(t.id, bits32(t.count));
    w[3] = pack2(bits32(t.interval_ms), bits32(t.hz));
    w[4] = pack2(bits32(t.amplitude), bits32(t.length_ms));
    w[5] = pack2(bits32(t.duck_tail_ms), bits32(t.duck_db));
    w[6] = bits32(t.rumble_duck_db);
    const std::uint32_t s = seq_.load(std::memory_order_relaxed);
    seq_.store(s + 1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    for (std::size_t i = 0; i < kWords; ++i) words_[i].store(w[i], std::memory_order_relaxed);
    seq_.store(s + 2, std::memory_order_release);
}

bool ShotTrainBox::load(ShotTrain& out) const noexcept {
    for (int attempt = 0; attempt < 4; ++attempt) {
        const std::uint32_t before = seq_.load(std::memory_order_acquire);
        if (before & 1u) continue;
        std::array<std::uint64_t, kWords> w{};
        for (std::size_t i = 0; i < kWords; ++i) w[i] = words_[i].load(std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_acquire);
        if (seq_.load(std::memory_order_relaxed) != before) continue;
        auto lo = [](std::uint64_t v) { return static_cast<std::uint32_t>(v); };
        auto hi = [](std::uint64_t v) { return static_cast<std::uint32_t>(v >> 32); };
        auto from32 = [](std::uint32_t u, auto& v) { std::memcpy(&v, &u, sizeof(u)); };
        ShotTrain t;
        if (before != 0) {  // never written: the empty train
            std::memcpy(&t.start, &w[0], sizeof(double));
            std::memcpy(&t.stop, &w[1], sizeof(double));
            t.id = lo(w[2]);
            from32(hi(w[2]), t.count);
            from32(lo(w[3]), t.interval_ms);
            from32(hi(w[3]), t.hz);
            from32(lo(w[4]), t.amplitude);
            from32(hi(w[4]), t.length_ms);
            from32(lo(w[5]), t.duck_tail_ms);
            from32(hi(w[5]), t.duck_db);
            from32(lo(w[6]), t.rumble_duck_db);
        }
        out = t;
        return true;
    }
    return false;
}

void LatencyStat::add(double seconds) noexcept {
    if (!std::isfinite(seconds) || seconds < 0.0 || seconds > 60.0) return;
    const auto us = static_cast<std::uint64_t>(seconds * 1e6);
    count_.fetch_add(1, std::memory_order_relaxed);
    sum_us_.fetch_add(us, std::memory_order_relaxed);
    std::uint64_t seen = max_us_.load(std::memory_order_relaxed);
    while (us > seen && !max_us_.compare_exchange_weak(seen, us, std::memory_order_relaxed)) {
    }
}

LatencyStat::Summary LatencyStat::take() noexcept {
    Summary s;
    s.count = count_.exchange(0, std::memory_order_relaxed);
    const std::uint64_t sum = sum_us_.exchange(0, std::memory_order_relaxed);
    s.max_ms = static_cast<double>(max_us_.exchange(0, std::memory_order_relaxed)) / 1000.0;
    if (s.count > 0) s.mean_ms = static_cast<double>(sum) / 1000.0 / static_cast<double>(s.count);
    return s;
}

}  // namespace ow2ds
