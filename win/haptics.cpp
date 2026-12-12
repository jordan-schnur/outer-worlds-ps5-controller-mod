#include "haptics.h"

#include "bus_probe.h"
#include "win_util.h"

#include "ow2ds/haptics_gate.h"
#include "ow2ds/haptics_pattern.h"
#include "ow2ds/shot_kick.h"
#include "ow2ds/ui_ticks.h"
#include "ow2ds/protocol.h"

#include <objbase.h>
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <mmreg.h>
#include <propsys.h>
#include <ks.h>
#include <ksmedia.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <utility>

namespace ow2ds::win {
namespace {

// The ring is trimmed back to kKeepFrames whenever more than kMaxBacklog
// frames wait: about 32 ms of normal buffering, and never more than 64 ms
// between a sound and its feel.
constexpr std::size_t kMaxBacklog = 192;
constexpr std::size_t kKeepFrames = 96;

constexpr std::size_t kFramesPerReport = kHapticsSamplesPerReport / 2;
// 32 stereo frames at 3 kHz: 10.667 ms per report.
constexpr double kReportPeriod = kFramesPerReport / kHapticsRate;
// A sender that wakes this late has stalled; it starts afresh instead of
// sending a burst of stale reports.
constexpr double kResyncAfter = 0.1;
// Ten in a row: about a tenth of a second when the pad refuses 0x32 at once,
// up to five seconds when each write runs into the transport's 500 ms
// timeout.
constexpr int kMaxConsecutiveFailures = 10;

constexpr double kUsbRate = 48000.0;
constexpr int kUsbUpsample = 16;  // 3 kHz to 48 kHz
constexpr REFERENCE_TIME kUsbBufferHns = 300000;  // 30 ms
constexpr DWORD kUsbStartTimeoutMs = 2000;

float peak_of(std::span<const StereoFrame> frames) {
    float p = 0.0f;
    for (const StereoFrame& f : frames) p = std::max({p, std::fabs(f.left), std::fabs(f.right)});
    return p;
}

// After an underrun, the sender waits for this many frames (21 ms) before
// reading again, so a capture that delivers in bursts does not underrun on
// every report. OURS.
constexpr std::size_t kPrimeFrames = 64;
// Below this the audio counts as silence for the underrun split. OURS.
constexpr float kSignalLevel = 1e-3f;

class GameSource final : public FrameSource {
public:
    explicit GameSource(HapticsShared& s)
        : shared_(s),
          synth_(kHapticsRate, s.config.haptics_rumble_low_hz, s.config.haptics_rumble_high_hz),
          mixer_(kHapticsRate, s.config.haptics, s.gain(), s.config.haptics_rumble_mix),
          ticks_on_(plan_buses(s.config).ui != static_cast<std::size_t>(-1)),
          detector_(s.config.haptics_ui_ticks),
          tick_(kHapticsRate, s.config.haptics_ui_ticks) {}

