#include "audio_capture.h"

#include "bus_probe.h"
#include "win_util.h"

#include "ow2ds/bus_drive.h"
#include "ow2ds/haptics_gate.h"

#include <objbase.h>
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <mmreg.h>
#include <ks.h>
#include <ksmedia.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace ow2ds::win {
namespace {

// From audioclientactivationparams.h (Windows SDK 10.0.20348), which
// mingw-w64 lacks. Renamed so they cannot clash where the SDK has them.
enum OwActivationType { kActivationDefault = 0, kActivationProcessLoopback = 1 };
enum OwLoopbackMode { kIncludeTargetProcessTree = 0, kExcludeTargetProcessTree = 1 };
struct OwProcessLoopbackParams {
    DWORD TargetProcessId;
    OwLoopbackMode ProcessLoopbackMode;
};
struct OwActivationParams {
    OwActivationType ActivationType;
    union {
        OwProcessLoopbackParams ProcessLoopbackParams;
    };
};
constexpr wchar_t kProcessLoopbackDevice[] = L"VAD\\Process_Loopback";

using ActivateFn = HRESULT(WINAPI*)(LPCWSTR, REFIID, PROPVARIANT*,
                                    IActivateAudioInterfaceCompletionHandler*,
                                    IActivateAudioInterfaceAsyncOperation**);

constexpr DWORD kActivateTimeoutMs = 2000;
constexpr REFERENCE_TIME kCaptureBufferHns = 2000000;  // 200 ms
constexpr DWORD kPollMs = 10;
constexpr double kCaptureRate = 48000.0;
constexpr DWORD kReopenAfterFailureMs = 5000;
constexpr DWORD kReopenAfterEndMs = 500;
constexpr double kShortRunSeconds = 2.0;
constexpr int kLoggedShortRuns = 3;

template <class T>
void release(T*& p) {
    if (p != nullptr) {
        p->Release();
        p = nullptr;
    }
}

std::string hr_text(const char* what, HRESULT hr) {
    char buf[160];
    std::snprintf(buf, sizeof(buf), "%s (0x%08lX)", what, static_cast<unsigned long>(hr));
    return buf;
}

// The activation completes on an MTA thread of the system's choosing, so the
// handler must be agile; all it does is signal an event.
class ActivationHandler final : public IActivateAudioInterfaceCompletionHandler,
                                public IAgileObject {
public:
    ActivationHandler() : done_(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}
    HANDLE done() const { return done_; }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override {
        if (out == nullptr) return E_POINTER;
        if (IsEqualIID(riid, __uuidof(IUnknown)) ||
            IsEqualIID(riid, __uuidof(IActivateAudioInterfaceCompletionHandler))) {
            *out = static_cast<IActivateAudioInterfaceCompletionHandler*>(this);
        } else if (IsEqualIID(riid, __uuidof(IAgileObject))) {
            *out = static_cast<IAgileObject*>(this);
        } else {
            *out = nullptr;
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs_); }
    ULONG STDMETHODCALLTYPE Release() override {
        const LONG n = InterlockedDecrement(&refs_);
        if (n == 0) delete this;
        return static_cast<ULONG>(n);
    }
    HRESULT STDMETHODCALLTYPE ActivateCompleted(IActivateAudioInterfaceAsyncOperation*) override {
        SetEvent(done_);
        return S_OK;
    }

private:
    ~ActivationHandler() {
        if (done_ != nullptr) CloseHandle(done_);
    }
    LONG refs_ = 1;
    HANDLE done_;
};

// Process loopback of our own process tree. Needs Windows 10 build 20348 or
// later; whether a process may capture itself is not documented, so failure
// here is expected on some systems and handled by the caller.
IAudioClient* activate_process_loopback(std::string& why) {
    wchar_t dir[MAX_PATH];
    const UINT n = GetSystemDirectoryW(dir, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        why = "no system directory";
        return nullptr;
    }
    // Loaded by full path and looked up at run time, so the DLL still loads
    // on systems without the function.
    HMODULE mmdevapi = LoadLibraryW((std::wstring(dir, n) + L"\\mmdevapi.dll").c_str());
    const auto activate = mmdevapi == nullptr
                              ? nullptr
                              : reinterpret_cast<ActivateFn>(reinterpret_cast<void*>(
                                    GetProcAddress(mmdevapi, "ActivateAudioInterfaceAsync")));
    if (activate == nullptr) {
        why = "ActivateAudioInterfaceAsync is not available";
        return nullptr;
    }

    OwActivationParams params{};
    params.ActivationType = kActivationProcessLoopback;
    params.ProcessLoopbackParams.TargetProcessId = GetCurrentProcessId();
    params.ProcessLoopbackParams.ProcessLoopbackMode = kIncludeTargetProcessTree;
    PROPVARIANT pv;
    PropVariantInit(&pv);
    pv.vt = VT_BLOB;
    pv.blob.cbSize = sizeof(params);
    pv.blob.pBlobData = reinterpret_cast<BYTE*>(&params);

    auto* handler = new (std::nothrow) ActivationHandler();
    if (handler == nullptr || handler->done() == nullptr) {
        if (handler != nullptr) handler->Release();
        why = "out of resources";
        return nullptr;
    }
    IActivateAudioInterfaceAsyncOperation* op = nullptr;
    HRESULT hr = activate(kProcessLoopbackDevice, __uuidof(IAudioClient), &pv, handler, &op);
    IAudioClient* client = nullptr;
    if (FAILED(hr)) {
        why = hr_text("process loopback activation refused", hr);
    } else if (WaitForSingleObject(handler->done(), kActivateTimeoutMs) != WAIT_OBJECT_0) {
        why = "process loopback activation timed out";
    } else {
        HRESULT activated = E_FAIL;
        IUnknown* unknown = nullptr;
        hr = op->GetActivateResult(&activated, &unknown);
        if (SUCCEEDED(hr) && SUCCEEDED(activated) && unknown != nullptr) {
            hr = unknown->QueryInterface(__uuidof(IAudioClient), reinterpret_cast<void**>(&client));
            if (FAILED(hr)) why = hr_text("process loopback gave no audio client", hr);
        } else {
            why = hr_text("process loopback activation failed", FAILED(hr) ? hr : activated);
        }
        release(unknown);
    }
    release(op);
    handler->Release();
    return client;
}

IAudioClient* activate_endpoint_loopback(std::string& why) {
    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* client = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                  __uuidof(IMMDeviceEnumerator),
                                  reinterpret_cast<void**>(&enumerator));
    if (SUCCEEDED(hr)) hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
    if (SUCCEEDED(hr)) {
        hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                              reinterpret_cast<void**>(&client));
    }
    if (FAILED(hr)) why = hr_text("no default render endpoint to capture", hr);
    release(device);
    release(enumerator);
    return client;
}

