// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "cypylor/actions/PromptResolver.h"
#include "cypylor/engine/InputSystem.h"

#include <cctype>
#include <cstdio>
#include <cstring>

namespace cypylor {

namespace {

struct ButtonLabels {
    const char* face[4]; // South, East, West, North
    const char* back;
    const char* guide;
    const char* start;
    const char* leftStick;
    const char* rightStick;
    const char* leftShoulder;
    const char* rightShoulder;
    const char* leftTrigger;
    const char* rightTrigger;
    const char* misc1;
    const char* prefix;
};

// clang-format off
constexpr ButtonLabels kXbox{{"A", "B", "X", "Y"}, "View", "Xbox", "Menu", "LS", "RS", "LB", "RB", "LT", "RT", "Share", "xbox"};
constexpr ButtonLabels kPlayStation{{"Cross", "Circle", "Square", "Triangle"}, "Create", "PS", "Options", "L3", "R3", "L1", "R1", "L2", "R2", "Mute", "ps"};
constexpr ButtonLabels kNintendo{{"B", "A", "Y", "X"}, "-", "Home", "+", "LS", "RS", "L", "R", "ZL", "ZR", "Capture", "switch"};
constexpr ButtonLabels kSteam{{"A", "B", "X", "Y"}, "View", "Steam", "Menu", "L3", "R3", "L1", "R1", "L2", "R2", "QAM", "steam"};
constexpr ButtonLabels kGeneric{{"South", "East", "West", "North"}, "Back", "Guide", "Start", "LS", "RS", "LB", "RB", "LT", "RT", "Misc", "gamepad"};
// clang-format on

const ButtonLabels& labelsFor(PromptFamily family) noexcept {
    switch (family) {
    case PromptFamily::Xbox: return kXbox;
    case PromptFamily::PlayStation: return kPlayStation;
    case PromptFamily::Nintendo: return kNintendo;
    case PromptFamily::Steam: return kSteam;
    default: return kGeneric;
    }
}

const char* gamepadButtonLabel(const ButtonLabels& l, GamepadButton b) noexcept {
    switch (b) {
    case GamepadButton::South: return l.face[0];
    case GamepadButton::East: return l.face[1];
    case GamepadButton::West: return l.face[2];
    case GamepadButton::North: return l.face[3];
    case GamepadButton::Back: return l.back;
    case GamepadButton::Guide: return l.guide;
    case GamepadButton::Start: return l.start;
    case GamepadButton::LeftStick: return l.leftStick;
    case GamepadButton::RightStick: return l.rightStick;
    case GamepadButton::LeftShoulder: return l.leftShoulder;
    case GamepadButton::RightShoulder: return l.rightShoulder;
    case GamepadButton::DpadUp: return "D-Pad Up";
    case GamepadButton::DpadDown: return "D-Pad Down";
    case GamepadButton::DpadLeft: return "D-Pad Left";
    case GamepadButton::DpadRight: return "D-Pad Right";
    case GamepadButton::Misc1: return l.misc1;
    case GamepadButton::RightPaddle1: return "P1";
    case GamepadButton::LeftPaddle1: return "P3";
    case GamepadButton::RightPaddle2: return "P2";
    case GamepadButton::LeftPaddle2: return "P4";
    case GamepadButton::Touchpad: return "Touchpad";
    default: return gamepadButtonName(b);
    }
}

const char* gamepadAxisLabel(const ButtonLabels& l, GamepadAxis a) noexcept {
    switch (a) {
    case GamepadAxis::LeftX: return "Left Stick X";
    case GamepadAxis::LeftY: return "Left Stick Y";
    case GamepadAxis::RightX: return "Right Stick X";
    case GamepadAxis::RightY: return "Right Stick Y";
    case GamepadAxis::LeftTrigger: return l.leftTrigger;
    case GamepadAxis::RightTrigger: return l.rightTrigger;
    default: return gamepadAxisName(a);
    }
}

const char* layoutKeyLabel(KeyCode key, KeyboardLayout layout) noexcept {
    if (layout == KeyboardLayout::Azerty) {
        switch (key) {
        case KeyCode::Q: return "A";
        case KeyCode::A: return "Q";
        case KeyCode::W: return "Z";
        case KeyCode::Z: return "W";
        case KeyCode::Semicolon: return "M";
        case KeyCode::M: return ",";
        default: break;
        }
    } else if (layout == KeyboardLayout::Qwertz) {
        switch (key) {
        case KeyCode::Y: return "Z";
        case KeyCode::Z: return "Y";
        default: break;
        }
    }
    return keyCodeName(key);
}

/// Bounded copy with intentional truncation (no printf: GCC's -Wformat-truncation).
template <std::size_t N>
void copyText(std::array<char, N>& dst, const char* src) noexcept {
    std::size_t i = 0;
    for (; src[i] != '\0' && i + 1 < N; ++i) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

/// Lowercase, spaces / punctuation -> '_'.
template <std::size_t N>
void makeIcon(std::array<char, N>& dst, const char* prefix, const char* body) noexcept {
    char raw[96];
    std::snprintf(raw, sizeof(raw), "%s_%s", prefix, body);
    std::size_t o = 0;
    for (std::size_t i = 0; raw[i] != '\0' && o + 1 < N; ++i) {
        const auto c = static_cast<unsigned char>(raw[i]);
        if (std::isalnum(c)) {
            dst[o++] = static_cast<char>(std::tolower(c));
        } else if (c == '+') {
            o += static_cast<std::size_t>(std::snprintf(dst.data() + o, N - o, "plus"));
        } else if (c == '-' && raw[i + 1] == '\0') {
            o += static_cast<std::size_t>(std::snprintf(dst.data() + o, N - o, "minus"));
        } else if (c == ',') {
            o += static_cast<std::size_t>(std::snprintf(dst.data() + o, N - o, "comma"));
        } else if (o > 0 && dst[o - 1] != '_') {
            dst[o++] = '_';
        }
        if (o >= N) {
            o = N - 1;
        }
    }
    dst[o] = '\0';
}

} // namespace

PromptFamily PromptResolver::familyFor(const DeviceInfo& info) noexcept {
    switch (info.kind) {
    case DeviceKind::Gamepad:
        switch (info.family) {
        case ControllerFamily::Xbox: return PromptFamily::Xbox;
        case ControllerFamily::PlayStation: return PromptFamily::PlayStation;
        case ControllerFamily::Nintendo: return PromptFamily::Nintendo;
        case ControllerFamily::Steam: return PromptFamily::Steam;
        default: return PromptFamily::GenericGamepad;
        }
    case DeviceKind::Joystick: return PromptFamily::Hotas;
    case DeviceKind::Touch: return PromptFamily::Touch;
    case DeviceKind::Xr: return PromptFamily::Xr;
    default: return PromptFamily::KeyboardMouse;
    }
}

bool PromptResolver::familyAccepts(PromptFamily family, InputSource source) noexcept {
    const DeviceKind kind = sourceDeviceKind(source);
    switch (family) {
    case PromptFamily::KeyboardMouse: return kind == DeviceKind::Keyboard || kind == DeviceKind::Mouse;
    case PromptFamily::Hotas: return kind == DeviceKind::Joystick;
    case PromptFamily::Touch: return kind == DeviceKind::Touch;
    case PromptFamily::Xr: return kind == DeviceKind::Xr;
    default: return kind == DeviceKind::Gamepad;
    }
}

PromptFamily PromptResolver::activeFamily(PlayerIndex player) const noexcept {
    const DeviceId id = system_->devices().lastActiveDevice(player);
    const DeviceSlot* slot = system_->devices().find(id);
    return slot ? familyFor(slot->info) : PromptFamily::KeyboardMouse;
}

InputPrompt PromptResolver::resolve(PlayerIndex player, ActionId action) const noexcept {
    InputPrompt p = resolve(player, action, activeFamily(player));
    if (p.valid) {
        return p;
    }
    InputSource sources[1];
    if (system_->findBindings(player, action, sources) > 0) {
        const DeviceKind kind = sourceDeviceKind(sources[0]);
        PromptFamily fallback = PromptFamily::KeyboardMouse;
        if (kind == DeviceKind::Gamepad) {
            fallback = PromptFamily::GenericGamepad;
        } else if (kind == DeviceKind::Joystick) {
            fallback = PromptFamily::Hotas;
        } else if (kind == DeviceKind::Touch) {
            fallback = PromptFamily::Touch;
        } else if (kind == DeviceKind::Xr) {
            fallback = PromptFamily::Xr;
        }
        return describe(sources[0], fallback);
    }
    return InputPrompt{};
}

InputPrompt PromptResolver::resolve(PlayerIndex player, ActionId action, PromptFamily family) const noexcept {
    InputSource sources[16];
    const std::size_t n = system_->findBindings(player, action, sources);
    for (std::size_t i = 0; i < n && i < 16; ++i) {
        if (familyAccepts(family, sources[i])) {
            return describe(sources[i], family);
        }
    }
    return InputPrompt{};
}

InputPrompt PromptResolver::describe(InputSource s, PromptFamily family) const noexcept {
    InputPrompt p;
    p.valid = s.valid();
    p.family = family;
    p.source = s;
    if (!p.valid) {
        return p;
    }
    const ButtonLabels& l = labelsFor(family);
    char buf[64];
    switch (s.kind) {
    case SourceKind::Key: {
        const char* label = layoutKeyLabel(static_cast<KeyCode>(s.code), layout_);
        copyText(p.label, label);
        std::snprintf(buf, sizeof(buf), "key_%s", label);
        makeIcon(p.iconId, "kbm", buf);
        break;
    }
    case SourceKind::MouseButton:
        std::snprintf(buf, sizeof(buf), "Mouse %s", mouseButtonName(static_cast<MouseButton>(s.code)));
        copyText(p.label, buf);
        makeIcon(p.iconId, "kbm", buf);
        break;
    case SourceKind::MouseAxis:
    case SourceKind::MouseDelta:
    case SourceKind::MouseWheel: {
        const bool wheel = s.kind == SourceKind::MouseWheel ||
                           (s.kind == SourceKind::MouseAxis && (s.code == static_cast<std::uint16_t>(MouseAxis::WheelX) ||
                                                                s.code == static_cast<std::uint16_t>(MouseAxis::WheelY)));
        copyText(p.label, wheel ? "Mouse Wheel" : "Mouse");
        makeIcon(p.iconId, "kbm", wheel ? "mouse_wheel" : "mouse_move");
        break;
    }
    case SourceKind::GamepadButton: {
        const char* label = gamepadButtonLabel(l, static_cast<GamepadButton>(s.code));
        copyText(p.label, label);
        makeIcon(p.iconId, l.prefix, label);
        break;
    }
    case SourceKind::GamepadAxis: {
        const char* label = gamepadAxisLabel(l, static_cast<GamepadAxis>(s.code));
        copyText(p.label, label);
        makeIcon(p.iconId, l.prefix, label);
        break;
    }
    case SourceKind::GamepadStick: {
        const char* label = s.code == 0 ? "Left Stick" : "Right Stick";
        copyText(p.label, label);
        makeIcon(p.iconId, l.prefix, label);
        break;
    }
    case SourceKind::GamepadSensor:
        copyText(p.label, "Motion");
        makeIcon(p.iconId, l.prefix, "motion");
        break;
    case SourceKind::GamepadTouchpad:
        copyText(p.label, "Touchpad");
        makeIcon(p.iconId, l.prefix, "touchpad");
        break;
    case SourceKind::JoystickAxis:
        std::snprintf(buf, sizeof(buf), "Axis %u", static_cast<unsigned>(s.code) + 1u);
        copyText(p.label, buf);
        makeIcon(p.iconId, "hotas", buf);
        break;
    case SourceKind::JoystickButton:
        std::snprintf(buf, sizeof(buf), "Button %u", static_cast<unsigned>(s.code) + 1u);
        copyText(p.label, buf);
        makeIcon(p.iconId, "hotas", buf);
        break;
    case SourceKind::JoystickHat: {
        const char* dir = (s.component & kHatUp)      ? "Up"
                          : (s.component & kHatDown)  ? "Down"
                          : (s.component & kHatLeft)  ? "Left"
                          : (s.component & kHatRight) ? "Right"
                                                      : "Center";
        std::snprintf(buf, sizeof(buf), "Hat %u %s", static_cast<unsigned>(s.code) + 1u, dir);
        copyText(p.label, buf);
        makeIcon(p.iconId, "hotas", buf);
        break;
    }
    case SourceKind::Gesture:
        copyText(p.label, gestureTypeName(static_cast<GestureType>(s.code)));
        makeIcon(p.iconId, "touch", gestureTypeName(static_cast<GestureType>(s.code)));
        break;
    case SourceKind::TouchPosition:
        copyText(p.label, "Touch");
        makeIcon(p.iconId, "touch", "point");
        break;
    case SourceKind::XrAxis:
        std::snprintf(buf, sizeof(buf), "%s %s", (s.code >> 8) == 0 ? "Left" : "Right",
                      xrAxisName(static_cast<XrAxis>(s.code & 0xFFu)));
        copyText(p.label, buf);
        makeIcon(p.iconId, "xr", buf);
        break;
    case SourceKind::XrButton:
        std::snprintf(buf, sizeof(buf), "%s %s", (s.code >> 8) == 0 ? "Left" : "Right",
                      xrButtonName(static_cast<XrButton>(s.code & 0xFFu)));
        copyText(p.label, buf);
        makeIcon(p.iconId, "xr", buf);
        break;
    case SourceKind::XrThumbstick:
        std::snprintf(buf, sizeof(buf), "%s Thumbstick", s.code == 0 ? "Left" : "Right");
        copyText(p.label, buf);
        makeIcon(p.iconId, "xr", buf);
        break;
    case SourceKind::XrPosePosition:
        copyText(p.label, "Controller");
        makeIcon(p.iconId, "xr", "pose");
        break;
    default:
        p.valid = false;
        break;
    }
    return p;
}

const char* promptFamilyName(PromptFamily family) noexcept {
    switch (family) {
    case PromptFamily::KeyboardMouse: return "KeyboardMouse";
    case PromptFamily::Xbox: return "Xbox";
    case PromptFamily::PlayStation: return "PlayStation";
    case PromptFamily::Nintendo: return "Nintendo";
    case PromptFamily::Steam: return "Steam";
    case PromptFamily::GenericGamepad: return "GenericGamepad";
    case PromptFamily::Hotas: return "Hotas";
    case PromptFamily::Touch: return "Touch";
    case PromptFamily::Xr: return "Xr";
    }
    return "Unknown";
}

} // namespace cypylor