    void fill(std::span<StereoFrame> out) override {
        if (ticks_on_) poll_ui();
        audio_.assign(out.size(), StereoFrame{});
        if (shared_.capture_running.load(std::memory_order_relaxed)) {
            read_audio();
        } else {
            priming_ = true;
        }
        const double now = now_seconds();
        const Rumble rumble = shared_.current_rumble();
        if (rumble.low != last_rumble_.low || rumble.high != last_rumble_.high) {
            last_rumble_ = rumble;
            const std::uint64_t level = static_cast<std::uint64_t>(rumble.low) |
                                        static_cast<std::uint64_t>(rumble.high) << 8;
            const std::uint64_t req = shared_.rumble_request.load(std::memory_order_relaxed);
            // Only a change the game asked for, to exactly this level: changes
            // the worker makes itself (timeout, effects off) are not timed.
            // The 48-bit microsecond clock wraps after about 9 years.
            if (req != 0 && req >> 48 == level) {
                const double requested = static_cast<double>(req & ((1ull << 48) - 1)) / 1e6;
                shared_.rumble_delay.add(now - requested);
            }
        }
        synth_.set(rumble);
        const bool rumble_active = rumble.low != 0 || rumble.high != 0;
        poll_shot(now);
        mixer_.set_gain(shared_.gain());
        mixer_.set_paused(shared_.paused.load(std::memory_order_relaxed));
        const bool muted = shared_.muted.load(std::memory_order_relaxed);
        // The tick is added after the mixer, so the pause fade (the Lua mod's
        // haptics pause, in menus and cutscenes) does not reach it; the
        // effects switch, the game's own vibration setting and XInputEnable
        // still do.
        const bool ticks_allowed = shared_.ui_ticks_allowed.load(std::memory_order_relaxed);
        const bool kicks_allowed = ticks_allowed && !shared_.paused.load(std::memory_order_relaxed);
        for (std::size_t i = 0; i < out.size(); ++i) {
            // The kick goes in with the game's rumble: synthesized, mixed on
            // top of the sound, not paused by the pause fade (a press only
            // starts a train when nothing is paused), and it ducks the sound
            // so the same shot's sound is not felt again a little later.
            const double t = now + static_cast<double>(i) / kHapticsRate;
            // Pause and the switches stop a kick at once, not at the worker's
            // next tick.
            const float k = kicks_allowed ? shot_.sample(t) : 0.0f;
            StereoFrame r = synth_.next();
            r = {r.left + k, r.right + k};
            const bool duck = rumble_active || shot_.duck(t);
            StereoFrame f = mixer_.process(audio_[i], r, duck);
            const float tick = tick_.next();
            if (tick != 0.0f && ticks_allowed)
                f = {soft_limit(f.left + tick), soft_limit(f.right + tick)};
            out[i] = muted ? StereoFrame{} : f;
        }
        HapticsShared::store_float(shared_.fatigue_bits, mixer_.fatigue_gain());
    }

private:
    // Once per fill (about 10 ms), at most one new Wwise frame (21 ms) in.
    void poll_ui() {
        float peak = 0.0f;
        std::uint32_t ui_frames = 0;
        std::uint32_t master_frames = 0;
        if (!read_ui_bus(peak, ui_frames, master_frames) || ui_frames == ui_frames_) return;
        ui_frames_ = ui_frames;
        if (detector_.on_frame(peak, master_frames)) {
            tick_.trigger();
            shared_.ui_ticks.fetch_add(1, std::memory_order_relaxed);
        }
    }

    void poll_shot(double now) {
        ShotTrain t;
        if (!shared_.shot.load(t)) return;
        const double delay = shot_.offer(t, now);
        if (delay >= 0.0) shared_.kick_delay.add(delay);
    }

    void read_audio() {
        HapticsRing<1024>& ring = shared_.ring;
        ring.trim(kMaxBacklog, kKeepFrames);
        if (priming_ && ring.available() < kPrimeFrames) {
            ring.fade_out(audio_);
            return;
        }
        priming_ = false;
        shared_.ring_wait.add(static_cast<double>(ring.available()) / kHapticsRate);
        const std::uint64_t before = ring.underruns();
        ring.read(audio_);
        if (ring.underruns() != before) {
            priming_ = true;
            (last_peak_ > kSignalLevel ? shared_.underruns_signal : shared_.underruns_silent)
                .fetch_add(1, std::memory_order_relaxed);
        }
        last_peak_ = peak_of(audio_);
    }

    HapticsShared& shared_;
    RumbleSynth synth_;
    AudioPathMixer mixer_;
    std::vector<StereoFrame> audio_;
    bool priming_ = true;
    float last_peak_ = 0.0f;
    bool ticks_on_;
    UiTickDetector detector_;
    TickSynth tick_;
    std::uint32_t ui_frames_ = 0;
    ShotPlayer shot_;
    Rumble last_rumble_{0, 0};
};

class FramesSource final : public FrameSource {
public:
    FramesSource(std::vector<StereoFrame> frames, HapticsShared& s)
        : frames_(std::move(frames)),
          mixer_(kHapticsRate, s.config.haptics, s.gain(), s.config.haptics_rumble_mix) {}