WAVEFORMATEX pcm16_stereo_48k() {
    WAVEFORMATEX f{};
    f.wFormatTag = WAVE_FORMAT_PCM;
    f.nChannels = 2;
    f.nSamplesPerSec = static_cast<DWORD>(kCaptureRate);
    f.wBitsPerSample = 16;
    f.nBlockAlign = 4;
    f.nAvgBytesPerSec = f.nSamplesPerSec * f.nBlockAlign;
    return f;
}

}  // namespace

struct CaptureStream {
    IAudioClient* client = nullptr;
    IAudioCaptureClient* capture = nullptr;
    HANDLE event = nullptr;  // null when the stream is polled
    WAVEFORMATEX format{};
    bool is_float = false;
};

namespace {

bool is_float_format(const WAVEFORMATEX* f) {
    if (f->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) return true;
    if (f->wFormatTag != WAVE_FORMAT_EXTENSIBLE) return false;
    const GUID& sub = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(f)->SubFormat;
    // KSDATAFORMAT_SUBTYPE_IEEE_FLOAT: {00000003-0000-0010-8000-00aa00389b71}
    return sub.Data1 == 3 && sub.Data2 == 0 && sub.Data3 == 0x10;
}

using Activator = IAudioClient* (*)(std::string& why);

// Each attempt gets a freshly activated client: an IAudioClient whose
// Initialize failed is not documented as reusable.
//
// Our own format first (16-bit stereo at 48 kHz, converted by the audio
// engine, as Microsoft's process loopback sample does), event-driven, then
// polled in case the system refuses events with loopback. For an endpoint,
// the engine's mix format is the last resort, if its rate suits the
// decimator.
bool open_stream(CaptureStream& s, Activator activate, bool allow_mix_format, std::string& why) {
    const WAVEFORMATEX ours = pcm16_stereo_48k();
    const DWORD base = AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
                       AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
    HRESULT hr = E_FAIL;
    for (int attempt = 0; attempt < 3 && FAILED(hr); ++attempt) {
        release(s.client);
        s.client = activate(why);
        if (s.client == nullptr) return false;
        if (attempt == 0) {
            s.format = ours;
            hr = s.client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                                      base | AUDCLNT_STREAMFLAGS_EVENTCALLBACK, kCaptureBufferHns,
                                      0, &ours, nullptr);
            if (SUCCEEDED(hr)) {
                s.event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
                if (s.event == nullptr || FAILED(s.client->SetEventHandle(s.event))) {
                    why = "could not set the capture event";
                    return false;
                }
            }
        } else if (attempt == 1) {
            hr = s.client->Initialize(AUDCLNT_SHAREMODE_SHARED, base, kCaptureBufferHns, 0, &ours,
                                      nullptr);
        } else if (allow_mix_format) {
            WAVEFORMATEX* mix = nullptr;
            if (SUCCEEDED(s.client->GetMixFormat(&mix)) && mix != nullptr) {
                const bool is_float = is_float_format(mix);
                if (!haptics_input_rate_supported(mix->nSamplesPerSec) ||
                    (!is_float && mix->wBitsPerSample != 16)) {
                    hr = AUDCLNT_E_UNSUPPORTED_FORMAT;
                } else {
                    hr = s.client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                                              AUDCLNT_STREAMFLAGS_LOOPBACK, kCaptureBufferHns, 0,
                                              mix, nullptr);
                    s.format = *mix;
                    s.is_float = is_float;
                }
                CoTaskMemFree(mix);
            }
        }
    }
    if (FAILED(hr)) {
        why = hr_text("could not initialize the capture stream", hr);
        return false;
    }
    hr = s.client->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(&s.capture));
    if (SUCCEEDED(hr)) hr = s.client->Start();
    if (FAILED(hr)) {
        why = hr_text("could not start the capture stream", hr);
        return false;
    }
    return true;
}

