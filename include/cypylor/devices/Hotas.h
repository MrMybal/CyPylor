// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include <array>
#include <cstdint>

namespace cypylor {

/// Raw joysticks: HOTAS (stick + throttle), pedals, wheels, arcade sticks...
inline constexpr std::uint8_t kMaxJoystickAxes = 16;
inline constexpr std::uint8_t kMaxJoystickButtons = 128;
inline constexpr std::uint8_t kMaxJoystickHats = 4;

/// POV hat direction bits (same values as SDL3 SDL_HAT_*).
enum HatDirection : std::uint8_t {
    kHatCentered = 0x00,
    kHatUp = 0x01,
    kHatRight = 0x02,
    kHatDown = 0x04,
    kHatLeft = 0x08,
};

enum class JoystickKind : std::uint8_t {
    Generic = 0,
    FlightStick,
    Throttle,
    Wheel,
    ArcadeStick,
    DancePad,
    Guitar,
    DrumKit,
    ArcadePad,
    Pedals,
};

struct JoystickState {
    std::array<float, kMaxJoystickAxes> axes{}; ///< [-1, 1] raw orientation of the device
    std::array<std::uint64_t, 2> buttons{};      ///< 128 button bits
    std::array<std::uint64_t, 2> pressedEdges{}; ///< pressed at least once this frame
    std::array<std::uint8_t, kMaxJoystickHats> hats{};
    std::array<std::uint8_t, kMaxJoystickHats> hatEdges{}; ///< directions pressed at least once this frame
    std::array<std::uint64_t, 2> repressedEdges{};         ///< pressed twice or more this frame
    std::array<std::uint8_t, kMaxJoystickHats> hatRepressedEdges{};

    [[nodiscard]] constexpr bool isDown(std::uint8_t button) const noexcept {
        return button < kMaxJoystickButtons && ((buttons[button >> 6] >> (button & 63u)) & 1u);
    }
    [[nodiscard]] constexpr bool isActive(std::uint8_t button) const noexcept {
        return button < kMaxJoystickButtons &&
               (((buttons[button >> 6] | pressedEdges[button >> 6]) >> (button & 63u)) & 1u);
    }
};

const char* joystickKindName(JoystickKind kind) noexcept;

} // namespace cypylor
