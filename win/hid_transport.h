#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "ow2ds/transport.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ow2ds::win {

inline constexpr USHORT kSonyVendorId = 0x054C;
inline constexpr USHORT kDualSenseProductId = 0x0CE6;
inline constexpr USHORT kDualSenseEdgeProductId = 0x0DF2;

struct HidDeviceInfo {
    std::wstring path;
    USHORT product_id = 0;
    Connection connection = Connection::Usb;
    USHORT input_length = 0;
    USHORT output_length = 0;
    USHORT feature_length = 0;
    // The device container this HID interface belongs to; the same container
    // holds the pad's USB audio endpoint. Zero when Windows gave none.
    GUID container_id{};
};

// Every DualSense HID interface present now. Never throws.
std::vector<HidDeviceInfo> enumerate_dualsenses() noexcept;

// An open DualSense. All I/O is overlapped with a timeout, so a pad that
// vanishes mid-call shows up as a failure rather than a hang.
class HidTransport final : public IHidTransport {
public:
    // nullptr when the device cannot be opened for reading and writing.
    static std::unique_ptr<HidTransport> open(const HidDeviceInfo& info) noexcept;
    ~HidTransport() override;

    HidTransport(const HidTransport&) = delete;
    HidTransport& operator=(const HidTransport&) = delete;

    Connection connection() const noexcept override { return info_.connection; }
    ReadResult read(std::span<std::uint8_t> buffer, std::size_t& size,
                    int timeout_ms) noexcept override;
    // Safe from two threads at once (the worker's state reports and the
    // haptics sender's 0x32 reports): writes are serialized by a lock, so
    // only one is ever in flight with the transport's OVERLAPPED and event.
    bool write(std::span<const std::uint8_t> report) noexcept override;

    const HidDeviceInfo& info() const noexcept { return info_; }
    HANDLE handle() const noexcept { return handle_; }

    // Windows accepts only writes of exactly OutputReportByteLength bytes.
    // Reports are padded with zeros or trimmed; the Bluetooth CRC sits inside
    // the first 78 bytes, so it survives either way. Writes into out, which
    // must hold output_length bytes; returns the length used.
    std::size_t fit_output(std::span<const std::uint8_t> report, std::uint8_t* out,
                           std::size_t capacity) const noexcept;

private:
    HidTransport(const HidDeviceInfo& info, HANDLE handle) noexcept;
    void cancel_pending_read() noexcept;
    bool write_locked(std::span<const std::uint8_t> report) noexcept;

    HidDeviceInfo info_;
    HANDLE handle_ = INVALID_HANDLE_VALUE;
    HANDLE read_event_ = nullptr;
    HANDLE write_event_ = nullptr;
    OVERLAPPED read_ov_{};
    OVERLAPPED write_ov_{};
    bool read_pending_ = false;
    std::vector<std::uint8_t> read_buffer_;
    std::vector<std::uint8_t> write_buffer_;
    SRWLOCK write_lock_ = SRWLOCK_INIT;
};

// Opens the first DualSense that can be opened, or returns nullptr.
std::unique_ptr<HidTransport> open_first_dualsense() noexcept;

}  // namespace ow2ds::win