    void fill(std::span<StereoFrame> out) override {
        for (StereoFrame& f : out) {
            const StereoFrame audio = next_ < frames_.size() ? frames_[next_++] : StereoFrame{};
            f = mixer_.process(audio, {}, false);
        }
    }

private:
    std::vector<StereoFrame> frames_;
    std::size_t next_ = 0;
    AudioPathMixer mixer_;
};

class PatternSource final : public FrameSource {
public:
    void fill(std::span<StereoFrame> out) override {
        for (StereoFrame& f : out) {
            f = haptics_test_pattern(t_);
            t_ += 1.0 / kHapticsRate;
        }
    }

private:
    double t_ = 0.0;
};

// Thread plumbing shared by both senders.
class ThreadedSender : public HapticsSender {
public:
    ~ThreadedSender() override { stop(); }
    bool failed() const noexcept override { return failed_.load(); }
    const std::string& description() const noexcept override { return description_; }

protected:
    bool start_thread() {
        stop_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (stop_event_ == nullptr) return false;
        thread_ = CreateThread(nullptr, 0, &ThreadedSender::thread_main, this, 0, nullptr);
        return thread_ != nullptr;
    }
    // Derived destructors must call this before their members go.
    void stop() noexcept {
        if (thread_ != nullptr) {
            SetEvent(stop_event_);
            WaitForSingleObject(thread_, INFINITE);
            CloseHandle(thread_);
            thread_ = nullptr;
        }
        if (stop_event_ != nullptr) {
            CloseHandle(stop_event_);
            stop_event_ = nullptr;
        }
    }
    bool stopping() const noexcept { return WaitForSingleObject(stop_event_, 0) == WAIT_OBJECT_0; }
    // For a thread stuck in a system call: asks it to stop and forgets it,
    // so the caller never waits. The object must then be leaked, since the
    // thread still uses it.
    void abandon() noexcept {
        // The stop event stays open and set: the thread checks it once its
        // call returns, and the leaked object keeps it alive.
        if (stop_event_ != nullptr) SetEvent(stop_event_);
        if (thread_ != nullptr) CloseHandle(thread_);
        thread_ = nullptr;
    }
    virtual void run() = 0;
    virtual void on_unexpected_error() noexcept {}

    HANDLE stop_event_ = nullptr;
    std::atomic<bool> failed_{false};
    std::string description_;

private:
    static DWORD WINAPI thread_main(void* self) {
        auto* s = static_cast<ThreadedSender*>(self);
        try {
            s->run();
        } catch (...) {
            s->failed_ = true;
            s->on_unexpected_error();
        }
        return 0;
    }

