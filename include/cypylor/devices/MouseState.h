// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include <cstdint>
#include <string_view>

namespace cypylor {

/// Mouse buttons (same numbering as SDL3 SDL_BUTTON_*).
enum class MouseButton : std::uint8_t { Left = 1, Middle = 2, Right = 3, X1 = 4, X2 = 5 };
inline constexpr std::uint8_t kMaxMouseButtons = 8;

/// Mouse axes usable as Axis1D binding sources.
enum class MouseAxis : std::uint8_t {
    DeltaX = 0, ///< raw relative motion this frame (pixels, +x right)
    DeltaY,     ///< raw relative motion this frame (pixels, +y down, screen convention)
    WheelX,     ///< horizontal wheel ticks this frame
    WheelY,     ///< vertical wheel ticks this frame (+ away from the user)
    PositionX,  ///< absolute window position (pixels)
    PositionY,
    Count
};

/// Per-frame state of a mouse. Deltas and wheel accumulate every high-frequency event received
/// during the frame and are cleared at the beginning of InputSystem::update().
struct MouseState {
    float x = 0.0f;
    float y = 0.0f;
    float deltaX = 0.0f;
    float deltaY = 0.0f;
    float wheelX = 0.0f;
    float wheelY = 0.0f;
    std::uint8_t buttons = 0;      ///< bit (button-1) set while held
    std::uint8_t pressedEdges = 0; ///< bit set if pressed at least once during this frame
    std::uint8_t repressedEdges = 0; ///< bit set if pressed twice or more during this frame

    [[nodiscard]] constexpr bool isDown(MouseButton button) const noexcept {
        return (buttons >> (static_cast<std::uint8_t>(button) - 1u)) & 1u;
    }
    [[nodiscard]] constexpr bool isActive(MouseButton button) const noexcept {
        return ((buttons | pressedEdges) >> (static_cast<std::uint8_t>(button) - 1u)) & 1u;
    }
};

const char* mouseButtonName(MouseButton button) noexcept;
bool mouseButtonFromName(std::string_view name, MouseButton& out) noexcept;
const char* mouseAxisName(MouseAxis axis) noexcept;
bool mouseAxisFromName(std::string_view name, MouseAxis& out) noexcept;

} // namespace cypylor