void close(CaptureStream& s) {
    if (s.client != nullptr) s.client->Stop();
    release(s.capture);
    release(s.client);
    if (s.event != nullptr) CloseHandle(s.event);
    s.event = nullptr;
    s.is_float = false;
}

}  // namespace

std::unique_ptr<AudioCapture> AudioCapture::start(HapticsShared& shared, HapticsSource source,
                                                  Reporter report) {
    std::unique_ptr<AudioCapture> c(new (std::nothrow) AudioCapture(shared, source, std::move(report)));
    if (c == nullptr || c->stop_ == nullptr) return nullptr;
    c->thread_ = CreateThread(nullptr, 0, &AudioCapture::thread_main, c.get(), 0, nullptr);
    if (c->thread_ == nullptr) return nullptr;
    return c;
}

AudioCapture::AudioCapture(HapticsShared& shared, HapticsSource source, Reporter report)
    : shared_(shared), source_(source), report_(std::move(report)) {
    stop_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
}

AudioCapture::~AudioCapture() {
    if (thread_ != nullptr) {
        SetEvent(stop_);
        WaitForSingleObject(thread_, INFINITE);
        CloseHandle(thread_);
    }
    if (stop_ != nullptr) CloseHandle(stop_);
}

DWORD WINAPI AudioCapture::thread_main(void* self) {
    auto* c = static_cast<AudioCapture*>(self);
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    try {
        c->run();
    } catch (...) {
        c->shared_.capture_running = false;
    }
    if (SUCCEEDED(com)) CoUninitialize();
    return 0;
}

void AudioCapture::run() {
    if (source_ == HapticsSource::None) {
        report_("audio capture off (source = none); haptics carry rumble only");
        return;
    }
    // A capture can end on its own (the user switches output device, or the
    // device is removed); it is opened again rather than lost for the rest of
    // the session. Only the first failure to open is reported.
    bool reported_failure = false;
    bool reported_process_failure = false;
    // Streams that die right after opening: after a few, stop logging them
    // and reopen slowly, so a broken device cannot fill the log.
    int short_runs = 0;
    while (WaitForSingleObject(stop_, 0) != WAIT_OBJECT_0) {
        CaptureStream s;
        std::string why;
        const char* name = nullptr;
        if (source_ == HapticsSource::Process) {
            if (open_stream(s, &activate_process_loopback, false, why)) {
                name = "process loopback (this game only)";
            } else {
                close(s);
                if (!reported_process_failure) {
                    report_("process loopback unavailable: " + why + "; trying the default endpoint");
                    reported_process_failure = true;
                }
            }
        }
        if (name == nullptr) {
            if (open_stream(s, &activate_endpoint_loopback, true, why)) {
                name = "default endpoint loopback (all sound on that device)";
            } else {
                close(s);
                if (!reported_failure) {
                    report_("audio capture unavailable: " + why +
                            "; haptics carry rumble only, retrying every 5 s");
                }
                reported_failure = true;
                WaitForSingleObject(stop_, kReopenAfterFailureMs);
                continue;
            }
        }
        reported_failure = false;
        const double started = now_seconds();
        capture(s, name, short_runs < kLoggedShortRuns);
        close(s);
        const bool short_run = now_seconds() - started < kShortRunSeconds;
        short_runs = short_run ? short_runs + 1 : 0;
        WaitForSingleObject(stop_, short_runs > 0 ? kReopenAfterFailureMs : kReopenAfterEndMs);
    }
}

