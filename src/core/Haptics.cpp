// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "cypylor/devices/Haptics.h"

#include <cyskalyr/core/Scalar.h>

namespace cypylor {

namespace {
std::uint8_t toByte(float unit) noexcept {
    if (!(unit > 0.0f)) {
        return 0;
    }
    if (unit >= 1.0f) {
        return 255;
    }
    return static_cast<std::uint8_t>(cyskalyr::roundToInt(unit * 255.0f));
}
std::uint8_t toHz(float hz) noexcept {
    if (!(hz > 0.0f)) {
        return 0;
    }
    if (hz >= 255.0f) {
        return 255;
    }
    return static_cast<std::uint8_t>(cyskalyr::roundToInt(hz));
}
} // namespace

void encodeDualSenseTriggerBlock(const AdaptiveTriggerEffect& effect,
                                 std::uint8_t (&out)[kDualSenseTriggerBlockSize]) noexcept {
    for (auto& b : out) {
        b = 0;
    }
    // Legacy DualSense trigger modes, as documented by SDL's testcontroller:
    //   0x05 off | 0x01 continuous resistance | 0x02 section resistance | 0x06 vibration.
    switch (effect.mode) {
    case AdaptiveTriggerMode::Off:
        out[0] = 0x05;
        break;
    case AdaptiveTriggerMode::Feedback:
        out[0] = 0x01;
        out[1] = toByte(effect.startPosition);
        out[2] = toByte(effect.strength);
        break;
    case AdaptiveTriggerMode::Weapon:
        out[0] = 0x02;
        out[1] = toByte(effect.startPosition);
        out[2] = toByte(effect.endPosition);
        out[3] = toByte(effect.strength);
        break;
    case AdaptiveTriggerMode::Vibration:
        out[0] = 0x06;
        out[1] = toHz(effect.frequencyHz);
        out[2] = toByte(effect.strength);
        out[3] = toByte(effect.startPosition);
        break;
    }
}

DualSenseEffectPacket encodeDualSenseTriggerEffects(const AdaptiveTriggerEffect& left,
                                                    const AdaptiveTriggerEffect& right) noexcept {
    DualSenseEffectPacket packet{};
    packet.bytes[0] = kDualSenseEnableRightTrigger | kDualSenseEnableLeftTrigger;
    std::uint8_t block[kDualSenseTriggerBlockSize];
    encodeDualSenseTriggerBlock(right, block);
    for (std::size_t i = 0; i < kDualSenseTriggerBlockSize; ++i) {
        packet.bytes[kDualSenseRightTriggerOffset + i] = block[i];
    }
    encodeDualSenseTriggerBlock(left, block);
    for (std::size_t i = 0; i < kDualSenseTriggerBlockSize; ++i) {
        packet.bytes[kDualSenseLeftTriggerOffset + i] = block[i];
    }
    return packet;
}

} // namespace cypylor
