#pragma once

#include "haptics.h"

#include "ow2ds/bus_drive.h"

#include <functional>
#include <memory>
#include <string>

namespace ow2ds::win {

struct CaptureStream;

// Captures the game's sound on its own thread (with its own COM apartment),
// turns it into haptic frames and pushes them into HapticsShared::ring.
//
// `source` Process tries WASAPI process loopback of this process first and
// falls back to loopback of the default render endpoint; Endpoint goes
// straight to the endpoint. The thread reports what started (or why nothing
// did) through `report`, called from the capture thread. When nothing
// starts, capture_running stays false and the haptics carry rumble only.
class AudioCapture {
public:
    using Reporter = std::function<void(const std::string&)>;

    static std::unique_ptr<AudioCapture> start(HapticsShared& shared, HapticsSource source,
                                               Reporter report);
    ~AudioCapture();

    AudioCapture(const AudioCapture&) = delete;
    AudioCapture& operator=(const AudioCapture&) = delete;

private:
    AudioCapture(HapticsShared& shared, HapticsSource source, Reporter report);
    static DWORD WINAPI thread_main(void* self);
    void run();
    void capture(CaptureStream& s, const char* name, bool verbose);
    // [haptics] drive = buses: the bus share gain on one block of output.
    void apply_drive(BusShareGain& gain, bool& was_live, std::span<StereoFrame> out);

    HapticsShared& shared_;
    HapticsSource source_;
    Reporter report_;
    HANDLE stop_ = nullptr;
    HANDLE thread_ = nullptr;
};

}  // namespace ow2ds::win
