// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace cypylor {

/// Dual-motor rumble. Intensities in [0, 1]. durationMs = 0 stops the rumble.
struct RumbleRequest {
    float lowFrequency = 0.0f;
    float highFrequency = 0.0f;
    std::uint32_t durationMs = 0;
};

/// Xbox One / Series "Impulse Triggers" (trigger motors). Intensities in [0, 1].
struct TriggerRumbleRequest {
    float left = 0.0f;
    float right = 0.0f;
    std::uint32_t durationMs = 0;
};

struct LedColor {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    friend constexpr bool operator==(const LedColor&, const LedColor&) noexcept = default;
};

/// DualSense adaptive trigger effect (resistance / weapon / vibration).
enum class AdaptiveTriggerMode : std::uint8_t {
    Off = 0,    ///< free trigger
    Feedback,   ///< continuous resistance from `startPosition` to the end of travel
    Weapon,     ///< resistance section between `startPosition` and `endPosition` (gun "click")
    Vibration,  ///< vibration from `startPosition` with `frequencyHz` and `strength`
};

struct AdaptiveTriggerEffect {
    AdaptiveTriggerMode mode = AdaptiveTriggerMode::Off;
    float startPosition = 0.0f; ///< [0, 1] trigger travel
    float endPosition = 1.0f;   ///< [0, 1] trigger travel (Weapon only)
    float strength = 0.0f;      ///< [0, 1]
    float frequencyHz = 0.0f;   ///< [0, 255] (Vibration only)

    static constexpr AdaptiveTriggerEffect off() noexcept { return {}; }
    static constexpr AdaptiveTriggerEffect feedback(float start, float force) noexcept {
        return {AdaptiveTriggerMode::Feedback, start, 1.0f, force, 0.0f};
    }
    static constexpr AdaptiveTriggerEffect weapon(float start, float end, float force) noexcept {
        return {AdaptiveTriggerMode::Weapon, start, end, force, 0.0f};
    }
    static constexpr AdaptiveTriggerEffect vibration(float start, float hz, float force) noexcept {
        return {AdaptiveTriggerMode::Vibration, start, 1.0f, force, hz};
    }
};

/// Raw DualSense output-report effect block accepted by `SDL_SendJoystickEffect()` (47 bytes,
/// layout of SDL's `DS5EffectsState_t`). Encoding lives in Core so it is unit-testable headless.
inline constexpr std::size_t kDualSenseEffectsSize = 47;
inline constexpr std::size_t kDualSenseTriggerBlockSize = 11;
inline constexpr std::size_t kDualSenseRightTriggerOffset = 10;
inline constexpr std::size_t kDualSenseLeftTriggerOffset = 21;
inline constexpr std::uint8_t kDualSenseEnableRightTrigger = 0x04;
inline constexpr std::uint8_t kDualSenseEnableLeftTrigger = 0x08;

struct DualSenseEffectPacket {
    std::array<std::uint8_t, kDualSenseEffectsSize> bytes{};
};

/// Encodes one trigger into the 11-byte DualSense trigger block.
void encodeDualSenseTriggerBlock(const AdaptiveTriggerEffect& effect,
                                 std::uint8_t (&out)[kDualSenseTriggerBlockSize]) noexcept;

/// Builds the full effect packet updating both triggers (enable bits 0x04 | 0x08).
DualSenseEffectPacket encodeDualSenseTriggerEffects(const AdaptiveTriggerEffect& left,
                                                    const AdaptiveTriggerEffect& right) noexcept;

} // namespace cypylor