    HANDLE thread_ = nullptr;
};

// Paced from the performance counter, not by counting timer ticks: each
// report has a deadline one period after the last, and a late wake sends
// the reports that are due. A 10 ms periodic timer would drift and stutter
// against the 10.667 ms period.
class BluetoothSender final : public ThreadedSender {
public:
    BluetoothSender(HidTransport& t, std::unique_ptr<FrameSource> s, HapticsShared& shared)
        : transport_(t), source_(std::move(s)), shared_(shared) {
        description_ = "Bluetooth 0x32 reports";
    }
    ~BluetoothSender() override {
        stop();
        if (timer_ != nullptr) CloseHandle(timer_);
    }
    bool start() {
        // High resolution where the system has it (Windows 10 1803 and
        // later); a plain timer still works, it just wakes late and sends
        // two reports at once now and then.
        timer_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                        TIMER_ALL_ACCESS);
        if (timer_ == nullptr) timer_ = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
        return timer_ != nullptr && start_thread();
    }

private:
    void run() override {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
        std::array<StereoFrame, kFramesPerReport> frames{};
        std::array<std::int8_t, kHapticsSamplesPerReport> samples{};
        std::uint8_t counter = 0;
        int failures = 0;
        double next = now_seconds();
        while (!stopping()) {
            double now = now_seconds();
            if (now - next > kResyncAfter) next = now;
            while (now >= next && !stopping()) {
                source_->fill(frames);
                shared_.note_peak(peak_of(frames));
                for (std::size_t i = 0; i < kFramesPerReport; ++i) {
                    samples[2 * i] = to_int8(frames[i].left);
                    samples[2 * i + 1] = to_int8(frames[i].right);
                }
                // The counter advances before each report, as DualSenseY-v2
                // does. The sequence nibble stays 0: DualSenseY-v2 leaves it
                // zero, and SAxense never sets it.
                ++counter;
                const auto report = build_haptics_report_bt(0, counter, samples);
                if (transport_.write(report)) {
                    shared_.sent.fetch_add(1, std::memory_order_relaxed);
                    failures = 0;
                } else {
                    shared_.write_failures.fetch_add(1, std::memory_order_relaxed);
                    if (++failures >= kMaxConsecutiveFailures) {
                        failed_ = true;
                        return;
                    }
                }
                next += kReportPeriod;
                now = now_seconds();
            }
            wait_until(next);
        }
    }

    void wait_until(double deadline) {
        const double remaining = deadline - now_seconds();
        if (remaining <= 0.0) return;
        LARGE_INTEGER due{};
        due.QuadPart = -static_cast<LONGLONG>(remaining * 1e7);  // relative, 100 ns units
        if (!SetWaitableTimer(timer_, &due, 0, nullptr, nullptr, FALSE)) {
            Sleep(1);
            return;
        }
        const HANDLE handles[] = {timer_, stop_event_};
        WaitForMultipleObjects(2, handles, FALSE, INFINITE);
    }

    HidTransport& transport_;
    std::unique_ptr<FrameSource> source_;
    HapticsShared& shared_;
    HANDLE timer_ = nullptr;
};

template <class T>
void release(T*& p) {
    if (p != nullptr) {
        p->Release();
        p = nullptr;
    }
}

// PKEY_Device_ContainerId and PKEY_Device_FriendlyName, declared here so no
// GUID library is needed.
const PROPERTYKEY kContainerIdKey = {
    {0x8c7ed206, 0x3f8a, 0x4827, {0xb3, 0xab, 0xae, 0x9e, 0x1f, 0xae, 0xfc, 0x6c}}, 2};
const PROPERTYKEY kFriendlyNameKey = {
    {0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};
const GUID kFloatSubtype = {
    0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};

struct Endpoint {
    IMMDevice* device = nullptr;
    std::wstring name;
    bool by_container = false;
};

std::wstring friendly_name(IPropertyStore* props) {
    PROPVARIANT v;
    PropVariantInit(&v);
    std::wstring name;
    if (SUCCEEDED(props->GetValue(kFriendlyNameKey, &v)) && v.vt == VT_LPWSTR && v.pwszVal) {
        name = v.pwszVal;
    }
    PropVariantClear(&v);
    return name;
}

bool same_container(IPropertyStore* props, const GUID& want) {
    PROPVARIANT v;
    PropVariantInit(&v);
    bool same = false;
    if (SUCCEEDED(props->GetValue(kContainerIdKey, &v)) && v.vt == VT_CLSID && v.puuid) {
        same = IsEqualGUID(*v.puuid, want) != FALSE;
    }
    PropVariantClear(&v);
    return same;
}

UINT mix_channels(IMMDevice* device) {
    IAudioClient* client = nullptr;
    if (FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                                reinterpret_cast<void**>(&client)))) {
        return 0;
    }
    WAVEFORMATEX* mix = nullptr;
    UINT channels = 0;
    if (SUCCEEDED(client->GetMixFormat(&mix)) && mix != nullptr) channels = mix->nChannels;
    CoTaskMemFree(mix);
    release(client);
    return channels;
}

