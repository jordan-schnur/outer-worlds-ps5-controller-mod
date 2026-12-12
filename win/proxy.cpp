// The xinput1_4.dll the game loads. Calls for the DualSense's slot are served
// from the runtime; everything else goes to the system's own xinput1_4.dll.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "log.h"
#include "runtime.h"
#include "win_util.h"

#include "ow2ds/settings.h"
#include "ow2ds/slot.h"
#include "ow2ds/version.h"
#include "ow2ds/xinput_map.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>

using namespace ow2ds;
using namespace ow2ds::win;

namespace {

// XInput's structs, declared here rather than taken from <xinput.h>, which
// declares the very functions this file defines as imports.
struct XState {
    DWORD dwPacketNumber;
    XInputGamepad Gamepad;
};
static_assert(sizeof(XState) == 16, "must match XINPUT_STATE");

struct XCapabilities {
    BYTE Type;
    BYTE SubType;
    WORD Flags;
    XInputGamepad Gamepad;
    XInputVibration Vibration;
};
static_assert(sizeof(XCapabilities) == 20, "must match XINPUT_CAPABILITIES");

// Undocumented; layout as in Wine's xinput.h (XINPUT_CAPABILITIES_EX).
struct XCapabilitiesEx {
    XCapabilities Capabilities;
    WORD VendorId;
    WORD ProductId;
    WORD VersionNumber;
    WORD unk1;
    DWORD unk2;
};
static_assert(sizeof(XCapabilitiesEx) == 32, "must match XINPUT_CAPABILITIES_EX");

struct XBattery {
    BYTE BatteryType;
    BYTE BatteryLevel;
};
static_assert(sizeof(XBattery) == 2, "must match XINPUT_BATTERY_INFORMATION");

struct XKeystroke {
    WORD VirtualKey;
    WCHAR Unicode;
    WORD Flags;
    BYTE UserIndex;
    BYTE HidCode;
};
static_assert(sizeof(XKeystroke) == 8, "must match XINPUT_KEYSTROKE");

constexpr DWORD kUserIndexAny = 0xFF;
// Long enough to enumerate HID devices and open a pad, short enough that a
// hitch at start-up goes unnoticed. With no pad, enumeration alone ends the
// wait early.
constexpr DWORD kFirstDiscoveryWaitMs = 200;
constexpr BYTE kDevTypeGamepad = 0x01;
constexpr BYTE kDevSubTypeGamepad = 0x01;
constexpr WORD kCapsWireless = 0x0002;
constexpr BYTE kBatteryDevTypeGamepad = 0x00;
constexpr BYTE kBatteryDevTypeHeadset = 0x01;
constexpr BYTE kBatteryTypeDisconnected = 0x00;
constexpr WORD kXInputGuide = 0x0400;
// Every button XInput defines except the guide button and the reserved bit.
constexpr WORD kAllButtons = 0xF3FF;
// GetCapabilitiesEx reports a generic Xbox 360 pad. Reporting Sony's ids
// would make SDL-based software (which reads these to avoid double-counting
// pads it drives over HID itself) skip the slot.
constexpr WORD kMicrosoftVendorId = 0x045E;
constexpr WORD kXbox360ProductId = 0x028E;

using GetStateFn = DWORD(WINAPI*)(DWORD, XState*);
using SetStateFn = DWORD(WINAPI*)(DWORD, XInputVibration*);
using GetCapabilitiesFn = DWORD(WINAPI*)(DWORD, DWORD, XCapabilities*);
using EnableFn = void(WINAPI*)(BOOL);
using GetBatteryFn = DWORD(WINAPI*)(DWORD, BYTE, XBattery*);
using GetKeystrokeFn = DWORD(WINAPI*)(DWORD, DWORD, XKeystroke*);
using GetAudioIdsFn = DWORD(WINAPI*)(DWORD, LPWSTR, UINT*, LPWSTR, UINT*);
using WaitGuideFn = DWORD(WINAPI*)(DWORD, DWORD, LPVOID);
using IndexOnlyFn = DWORD(WINAPI*)(DWORD);
using BaseBusFn = DWORD(WINAPI*)(DWORD, LPVOID);
using GetCapabilitiesExFn = DWORD(WINAPI*)(DWORD, DWORD, DWORD, XCapabilitiesEx*);

struct RealXInput {
    HMODULE module = nullptr;
    GetStateFn get_state = nullptr;
    SetStateFn set_state = nullptr;
    GetCapabilitiesFn get_capabilities = nullptr;
    EnableFn enable = nullptr;
    GetBatteryFn get_battery = nullptr;
    GetKeystrokeFn get_keystroke = nullptr;
    GetAudioIdsFn get_audio_ids = nullptr;
    GetStateFn get_state_ex = nullptr;               // ordinal 100
    WaitGuideFn wait_for_guide = nullptr;            // ordinal 101
    IndexOnlyFn cancel_guide_wait = nullptr;         // ordinal 102
    IndexOnlyFn power_off = nullptr;                 // ordinal 103
    BaseBusFn get_base_bus = nullptr;                // ordinal 104
    GetCapabilitiesExFn get_capabilities_ex = nullptr;  // ordinal 108
};

HMODULE g_module = nullptr;
INIT_ONCE g_init_once = INIT_ONCE_STATIC_INIT;
RealXInput g_real;
std::atomic<Runtime*> g_runtime{nullptr};

template <class Fn>
Fn resolve(HMODULE m, const char* name) {
    return reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(m, name)));
}

