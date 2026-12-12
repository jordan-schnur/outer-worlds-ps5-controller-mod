#include "ow2ds/protocol.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace ow2ds {

namespace {

constexpr std::uint8_t kUsbInputId = 0x01;
constexpr std::uint8_t kBtInputId = 0x31;
constexpr std::uint8_t kUsbOutputId = 0x02;
constexpr std::uint8_t kBtOutputId = 0x31;

constexpr std::size_t kUsbInputSize = 64;
constexpr std::size_t kBtInputSize = 78;
constexpr std::size_t kUsbOutputSize = 63;
constexpr std::size_t kBtOutputSize = 78;
constexpr std::size_t kCrcSize = 4;

constexpr std::size_t kUsbCommonOffset = 1;
constexpr std::size_t kBtInputCommonOffset = 2;
constexpr std::size_t kBtOutputCommonOffset = 3;

// The CRC covers the HID transaction header byte as well, which never appears
// in the report itself.
constexpr std::uint8_t kInputCrcSeed = 0xA1;
constexpr std::uint8_t kOutputCrcSeed = 0xA2;

// Offsets inside the common input state.
constexpr std::size_t kInLx = 0, kInLy = 1, kInRx = 2, kInRy = 3, kInL2 = 4, kInR2 = 5;
constexpr std::size_t kInButtons0 = 7, kInButtons1 = 8, kInButtons2 = 9;
constexpr std::size_t kInTriggerStatusR2 = 41, kInTriggerStatusL2 = 42, kInTriggerEffects = 47;
constexpr std::size_t kInBattery = 52;
constexpr std::size_t kInputCommonNeeded = kInBattery + 1;

// Offsets inside the common output block.
constexpr std::size_t kOutFlag0 = 0, kOutFlag1 = 1, kOutMotorRight = 2, kOutMotorLeft = 3;
constexpr std::size_t kOutMicLed = 8, kOutRightTrigger = 10, kOutLeftTrigger = 21;
constexpr std::size_t kOutFlag2 = 38, kOutLightbarSetup = 41;
constexpr std::size_t kOutPlayerLeds = 43, kOutRed = 44, kOutGreen = 45, kOutBlue = 46;

constexpr std::uint8_t kFlag0Vibration = 0x01;
constexpr std::uint8_t kFlag0HapticsSelect = 0x02;
constexpr std::uint8_t kFlag0RightTrigger = 0x04;
constexpr std::uint8_t kFlag0LeftTrigger = 0x08;
constexpr std::uint8_t kFlag1MicLed = 0x01;
constexpr std::uint8_t kFlag1Lightbar = 0x04;
constexpr std::uint8_t kFlag1PlayerLeds = 0x10;
constexpr std::uint8_t kFlag2LightbarSetup = 0x02;
constexpr std::uint8_t kLightbarSetupLightOut = 0x02;

constexpr std::array<std::uint32_t, 256> make_crc_table() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int bit = 0; bit < 8; ++bit) c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        table[i] = c;
    }
    return table;
}

constexpr auto kCrcTable = make_crc_table();

std::uint32_t read_le32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | static_cast<std::uint32_t>(p[1]) << 8 |
           static_cast<std::uint32_t>(p[2]) << 16 | static_cast<std::uint32_t>(p[3]) << 24;
}

std::uint32_t hat_to_dpad(std::uint8_t hat) {
    switch (hat) {
        case 0: return kDpadUp;
        case 1: return kDpadUp | kDpadRight;
        case 2: return kDpadRight;
        case 3: return kDpadDown | kDpadRight;
        case 4: return kDpadDown;
        case 5: return kDpadDown | kDpadLeft;
        case 6: return kDpadLeft;
        case 7: return kDpadUp | kDpadLeft;
        default: return 0;  // 8 is neutral; anything else is not a direction
    }
}