// The render endpoint in the same device container as the HID interface (as
// DualSenseY-v2 finds it), else the first endpoint whose name says DualSense
// and that has the actuator channels.
Endpoint find_endpoint(const GUID& container) {
    Endpoint found;
    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDeviceCollection* devices = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                __uuidof(IMMDeviceEnumerator),
                                reinterpret_cast<void**>(&enumerator)))) {
        return found;
    }
    UINT count = 0;
    if (SUCCEEDED(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &devices))) {
        devices->GetCount(&count);
    }
    const bool have_container = !IsEqualGUID(container, GUID{});
    for (UINT i = 0; i < count && !found.by_container; ++i) {
        IMMDevice* device = nullptr;
        IPropertyStore* props = nullptr;
        if (FAILED(devices->Item(i, &device))) continue;
        if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, &props))) {
            const std::wstring name = friendly_name(props);
            if (have_container && same_container(props, container)) {
                release(found.device);
                found = Endpoint{device, name, true};
                device = nullptr;
            } else if (found.device == nullptr &&
                       (name.find(L"DualSense") != std::wstring::npos ||
                        name.find(L"Wireless Controller") != std::wstring::npos) &&
                       mix_channels(device) >= 4) {
                found = Endpoint{device, name, false};
                device = nullptr;
            }
        }
        release(props);
        release(device);
    }
    release(devices);
    release(enumerator);
    return found;
}

// Renders the haptic signal into channels 3 and 4 of the pad's own 48 kHz
// endpoint; channels 1 and 2 (speaker and headphones) always carry silence,
// never game audio. Shared mode, event driven, on its own thread with its
// own COM apartment.
class UsbSender final : public ThreadedSender {
public:
    UsbSender(const HidDeviceInfo& info, std::unique_ptr<FrameSource> s, HapticsShared& shared)
        : container_(info.container_id), source_(std::move(s)), shared_(shared), up_(kUsbUpsample) {
        ready_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    }
    ~UsbSender() override {
        stop();
        if (ready_ != nullptr) CloseHandle(ready_);
    }
    // Waits for the render thread to open the endpoint. False with
    // `abandoned` set means the thread is stuck in an audio call: the caller
    // must leak this object rather than destroy it, because destroying it
    // would wait for that thread.
    bool start(std::string& why, bool& abandoned) {
        abandoned = false;
        if (ready_ == nullptr || !start_thread()) {
            why = "could not start the USB haptics thread";
            return false;
        }
        if (WaitForSingleObject(ready_, kUsbStartTimeoutMs) != WAIT_OBJECT_0) {
            why = "the pad's audio endpoint did not start within 2 s";
            abandon();
            abandoned = true;
            return false;
        }
        if (!started_) {
            why = start_error_;
            return false;
        }
        return true;
    }

private:
    void run() override {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        render();
        if (SUCCEEDED(com)) CoUninitialize();
        SetEvent(ready_);  // in case render() returned before signalling
    }

    void on_unexpected_error() noexcept override {
        if (!started_) {
            start_error_ = "unexpected error while opening the pad's audio endpoint";
            SetEvent(ready_);
        }
    }

