// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include <cmath>
#include <cstdint>

namespace cypylor {

// ---------------------------------------------------------------------------
// Players
// ---------------------------------------------------------------------------
using PlayerIndex = std::uint8_t;
inline constexpr PlayerIndex kMaxPlayers = 8; ///< Players 0..7
inline constexpr PlayerIndex kInvalidPlayer = 0xFF;

constexpr bool isValidPlayer(PlayerIndex player) noexcept { return player < kMaxPlayers; }

// ---------------------------------------------------------------------------
// Small math types (plain aggregates, no SIMD to keep results bit-exact everywhere)
// ---------------------------------------------------------------------------
struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
    friend constexpr bool operator==(const Vec2&, const Vec2&) noexcept = default;
};

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    friend constexpr bool operator==(const Vec3&, const Vec3&) noexcept = default;
};

struct Quat {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;
    friend constexpr bool operator==(const Quat&, const Quat&) noexcept = default;
};

// ---------------------------------------------------------------------------
// Devices
// ---------------------------------------------------------------------------
/// Device identifier: high 8 bits = backend slot (0 = built-in injection devices),
/// low 24 bits = backend-local device number.
struct DeviceId {
    std::uint32_t value = 0;

    [[nodiscard]] constexpr bool valid() const noexcept { return value != 0; }
    friend constexpr bool operator==(DeviceId, DeviceId) noexcept = default;
};

inline constexpr DeviceId kInvalidDevice{0};

constexpr DeviceId makeDeviceId(std::uint8_t backendSlot, std::uint32_t localId) noexcept {
    return DeviceId{(static_cast<std::uint32_t>(backendSlot) << 24) | (localId & 0x00FFFFFFu)};
}
constexpr std::uint8_t deviceBackendSlot(DeviceId id) noexcept {
    return static_cast<std::uint8_t>(id.value >> 24);
}

/// Built-in devices created by InputSystem for direct `push*()` injection (CySlyn, tests, tools).
inline constexpr DeviceId kBuiltinKeyboard = makeDeviceId(0, 1);
inline constexpr DeviceId kBuiltinMouse = makeDeviceId(0, 2);
inline constexpr DeviceId kBuiltinTouch = makeDeviceId(0, 3);
inline constexpr DeviceId kBuiltinXr = makeDeviceId(0, 4);

enum class DeviceKind : std::uint8_t {
    Unknown = 0,
    Keyboard,
    Mouse,
    Gamepad,
    Joystick, ///< HOTAS, flight sticks, throttles, pedals, wheels, arcade sticks
    Touch,
    Xr,
    Count
};

constexpr std::uint32_t deviceKindBit(DeviceKind kind) noexcept {
    return 1u << static_cast<std::uint32_t>(kind);
}
inline constexpr std::uint32_t kAllDeviceKinds = 0xFFFFFFFFu;

// ---------------------------------------------------------------------------
// Input values
// ---------------------------------------------------------------------------
enum class ValueType : std::uint8_t { Bool = 0, Axis1D, Axis2D, Axis3D };

constexpr int valueDimensions(ValueType type) noexcept {
    switch (type) {
    case ValueType::Bool:
    case ValueType::Axis1D:
        return 1;
    case ValueType::Axis2D:
        return 2;
    case ValueType::Axis3D:
        return 3;
    }
    return 1;
}

/// Value of an action or of a raw source: Bool / Axis1D use `x`, Axis2D `x,y`, Axis3D `x,y,z`.
struct InputValue {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    ValueType type = ValueType::Bool;

    static constexpr InputValue fromBool(bool value) noexcept {
        return InputValue{value ? 1.0f : 0.0f, 0.0f, 0.0f, ValueType::Bool};
    }
    static constexpr InputValue fromAxis1D(float value) noexcept {
        return InputValue{value, 0.0f, 0.0f, ValueType::Axis1D};
    }
    static constexpr InputValue fromAxis2D(float vx, float vy) noexcept {
        return InputValue{vx, vy, 0.0f, ValueType::Axis2D};
    }
    static constexpr InputValue fromAxis3D(float vx, float vy, float vz) noexcept {
        return InputValue{vx, vy, vz, ValueType::Axis3D};
    }
    static constexpr InputValue zero(ValueType valueType) noexcept {
        return InputValue{0.0f, 0.0f, 0.0f, valueType};
    }

    [[nodiscard]] constexpr float magnitudeSquared() const noexcept {
        switch (type) {
        case ValueType::Bool:
        case ValueType::Axis1D:
            return x * x;
        case ValueType::Axis2D:
            return x * x + y * y;
        case ValueType::Axis3D:
            return x * x + y * y + z * z;
        }
        return 0.0f;
    }
    [[nodiscard]] float magnitude() const noexcept { return std::sqrt(magnitudeSquared()); }
    [[nodiscard]] constexpr bool asBool() const noexcept { return magnitudeSquared() > 0.0f; }
    [[nodiscard]] constexpr float asAxis1D() const noexcept { return x; }
    [[nodiscard]] constexpr Vec2 asAxis2D() const noexcept { return Vec2{x, y}; }
    [[nodiscard]] constexpr Vec3 asAxis3D() const noexcept { return Vec3{x, y, z}; }

    friend constexpr bool operator==(const InputValue&, const InputValue&) noexcept = default;
};

} // namespace cypylor
