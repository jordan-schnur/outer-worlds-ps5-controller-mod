#pragma once

#include <cstdint>
#include <optional>

namespace ow2ds {

inline constexpr std::uint32_t kXInputUserCount = 4;

// Where one game-side XInput user index goes.
struct SlotTarget {
    enum class Kind : std::uint8_t { DualSense, System, None };
    Kind kind = Kind::None;
    std::uint32_t system_index = 0;  // meaningful only for System

    bool operator==(const SlotTarget&) const = default;
};

// The index the DualSense takes. Config::slot is -1 for auto; auto means 0
// because an Unreal single-player game listens only to the first pad. An
// out-of-range value counts as auto.
std::uint32_t dualsense_slot(int configured_slot);

// While the DualSense is connected it takes its slot and the system pads fill
// the other indices in order, so system pad 0 lands on the first free index
// and the last system pad that no longer fits is hidden. While it is not
// connected every index goes straight to the system.
SlotTarget map_user_index(std::uint32_t user_index, int configured_slot,
                          bool dualsense_connected);

// The inverse for a system pad: the game-side index it appears at, or nullopt
// when it is hidden. Used to rewrite indices the system DLL reports back.
std::optional<std::uint32_t> game_index_for_system(std::uint32_t system_index,
                                                   int configured_slot,
                                                   bool dualsense_connected);

}  // namespace ow2ds
