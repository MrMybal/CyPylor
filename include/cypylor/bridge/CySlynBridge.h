// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
//
// CyPylor::CySlynBridge - forwards CySlyn window input (keyboard, mouse, touch, focus) into an
// InputSystem. The API is expressed in the vocabulary both libraries share (USB HID scancodes,
// SDL-compatible mouse buttons, normalized touch), so it contains no CySlyn or SDL type:
// a CySlyn event loop maps each of its events to one call. Gamepads / HOTAS are NOT forwarded
// here: they come from CyPylor::Sdl3Devices in pollOnly mode, sharing CySlyn's SDL3.
#pragma once

#include "cypylor/core/Types.h"
#include "cypylor/devices/MouseState.h"
#include "cypylor/devices/Touch.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace cypylor {

class InputSystem;

namespace bridge {

struct CySlynBridgeConfig {
    bool ignoreKeyRepeat = true;       ///< OS auto-repeat never re-triggers actions
    bool releaseOnFocusLoss = true;    ///< focus loss releases every held key / button / touch
    bool ignoreInputWhileUnfocused = true;
    bool forwardTouch = true;
    bool forwardMousePosition = true;
    DeviceId keyboard = kBuiltinKeyboard;
    DeviceId mouse = kBuiltinMouse;
    DeviceId touch = kBuiltinTouch;
    bool stopRumbleOnFocusLoss = true; ///< focus loss stops the rumble of every device
};

enum class WindowInputType : std::uint8_t {
    Key = 0,
    MouseMotion,
    MouseButton,
    MouseWheel,
    Touch,
    FocusGained,
    FocusLost,
};

/// Plain, CySlyn-shaped window input event (one per OS event).
struct WindowInputEvent {
    WindowInputType type = WindowInputType::Key;
    bool down = false;
    bool repeat = false;
    std::uint8_t mouseButton = 0;   ///< SDL / CySlyn numbering (1 = left)
    std::uint16_t scancode = 0;     ///< USB HID usage page 0x07 == KeyCode
    TouchPhase touchPhase = TouchPhase::Down;
    std::uint64_t fingerId = 0;     ///< 64-bit OS finger id (SDL_FingerID)
    float x = 0.0f;                 ///< mouse: window pixels; touch: normalized [0, 1]
    float y = 0.0f;
    float dx = 0.0f;                ///< mouse relative motion / wheel delta
    float dy = 0.0f;
    float pressure = 1.0f;
};

class CySlynBridge {
public:
    struct Stats {
        std::uint32_t forwarded = 0;
        std::uint32_t ignoredRepeats = 0;
        std::uint32_t ignoredUnfocused = 0;
        std::uint32_t focusReleases = 0;
    };

    explicit CySlynBridge(InputSystem& system, const CySlynBridgeConfig& config = {}) noexcept;

    void onKey(std::uint16_t hidScancode, bool down, bool repeat = false) noexcept;
    void onMouseMotion(float x, float y, float dx, float dy) noexcept;
    void onMouseButton(std::uint8_t button, bool down) noexcept;
    void onMouseWheel(float x, float y) noexcept;
    void onTouch(TouchPhase phase, std::uint64_t fingerId, float x, float y, float pressure = 1.0f) noexcept;
    void onFocusChanged(bool focused) noexcept;

    void dispatch(const WindowInputEvent& event) noexcept;
    std::size_t dispatch(std::span<const WindowInputEvent> events) noexcept;

    [[nodiscard]] bool focused() const noexcept { return focused_; }
    [[nodiscard]] const Stats& stats() const noexcept { return stats_; }
    [[nodiscard]] const CySlynBridgeConfig& config() const noexcept { return config_; }

    /// Recommended CyPylor::Sdl3Devices settings when CySlyn owns the SDL3 event loop:
    /// Sdl3BackendConfig{.pollOnly = true, .updateJoysticks = false} if CySlyn pumps events
    /// before InputSystem::update(), `true` otherwise. Documented in docs/ConsumerHandoff.md.
    static constexpr bool kRecommendedSdl3PollOnly = true;

private:
    std::uint32_t touchSlot(std::uint64_t fingerId, bool create) noexcept;
    void releaseFinger(std::uint64_t fingerId) noexcept;

    InputSystem* system_;
    CySlynBridgeConfig config_;
    bool focused_ = true;
    Stats stats_{};
    std::array<std::uint64_t, kMaxTouches> fingerIds_{};
    std::array<bool, kMaxTouches> fingerUsed_{};
};

} // namespace bridge
} // namespace cypylor