    void fail_start(const char* text, HRESULT hr) {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "%s (0x%08lX)", text, static_cast<unsigned long>(hr));
        start_error_ = buf;
        failed_ = true;
        SetEvent(ready_);
    }

    void render() {
        Endpoint ep = find_endpoint(container_);
        if (ep.device == nullptr) return fail_start("no DualSense audio endpoint found", S_OK);

        IAudioClient* client = nullptr;
        IAudioRenderClient* renderer = nullptr;
        WAVEFORMATEX* mix = nullptr;
        HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        HRESULT hr = ep.device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                                         reinterpret_cast<void**>(&client));
        release(ep.device);
        if (FAILED(hr) || event == nullptr) {
            if (event != nullptr) CloseHandle(event);
            return fail_start("could not activate the pad's audio endpoint", hr);
        }

        UINT channels = 0;
        DWORD mask = 0;
        if (SUCCEEDED(client->GetMixFormat(&mix)) && mix != nullptr) {
            channels = mix->nChannels;
            if (mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
                mask = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(mix)->dwChannelMask;
            }
        }
        CoTaskMemFree(mix);
        if (channels < 4) {
            release(client);
            CloseHandle(event);
            return fail_start("the pad's audio endpoint has fewer than 4 channels", S_OK);
        }

        // Our own format: float at 48 kHz with the endpoint's channel count;
        // the audio engine converts if the endpoint runs differently.
        WAVEFORMATEXTENSIBLE fmt{};
        fmt.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
        fmt.Format.nChannels = static_cast<WORD>(channels);
        fmt.Format.nSamplesPerSec = static_cast<DWORD>(kUsbRate);
        fmt.Format.wBitsPerSample = 32;
        fmt.Format.nBlockAlign = static_cast<WORD>(channels * 4);
        fmt.Format.nAvgBytesPerSec = fmt.Format.nSamplesPerSec * fmt.Format.nBlockAlign;
        fmt.Format.cbSize = sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX);
        fmt.Samples.wValidBitsPerSample = 32;
        fmt.dwChannelMask = mask;
        fmt.SubFormat = kFloatSubtype;

        hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                                AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
                                    AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
                                kUsbBufferHns, 0, &fmt.Format, nullptr);
        UINT32 buffer_frames = 0;
        if (SUCCEEDED(hr)) hr = client->SetEventHandle(event);
        if (SUCCEEDED(hr)) hr = client->GetBufferSize(&buffer_frames);
        if (SUCCEEDED(hr)) {
            hr = client->GetService(__uuidof(IAudioRenderClient), reinterpret_cast<void**>(&renderer));
        }
        if (SUCCEEDED(hr) && stopping()) hr = E_ABORT;  // abandoned while opening
        if (SUCCEEDED(hr)) hr = client->Start();
        if (FAILED(hr)) {
            release(renderer);
            release(client);
            CloseHandle(event);
            return fail_start("could not start the pad's audio endpoint", hr);
        }

        char text[256];
        std::snprintf(text, sizeof(text), "USB audio endpoint \"%s\" (%u channels, %s)",
                      narrow(ep.name).c_str(), channels,
                      ep.by_container ? "matched by container id" : "matched by name");
        description_ = text;
        started_ = true;
        SetEvent(ready_);

        const HANDLE handles[] = {event, stop_event_};
        while (!stopping()) {
            const DWORD w = WaitForMultipleObjects(2, handles, FALSE, 200);
            if (w == WAIT_OBJECT_0 + 1) break;
            UINT32 padding = 0;
            if (FAILED(client->GetCurrentPadding(&padding))) {
                failed_ = true;  // the endpoint went away
                break;
            }
            const UINT32 frames = buffer_frames - padding;
            if (frames == 0) continue;
            BYTE* data = nullptr;
            if (FAILED(renderer->GetBuffer(frames, &data))) {
                shared_.write_failures.fetch_add(1, std::memory_order_relaxed);
                failed_ = true;
                break;
            }
            fill(reinterpret_cast<float*>(data), frames, channels);
            renderer->ReleaseBuffer(frames, 0);
            shared_.sent.fetch_add(1, std::memory_order_relaxed);
        }
        client->Stop();
        release(renderer);
        release(client);
        CloseHandle(event);
    }

    void fill(float* out, UINT32 frames, UINT channels) {
        while (pending_.size() < frames) {
            std::array<StereoFrame, kFramesPerReport> block{};
            source_->fill(block);
            shared_.note_peak(peak_of(block));
            up_.process(block, pending_);
        }
        for (UINT32 i = 0; i < frames; ++i) {
            float* frame = out + static_cast<std::size_t>(i) * channels;
            std::memset(frame, 0, sizeof(float) * channels);
            frame[2] = pending_[i].left;
            frame[3] = pending_[i].right;
        }
        pending_.erase(pending_.begin(), pending_.begin() + frames);
    }

    GUID container_;
    std::unique_ptr<FrameSource> source_;
    HapticsShared& shared_;
    Upsampler up_;
    std::vector<StereoFrame> pending_;
    HANDLE ready_ = nullptr;
    std::atomic<bool> started_{false};
    std::string start_error_;
};

}  // namespace