ControllerState decode_common(const std::uint8_t* c) {
    ControllerState s;
    s.left_x = c[kInLx];
    s.left_y = c[kInLy];
    s.right_x = c[kInRx];
    s.right_y = c[kInRy];
    s.l2 = c[kInL2];
    s.r2 = c[kInR2];
    s.r2_status = c[kInTriggerStatusR2];
    s.l2_status = c[kInTriggerStatusL2];
    s.trigger_effects = c[kInTriggerEffects];

    const std::uint8_t b0 = c[kInButtons0];
    const std::uint8_t b1 = c[kInButtons1];
    const std::uint8_t b2 = c[kInButtons2];
    std::uint32_t buttons = hat_to_dpad(b0 & 0x0F);
    const auto set = [&](bool on, std::uint32_t flag) {
        if (on) buttons |= flag;
    };
    set(b0 & 0x10, kSquare);
    set(b0 & 0x20, kCross);
    set(b0 & 0x40, kCircle);
    set(b0 & 0x80, kTriangle);
    set(b1 & 0x01, kL1);
    set(b1 & 0x02, kR1);
    set(b1 & 0x04, kL2);
    set(b1 & 0x08, kR2);
    set(b1 & 0x10, kCreate);
    set(b1 & 0x20, kOptions);
    set(b1 & 0x40, kL3);
    set(b1 & 0x80, kR3);
    set(b2 & 0x01, kPs);
    set(b2 & 0x02, kTouchpad);
    set(b2 & 0x04, kMute);
    s.buttons = buttons;

    const std::uint8_t status = c[kInBattery] >> 4;
    const std::uint8_t level = c[kInBattery] & 0x0F;
    // Level N means N*10 to N*10+9 percent; both reference drivers report the
    // middle of the band.
    s.battery_percent = status == 2 ? 100 : static_cast<std::uint8_t>(std::min(level * 10 + 5, 100));
    s.charging = status == 1;
    return s;
}

// Returns the zeroed report with its header (and, for Bluetooth, sequence and
// tag) written; *common is pointed at the start of the 47-byte block.
std::vector<std::uint8_t> begin_output(Connection connection, std::uint8_t sequence,
                                       std::uint8_t** common) {
    if (connection == Connection::Usb) {
        std::vector<std::uint8_t> r(kUsbOutputSize, 0);
        r[0] = kUsbOutputId;
        *common = r.data() + kUsbCommonOffset;
        return r;
    }
    std::vector<std::uint8_t> r(kBtOutputSize, 0);
    r[0] = kBtOutputId;
    r[1] = static_cast<std::uint8_t>((sequence & 0x0F) << 4);
    r[2] = 0x10;  // tag the pad requires on every Bluetooth output report
    *common = r.data() + kBtOutputCommonOffset;
    return r;
}

void finish_output(Connection connection, std::vector<std::uint8_t>& r) {
    if (connection != Connection::Bluetooth) return;
    const std::array<std::uint8_t, 1> seed{kOutputCrcSeed};
    std::uint32_t crc = crc32(seed);
    crc = crc32(std::span<const std::uint8_t>(r.data(), kBtOutputSize - kCrcSize), crc);
    for (std::size_t i = 0; i < kCrcSize; ++i) {
        r[kBtOutputSize - kCrcSize + i] = static_cast<std::uint8_t>(crc >> (8 * i));
    }
}

}  // namespace

std::uint32_t crc32(std::span<const std::uint8_t> data, std::uint32_t seed_crc) {
    std::uint32_t c = ~seed_crc;
    for (const std::uint8_t byte : data) c = kCrcTable[(c ^ byte) & 0xFF] ^ (c >> 8);
    return ~c;
}

std::optional<ControllerState> parse_input_report(Connection connection,
                                                  std::span<const std::uint8_t> report) {
    if (connection == Connection::Usb) {
        if (report.size() < kUsbInputSize || report[0] != kUsbInputId) return std::nullopt;
        return decode_common(report.data() + kUsbCommonOffset);
    }

    // The 10-byte simple report (id 0x01) fails both checks here by design.
    if (report.size() < kBtInputSize || report[0] != kBtInputId) return std::nullopt;
    const std::array<std::uint8_t, 1> seed{kInputCrcSeed};
    std::uint32_t crc = crc32(seed);
    crc = crc32(report.first(kBtInputSize - kCrcSize), crc);
    if (crc != read_le32(report.data() + kBtInputSize - kCrcSize)) return std::nullopt;
    static_assert(kBtInputCommonOffset + kInputCommonNeeded <= kBtInputSize - kCrcSize);
    return decode_common(report.data() + kBtInputCommonOffset);
}

