#pragma once

#include "ow2ds/command.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace ow2ds {

// One thing the pipe reports to the device: a command, or nullopt for "the
// client disconnected", which the device treats as `reset`.
using PipeEvent = std::optional<Command>;

// Holds pipe events until the worker takes them. Bounded, because a client
// that floods (or reconnects in a loop while the worker is gone) must not
// grow memory inside the game without limit. Not thread-safe; the owner
// serialises access.
class PipeEventQueue {
public:
    static constexpr std::size_t kDefaultCapacity = 1024;

    explicit PipeEventQueue(std::size_t capacity = kDefaultCapacity);

    // False when the queue is full and the command was dropped.
    bool push_command(const Command& command);
    // Never lost and never exceeds the capacity: repeated disconnects
    // collapse into one, and on a full queue the marker replaces the newest
    // command, whose triggers and light bar the reset would undo anyway.
    void push_client_gone();

    std::vector<PipeEvent> take();

private:
    std::size_t capacity_;
    std::vector<PipeEvent> events_;
};

}  // namespace ow2ds
