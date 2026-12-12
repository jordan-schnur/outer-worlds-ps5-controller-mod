#include "ow2ds/pipe_events.h"

#include <utility>

namespace ow2ds {

PipeEventQueue::PipeEventQueue(std::size_t capacity) : capacity_(capacity == 0 ? 1 : capacity) {}

bool PipeEventQueue::push_command(const Command& command) {
    if (events_.size() >= capacity_) return false;
    events_.emplace_back(command);
    return true;
}

void PipeEventQueue::push_client_gone() {
    if (!events_.empty() && !events_.back().has_value()) return;
    if (events_.size() >= capacity_) {
        events_.back() = std::nullopt;
        return;
    }
    events_.emplace_back(std::nullopt);
}

std::vector<PipeEvent> PipeEventQueue::take() {
    std::vector<PipeEvent> out;
    out.swap(events_);
    return out;
}

}  // namespace ow2ds