void HapticsShared::store_float(std::atomic<std::uint32_t>& a, float v) noexcept {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    a.store(bits, std::memory_order_relaxed);
}

float HapticsShared::load_float(const std::atomic<std::uint32_t>& a) noexcept {
    const std::uint32_t bits = a.load(std::memory_order_relaxed);
    float v = 0.0f;
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

void HapticsShared::note_max(std::atomic<std::uint32_t>& a, float v) noexcept {
    if (!(v > 0.0f)) return;
    std::uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    // Non-negative floats order the same as their bit patterns.
    std::uint32_t seen = a.load(std::memory_order_relaxed);
    while (bits > seen && !a.compare_exchange_weak(seen, bits, std::memory_order_relaxed)) {
    }
}

float HapticsShared::take_max(std::atomic<std::uint32_t>& a) noexcept {
    const std::uint32_t bits = a.exchange(0, std::memory_order_relaxed);
    float v = 0.0f;
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

void HapticsShared::note_rumble_request(Rumble r, double at) noexcept {
    const auto us = static_cast<std::uint64_t>(std::max(0.0, at) * 1e6) & ((1ull << 48) - 1);
    const std::uint64_t level = static_cast<std::uint64_t>(r.low) | static_cast<std::uint64_t>(r.high) << 8;
    rumble_request.store(us | level << 48, std::memory_order_relaxed);
}

void HapticsShared::note_peak(float level) noexcept { note_max(peak_bits, level); }

float HapticsShared::take_peak() noexcept { return take_max(peak_bits); }

std::unique_ptr<FrameSource> make_game_source(HapticsShared& shared) {
    return std::make_unique<GameSource>(shared);
}

std::unique_ptr<FrameSource> make_frames_source(std::vector<StereoFrame> frames,
                                                HapticsShared& shared) {
    return std::make_unique<FramesSource>(std::move(frames), shared);
}

std::unique_ptr<FrameSource> make_pattern_source() { return std::make_unique<PatternSource>(); }

std::unique_ptr<HapticsSender> start_bluetooth_sender(HidTransport& transport,
                                                      std::unique_ptr<FrameSource> source,
                                                      HapticsShared& shared, std::string& why) {
    auto sender = std::make_unique<BluetoothSender>(transport, std::move(source), shared);
    if (!sender->start()) {
        why = "could not start the Bluetooth haptics thread";
        return nullptr;
    }
    return sender;
}

std::unique_ptr<HapticsSender> start_usb_sender(const HidDeviceInfo& info,
                                                std::unique_ptr<FrameSource> source,
                                                HapticsShared& shared, std::string& why) {
    auto sender = std::make_unique<UsbSender>(info, std::move(source), shared);
    bool abandoned = false;
    if (!sender->start(why, abandoned)) {
        // A stuck thread keeps using the sender; leaking it is the only way
        // not to wait for it. It stops by itself if the call ever returns.
        if (abandoned) static_cast<void>(sender.release());
        return nullptr;
    }
    return sender;
}

}  // namespace ow2ds::win
