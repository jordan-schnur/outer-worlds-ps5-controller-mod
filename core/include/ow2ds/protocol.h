#pragma once

#include "ow2ds/controller_state.h"
#include "ow2ds/output_state.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace ow2ds {

// Standard CRC-32 (IEEE, reflected, polynomial 0xEDB88320). Passing the result
// of an earlier call as seed_crc continues that checksum, which is how the
// Bluetooth seed byte is prepended without copying the report.
std::uint32_t crc32(std::span<const std::uint8_t> data, std::uint32_t seed_crc = 0);

// Decodes one input report as read from the device, report id included.
// Returns nullopt for anything that is not a full-mode report for this
// connection: short buffers, unknown ids, the 10-byte Bluetooth simple report
// and Bluetooth reports whose CRC32 is wrong.
std::optional<ControllerState> parse_input_report(Connection connection,
                                                  std::span<const std::uint8_t> report);

// Builds the full output report for the device. `sequence` is the caller's
// rolling 0-15 counter and is used only for Bluetooth.
std::vector<std::uint8_t> build_output_report(Connection connection, const OutputState& state,
                                              std::uint8_t sequence);

// The one-off report that stops the Bluetooth pairing light animation so our
// colour shows.
std::vector<std::uint8_t> build_lightbar_setup_report(Connection connection,
                                                      std::uint8_t sequence);

inline constexpr std::size_t kHapticsReportSize = 142;
inline constexpr std::size_t kHapticsSamplesPerReport = 64;  // 32 stereo frames

// One Bluetooth audio haptics report (id 0x32): 32 frames of signed 8-bit
// stereo at 3 kHz. The layout is community-documented, not Sony's: SAxense
// (github.com/egormanga/SAxense) and DualSenseY-v2
// (github.com/WujekFoliarz/DualSenseY-v2) were the protocol references.
// `sequence` keeps its low four bits; `counter` advances once per report.
std::array<std::uint8_t, kHapticsReportSize> build_haptics_report_bt(
    std::uint8_t sequence, std::uint8_t counter,
    std::span<const std::int8_t, kHapticsSamplesPerReport> samples);

}  // namespace ow2ds
