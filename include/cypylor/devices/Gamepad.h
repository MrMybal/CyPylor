// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/core/Types.h"

#include <array>
#include <cstdint>
#include <string_view>

namespace cypylor {

/// Standardized gamepad buttons, positional (same order as SDL3 SDL_GamepadButton).
/// South = A on Xbox, Cross on PlayStation, B on Nintendo.
enum class GamepadButton : std::uint8_t {
    South = 0,
    East,
    West,
    North,
    Back,
    Guide,
    Start,
    LeftStick,
    RightStick,
    LeftShoulder,
    RightShoulder,
    DpadUp,
    DpadDown,
    DpadLeft,
    DpadRight,
    Misc1, ///< Xbox Series share, PS5 microphone, Switch Pro capture
    RightPaddle1,
    LeftPaddle1,
    RightPaddle2,
    LeftPaddle2,
    Touchpad, ///< PS4/PS5 touchpad click
    Misc2,
    Misc3,
    Misc4,
    Misc5,
    Misc6,
    Count
};
inline constexpr std::uint8_t kGamepadButtonCount = static_cast<std::uint8_t>(GamepadButton::Count);

/// Standardized gamepad axes. Sticks are in [-1, 1] with **+Y = up** (CyPylor convention,
/// backends flip SDL's +Y-down). Triggers are in [0, 1].
enum class GamepadAxis : std::uint8_t { LeftX = 0, LeftY, RightX, RightY, LeftTrigger, RightTrigger, Count };
inline constexpr std::uint8_t kGamepadAxisCount = static_cast<std::uint8_t>(GamepadAxis::Count);

enum class GamepadStick : std::uint8_t { Left = 0, Right = 1 };

enum class GamepadSensor : std::uint8_t {
    /// rad/s in Cyngine's frame (+X forward, +Y right, +Z up, left-handed rotation sense):
    /// +x roll with the right side rising, +y pitch nose down, +z yaw to the right.
    Gyro = 0,
    /// cm/s^2 in Cyngine's frame, gravity included (about +981 on z when held flat and still).
    Accelerometer = 1,
};

/// Controller family, used for prompts (button glyphs) and capability defaults.
enum class ControllerFamily : std::uint8_t {
    Unknown = 0,
    Xbox,
    PlayStation,
    Nintendo,
    Steam, ///< Steam Controller / Steam Deck
    Generic,
};

/// Hardware capability bits reported by backends in DeviceInfo::capabilities.
enum DeviceCapability : std::uint32_t {
    kCapRumble = 1u << 0,
    kCapTriggerRumble = 1u << 1, ///< Xbox One / Series "Impulse Triggers"
    kCapLed = 1u << 2,
    kCapGyro = 1u << 3,
    kCapAccelerometer = 1u << 4,
    kCapTouchpad = 1u << 5,
    kCapAdaptiveTriggers = 1u << 6, ///< DualSense
    kCapPlayerLed = 1u << 7,
};

inline constexpr std::uint8_t kMaxTouchpadFingers = 2;

struct TouchpadFinger {
    float x = 0.0f; ///< [0, 1] left to right
    float y = 0.0f; ///< [0, 1] top to bottom
    float pressure = 0.0f;
    bool down = false;
};

/// Standardized per-frame gamepad state.
struct GamepadState {
    std::array<float, kGamepadAxisCount> axes{};
    std::uint32_t buttons = 0;      ///< bit per GamepadButton while held
    std::uint32_t pressedEdges = 0; ///< bit set if pressed at least once during this frame
    cyskalyr::Vec3 gyro{};  ///< rad/s, see GamepadSensor::Gyro
    cyskalyr::Vec3 accel{}; ///< cm/s^2, see GamepadSensor::Accelerometer
    std::array<TouchpadFinger, kMaxTouchpadFingers> touchpad{};
    std::uint32_t repressedEdges = 0; ///< bit set if pressed twice or more during this frame

    [[nodiscard]] constexpr bool isDown(GamepadButton b) const noexcept {
        return (buttons >> static_cast<std::uint32_t>(b)) & 1u;
    }
    [[nodiscard]] constexpr bool isActive(GamepadButton b) const noexcept {
        return ((buttons | pressedEdges) >> static_cast<std::uint32_t>(b)) & 1u;
    }
    [[nodiscard]] constexpr float axis(GamepadAxis a) const noexcept {
        return axes[static_cast<std::size_t>(a)];
    }
};

const char* gamepadButtonName(GamepadButton button) noexcept;
bool gamepadButtonFromName(std::string_view name, GamepadButton& out) noexcept;
const char* gamepadAxisName(GamepadAxis axis) noexcept;
bool gamepadAxisFromName(std::string_view name, GamepadAxis& out) noexcept;
const char* controllerFamilyName(ControllerFamily family) noexcept;

} // namespace cypylor
