// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/core/Types.h"

#include <cstdint>

namespace cypylor {

/// Value modifiers, applied in order to a binding value (binding-level) and then to the
/// accumulated action value (action-level). Plain POD: no virtual calls, no allocation.
enum class ModifierType : std::uint8_t {
    None = 0,
    DeadZone,         ///< params: lower, upper; deadZoneType
    Negate,           ///< flags: bit0 x, bit1 y, bit2 z
    Swizzle,          ///< swizzle order
    Scale,            ///< "Sensitivity": params x, y, z multipliers
    ResponseCurve,    ///< exponential curve: sign(v) * |v|^exponent per component (params x,y,z)
    Smooth,           ///< exponential smoothing, params[0] = time constant (seconds)
    ScaleByDeltaTime, ///< v *= dt (frame-rate independent mouse/keyboard rotations)
    Clamp,            ///< params: min, max (per component)
};

enum class DeadZoneType : std::uint8_t {
    Axial = 0,      ///< per component, rescaled to [0, 1] between lower and upper
    Radial,         ///< on the vector magnitude, rescaled (keeps direction)
    UnscaledRadial, ///< zero below lower, magnitude clamped to upper, no rescale
};

enum class SwizzleOrder : std::uint8_t { YXZ = 0, ZYX, XZY, YZX, ZXY };

struct Modifier {
    ModifierType type = ModifierType::None;
    DeadZoneType deadZoneType = DeadZoneType::Radial;
    SwizzleOrder swizzle = SwizzleOrder::YXZ;
    std::uint8_t flags = 0;
    float params[3] = {0.0f, 0.0f, 0.0f};

    static constexpr Modifier deadZone(float lower = 0.2f, float upper = 1.0f,
                                       DeadZoneType kind = DeadZoneType::Radial) noexcept {
        Modifier m;
        m.type = ModifierType::DeadZone;
        m.deadZoneType = kind;
        m.params[0] = lower;
        m.params[1] = upper;
        return m;
    }
    static constexpr Modifier negate(bool x = true, bool y = true, bool z = true) noexcept {
        Modifier m;
        m.type = ModifierType::Negate;
        m.flags = static_cast<std::uint8_t>((x ? 1 : 0) | (y ? 2 : 0) | (z ? 4 : 0));
        return m;
    }
    static constexpr Modifier swizzleAxes(SwizzleOrder order = SwizzleOrder::YXZ) noexcept {
        Modifier m;
        m.type = ModifierType::Swizzle;
        m.swizzle = order;
        return m;
    }
    static constexpr Modifier scale(float x, float y = 1.0f, float z = 1.0f) noexcept {
        Modifier m;
        m.type = ModifierType::Scale;
        m.params[0] = x;
        m.params[1] = y;
        m.params[2] = z;
        return m;
    }
    /// Alias of scale(): "Sensitivity" in UI terms.
    static constexpr Modifier sensitivity(float x, float y = 1.0f, float z = 1.0f) noexcept {
        return scale(x, y, z);
    }
    static constexpr Modifier responseCurve(float exponentX, float exponentY = 1.0f,
                                            float exponentZ = 1.0f) noexcept {
        Modifier m;
        m.type = ModifierType::ResponseCurve;
        m.params[0] = exponentX;
        m.params[1] = exponentY;
        m.params[2] = exponentZ;
        return m;
    }
    static constexpr Modifier smooth(float timeConstantSeconds = 0.05f) noexcept {
        Modifier m;
        m.type = ModifierType::Smooth;
        m.params[0] = timeConstantSeconds;
        return m;
    }
    static constexpr Modifier scaleByDeltaTime() noexcept {
        Modifier m;
        m.type = ModifierType::ScaleByDeltaTime;
        return m;
    }
    static constexpr Modifier clamp(float minValue, float maxValue) noexcept {
        Modifier m;
        m.type = ModifierType::Clamp;
        m.params[0] = minValue;
        m.params[1] = maxValue;
        return m;
    }
};

/// Per-instance runtime state: Smooth's filtered value, and a memo of the last elementary function
/// results. The memo is exact: a result is reused only when every input has the same bits, so it
/// is the value that computing again would give. ResponseCurve memoizes pow per component (input,
/// exponent -> result); Smooth memoizes its blend factor (dt, time constant -> 1 - exp(-dt / tau)).
struct ModifierState {
    float s[3] = {0.0f, 0.0f, 0.0f}; ///< Smooth: filtered value
    float memoIn[3] = {0.0f, 0.0f, 0.0f};
    float memoParam[3] = {0.0f, 0.0f, 0.0f};
    float memoOut[3] = {0.0f, 0.0f, 0.0f};
    bool initialized = false;                ///< Smooth: `s` holds a value
    ModifierType memo = ModifierType::None; ///< which modifier filled the memo (None: empty)
};

/// Applies one modifier. `value.type` is preserved.
InputValue applyModifier(const Modifier& modifier, ModifierState& state, InputValue value,
                         float dt) noexcept;

const char* modifierTypeName(ModifierType type) noexcept;

} // namespace cypylor
