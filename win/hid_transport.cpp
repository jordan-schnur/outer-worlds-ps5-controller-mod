#include "hid_transport.h"

#include <setupapi.h>
#include <devpropdef.h>
// hidsdi.h needs windows.h first and pulls in hidpi.h and hidusage.h.
#include <hidsdi.h>

#include <algorithm>
#include <cstring>
#include <cwctype>
#include <optional>

namespace ow2ds::win {
namespace {

// HidP_GetCaps report sizes, report id included. These tell the two
// connections apart (as DualSense-Windows does).
constexpr USHORT kUsbInputLength = 64;
constexpr USHORT kBluetoothInputLength = 78;

// Over Bluetooth the pad sends short 0x01 reports until a feature report is
// read; 0x05 (calibration) is the one DualSense-Windows reads for this.
constexpr UCHAR kSwitchFeatureReport = 0x05;
constexpr USHORT kMinFeatureBuffer = 64;

// A Bluetooth write can take several milliseconds; one that takes this long
// means the link is gone.
constexpr DWORD kWriteTimeoutMs = 500;

struct Handle {
    HANDLE h = INVALID_HANDLE_VALUE;
    ~Handle() {
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
    HANDLE release() {
        HANDLE r = h;
        h = INVALID_HANDLE_VALUE;
        return r;
    }
};

struct DeviceInfoSet {
    HDEVINFO set;
    ~DeviceInfoSet() {
        if (set != INVALID_HANDLE_VALUE) SetupDiDestroyDeviceInfoList(set);
    }
};

// Switches a Bluetooth pad to full reports. Done on its own handle opened
// without FILE_FLAG_OVERLAPPED: hid.dll sends the feature request with no
// OVERLAPPED, which on an overlapped handle may return while the driver
// still owns the buffer. On a synchronous handle the call returns only once
// the request is complete, so freeing the buffer afterwards is safe. The
// cost is that a pad that never answers blocks the worker thread, never a
// game thread.
void request_full_reports(const HidDeviceInfo& info) {
    Handle sync{CreateFileW(info.path.c_str(), GENERIC_READ | GENERIC_WRITE,
                            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0,
                            nullptr)};
    if (sync.h == INVALID_HANDLE_VALUE) return;
    std::vector<std::uint8_t> feature(std::max(info.feature_length, kMinFeatureBuffer), 0);
    feature[0] = kSwitchFeatureReport;
    const ULONG length =
        info.feature_length != 0 ? info.feature_length : static_cast<ULONG>(feature.size());
    HidD_GetFeature(sync.h, feature.data(), length);
}

// DEVPKEY_Device_ContainerId, declared here so no GUID library is needed.
const DEVPROPKEY kContainerIdKey = {
    {0x8c7ed206, 0x3f8a, 0x4827, {0xb3, 0xab, 0xae, 0x9e, 0x1f, 0xae, 0xfc, 0x6c}}, 2};

GUID container_id(HDEVINFO set, SP_DEVINFO_DATA& device) {
    GUID id{};
    DEVPROPTYPE type = 0;
    if (!SetupDiGetDevicePropertyW(set, &device, &kContainerIdKey, &type,
                                   reinterpret_cast<PBYTE>(&id), sizeof(id), nullptr, 0) ||
        type != DEVPROP_TYPE_GUID) {
        return GUID{};
    }
    return id;
}

std::optional<HidDeviceInfo> probe(const std::wstring& path) {
    // Access 0 queries attributes without needing the device to be free.
    Handle dev{CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, 0, nullptr)};
    if (dev.h == INVALID_HANDLE_VALUE) return std::nullopt;

    HIDD_ATTRIBUTES attr{};
    attr.Size = sizeof(attr);
    if (!HidD_GetAttributes(dev.h, &attr)) return std::nullopt;
    if (attr.VendorID != kSonyVendorId) return std::nullopt;
    if (attr.ProductID != kDualSenseProductId && attr.ProductID != kDualSenseEdgeProductId) {
        return std::nullopt;
    }

