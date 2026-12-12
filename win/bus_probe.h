#pragma once

#include "ow2ds/bus_drive.h"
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
//
// It also feeds [haptics] drive = buses: with that set it runs even with
// wwise_probe off (registering only the drive's buses and the master, and
// logging no level lines).
void start_bus_probe(const Config& config) noexcept;

// The latest levels of the drive's buses, for the capture thread. False when
// drive = buses is not set up (not started, or drive = mix). A probe that
// turned itself off leaves the frame counts still, which BusShareGain takes
// as a lost feed. Lock-free; never blocks.
bool read_bus_drive(BusShareReading& out) noexcept;

// Seconds since the master bus last called back, or -1 before it has.
double bus_level_age() noexcept;

// The UI bus's latest peak and frame count, and the master's frame count,
// for the UI ticks. False unless drive = buses with ui_ticks.
bool read_ui_bus(float& peak, std::uint32_t& ui_frames, std::uint32_t& master_frames) noexcept;

}  // namespace ow2ds::win