template <class Fn>
Fn resolve(HMODULE m, WORD ordinal) {
    return resolve<Fn>(m, MAKEINTRESOURCEA(ordinal));
}

void load_real_xinput() {
    wchar_t system_dir[MAX_PATH];
    const UINT n = GetSystemDirectoryW(system_dir, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return;
    // Full path, never the bare name: the bare name would find this DLL.
    const std::wstring path = std::wstring(system_dir, n) + L"\\xinput1_4.dll";
    HMODULE m = LoadLibraryW(path.c_str());
    if (m == nullptr) return;
    if (m == g_module) {
        FreeLibrary(m);
        return;
    }
    g_real.module = m;
    g_real.get_state = resolve<GetStateFn>(m, "XInputGetState");
    g_real.set_state = resolve<SetStateFn>(m, "XInputSetState");
    g_real.get_capabilities = resolve<GetCapabilitiesFn>(m, "XInputGetCapabilities");
    g_real.enable = resolve<EnableFn>(m, "XInputEnable");
    g_real.get_battery = resolve<GetBatteryFn>(m, "XInputGetBatteryInformation");
    g_real.get_keystroke = resolve<GetKeystrokeFn>(m, "XInputGetKeystroke");
    g_real.get_audio_ids = resolve<GetAudioIdsFn>(m, "XInputGetAudioDeviceIds");
    g_real.get_state_ex = resolve<GetStateFn>(m, 100);
    g_real.wait_for_guide = resolve<WaitGuideFn>(m, 101);
    g_real.cancel_guide_wait = resolve<IndexOnlyFn>(m, 102);
    g_real.power_off = resolve<IndexOnlyFn>(m, 103);
    g_real.get_base_bus = resolve<BaseBusFn>(m, 104);
    g_real.get_capabilities_ex = resolve<GetCapabilitiesExFn>(m, 108);
}

// The worker and pipe threads run this DLL's code; pinning means a
// FreeLibrary by the game can never unmap it under them.
bool pin_self() {
    HMODULE pinned = nullptr;
    return GetModuleHandleExW(
               GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
               reinterpret_cast<LPCWSTR>(&pin_self), &pinned) != FALSE;
}

const char* slot_text(int slot, char* buf, std::size_t size) {
    if (slot < 0) return "auto (0)";
    std::snprintf(buf, size, "%d", slot);
    return buf;
}

void start_up() {
    load_real_xinput();

    const std::wstring dir = module_dir(g_module);
    bool created = false;
    const Config config = load_config(dir, &created);
    if (config.log && !dir.empty()) log().open(dir + L"ow2ds.log");

    char slot_buf[16];
    log().write("ow2ds %s starting", version());
    log().write("system xinput1_4.dll %s", g_real.module ? "loaded" : "NOT loaded");
    log().write("config %s; slot %s", created ? "created with defaults" : "read",
                slot_text(config.slot, slot_buf, sizeof(slot_buf)));

    if (!config.enabled) {
        log().write("disabled in ow2ds.ini; passing everything to the system DLL");
        return;
    }
    if (!pin_self()) {
        log().write("could not pin the DLL (error %lu); pass-through only", GetLastError());
        return;
    }
    if (!dir.empty()) {
        // What parse_config silently ignored, so a typo in the ini shows.
        if (const auto text = read_text_file(dir + L"ow2ds.ini")) {
            const auto problems = validate_config_text(*text);
            for (std::size_t i = 0; i < problems.size() && i < 20; ++i)
                log().write("ow2ds.ini line %d: %s", problems[i].line, problems[i].message.c_str());
        }
    }
    Runtime* rt = Runtime::start(config, dir.empty() ? std::wstring{} : dir + L"ow2ds.ini");
    if (rt == nullptr) {
        log().write("could not start the worker thread; pass-through only");
        return;
    }
    // The one wait an export may make (docs/architecture.md): a bounded wait
    // for the worker's first discovery, so the game's first answer for the
    // DualSense's slot is already right when the pad is present. A game may
    // check a slot it saw as empty only after a device-change message.
    const double before = now_seconds();
    const bool in_time = rt->wait_first_discovery(kFirstDiscoveryWaitMs);
    log().write("first discovery %s after %.0f ms", in_time ? "finished" : "still running",
                (now_seconds() - before) * 1000.0);
    g_runtime.store(rt, std::memory_order_release);
}

BOOL CALLBACK init_once(PINIT_ONCE, PVOID, PVOID*) {
    try {
        start_up();
    } catch (...) {
        // Whatever failed, the game keeps the system's XInput.
    }
    return TRUE;
}

Runtime* runtime() noexcept {
    InitOnceExecuteOnce(&g_init_once, init_once, nullptr, nullptr);
    return g_runtime.load(std::memory_order_acquire);
}

struct Route {
    SlotTarget target;
    Runtime* rt = nullptr;
    PadSnapshot pad;
    // The index to hand the system DLL. An index past the last user is passed
    // on unchanged so the system DLL answers it exactly as it would without
    // the mod.
    DWORD system_index = 0;
};

Route route(DWORD user_index) noexcept {
    Route r;
    r.rt = runtime();
    if (r.rt != nullptr) r.pad = r.rt->snapshot();
    r.target = map_user_index(user_index, r.rt ? r.rt->config().slot : -1, r.pad.connected);
    r.system_index = r.target.kind == SlotTarget::Kind::System ? r.target.system_index : user_index;
    return r;
}

bool is_dualsense(const Route& r) noexcept { return r.target.kind == SlotTarget::Kind::DualSense; }

void fill_state(const Route& r, XState* out, bool with_guide) {
    std::memset(out, 0, sizeof(*out));
    out->dwPacketNumber = r.pad.packet;
    // XInputEnable(FALSE) means a neutral pad until the game enables input.
    if (!r.pad.xinput_enabled) return;
    out->Gamepad = to_xinput(r.pad.state, r.pad.touchpad_as_back);
    if (with_guide && (r.pad.state.buttons & kPs)) out->Gamepad.wButtons |= kXInputGuide;
}

void fill_capabilities(const Route& r, XCapabilities* out) {
    std::memset(out, 0, sizeof(*out));
    out->Type = kDevTypeGamepad;
    out->SubType = kDevSubTypeGamepad;
    out->Flags = r.pad.connection == Connection::Bluetooth ? kCapsWireless : 0;
    out->Gamepad.wButtons = kAllButtons;
    out->Gamepad.bLeftTrigger = 0xFF;
    out->Gamepad.bRightTrigger = 0xFF;
    out->Gamepad.sThumbLX = out->Gamepad.sThumbLY = static_cast<std::int16_t>(0xFFC0);
    out->Gamepad.sThumbRX = out->Gamepad.sThumbRY = static_cast<std::int16_t>(0xFFC0);
    out->Vibration.wLeftMotorSpeed = 0xFFFF;
    out->Vibration.wRightMotorSpeed = 0xFFFF;
}

DWORD get_state(DWORD user_index, XState* state, bool ex) {
    const Route r = route(user_index);
    DWORD result = ERROR_DEVICE_NOT_CONNECTED;
    if (is_dualsense(r)) {
        result = ERROR_BAD_ARGUMENTS;
        if (state != nullptr) {
            fill_state(r, state, ex);
            result = ERROR_SUCCESS;
        }
    } else {
        const GetStateFn real = ex ? g_real.get_state_ex : g_real.get_state;
        if (real != nullptr) result = real(r.system_index, state);
    }
    if (r.rt != nullptr) r.rt->note_get_state(user_index, ex, is_dualsense(r), result);
    return result;
}

// Each export catches everything: an exception escaping into the game would
// end it.
template <class F>
DWORD guarded(F&& f) noexcept {
    try {
        return f();
    } catch (...) {
        return ERROR_DEVICE_NOT_CONNECTED;
    }
}

}  // namespace