    PHIDP_PREPARSED_DATA preparsed = nullptr;
    if (!HidD_GetPreparsedData(dev.h, &preparsed)) return std::nullopt;
    HIDP_CAPS caps{};
    const NTSTATUS status = HidP_GetCaps(preparsed, &caps);
    HidD_FreePreparsedData(preparsed);
    if (status != HIDP_STATUS_SUCCESS) return std::nullopt;

    HidDeviceInfo info;
    info.path = path;
    info.product_id = attr.ProductID;
    info.input_length = caps.InputReportByteLength;
    info.output_length = caps.OutputReportByteLength;
    info.feature_length = caps.FeatureReportByteLength;
    if (caps.InputReportByteLength == kUsbInputLength) {
        info.connection = Connection::Usb;
    } else if (caps.InputReportByteLength == kBluetoothInputLength) {
        info.connection = Connection::Bluetooth;
    } else {
        return std::nullopt;  // a collection that is not the gamepad
    }
    if (info.output_length == 0) return std::nullopt;
    return info;
}

std::vector<HidDeviceInfo> enumerate() {
    std::vector<HidDeviceInfo> found;
    GUID hid_guid{};
    HidD_GetHidGuid(&hid_guid);
    const DeviceInfoSet devices{SetupDiGetClassDevsW(&hid_guid, nullptr, nullptr,
                                                     DIGCF_PRESENT | DIGCF_DEVICEINTERFACE)};
    const HDEVINFO set = devices.set;
    if (set == INVALID_HANDLE_VALUE) return found;

    for (DWORD i = 0;; ++i) {
        SP_DEVICE_INTERFACE_DATA iface{};
        iface.cbSize = sizeof(iface);
        if (!SetupDiEnumDeviceInterfaces(set, nullptr, &hid_guid, i, &iface)) break;

        DWORD needed = 0;
        SetupDiGetDeviceInterfaceDetailW(set, &iface, nullptr, 0, &needed, nullptr);
        if (needed < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)) continue;
        std::vector<std::uint8_t> storage(needed);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(storage.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        SP_DEVINFO_DATA device{};
        device.cbSize = sizeof(device);
        if (!SetupDiGetDeviceInterfaceDetailW(set, &iface, detail, needed, nullptr, &device)) {
            continue;
        }
        std::wstring path(detail->DevicePath);
        // Skip opening every HID device in the system: both USB
        // ("vid_054c") and Bluetooth ("vid&0002054c") paths carry the id.
        std::wstring lower = path;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
        if (lower.find(L"054c") == std::wstring::npos) continue;
        if (auto info = probe(path)) {
            info->container_id = container_id(set, device);
            found.push_back(std::move(*info));
        }
    }
    return found;
}

}  // namespace

std::vector<HidDeviceInfo> enumerate_dualsenses() noexcept {
    try {
        return enumerate();
    } catch (...) {
        return {};
    }
}

std::unique_ptr<HidTransport> HidTransport::open(const HidDeviceInfo& info) noexcept {
    try {
        Handle dev{CreateFileW(info.path.c_str(), GENERIC_READ | GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                               FILE_FLAG_OVERLAPPED, nullptr)};
        if (dev.h == INVALID_HANDLE_VALUE) return nullptr;

        // Best effort: a failed feature read does not fail the open, since a
        // pad already in full mode still works.
        if (info.connection == Connection::Bluetooth) {
            try {
                request_full_reports(info);
            } catch (...) {
            }
        }

        std::unique_ptr<HidTransport> t(new HidTransport(info, dev.release()));
        if (t->read_event_ == nullptr || t->write_event_ == nullptr) return nullptr;
        return t;
    } catch (...) {
        return nullptr;
    }
}

HidTransport::HidTransport(const HidDeviceInfo& info, HANDLE handle) noexcept
    : info_(info), handle_(handle) {
    read_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    write_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    try {
        read_buffer_.resize(info_.input_length);
        write_buffer_.resize(info_.output_length);
    } catch (...) {
        // Leaves the buffers empty; read and write then report failure.
    }
}

HidTransport::~HidTransport() {
    cancel_pending_read();
    if (handle_ != INVALID_HANDLE_VALUE) CloseHandle(handle_);
    if (read_event_ != nullptr) CloseHandle(read_event_);
    if (write_event_ != nullptr) CloseHandle(write_event_);
}

void HidTransport::cancel_pending_read() noexcept {
    if (!read_pending_) return;
    CancelIoEx(handle_, &read_ov_);
    // The kernel still owns read_ov_ and read_buffer_ until the cancelled
    // read completes, so wait for it before anything is freed.
    DWORD ignored = 0;
    GetOverlappedResult(handle_, &read_ov_, &ignored, TRUE);
    read_pending_ = false;
}

ReadResult HidTransport::read(std::span<std::uint8_t> buffer, std::size_t& size,
                              int timeout_ms) noexcept {
    if (read_buffer_.empty()) return ReadResult::Failed;
    if (!read_pending_) {
        ResetEvent(read_event_);
        read_ov_ = OVERLAPPED{};
        read_ov_.hEvent = read_event_;
        if (!ReadFile(handle_, read_buffer_.data(), static_cast<DWORD>(read_buffer_.size()),
                      nullptr, &read_ov_) &&
            GetLastError() != ERROR_IO_PENDING) {
            return ReadResult::Failed;
        }
        read_pending_ = true;
    }

    // A timed-out read stays in flight and is picked up by the next call, so
    // no report is lost to the timeout.
    const DWORD wait = WaitForSingleObject(read_event_, timeout_ms < 0 ? 0 : static_cast<DWORD>(timeout_ms));
    if (wait == WAIT_TIMEOUT) return ReadResult::Timeout;
    if (wait != WAIT_OBJECT_0) {
        cancel_pending_read();
        return ReadResult::Failed;
    }
    read_pending_ = false;
    DWORD got = 0;
    if (!GetOverlappedResult(handle_, &read_ov_, &got, FALSE)) return ReadResult::Failed;
    size = std::min<std::size_t>(got, buffer.size());
    std::memcpy(buffer.data(), read_buffer_.data(), size);
    return ReadResult::Data;
}

std::size_t HidTransport::fit_output(std::span<const std::uint8_t> report, std::uint8_t* out,
                                     std::size_t capacity) const noexcept {
    const std::size_t length = std::min<std::size_t>(info_.output_length, capacity);
    const std::size_t copied = std::min(report.size(), length);
    std::memcpy(out, report.data(), copied);
    std::memset(out + copied, 0, length - copied);
    return length;
}

bool HidTransport::write(std::span<const std::uint8_t> report) noexcept {
    // A report longer than the driver's output length would lose its tail,
    // and with it the Bluetooth CRC.
    if (write_buffer_.empty() || report.empty() || report.size() > write_buffer_.size()) {
        return false;
    }
    AcquireSRWLockExclusive(&write_lock_);
    const bool ok = write_locked(report);
    ReleaseSRWLockExclusive(&write_lock_);
    return ok;
}

bool HidTransport::write_locked(std::span<const std::uint8_t> report) noexcept {
    const std::size_t length = fit_output(report, write_buffer_.data(), write_buffer_.size());

    ResetEvent(write_event_);
    write_ov_ = OVERLAPPED{};
    write_ov_.hEvent = write_event_;
    if (!WriteFile(handle_, write_buffer_.data(), static_cast<DWORD>(length), nullptr,
                   &write_ov_) &&
        GetLastError() != ERROR_IO_PENDING) {
        return false;
    }
    DWORD written = 0;
    if (WaitForSingleObject(write_event_, kWriteTimeoutMs) != WAIT_OBJECT_0) {
        CancelIoEx(handle_, &write_ov_);
        // As for reads: write_ov_ and write_buffer_ belong to the kernel
        // until the cancelled write completes.
        GetOverlappedResult(handle_, &write_ov_, &written, TRUE);
        return false;
    }
    if (!GetOverlappedResult(handle_, &write_ov_, &written, FALSE)) return false;
    return written == length;
}

std::unique_ptr<HidTransport> open_first_dualsense() noexcept {
    for (const HidDeviceInfo& info : enumerate_dualsenses()) {
        if (auto t = HidTransport::open(info)) return t;
    }
    return nullptr;
}

}  // namespace ow2ds::win
