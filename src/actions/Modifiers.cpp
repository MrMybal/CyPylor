// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "cypylor/actions/Modifiers.h"

#include <bit>
#include <cstdint>

#include <cyskalyr/core/Math.h>
#include <cyskalyr/core/Scalar.h>

namespace cypylor {

namespace {

float axialDeadZone(float v, float lower, float upper) noexcept {
    const float a = cyskalyr::abs(v);
    if (a <= lower) {
        return 0.0f;
    }
    const float range = upper - lower;
    float scaled = range > 0.0f ? (a - lower) / range : 1.0f;
    if (scaled > 1.0f) {
        scaled = 1.0f;
    }
    return v < 0.0f ? -scaled : scaled;
}

float signedPow(float v, float exponent) noexcept {
    const float m = cyskalyr::pow(cyskalyr::abs(v), exponent);
    return v < 0.0f ? -m : m;
}

/// Bitwise equality: the memo key. Distinguishes -0 from +0, and a NaN matches only itself.
bool sameBits(float a, float b) noexcept {
    return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b);
}

/// signedPow through the memo of component `i` (exact: same bits as calling signedPow).
float memoSignedPow(ModifierState& state, bool memoValid, int i, float v, float exponent) noexcept {
    if (memoValid && sameBits(state.memoIn[i], v) && sameBits(state.memoParam[i], exponent)) {
        return state.memoOut[i];
    }
    const float r = signedPow(v, exponent);
    state.memoIn[i] = v;
    state.memoParam[i] = exponent;
    state.memoOut[i] = r;
    return r;
}

} // namespace

InputValue applyModifier(const Modifier& modifier, ModifierState& state, InputValue value,
                         float dt) noexcept {
    const int dims = valueDimensions(value.type);
    float* c[3] = {&value.x, &value.y, &value.z};

    switch (modifier.type) {
    case ModifierType::None:
        break;

    case ModifierType::DeadZone: {
        const float lower = modifier.params[0];
        const float upper = modifier.params[1] > lower ? modifier.params[1] : 1.0f;
        if (modifier.deadZoneType == DeadZoneType::Axial || dims == 1) {
            for (int i = 0; i < dims; ++i) {
                *c[i] = axialDeadZone(*c[i], lower, upper);
            }
            break;
        }
        const float mag = value.magnitude();
        if (mag <= lower) {
            value.x = value.y = value.z = 0.0f;
            break;
        }
        float newMag = mag;
        if (modifier.deadZoneType == DeadZoneType::Radial) {
            newMag = (mag - lower) / (upper - lower);
            if (newMag > 1.0f) {
                newMag = 1.0f;
            }
        } else if (newMag > upper) {
            newMag = upper;
        }
        const float k = newMag / mag;
        for (int i = 0; i < dims; ++i) {
            *c[i] *= k;
        }
        break;
    }

    case ModifierType::Negate:
        for (int i = 0; i < 3; ++i) {
            if (modifier.flags & (1u << i)) {
                *c[i] = -*c[i];
            }
        }
        break;

    case ModifierType::Swizzle: {
        const float x = value.x;
        const float y = value.y;
        const float z = value.z;
        switch (modifier.swizzle) {
        case SwizzleOrder::YXZ: value.x = y; value.y = x; value.z = z; break;
        case SwizzleOrder::ZYX: value.x = z; value.y = y; value.z = x; break;
        case SwizzleOrder::XZY: value.x = x; value.y = z; value.z = y; break;
        case SwizzleOrder::YZX: value.x = y; value.y = z; value.z = x; break;
        case SwizzleOrder::ZXY: value.x = z; value.y = x; value.z = y; break;
        }
        break;
    }

    case ModifierType::Scale:
        value.x *= modifier.params[0];
        value.y *= modifier.params[1];
        value.z *= modifier.params[2];
        break;

    case ModifierType::ResponseCurve: {
        // A held stick gives the same input frame after frame: pow is the cost (no exact shortcut
        // for exponents other than 1, 2 and 0.5), so its last result per component is reused.
        const bool memoValid = state.memo == ModifierType::ResponseCurve;
        value.x = memoSignedPow(state, memoValid, 0, value.x, modifier.params[0]);
        value.y = memoSignedPow(state, memoValid, 1, value.y, modifier.params[1]);
        value.z = memoSignedPow(state, memoValid, 2, value.z, modifier.params[2]);
        state.memo = ModifierType::ResponseCurve;
        break;
    }

    case ModifierType::Smooth: {
        if (!state.initialized) {
            state.s[0] = value.x;
            state.s[1] = value.y;
            state.s[2] = value.z;
            state.initialized = true;
        } else {
            const float tau = modifier.params[0];
            float alpha = 1.0f;
            if (tau > 0.0f && dt > 0.0f) {
                // dt and the time constant rarely change: exp is computed once per change.
                if (state.memo != ModifierType::Smooth || !sameBits(state.memoIn[0], dt) ||
                    !sameBits(state.memoParam[0], tau)) {
                    state.memoIn[0] = dt;
                    state.memoParam[0] = tau;
                    state.memoOut[0] = 1.0f - cyskalyr::exp(-dt / tau);
                    state.memo = ModifierType::Smooth;
                }
                alpha = state.memoOut[0];
            }
            for (int i = 0; i < 3; ++i) {
                state.s[i] += (*c[i] - state.s[i]) * alpha;
            }
        }
        value.x = state.s[0];
        value.y = state.s[1];
        value.z = state.s[2];
        break;
    }

    case ModifierType::ScaleByDeltaTime:
        value.x *= dt;
        value.y *= dt;
        value.z *= dt;
        break;

    case ModifierType::Clamp:
        // Requires min <= max (asserted in debug builds); a NaN component becomes min.
        for (int i = 0; i < 3; ++i) {
            *c[i] = cyskalyr::clamp(*c[i], modifier.params[0], modifier.params[1]);
        }
        break;
    }

    // Keep unused components at exactly zero so magnitudes and hashes stay well defined.
    if (dims < 3) {
        value.z = 0.0f;
    }
    if (dims < 2) {
        value.y = 0.0f;
    }
    return value;
}

const char* modifierTypeName(ModifierType type) noexcept {
    switch (type) {
    case ModifierType::None: return "None";
    case ModifierType::DeadZone: return "DeadZone";
    case ModifierType::Negate: return "Negate";
    case ModifierType::Swizzle: return "Swizzle";
    case ModifierType::Scale: return "Scale";
    case ModifierType::ResponseCurve: return "ResponseCurve";
    case ModifierType::Smooth: return "Smooth";
    case ModifierType::ScaleByDeltaTime: return "ScaleByDeltaTime";
    case ModifierType::Clamp: return "Clamp";
    }
    return "Unknown";
}

} // namespace cypylor