extern "C" {

DWORD WINAPI XInputGetState(DWORD dwUserIndex, XState* pState) {
    return guarded([&] { return get_state(dwUserIndex, pState, false); });
}

DWORD WINAPI ow2ds_XInputGetStateEx(DWORD dwUserIndex, XState* pState) {
    return guarded([&] { return get_state(dwUserIndex, pState, true); });
}

DWORD WINAPI XInputSetState(DWORD dwUserIndex, XInputVibration* pVibration) {
    return guarded([&]() -> DWORD {
        const Route r = route(dwUserIndex);
        if (is_dualsense(r)) {
            if (pVibration == nullptr) return ERROR_BAD_ARGUMENTS;
            r.rt->set_rumble(*pVibration);
            return ERROR_SUCCESS;
        }
        return g_real.set_state ? g_real.set_state(r.system_index, pVibration)
                                : ERROR_DEVICE_NOT_CONNECTED;
    });
}

DWORD WINAPI XInputGetCapabilities(DWORD dwUserIndex, DWORD dwFlags,
                                   XCapabilities* pCapabilities) {
    return guarded([&]() -> DWORD {
        const Route r = route(dwUserIndex);
        if (is_dualsense(r)) {
            if (pCapabilities == nullptr) return ERROR_BAD_ARGUMENTS;
            fill_capabilities(r, pCapabilities);
            return ERROR_SUCCESS;
        }
        return g_real.get_capabilities
                   ? g_real.get_capabilities(r.system_index, dwFlags, pCapabilities)
                   : ERROR_DEVICE_NOT_CONNECTED;
    });
}

void WINAPI XInputEnable(BOOL enable) {
    guarded([&]() -> DWORD {
        if (Runtime* rt = runtime()) rt->set_xinput_enabled(enable != FALSE);
        if (g_real.enable) g_real.enable(enable);
        return ERROR_SUCCESS;
    });
}

DWORD WINAPI XInputGetBatteryInformation(DWORD dwUserIndex, BYTE devType,
                                         XBattery* pBatteryInformation) {
    return guarded([&]() -> DWORD {
        const Route r = route(dwUserIndex);
        if (is_dualsense(r)) {
            if (pBatteryInformation == nullptr) return ERROR_BAD_ARGUMENTS;
            if (devType == kBatteryDevTypeHeadset) {
                pBatteryInformation->BatteryType = kBatteryTypeDisconnected;
                pBatteryInformation->BatteryLevel = kXInputBatteryLevelEmpty;
                return ERROR_SUCCESS;
            }
            if (devType != kBatteryDevTypeGamepad) return ERROR_BAD_ARGUMENTS;
            const XInputBattery b = to_xinput_battery(r.pad.state, r.pad.connection);
            pBatteryInformation->BatteryType = b.type;
            pBatteryInformation->BatteryLevel = b.level;
            return ERROR_SUCCESS;
        }
        return g_real.get_battery ? g_real.get_battery(r.system_index, devType, pBatteryInformation)
                                  : ERROR_DEVICE_NOT_CONNECTED;
    });
}

DWORD WINAPI XInputGetKeystroke(DWORD dwUserIndex, DWORD dwReserved, XKeystroke* pKeystroke) {
    return guarded([&]() -> DWORD {
        if (dwUserIndex == kUserIndexAny) {
            // The DualSense produces no keystrokes, so "any" means any system
            // pad, whose index is then rewritten to where the game sees it.
            Runtime* rt = runtime();
            if (g_real.get_keystroke == nullptr) return ERROR_EMPTY;
            const DWORD result = g_real.get_keystroke(kUserIndexAny, dwReserved, pKeystroke);
            if (result != ERROR_SUCCESS || pKeystroke == nullptr || rt == nullptr) return result;
            const PadSnapshot pad = rt->snapshot();
            const auto game = game_index_for_system(pKeystroke->UserIndex, rt->config().slot,
                                                    pad.connected);
            if (!game) return ERROR_EMPTY;
            pKeystroke->UserIndex = static_cast<BYTE>(*game);
            return ERROR_SUCCESS;
        }
        const Route r = route(dwUserIndex);
        if (is_dualsense(r)) return ERROR_EMPTY;
        if (g_real.get_keystroke == nullptr) return ERROR_DEVICE_NOT_CONNECTED;
        const DWORD result = g_real.get_keystroke(r.system_index, dwReserved, pKeystroke);
        if (result == ERROR_SUCCESS && pKeystroke != nullptr) {
            pKeystroke->UserIndex = static_cast<BYTE>(dwUserIndex);
        }
        return result;
    });
}

DWORD WINAPI XInputGetAudioDeviceIds(DWORD dwUserIndex, LPWSTR pRenderDeviceId,
                                     UINT* pRenderCount, LPWSTR pCaptureDeviceId,
                                     UINT* pCaptureCount) {
    return guarded([&]() -> DWORD {
        const Route r = route(dwUserIndex);
        if (is_dualsense(r)) {
            // No audio device: empty ids, zero lengths.
            if (pRenderCount != nullptr) {
                if (pRenderDeviceId != nullptr && *pRenderCount > 0) pRenderDeviceId[0] = L'\0';
                *pRenderCount = 0;
            }
            if (pCaptureCount != nullptr) {
                if (pCaptureDeviceId != nullptr && *pCaptureCount > 0) pCaptureDeviceId[0] = L'\0';
                *pCaptureCount = 0;
            }
            return ERROR_SUCCESS;
        }
        return g_real.get_audio_ids
                   ? g_real.get_audio_ids(r.system_index, pRenderDeviceId, pRenderCount,
                                          pCaptureDeviceId, pCaptureCount)
                   : ERROR_DEVICE_NOT_CONNECTED;
    });
}

// Ordinals 101-104 and 108 are undocumented. Signatures as in Wine and the
// community headers; on x64 there is one calling convention, so passing the
// arguments through is faithful as long as the count is right. They carry a
// user index, so it is remapped like every other call.

DWORD WINAPI ow2ds_XInputWaitForGuideButton(DWORD dwUserIndex, DWORD dwFlag, LPVOID pVoid) {
    return guarded([&]() -> DWORD {
        const Route r = route(dwUserIndex);
        if (is_dualsense(r) || g_real.wait_for_guide == nullptr) return ERROR_DEVICE_NOT_CONNECTED;
        return g_real.wait_for_guide(r.system_index, dwFlag, pVoid);
    });
}

DWORD WINAPI ow2ds_XInputCancelGuideButtonWait(DWORD dwUserIndex) {
    return guarded([&]() -> DWORD {
        const Route r = route(dwUserIndex);
        if (is_dualsense(r) || g_real.cancel_guide_wait == nullptr) return ERROR_DEVICE_NOT_CONNECTED;
        return g_real.cancel_guide_wait(r.system_index);
    });
}

DWORD WINAPI ow2ds_XInputPowerOffController(DWORD dwUserIndex) {
    return guarded([&]() -> DWORD {
        const Route r = route(dwUserIndex);
        if (is_dualsense(r) || g_real.power_off == nullptr) return ERROR_DEVICE_NOT_CONNECTED;
        return g_real.power_off(r.system_index);
    });
}

DWORD WINAPI ow2ds_XInputGetBaseBusInformation(DWORD dwUserIndex, LPVOID pBusInformation) {
    return guarded([&]() -> DWORD {
        const Route r = route(dwUserIndex);
        if (is_dualsense(r) || g_real.get_base_bus == nullptr) return ERROR_DEVICE_NOT_CONNECTED;
        return g_real.get_base_bus(r.system_index, pBusInformation);
    });
}

DWORD WINAPI ow2ds_XInputGetCapabilitiesEx(DWORD dwReserved, DWORD dwUserIndex, DWORD dwFlags,
                                           XCapabilitiesEx* pCapabilities) {
    return guarded([&]() -> DWORD {
        const Route r = route(dwUserIndex);
        if (is_dualsense(r)) {
            if (pCapabilities == nullptr) return ERROR_BAD_ARGUMENTS;
            std::memset(pCapabilities, 0, sizeof(*pCapabilities));
            fill_capabilities(r, &pCapabilities->Capabilities);
            pCapabilities->VendorId = kMicrosoftVendorId;
            pCapabilities->ProductId = kXbox360ProductId;
            return ERROR_SUCCESS;
        }
        return g_real.get_capabilities_ex
                   ? g_real.get_capabilities_ex(dwReserved, r.system_index, dwFlags, pCapabilities)
                   : ERROR_DEVICE_NOT_CONNECTED;
    });
}

// Records the module handle and nothing else on attach: anything more (a
// LoadLibrary, a thread, file I/O) risks deadlocking on the loader lock, so
// start-up waits for the first XInput call.
BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = instance;
    } else if (reason == DLL_PROCESS_DETACH && reserved != nullptr) {
        // reserved != nullptr: the process is terminating. Once started, the
        // DLL is pinned, so this is the only detach that can follow start-up.
        // Best effort: release the triggers and stop rumble so the pad is not
        // left stiff or buzzing. See Runtime::write_exit_report for why this
        // single bounded write is the most that is safe here.
        if (Runtime* rt = g_runtime.load(std::memory_order_acquire)) rt->write_exit_report();
    }
    return TRUE;
}

}  // extern "C"