void AudioCapture::capture(CaptureStream& s, const char* name, bool verbose) {
    const WAVEFORMATEX& f = s.format;
    char text[256];
    std::snprintf(text, sizeof(text), "audio capture started: %s, %lu Hz, %u channels, %s%s",
                  name, static_cast<unsigned long>(f.nSamplesPerSec), f.nChannels,
                  s.is_float ? "float" : "16-bit", s.event != nullptr ? "" : ", polled");
    if (verbose) report_(text);

    AudioHapticsProcessor processor(f.nSamplesPerSec, shared_.config.haptics_lowpass_hz,
                                    shared_.config.haptics);
    std::vector<StereoFrame> in;
    std::vector<StereoFrame> out;
    std::vector<float> channel_values(f.nChannels);
    const bool drive = shared_.config.haptics_drive == HapticsDrive::Buses;
    BusShareGain drive_gain(processor.output_rate(), shared_.config.haptics_bus_drive);
    bool drive_live = false;
    if (drive && verbose)
        report_("haptics drive: buses; the whole gated mix until the Wwise bus levels arrive");
    shared_.capture_running = true;

    const HANDLE handles[] = {stop_, s.event};
    const DWORD count = s.event != nullptr ? 2 : 1;
    for (;;) {
        const DWORD w = WaitForMultipleObjects(count, handles, FALSE, kPollMs);
        if (w == WAIT_OBJECT_0) break;
        UINT32 packet = 0;
        HRESULT hr = s.capture->GetNextPacketSize(&packet);
        while (SUCCEEDED(hr) && packet > 0) {
            BYTE* data = nullptr;
            UINT32 frames = 0;
            DWORD flags = 0;
            UINT64 qpc_position = 0;
            hr = s.capture->GetBuffer(&data, &frames, &flags, nullptr, &qpc_position);
            if (FAILED(hr)) break;
            // QPC in 100 ns units when the engine recorded the packet's first
            // frame: how old the sound is when we first see it.
            if (qpc_position != 0)
                shared_.capture_age.add(now_seconds() - static_cast<double>(qpc_position) * 1e-7);
            in.clear();
            const bool silent = (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0;
            for (UINT32 i = 0; i < frames; ++i) {
                if (silent) {
                    in.push_back({});
                    continue;
                }
                for (WORD c = 0; c < f.nChannels; ++c) {
                    const std::size_t at = static_cast<std::size_t>(i) * f.nChannels + c;
                    if (s.is_float) {
                        float v = 0.0f;
                        std::memcpy(&v, data + at * 4, sizeof(v));
                        channel_values[c] = v;
                    } else {
                        std::int16_t v = 0;
                        std::memcpy(&v, data + at * 2, sizeof(v));
                        channel_values[c] = int16_to_float(v);
                    }
                }
                in.push_back(downmix_to_stereo(channel_values));
            }
            s.capture->ReleaseBuffer(frames);
            out.clear();
            processor.process(in, out);
            if (drive) apply_drive(drive_gain, drive_live, out);
            shared_.ring.push(out);
            const HapticsGateStats stats = processor.take_stats();
            HapticsShared::note_max(shared_.raw_peak_bits, stats.raw_peak);
            HapticsShared::note_max(shared_.gated_peak_bits, stats.gated_peak);
            shared_.gate_open_frames.fetch_add(stats.open_frames, std::memory_order_relaxed);
            shared_.gate_frames.fetch_add(stats.frames, std::memory_order_relaxed);
            hr = s.capture->GetNextPacketSize(&packet);
        }
        if (FAILED(hr)) {
            if (verbose) report_(hr_text("audio capture stopped; reopening", hr));
            break;
        }
    }
    shared_.capture_running = false;
}

void AudioCapture::apply_drive(BusShareGain& gain, bool& was_live, std::span<StereoFrame> out) {
    BusShareReading reading;
    if (read_bus_drive(reading)) {
        gain.update(reading);
        const double age = bus_level_age();
        if (age >= 0.0) shared_.bus_age.add(age);
    }
    gain.process(out);
    // Per block (about 10 ms), which is fine for a percentage in the status line.
    if (gain.gain() > 0.5f) shared_.drive_open_frames.fetch_add(out.size(), std::memory_order_relaxed);
    shared_.drive_frames.fetch_add(out.size(), std::memory_order_relaxed);
    const bool live = gain.live();
    if (live == was_live) return;
    was_live = live;
    // Only on a change, so a feed that comes and goes cannot fill the log.
    report_(live ? "haptics drive: following the Wwise buses"
                 : "haptics drive: no Wwise bus levels; feeling the whole gated mix");
}

}  // namespace ow2ds::win
