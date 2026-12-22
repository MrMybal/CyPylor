// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/core/Types.h"
#include "cypylor/devices/DeviceBackend.h"
#include "cypylor/devices/Gamepad.h"
#include "cypylor/devices/Hotas.h"
#include "cypylor/devices/KeyCode.h"
#include "cypylor/devices/MouseState.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace cypylor {

struct KeyboardState {
    std::array<std::uint64_t, kKeyCodeCount / 64> down{};
    std::array<std::uint64_t, kKeyCodeCount / 64> pressedEdges{};
    std::array<std::uint64_t, kKeyCodeCount / 64> repressedEdges{}; ///< pressed twice or more this frame

    [[nodiscard]] constexpr bool isDown(KeyCode key) const noexcept {
        const auto k = static_cast<std::uint16_t>(key);
        return k < kKeyCodeCount && ((down[k >> 6] >> (k & 63u)) & 1u);
    }
    [[nodiscard]] constexpr bool isActive(KeyCode key) const noexcept {
        const auto k = static_cast<std::uint16_t>(key);
        return k < kKeyCodeCount && (((down[k >> 6] | pressedEdges[k >> 6]) >> (k & 63u)) & 1u);
    }
};

/// How newly connected devices are given to players.
enum class AutoAssignPolicy : std::uint8_t {
    /// Keyboard, mouse, touch, XR and joysticks (HOTAS) -> player 0; each gamepad -> the lowest
    /// player that has no gamepad yet (first pad shares player 0 with the keyboard).
    GamepadPerPlayer = 0,
    /// Every device -> player 0.
    SharedPlayer0,
    /// Nothing is assigned automatically except built-in injection devices (player 0).
    Manual,
};

struct DeviceSlot {
    DeviceInfo info{};
    bool used = false;
    bool connected = false;
    PlayerIndex player = kInvalidPlayer;
    std::uint64_t lastActiveTick = 0;
    std::uint64_t activitySequence = 0; ///< monotonic, larger = more recent activity
    KeyboardState keyboard{};
    MouseState mouse{};
    GamepadState gamepad{};
    JoystickState joystick{};
};

/// Fixed-capacity device table: hot-plug, player assignment and "last active device" tracking.
/// Capacity is reserved at construction; no allocation afterwards.
class DeviceManager {
public:
    explicit DeviceManager(std::uint16_t capacity = 32);

    void setPolicy(AutoAssignPolicy policy) noexcept { policy_ = policy; }
    [[nodiscard]] AutoAssignPolicy policy() const noexcept { return policy_; }

    /// Registers (or refreshes) a device. Not yet connected until markConnected().
    DeviceSlot* acquire(const DeviceInfo& info) noexcept;
    void markConnected(DeviceSlot& slot) noexcept;
    void release(DeviceId id) noexcept;

    [[nodiscard]] DeviceSlot* find(DeviceId id) noexcept;
    [[nodiscard]] const DeviceSlot* find(DeviceId id) const noexcept;

    void assign(DeviceId id, PlayerIndex player) noexcept;
    [[nodiscard]] PlayerIndex playerOf(DeviceId id) const noexcept;
    [[nodiscard]] PlayerIndex chooseAutoPlayer(const DeviceInfo& info) const noexcept;

    void markActive(DeviceSlot& slot, std::uint64_t tick) noexcept;
    /// Most recently active connected device of a player (kInvalidDevice if none).
    [[nodiscard]] DeviceId lastActiveDevice(PlayerIndex player) const noexcept;
    /// Most recently active device of a player restricted to a kind.
    [[nodiscard]] DeviceId lastActiveDevice(PlayerIndex player, DeviceKind kind) const noexcept;

    /// Clears per-frame edges and relative deltas of every device.
    void beginFrame() noexcept;

    [[nodiscard]] std::span<DeviceSlot> slots() noexcept { return slots_; }
    [[nodiscard]] std::span<const DeviceSlot> slots() const noexcept { return slots_; }
    [[nodiscard]] std::uint32_t connectedCount() const noexcept;
    [[nodiscard]] std::uint32_t connectedCount(DeviceKind kind) const noexcept;
    [[nodiscard]] std::uint16_t capacity() const noexcept {
        return static_cast<std::uint16_t>(slots_.size());
    }

private:
    std::vector<DeviceSlot> slots_;
    AutoAssignPolicy policy_ = AutoAssignPolicy::GamepadPerPlayer;
    std::uint64_t activityCounter_ = 0;
};

} // namespace cypylor
