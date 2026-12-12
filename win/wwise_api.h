#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstddef>
#include <cstdint>

// The game's own Wwise sound engine, reached through the functions its
// executable exports by decorated name (Wwise 2021.1, statically linked).
// No pattern scanning and no hooks: GetProcAddress on the game's module.
//
// The declarations below are only what the probe calls, written from the
// Wwise 2021.1.5 (build 7749) SDK headers as published in the public
// arinWald/KaChowEngine repository (Wwise/include/AK, AkWwiseSDKVersion.h
// states 2021.1.5), and checked against the manglings of the game's exports.
// Audiokinetic's headers are not vendored.
namespace ow2ds::win::ak {

// AkTypes.h: AKRESULT is a plain enum, returned in eax ("W4AKRESULT").
using AKRESULT = int;
inline constexpr AKRESULT AK_Success = 1;

// AkTypes.h: AkMeteringFlags, passed by value ("W4AkMeteringFlags").
inline constexpr int AK_EnableBusMeter_Peak = 1 << 0;
inline constexpr int AK_EnableBusMeter_RMS = 1 << 2;

// AkTypes.h; GetAudioSettings takes it by reference ("AEAUAkAudioSettings").
struct AkAudioSettings {
    std::uint32_t uNumSamplesPerFrame;
    std::uint32_t uNumSamplesPerSecond;
};
static_assert(sizeof(AkAudioSettings) == 8);

// AkCallback.h: AkBusMeteringCallbackInfo derives from AkCallbackInfo
// { void* pCookie; AkGameObjectID gameObjID (AkUInt64); } and adds
// { AK::IAkMetering* pMetering; AkChannelConfig channelConfig;
//   AkMeteringFlags eMeteringFlags; }. AkChannelConfig (AkSpeakerConfig.h)
// is one AkUInt32 of bit fields, uNumChannels in the low 8 bits; it is kept
// as the raw word so neither compiler's bit-field layout matters.
struct AkBusMeteringCallbackInfo {
    void* pCookie;
    std::uint64_t gameObjID;
    void* pMetering;
    std::uint32_t channelConfig;
    int eMeteringFlags;
};
static_assert(offsetof(AkBusMeteringCallbackInfo, pMetering) == 16);
static_assert(offsetof(AkBusMeteringCallbackInfo, channelConfig) == 24);
static_assert(offsetof(AkBusMeteringCallbackInfo, eMeteringFlags) == 28);
static_assert(sizeof(AkBusMeteringCallbackInfo) == 32);

// AK::IAkMetering (AkCommonDefs.h) is called through its vtable by slot
// number, not declared as a class: it has a virtual destructor first, which
// takes one slot under MSVC (the game's compiler) but two under the Itanium
// ABI mingw-w64 uses, so a mingw declaration would call the wrong slot.
// MSVC order: 0 destructor, 1 GetPeak, 2 GetTruePeak, 3 GetRMS,
// 4 GetKWeightedPower. GetPeak and GetRMS return
// AK::SpeakerVolumes::ConstVectorPtr (const AkReal32*), one linear level per
// channel, or null when the flag was not asked for. On x64 `this` goes in
// rcx for both compilers, so a free function taking it first is the same call.
inline constexpr std::size_t kMeteringGetPeakSlot = 1;
inline constexpr std::size_t kMeteringGetRmsSlot = 3;
using MeteringVectorFn = const float* (*)(void* self);

// AkCallback.h AkBusMeteringCallbackFunc: "P6AXPEAUAkBusMeteringCallbackInfo@@@Z".
using BusMeteringCallback = void (*)(AkBusMeteringCallbackInfo*);

}  // namespace ow2ds::win::ak

namespace ow2ds::win {

// Every pointer may be null: the game may not export it, or a game update
// may have moved to a Wwise whose decorated names differ.
struct WwiseApi {
    // ?IsInitialized@SoundEngine@AK@@YA_NXZ
    bool (*is_initialized)() = nullptr;
    // ?GetSampleRate@SoundEngine@AK@@YAIXZ (not in the 2021.1.5 headers;
    // the mangling gives AkUInt32 GetSampleRate(void))
    std::uint32_t (*get_sample_rate)() = nullptr;
    // ?GetAudioSettings@SoundEngine@AK@@YA?AW4AKRESULT@@AEAUAkAudioSettings@@@Z
    ak::AKRESULT (*get_audio_settings)(ak::AkAudioSettings&) = nullptr;
    // ?GetIDFromString@SoundEngine@AK@@YAIPEBD@Z (the char overload)
    std::uint32_t (*get_id_from_string)(const char*) = nullptr;
    // ?RegisterBusMeteringCallback@SoundEngine@AK@@YA?AW4AKRESULT@@IP6AXPEAUAkBusMeteringCallbackInfo@@@ZW4AkMeteringFlags@@PEAX@Z
    // A null callback unregisters (AkSoundEngine.h).
    ak::AKRESULT (*register_bus_metering)(std::uint32_t bus_id, ak::BusMeteringCallback callback,
                                          int flags, void* cookie) = nullptr;
    // Resolved only to report whether it exists, for a later bus audio tap.
    void* register_capture_callback = nullptr;

    // The game executable's image, for checking that a vtable and its
    // functions point into it before calling them.
    std::uintptr_t image_begin = 0;
    std::uintptr_t image_end = 0;

    int found = 0;
    static constexpr int kExpected = 6;

    // The probe needs all of these; without one it stays off.
    bool usable() const noexcept {
        return is_initialized && get_sample_rate && get_audio_settings && get_id_from_string &&
               register_bus_metering && image_end > image_begin;
    }
    bool in_image(const void* p) const noexcept {
        const auto a = reinterpret_cast<std::uintptr_t>(p);
        return a >= image_begin && a < image_end;
    }
};

WwiseApi resolve_wwise_api() noexcept;

// Engine calls behind structured exception handling under MSVC: each
// returns false if the call faulted, leaving `out` unspecified. mingw-w64's
// GCC has no __try, so there the call is made unguarded and always returns
// true; the probe's plausibility checks are the only guard on that build.
bool guarded_is_initialized(const WwiseApi& api, bool& out) noexcept;
bool guarded_get_sample_rate(const WwiseApi& api, std::uint32_t& out) noexcept;
bool guarded_get_audio_settings(const WwiseApi& api, ak::AkAudioSettings& settings,
                                ak::AKRESULT& out) noexcept;
bool guarded_get_id(const WwiseApi& api, const char* name, std::uint32_t& out) noexcept;
bool guarded_register_bus_metering(const WwiseApi& api, std::uint32_t bus_id,
                                   ak::BusMeteringCallback callback, int flags, void* cookie,
                                   ak::AKRESULT& out) noexcept;

// True when this build catches faults in engine calls.
constexpr bool kWwiseCallsGuarded =
#if defined(_MSC_VER)
    true;
#else
    false;
#endif

}  // namespace ow2ds::win
