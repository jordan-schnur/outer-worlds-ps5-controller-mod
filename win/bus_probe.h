#pragma once

#include "ow2ds/config.h"

namespace ow2ds::win {

// [haptics] wwise_probe, called by the worker when a DualSense attaches; only
// the first call does anything, and a mingw build stops after logging the
// exports. On its own thread, waits for the game's Wwise sound engine,
// registers a metering callback on each candidate bus, logs which
// registered, and logs the buses' levels once a second (every 30 s after
// the first five minutes, to stay inside the log's size cap). It only
// measures; nothing it does reaches the controller or the game's sound.
//
// Started once and never stopped: the thread, the meters and the callback
// live as long as the pinned DLL. At process exit nothing is unregistered,
// since the loader lock is held and the engine may already be gone; the
// callback stays valid because the DLL is never unmapped.
void start_bus_probe(const Config& config) noexcept;

}  // namespace ow2ds::win
