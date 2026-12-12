#include "wwise_api.h"

namespace ow2ds::win {
namespace {

template <class Fn>
Fn resolve(HMODULE m, const char* name, int& found) {
    auto fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(m, name)));
    if (fn != nullptr) ++found;
    return fn;
}

// The image range from the module's own headers, which the loader has
// mapped and which stay mapped for the life of the process.
void image_range(HMODULE m, std::uintptr_t& begin, std::uintptr_t& end) {
    const auto base = reinterpret_cast<std::uintptr_t>(m);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + static_cast<std::uintptr_t>(dos->e_lfanew));
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    begin = base;
    end = base + nt->OptionalHeader.SizeOfImage;
}

}  // namespace

WwiseApi resolve_wwise_api() noexcept {
    WwiseApi api;
    // The executable, not this DLL: the game links Wwise statically.
    HMODULE game = GetModuleHandleW(nullptr);
    if (game == nullptr) return api;
    image_range(game, api.image_begin, api.image_end);
    api.is_initialized =
        resolve<decltype(api.is_initialized)>(game, "?IsInitialized@SoundEngine@AK@@YA_NXZ", api.found);
    api.get_sample_rate =
        resolve<decltype(api.get_sample_rate)>(game, "?GetSampleRate@SoundEngine@AK@@YAIXZ", api.found);
    api.get_audio_settings = resolve<decltype(api.get_audio_settings)>(
        game, "?GetAudioSettings@SoundEngine@AK@@YA?AW4AKRESULT@@AEAUAkAudioSettings@@@Z", api.found);
    api.get_id_from_string = resolve<decltype(api.get_id_from_string)>(
        game, "?GetIDFromString@SoundEngine@AK@@YAIPEBD@Z", api.found);
    api.register_bus_metering = resolve<decltype(api.register_bus_metering)>(
        game,
        "?RegisterBusMeteringCallback@SoundEngine@AK@@YA?AW4AKRESULT@@IP6AXPEAUAkBusMeteringCallbackInfo@@@"
        "ZW4AkMeteringFlags@@PEAX@Z",
        api.found);
    api.register_capture_callback = resolve<void*>(
        game, "?RegisterCaptureCallback@SoundEngine@AK@@YA?AW4AKRESULT@@P6AXAEAVAkAudioBuffer@@_KPEAX@Z12@Z",
        api.found);
    return api;
}

// Each shim is C-style on purpose: MSVC refuses __try in a function that
// needs C++ object unwinding, and keeping each call alone means a fault
// names the call that made it.
#if defined(_MSC_VER)
#define OW2DS_GUARD_BEGIN __try {
#define OW2DS_GUARD_END                  \
    }                                    \
    __except (EXCEPTION_EXECUTE_HANDLER) { \
        return false;                    \
    }
#else
#define OW2DS_GUARD_BEGIN {
#define OW2DS_GUARD_END }
#endif

bool guarded_is_initialized(const WwiseApi& api, bool& out) noexcept {
    OW2DS_GUARD_BEGIN
    out = api.is_initialized();
    OW2DS_GUARD_END
    return true;
}

bool guarded_get_sample_rate(const WwiseApi& api, std::uint32_t& out) noexcept {
    OW2DS_GUARD_BEGIN
    out = api.get_sample_rate();
    OW2DS_GUARD_END
    return true;
}

bool guarded_get_audio_settings(const WwiseApi& api, ak::AkAudioSettings& settings,
                                ak::AKRESULT& out) noexcept {
    OW2DS_GUARD_BEGIN
    out = api.get_audio_settings(settings);
    OW2DS_GUARD_END
    return true;
}

bool guarded_get_id(const WwiseApi& api, const char* name, std::uint32_t& out) noexcept {
    OW2DS_GUARD_BEGIN
    out = api.get_id_from_string(name);
    OW2DS_GUARD_END
    return true;
}

bool guarded_register_bus_metering(const WwiseApi& api, std::uint32_t bus_id,
                                   ak::BusMeteringCallback callback, int flags, void* cookie,
                                   ak::AKRESULT& out) noexcept {
    OW2DS_GUARD_BEGIN
    out = api.register_bus_metering(bus_id, callback, flags, cookie);
    OW2DS_GUARD_END
    return true;
}

#undef OW2DS_GUARD_BEGIN
#undef OW2DS_GUARD_END

}  // namespace ow2ds::win