std::vector<std::uint8_t> build_output_report(Connection connection, const OutputState& state,
                                              std::uint8_t sequence) {
    std::uint8_t* c = nullptr;
    std::vector<std::uint8_t> r = begin_output(connection, sequence, &c);

    // Every field is flagged valid on every report so the pad always converges
    // on the latest OutputState, and a zero rumble value actually stops motors.
    // Rumble uses the compatible-vibration flag alone: it works on every
    // firmware, while the improved-rumble flag needs 2.24+ and must not be
    // combined with it.
    // Both emulated-rumble bits select classic rumble; leaving them clear (and
    // valid_flag2 bit 2, which is never set here) lets the actuators play an
    // audio haptics stream instead.
    c[kOutFlag0] = kFlag0RightTrigger | kFlag0LeftTrigger;
    if (!state.audio_haptics) c[kOutFlag0] |= kFlag0Vibration | kFlag0HapticsSelect;
    c[kOutFlag1] = kFlag1MicLed | kFlag1Lightbar | kFlag1PlayerLeds;
    c[kOutMotorRight] = state.rumble_high;
    c[kOutMotorLeft] = state.rumble_low;
    c[kOutMicLed] = static_cast<std::uint8_t>(state.mic_led);
    std::copy(state.right_trigger.bytes.begin(), state.right_trigger.bytes.end(), c + kOutRightTrigger);
    std::copy(state.left_trigger.bytes.begin(), state.left_trigger.bytes.end(), c + kOutLeftTrigger);
    c[kOutPlayerLeds] = state.player_leds & 0x1F;
    c[kOutRed] = state.lightbar.r;
    c[kOutGreen] = state.lightbar.g;
    c[kOutBlue] = state.lightbar.b;

    finish_output(connection, r);
    return r;
}

std::array<std::uint8_t, kHapticsReportSize> build_haptics_report_bt(
    std::uint8_t sequence, std::uint8_t counter,
    std::span<const std::int8_t, kHapticsSamplesPerReport> samples) {
    // Two sub-packets: 0x91 (7 bytes, ending in the per-report counter) and
    // 0x92 (the 64 samples). The remainder up to the CRC stays zero.
    constexpr std::uint8_t kHapticsReportId = 0x32;
    constexpr std::uint8_t kControlPacket = 0x91;
    constexpr std::uint8_t kSamplePacket = 0x92;
    constexpr std::uint8_t kControl[] = {0xFE, 0x00, 0x00, 0x00, 0x00, 0xFF};

    std::array<std::uint8_t, kHapticsReportSize> r{};
    r[0] = kHapticsReportId;
    r[1] = static_cast<std::uint8_t>((sequence & 0x0F) << 4);
    r[2] = kControlPacket;
    r[3] = sizeof(kControl) + 1;
    std::copy(std::begin(kControl), std::end(kControl), r.begin() + 4);
    r[10] = counter;
    r[11] = kSamplePacket;
    r[12] = static_cast<std::uint8_t>(kHapticsSamplesPerReport);
    for (std::size_t i = 0; i < kHapticsSamplesPerReport; ++i) {
        r[13 + i] = static_cast<std::uint8_t>(samples[i]);
    }
    const std::array<std::uint8_t, 1> seed{kOutputCrcSeed};
    const std::uint32_t crc =
        crc32(std::span<const std::uint8_t>(r.data(), kHapticsReportSize - kCrcSize), crc32(seed));
    for (std::size_t i = 0; i < kCrcSize; ++i) {
        r[kHapticsReportSize - kCrcSize + i] = static_cast<std::uint8_t>(crc >> (8 * i));
    }
    return r;
}

std::vector<std::uint8_t> build_lightbar_setup_report(Connection connection,
                                                      std::uint8_t sequence) {
    std::uint8_t* c = nullptr;
    std::vector<std::uint8_t> r = begin_output(connection, sequence, &c);
    // Only the setup flag is raised, so this report cannot disturb rumble,
    // triggers or colour.
    c[kOutFlag2] = kFlag2LightbarSetup;
    c[kOutLightbarSetup] = kLightbarSetupLightOut;
    finish_output(connection, r);
    return r;
}

}  // namespace ow2ds
