// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include <cstdint>
#include <string_view>

namespace cypylor {

/// Physical key positions = USB HID Usage Page 0x07 (Keyboard/Keypad).
/// Values are identical to SDL3 `SDL_Scancode` and to CySlyn scancodes, so a bridge is a
/// plain cast. Positional: `KeyCode::W` is the key at the QWERTY "W" position on any layout.
enum class KeyCode : std::uint16_t {
    Unknown = 0,

    A = 4, B = 5, C = 6, D = 7, E = 8, F = 9, G = 10, H = 11, I = 12, J = 13, K = 14, L = 15,
    M = 16, N = 17, O = 18, P = 19, Q = 20, R = 21, S = 22, T = 23, U = 24, V = 25, W = 26,
    X = 27, Y = 28, Z = 29,

    Num1 = 30, Num2 = 31, Num3 = 32, Num4 = 33, Num5 = 34,
    Num6 = 35, Num7 = 36, Num8 = 37, Num9 = 38, Num0 = 39,

    Return = 40,
    Escape = 41,
    Backspace = 42,
    Tab = 43,
    Space = 44,
    Minus = 45,
    Equals = 46,
    LeftBracket = 47,
    RightBracket = 48,
    Backslash = 49,
    NonUsHash = 50,
    Semicolon = 51,
    Apostrophe = 52,
    Grave = 53,
    Comma = 54,
    Period = 55,
    Slash = 56,
    CapsLock = 57,

    F1 = 58, F2 = 59, F3 = 60, F4 = 61, F5 = 62, F6 = 63,
    F7 = 64, F8 = 65, F9 = 66, F10 = 67, F11 = 68, F12 = 69,

    PrintScreen = 70,
    ScrollLock = 71,
    Pause = 72,
    Insert = 73,
    Home = 74,
    PageUp = 75,
    Delete = 76,
    End = 77,
    PageDown = 78,
    Right = 79,
    Left = 80,
    Down = 81,
    Up = 82,

    NumLockClear = 83,
    KpDivide = 84,
    KpMultiply = 85,
    KpMinus = 86,
    KpPlus = 87,
    KpEnter = 88,
    Kp1 = 89, Kp2 = 90, Kp3 = 91, Kp4 = 92, Kp5 = 93,
    Kp6 = 94, Kp7 = 95, Kp8 = 96, Kp9 = 97, Kp0 = 98,
    KpPeriod = 99,

    NonUsBackslash = 100,
    Application = 101,
    Power = 102,
    KpEquals = 103,
    F13 = 104, F14 = 105, F15 = 106, F16 = 107, F17 = 108, F18 = 109,
    F19 = 110, F20 = 111, F21 = 112, F22 = 113, F23 = 114, F24 = 115,

    Execute = 116, Help = 117, Menu = 118, Select = 119, Stop = 120, Again = 121, Undo = 122,
    Cut = 123, Copy = 124, Paste = 125, Find = 126,
    Mute = 127, VolumeUp = 128, VolumeDown = 129,

    KpComma = 133, ///< Brazilian (ABNT2) keypad "."
    KpEqualsAs400 = 134,
    International1 = 135, ///< Brazilian "/ ?", Japanese "\ _" (Ro)
    International2 = 136, ///< Japanese Katakana / Hiragana
    International3 = 137, ///< Japanese Yen
    International4 = 138, ///< Japanese Henkan
    International5 = 139, ///< Japanese Muhenkan
    International6 = 140, International7 = 141, International8 = 142, International9 = 143,
    Lang1 = 144, ///< Korean Hangul / English
    Lang2 = 145, ///< Korean Hanja
    Lang3 = 146, Lang4 = 147, Lang5 = 148, Lang6 = 149, Lang7 = 150, Lang8 = 151, Lang9 = 152,

    LeftCtrl = 224,
    LeftShift = 225,
    LeftAlt = 226,
    LeftGui = 227,
    RightCtrl = 228,
    RightShift = 229,
    RightAlt = 230,
    RightGui = 231,

    // Consumer keys (HID page 0x0C), at the values SDL3 gives them.
    Sleep = 258, Wake = 259,
    MediaPlay = 262, MediaPause = 263, MediaRecord = 264, MediaFastForward = 265,
    MediaRewind = 266, MediaNextTrack = 267, MediaPreviousTrack = 268, MediaStop = 269,
    MediaEject = 270, MediaPlayPause = 271, MediaSelect = 272,
    AcSearch = 280, AcHome = 281, AcBack = 282, AcForward = 283, AcStop = 284, AcRefresh = 285,
    AcBookmarks = 286,
};

/// Same bound as `SDL_SCANCODE_COUNT`: every valid KeyCode is < kKeyCodeCount.
inline constexpr std::uint16_t kKeyCodeCount = 512;

/// Stable, layout-independent name ("Space", "W", "LeftShift", "F12"...). "Unknown" if unnamed:
/// `formatInputSource` then writes the number ("Key:#300").
const char* keyCodeName(KeyCode key) noexcept;

/// Reverse lookup of keyCodeName (case sensitive). Returns KeyCode::Unknown when not found.
KeyCode keyCodeFromName(std::string_view name) noexcept;

constexpr bool isModifierKey(KeyCode key) noexcept {
    const auto v = static_cast<std::uint16_t>(key);
    return v >= 224 && v <= 231;
}

} // namespace cypylor
