// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/core/Types.h"
#include "cypylor/devices/Gamepad.h"
#include "cypylor/devices/Hotas.h"
#include "cypylor/devices/KeyCode.h"
#include "cypylor/devices/MouseState.h"
#include "cypylor/devices/Touch.h"
#include "cypylor/devices/XrInputSource.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace cypylor {

/// What a binding reads. Device-agnostic: the InputSystem resolves it against every device
/// assigned to the player that owns the mapping context.
enum class SourceKind : std::uint8_t {
    None = 0,
    Key,               ///< code = KeyCode                                     (Bool)
    MouseButton,       ///< code = MouseButton                                 (Bool)
    MouseAxis,         ///< code = MouseAxis                                   (Axis1D)
    MouseDelta,        ///< raw relative motion (pixels, +y down)              (Axis2D)
    MouseWheel,        ///< wheel x, y                                         (Axis2D)
    GamepadButton,     ///< code = GamepadButton                               (Bool)
    GamepadAxis,       ///< code = GamepadAxis, component = AxisHalf           (Axis1D)
    GamepadStick,      ///< code = GamepadStick                                (Axis2D)
    GamepadSensor,     ///< code = GamepadSensor (gyro rad/s, accel cm/s^2)    (Axis3D)
    GamepadTouchpad,   ///< code = finger, value = position while down         (Axis2D)
    JoystickAxis,      ///< code = axis index, component = AxisHalf            (Axis1D)
    JoystickButton,    ///< code = button index                                (Bool)
    JoystickHat,       ///< code = hat index, component = HatDirection mask    (Bool)
    Gesture,           ///< code = GestureType (see below for value shape)
    TouchPosition,     ///< primary touch position (normalized)                (Axis2D)
    XrAxis,            ///< code = hand << 8 | XrAxis                          (Axis1D)
    XrThumbstick,      ///< code = hand                                        (Axis2D)
    XrButton,          ///< code = hand << 8 | XrButton                        (Bool)
    XrPosePosition,    ///< code = hand << 8 | XrPoseKind                      (Axis3D)
    Count
};

/// Half-axis selection for GamepadAxis / JoystickAxis sources.
enum class AxisHalf : std::uint8_t { Full = 0, Positive = 1, Negative = 2 };

/// 4-byte, trivially copyable source descriptor.
struct InputSource {
    SourceKind kind = SourceKind::None;
    std::uint8_t component = 0;
    std::uint16_t code = 0;

    friend constexpr bool operator==(const InputSource&, const InputSource&) noexcept = default;

    [[nodiscard]] constexpr bool valid() const noexcept { return kind != SourceKind::None; }
    [[nodiscard]] constexpr std::uint32_t packed() const noexcept {
        return static_cast<std::uint32_t>(kind) | (static_cast<std::uint32_t>(component) << 8) |
               (static_cast<std::uint32_t>(code) << 16);
    }

