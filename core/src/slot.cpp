#include "ow2ds/slot.h"

namespace ow2ds {

std::uint32_t dualsense_slot(int configured_slot) {
    if (configured_slot < 0 || configured_slot >= static_cast<int>(kXInputUserCount)) return 0;
    return static_cast<std::uint32_t>(configured_slot);
}

SlotTarget map_user_index(std::uint32_t user_index, int configured_slot,
                          bool dualsense_connected) {
    if (user_index >= kXInputUserCount) return {SlotTarget::Kind::None, 0};
    if (!dualsense_connected) return {SlotTarget::Kind::System, user_index};
    const std::uint32_t ds = dualsense_slot(configured_slot);
    if (user_index == ds) return {SlotTarget::Kind::DualSense, 0};
    return {SlotTarget::Kind::System, user_index < ds ? user_index : user_index - 1};
}

std::optional<std::uint32_t> game_index_for_system(std::uint32_t system_index,
                                                   int configured_slot,
                                                   bool dualsense_connected) {
    if (system_index >= kXInputUserCount) return std::nullopt;
    if (!dualsense_connected) return system_index;
    const std::uint32_t ds = dualsense_slot(configured_slot);
    const std::uint32_t game = system_index < ds ? system_index : system_index + 1;
    if (game >= kXInputUserCount) return std::nullopt;
    return game;
}

}  // namespace ow2ds
