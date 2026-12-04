// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include <cstdint>

#define CYPYLOR_VERSION_MAJOR 0
#define CYPYLOR_VERSION_MINOR 3
#define CYPYLOR_VERSION_PATCH 1

namespace cypylor {

struct Version {
    std::uint16_t major = 0;
    std::uint16_t minor = 0;
    std::uint16_t patch = 0;
};

inline constexpr Version kVersion{CYPYLOR_VERSION_MAJOR, CYPYLOR_VERSION_MINOR,
                                  CYPYLOR_VERSION_PATCH};

constexpr const char* versionString() noexcept { return "0.3.1"; }

/// Version of the binary formats written by the replay recorder and the binding codecs.
/// Replay 2: values in Cyngine's frame and units (cm, cm/s^2; CySkalyr's exact maths). Version 1
/// files (SDL / OpenXR axes, metres) are refused: there is no compatibility reader.
inline constexpr std::uint16_t kReplayFormatVersion = 2;
/// Bindings hold source references only (no coordinates, no units): unchanged.
inline constexpr std::uint16_t kBindingFormatVersion = 1;

} // namespace cypylor
