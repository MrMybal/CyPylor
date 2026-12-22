// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "cypylor/devices/DeviceBackend.h"
#include "cypylor/devices/Gamepad.h"
#include "cypylor/devices/Hotas.h"
#include "cypylor/devices/KeyCode.h"
#include "cypylor/devices/MouseState.h"
#include "cypylor/devices/XrInputSource.h"

#include <cstring>

namespace cypylor {

namespace {

struct KeyName {
    KeyCode key;
    const char* name;
};

// clang-format off
constexpr KeyName kKeyNames[] = {
    {KeyCode::A, "A"}, {KeyCode::B, "B"}, {KeyCode::C, "C"}, {KeyCode::D, "D"}, {KeyCode::E, "E"},
    {KeyCode::F, "F"}, {KeyCode::G, "G"}, {KeyCode::H, "H"}, {KeyCode::I, "I"}, {KeyCode::J, "J"},
    {KeyCode::K, "K"}, {KeyCode::L, "L"}, {KeyCode::M, "M"}, {KeyCode::N, "N"}, {KeyCode::O, "O"},
    {KeyCode::P, "P"}, {KeyCode::Q, "Q"}, {KeyCode::R, "R"}, {KeyCode::S, "S"}, {KeyCode::T, "T"},
    {KeyCode::U, "U"}, {KeyCode::V, "V"}, {KeyCode::W, "W"}, {KeyCode::X, "X"}, {KeyCode::Y, "Y"},
    {KeyCode::Z, "Z"},
    {KeyCode::Num1, "1"}, {KeyCode::Num2, "2"}, {KeyCode::Num3, "3"}, {KeyCode::Num4, "4"},
    {KeyCode::Num5, "5"}, {KeyCode::Num6, "6"}, {KeyCode::Num7, "7"}, {KeyCode::Num8, "8"},
    {KeyCode::Num9, "9"}, {KeyCode::Num0, "0"},
    {KeyCode::Return, "Return"}, {KeyCode::Escape, "Escape"}, {KeyCode::Backspace, "Backspace"},
    {KeyCode::Tab, "Tab"}, {KeyCode::Space, "Space"}, {KeyCode::Minus, "Minus"},
    {KeyCode::Equals, "Equals"}, {KeyCode::LeftBracket, "LeftBracket"},
    {KeyCode::RightBracket, "RightBracket"}, {KeyCode::Backslash, "Backslash"},
    {KeyCode::NonUsHash, "NonUsHash"}, {KeyCode::Semicolon, "Semicolon"},
    {KeyCode::Apostrophe, "Apostrophe"}, {KeyCode::Grave, "Grave"}, {KeyCode::Comma, "Comma"},
    {KeyCode::Period, "Period"}, {KeyCode::Slash, "Slash"}, {KeyCode::CapsLock, "CapsLock"},
    {KeyCode::F1, "F1"}, {KeyCode::F2, "F2"}, {KeyCode::F3, "F3"}, {KeyCode::F4, "F4"},
    {KeyCode::F5, "F5"}, {KeyCode::F6, "F6"}, {KeyCode::F7, "F7"}, {KeyCode::F8, "F8"},
    {KeyCode::F9, "F9"}, {KeyCode::F10, "F10"}, {KeyCode::F11, "F11"}, {KeyCode::F12, "F12"},
    {KeyCode::PrintScreen, "PrintScreen"}, {KeyCode::ScrollLock, "ScrollLock"},
    {KeyCode::Pause, "Pause"}, {KeyCode::Insert, "Insert"}, {KeyCode::Home, "Home"},
    {KeyCode::PageUp, "PageUp"}, {KeyCode::Delete, "Delete"}, {KeyCode::End, "End"},
    {KeyCode::PageDown, "PageDown"}, {KeyCode::Right, "Right"}, {KeyCode::Left, "Left"},
    {KeyCode::Down, "Down"}, {KeyCode::Up, "Up"}, {KeyCode::NumLockClear, "NumLock"},
    {KeyCode::KpDivide, "KpDivide"}, {KeyCode::KpMultiply, "KpMultiply"},
    {KeyCode::KpMinus, "KpMinus"}, {KeyCode::KpPlus, "KpPlus"}, {KeyCode::KpEnter, "KpEnter"},
    {KeyCode::Kp1, "Kp1"}, {KeyCode::Kp2, "Kp2"}, {KeyCode::Kp3, "Kp3"}, {KeyCode::Kp4, "Kp4"},
    {KeyCode::Kp5, "Kp5"}, {KeyCode::Kp6, "Kp6"}, {KeyCode::Kp7, "Kp7"}, {KeyCode::Kp8, "Kp8"},
    {KeyCode::Kp9, "Kp9"}, {KeyCode::Kp0, "Kp0"}, {KeyCode::KpPeriod, "KpPeriod"},
    {KeyCode::NonUsBackslash, "NonUsBackslash"}, {KeyCode::Application, "Application"},
    {KeyCode::Power, "Power"}, {KeyCode::KpEquals, "KpEquals"},
    {KeyCode::F13, "F13"}, {KeyCode::F14, "F14"}, {KeyCode::F15, "F15"}, {KeyCode::F16, "F16"},
    {KeyCode::F17, "F17"}, {KeyCode::F18, "F18"}, {KeyCode::F19, "F19"}, {KeyCode::F20, "F20"},
    {KeyCode::F21, "F21"}, {KeyCode::F22, "F22"}, {KeyCode::F23, "F23"}, {KeyCode::F24, "F24"},
    {KeyCode::Execute, "Execute"}, {KeyCode::Help, "Help"}, {KeyCode::Menu, "Menu"},
    {KeyCode::Select, "Select"}, {KeyCode::Stop, "Stop"}, {KeyCode::Again, "Again"},
    {KeyCode::Undo, "Undo"}, {KeyCode::Cut, "Cut"}, {KeyCode::Copy, "Copy"},
    {KeyCode::Paste, "Paste"}, {KeyCode::Find, "Find"}, {KeyCode::Mute, "Mute"},
    {KeyCode::VolumeUp, "VolumeUp"}, {KeyCode::VolumeDown, "VolumeDown"},
    {KeyCode::KpComma, "KpComma"}, {KeyCode::KpEqualsAs400, "KpEqualsAs400"},
    {KeyCode::International1, "International1"}, {KeyCode::International2, "International2"},
    {KeyCode::International3, "International3"}, {KeyCode::International4, "International4"},
    {KeyCode::International5, "International5"}, {KeyCode::International6, "International6"},
    {KeyCode::International7, "International7"}, {KeyCode::International8, "International8"},
    {KeyCode::International9, "International9"},
    {KeyCode::Lang1, "Lang1"}, {KeyCode::Lang2, "Lang2"}, {KeyCode::Lang3, "Lang3"},
    {KeyCode::Lang4, "Lang4"}, {KeyCode::Lang5, "Lang5"}, {KeyCode::Lang6, "Lang6"},
    {KeyCode::Lang7, "Lang7"}, {KeyCode::Lang8, "Lang8"}, {KeyCode::Lang9, "Lang9"},
    {KeyCode::LeftCtrl, "LeftCtrl"}, {KeyCode::LeftShift, "LeftShift"},
    {KeyCode::LeftAlt, "LeftAlt"}, {KeyCode::LeftGui, "LeftGui"},
    {KeyCode::RightCtrl, "RightCtrl"}, {KeyCode::RightShift, "RightShift"},
    {KeyCode::RightAlt, "RightAlt"}, {KeyCode::RightGui, "RightGui"},
    {KeyCode::Sleep, "Sleep"}, {KeyCode::Wake, "Wake"},
    {KeyCode::MediaPlay, "MediaPlay"}, {KeyCode::MediaPause, "MediaPause"},
    {KeyCode::MediaRecord, "MediaRecord"}, {KeyCode::MediaFastForward, "MediaFastForward"},
    {KeyCode::MediaRewind, "MediaRewind"}, {KeyCode::MediaNextTrack, "MediaNextTrack"},
    {KeyCode::MediaPreviousTrack, "MediaPreviousTrack"}, {KeyCode::MediaStop, "MediaStop"},
    {KeyCode::MediaEject, "MediaEject"}, {KeyCode::MediaPlayPause, "MediaPlayPause"},
    {KeyCode::MediaSelect, "MediaSelect"},
    {KeyCode::AcSearch, "AcSearch"}, {KeyCode::AcHome, "AcHome"}, {KeyCode::AcBack, "AcBack"},
    {KeyCode::AcForward, "AcForward"}, {KeyCode::AcStop, "AcStop"},
    {KeyCode::AcRefresh, "AcRefresh"}, {KeyCode::AcBookmarks, "AcBookmarks"},
};

constexpr const char* kGamepadButtonNames[kGamepadButtonCount] = {
    "South", "East", "West", "North", "Back", "Guide", "Start", "LeftStick", "RightStick",
    "LeftShoulder", "RightShoulder", "DpadUp", "DpadDown", "DpadLeft", "DpadRight", "Misc1",
    "RightPaddle1", "LeftPaddle1", "RightPaddle2", "LeftPaddle2", "Touchpad", "Misc2", "Misc3",
    "Misc4", "Misc5", "Misc6",
};
constexpr const char* kGamepadAxisNames[kGamepadAxisCount] = {
    "LeftX", "LeftY", "RightX", "RightY", "LeftTrigger", "RightTrigger",
};
constexpr const char* kMouseAxisNames[] = {"DeltaX", "DeltaY", "WheelX", "WheelY", "PositionX", "PositionY"};
constexpr const char* kMouseButtonNames[kMaxMouseButtons + 1] = {"", "Left", "Middle", "Right", "X1", "X2", "6", "7", "8"};
constexpr const char* kXrAxisNames[kXrAxisCount] = {"Trigger", "Squeeze", "ThumbstickX", "ThumbstickY", "TrackpadX", "TrackpadY"};
constexpr const char* kXrButtonNames[kXrButtonCount] = {"Primary", "Secondary", "Menu", "System", "ThumbstickClick", "TrackpadClick", "TriggerTouch", "ThumbstickTouch"};
// clang-format on

bool equals(std::string_view a, const char* b) noexcept { return a == std::string_view(b); }

} // namespace

const char* keyCodeName(KeyCode key) noexcept {
    for (const auto& entry : kKeyNames) {
        if (entry.key == key) {
            return entry.name;
        }
    }
    return "Unknown";
}

KeyCode keyCodeFromName(std::string_view name) noexcept {
    for (const auto& entry : kKeyNames) {
        if (equals(name, entry.name)) {
            return entry.key;
        }
    }
    return KeyCode::Unknown;
}

const char* mouseButtonName(MouseButton button) noexcept {
    const auto i = static_cast<std::uint8_t>(button);
    return (i >= 1 && i <= kMaxMouseButtons) ? kMouseButtonNames[i] : "Unknown";
}

bool mouseButtonFromName(std::string_view name, MouseButton& out) noexcept {
    for (std::uint8_t i = 1; i <= kMaxMouseButtons; ++i) {
        if (equals(name, kMouseButtonNames[i])) {
            out = static_cast<MouseButton>(i);
            return true;
        }
    }
    return false;
}

const char* mouseAxisName(MouseAxis axis) noexcept {
    const auto i = static_cast<std::uint8_t>(axis);
    return i < static_cast<std::uint8_t>(MouseAxis::Count) ? kMouseAxisNames[i] : "Unknown";
}

bool mouseAxisFromName(std::string_view name, MouseAxis& out) noexcept {
    for (std::uint8_t i = 0; i < static_cast<std::uint8_t>(MouseAxis::Count); ++i) {
        if (equals(name, kMouseAxisNames[i])) {
            out = static_cast<MouseAxis>(i);
            return true;
        }
    }
    return false;
}

const char* gamepadButtonName(GamepadButton button) noexcept {
    const auto i = static_cast<std::uint8_t>(button);
    return i < kGamepadButtonCount ? kGamepadButtonNames[i] : "Unknown";
}

bool gamepadButtonFromName(std::string_view name, GamepadButton& out) noexcept {
    for (std::uint8_t i = 0; i < kGamepadButtonCount; ++i) {
        if (equals(name, kGamepadButtonNames[i])) {
            out = static_cast<GamepadButton>(i);
            return true;
        }
    }
    return false;
}

const char* gamepadAxisName(GamepadAxis axis) noexcept {
    const auto i = static_cast<std::uint8_t>(axis);
    return i < kGamepadAxisCount ? kGamepadAxisNames[i] : "Unknown";
}

bool gamepadAxisFromName(std::string_view name, GamepadAxis& out) noexcept {
    for (std::uint8_t i = 0; i < kGamepadAxisCount; ++i) {
        if (equals(name, kGamepadAxisNames[i])) {
            out = static_cast<GamepadAxis>(i);
            return true;
        }
    }
    return false;
}

const char* controllerFamilyName(ControllerFamily family) noexcept {
    switch (family) {
    case ControllerFamily::Unknown: return "Unknown";
    case ControllerFamily::Xbox: return "Xbox";
    case ControllerFamily::PlayStation: return "PlayStation";
    case ControllerFamily::Nintendo: return "Nintendo";
    case ControllerFamily::Steam: return "Steam";
    case ControllerFamily::Generic: return "Generic";
    }
    return "Unknown";
}

const char* joystickKindName(JoystickKind kind) noexcept {
    switch (kind) {
    case JoystickKind::Generic: return "Generic";
    case JoystickKind::FlightStick: return "FlightStick";
    case JoystickKind::Throttle: return "Throttle";
    case JoystickKind::Wheel: return "Wheel";
    case JoystickKind::ArcadeStick: return "ArcadeStick";
    case JoystickKind::DancePad: return "DancePad";
    case JoystickKind::Guitar: return "Guitar";
    case JoystickKind::DrumKit: return "DrumKit";
    case JoystickKind::ArcadePad: return "ArcadePad";
    case JoystickKind::Pedals: return "Pedals";
    }
    return "Generic";
}

const char* xrAxisName(XrAxis axis) noexcept {
    const auto i = static_cast<std::uint8_t>(axis);
    return i < kXrAxisCount ? kXrAxisNames[i] : "Unknown";
}

const char* xrButtonName(XrButton button) noexcept {
    const auto i = static_cast<std::uint8_t>(button);
    return i < kXrButtonCount ? kXrButtonNames[i] : "Unknown";
}

void unpackDeviceSummary(const RawInputEvent& event, DeviceInfo& out) noexcept {
    out.id = event.device;
    out.kind = static_cast<DeviceKind>(event.code);
    out.family = static_cast<ControllerFamily>(event.aux & 0xFFu);
    out.joystickKind = static_cast<JoystickKind>((event.aux >> 8) & 0xFFu);
    out.numAxes = static_cast<std::uint8_t>((event.aux >> 16) & 0xFFu);
    out.numButtons = static_cast<std::uint8_t>((event.aux >> 24) & 0xFFu);
}

} // namespace cypylor