    static constexpr InputSource key(KeyCode k) noexcept {
        return {SourceKind::Key, 0, static_cast<std::uint16_t>(k)};
    }
    static constexpr InputSource mouseButton(MouseButton b) noexcept {
        return {SourceKind::MouseButton, 0, static_cast<std::uint16_t>(b)};
    }
    static constexpr InputSource mouseAxis(MouseAxis a) noexcept {
        return {SourceKind::MouseAxis, 0, static_cast<std::uint16_t>(a)};
    }
    static constexpr InputSource mouseDelta() noexcept { return {SourceKind::MouseDelta, 0, 0}; }
    static constexpr InputSource mouseWheel() noexcept { return {SourceKind::MouseWheel, 0, 0}; }
    static constexpr InputSource gamepadButton(GamepadButton b) noexcept {
        return {SourceKind::GamepadButton, 0, static_cast<std::uint16_t>(b)};
    }
    static constexpr InputSource gamepadAxis(GamepadAxis a, AxisHalf half = AxisHalf::Full) noexcept {
        return {SourceKind::GamepadAxis, static_cast<std::uint8_t>(half), static_cast<std::uint16_t>(a)};
    }
    static constexpr InputSource gamepadStick(GamepadStick s) noexcept {
        return {SourceKind::GamepadStick, 0, static_cast<std::uint16_t>(s)};
    }
    static constexpr InputSource gamepadGyro() noexcept {
        return {SourceKind::GamepadSensor, 0, static_cast<std::uint16_t>(GamepadSensor::Gyro)};
    }
    static constexpr InputSource gamepadAccelerometer() noexcept {
        return {SourceKind::GamepadSensor, 0, static_cast<std::uint16_t>(GamepadSensor::Accelerometer)};
    }
    static constexpr InputSource gamepadTouchpad(std::uint8_t finger = 0) noexcept {
        return {SourceKind::GamepadTouchpad, 0, finger};
    }
    static constexpr InputSource joystickAxis(std::uint8_t axis, AxisHalf half = AxisHalf::Full) noexcept {
        return {SourceKind::JoystickAxis, static_cast<std::uint8_t>(half), axis};
    }
    static constexpr InputSource joystickButton(std::uint8_t button) noexcept {
        return {SourceKind::JoystickButton, 0, button};
    }
    static constexpr InputSource joystickHat(std::uint8_t hat, std::uint8_t directionMask) noexcept {
        return {SourceKind::JoystickHat, directionMask, hat};
    }
    /// Tap / DoubleTap / LongPress: Bool pulse. Swipe: Axis2D unit direction. Drag: Axis2D
    /// delta. Pinch: Axis1D (scale - 1). Rotate: Axis1D radians.
    static constexpr InputSource gesture(GestureType g) noexcept {
        return {SourceKind::Gesture, 0, static_cast<std::uint16_t>(g)};
    }
    static constexpr InputSource touchPosition() noexcept { return {SourceKind::TouchPosition, 0, 0}; }
    static constexpr InputSource xrAxis(XrHand hand, XrAxis axis) noexcept {
        return {SourceKind::XrAxis, 0,
                static_cast<std::uint16_t>((static_cast<unsigned>(hand) << 8) | static_cast<unsigned>(axis))};
    }
    static constexpr InputSource xrThumbstick(XrHand hand) noexcept {
        return {SourceKind::XrThumbstick, 0, static_cast<std::uint16_t>(hand)};
    }
    static constexpr InputSource xrButton(XrHand hand, XrButton button) noexcept {
        return {SourceKind::XrButton, 0,
                static_cast<std::uint16_t>((static_cast<unsigned>(hand) << 8) | static_cast<unsigned>(button))};
    }
    static constexpr InputSource xrPosition(XrHand hand, XrPoseKind pose = XrPoseKind::Aim) noexcept {
        return {SourceKind::XrPosePosition, 0,
                static_cast<std::uint16_t>((static_cast<unsigned>(hand) << 8) | static_cast<unsigned>(pose))};
    }
};

/// Natural value type produced by a source.
ValueType naturalValueType(InputSource source) noexcept;
/// Device kind a source reads from.
DeviceKind sourceDeviceKind(InputSource source) noexcept;

/// Stable text form: "Key:Space" ("Key:#300" for a key without a name; the number is accepted for
/// every key), "Mouse:Left", "MouseAxis:DeltaX", "MouseDelta", "MouseWheel",
/// "Gamepad:South", "GamepadAxis:LeftX[+|-]", "GamepadStick:Left", "GamepadSensor:Gyro",
/// "GamepadTouchpad:0", "JoyAxis:3[+|-]", "JoyButton:17", "JoyHat:0:Up+Right", "Gesture:Pinch",
/// "TouchPosition", "XrAxis:Right:Trigger", "XrStick:Left", "XrButton:Right:Primary",
/// "XrPose:Left:Aim". Returns the number of characters written (0 on failure, always
/// NUL-terminated when out is not empty).
std::size_t formatInputSource(InputSource source, std::span<char> out) noexcept;
bool parseInputSource(std::string_view text, InputSource& out) noexcept;

} // namespace cypylor
