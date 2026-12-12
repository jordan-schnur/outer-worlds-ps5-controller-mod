#pragma once

#include "ow2ds/controller_state.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace ow2ds {

enum class ReadResult : std::uint8_t { Data, Timeout, Failed };

// One open DualSense HID interface. The Windows layer implements it over the
// HID driver; tests implement it with a fake. Implementations never throw,
// since the device session runs inside the game process.
class IHidTransport {
public:
    virtual ~IHidTransport() = default;

    virtual Connection connection() const noexcept = 0;

    // Reads one input report, report id included, into buffer and sets size.
    // Waits at most timeout_ms. Failed means the device is gone.
    virtual ReadResult read(std::span<std::uint8_t> buffer, std::size_t& size,
                            int timeout_ms) noexcept = 0;

    // Writes one output report as build_output_report made it; the
    // implementation pads or trims it to what the driver wants. False means
    // the device is gone.
    virtual bool write(std::span<const std::uint8_t> report) noexcept = 0;
};

}  // namespace ow2ds
