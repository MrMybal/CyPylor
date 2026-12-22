// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "cypylor/actions/InputSource.h"

#include <charconv>
#include <cstdio>
#include <cstring>

namespace cypylor {

ValueType naturalValueType(InputSource source) noexcept {
    switch (source.kind) {
    case SourceKind::Key:
    case SourceKind::MouseButton:
    case SourceKind::GamepadButton:
    case SourceKind::JoystickButton:
    case SourceKind::JoystickHat:
    case SourceKind::XrButton:
        return ValueType::Bool;
    case SourceKind::MouseAxis:
    case SourceKind::GamepadAxis:
    case SourceKind::JoystickAxis:
    case SourceKind::XrAxis:
        return ValueType::Axis1D;
    case SourceKind::MouseDelta:
    case SourceKind::MouseWheel:
    case SourceKind::GamepadStick:
    case SourceKind::GamepadTouchpad:
    case SourceKind::TouchPosition:
    case SourceKind::XrThumbstick:
        return ValueType::Axis2D;
    case SourceKind::GamepadSensor:
    case SourceKind::XrPosePosition:
        return ValueType::Axis3D;
    case SourceKind::Gesture:
        switch (static_cast<GestureType>(source.code)) {
        case GestureType::Swipe:
        case GestureType::Drag:
            return ValueType::Axis2D;
        case GestureType::Pinch:
        case GestureType::Rotate:
            return ValueType::Axis1D;
        default:
            return ValueType::Bool;
        }
    case SourceKind::None:
    case SourceKind::Count:
        break;
    }
    return ValueType::Bool;
}

DeviceKind sourceDeviceKind(InputSource source) noexcept {
    switch (source.kind) {
    case SourceKind::Key:
        return DeviceKind::Keyboard;
    case SourceKind::MouseButton:
    case SourceKind::MouseAxis:
    case SourceKind::MouseDelta:
    case SourceKind::MouseWheel:
        return DeviceKind::Mouse;
    case SourceKind::GamepadButton:
    case SourceKind::GamepadAxis:
    case SourceKind::GamepadStick:
    case SourceKind::GamepadSensor:
    case SourceKind::GamepadTouchpad:
        return DeviceKind::Gamepad;
    case SourceKind::JoystickAxis:
    case SourceKind::JoystickButton:
    case SourceKind::JoystickHat:
        return DeviceKind::Joystick;
    case SourceKind::Gesture:
    case SourceKind::TouchPosition:
        return DeviceKind::Touch;
    case SourceKind::XrAxis:
    case SourceKind::XrThumbstick:
    case SourceKind::XrButton:
    case SourceKind::XrPosePosition:
        return DeviceKind::Xr;
    case SourceKind::None:
    case SourceKind::Count:
        break;
    }
    return DeviceKind::Unknown;
}

namespace {

const char* gestureNames[] = {"None", "Tap", "DoubleTap", "LongPress", "Swipe", "Drag", "Pinch", "Rotate"};

const char* halfSuffix(std::uint8_t half) noexcept {
    switch (static_cast<AxisHalf>(half)) {
    case AxisHalf::Positive: return "+";
    case AxisHalf::Negative: return "-";
    default: return "";
    }
}

const char* handName(unsigned hand) noexcept { return hand == 0 ? "Left" : "Right"; }

void hatText(std::uint8_t mask, char* out, std::size_t size) noexcept {
    out[0] = '\0';
    const struct {
        std::uint8_t bit;
        const char* name;
    } dirs[] = {{kHatUp, "Up"}, {kHatRight, "Right"}, {kHatDown, "Down"}, {kHatLeft, "Left"}};
    bool first = true;
    for (const auto& d : dirs) {
        if (mask & d.bit) {
            std::snprintf(out + std::strlen(out), size - std::strlen(out), "%s%s", first ? "" : "+", d.name);
            first = false;
        }
    }
    if (first) {
        std::snprintf(out, size, "Centered");
    }
}

bool parseUInt(std::string_view text, unsigned& out) noexcept {
    if (text.empty()) {
        return false;
    }
    const auto res = std::from_chars(text.data(), text.data() + text.size(), out);
    return res.ec == std::errc{} && res.ptr == text.data() + text.size();
}

bool splitHalf(std::string_view& name, std::uint8_t& half) noexcept {
    half = static_cast<std::uint8_t>(AxisHalf::Full);
    if (!name.empty() && (name.back() == '+' || name.back() == '-')) {
        half = static_cast<std::uint8_t>(name.back() == '+' ? AxisHalf::Positive : AxisHalf::Negative);
        name.remove_suffix(1);
    }
    return true;
}

bool parseHand(std::string_view text, unsigned& hand) noexcept {
    if (text == "Left") {
        hand = 0;
        return true;
    }
    if (text == "Right") {
        hand = 1;
        return true;
    }
    return false;
}

std::string_view nextToken(std::string_view& rest) noexcept {
    const auto pos = rest.find(':');
    std::string_view tok = rest.substr(0, pos);
    rest = pos == std::string_view::npos ? std::string_view{} : rest.substr(pos + 1);
    return tok;
}

} // namespace

std::size_t formatInputSource(InputSource s, std::span<char> out) noexcept {
    if (out.empty()) {
        return 0;
    }
    char buf[96];
    buf[0] = '\0';
    const unsigned hand = s.code >> 8;
    const unsigned low = s.code & 0xFFu;
    switch (s.kind) {
    case SourceKind::Key: {
        const char* name = keyCodeName(static_cast<KeyCode>(s.code));
        if (keyCodeFromName(name) == KeyCode::Unknown) {
            std::snprintf(buf, sizeof(buf), "Key:#%u", static_cast<unsigned>(s.code)); // no name
        } else {
            std::snprintf(buf, sizeof(buf), "Key:%s", name);
        }
        break;
    }
    case SourceKind::MouseButton:
        std::snprintf(buf, sizeof(buf), "Mouse:%s", mouseButtonName(static_cast<MouseButton>(s.code)));
        break;
    case SourceKind::MouseAxis:
        std::snprintf(buf, sizeof(buf), "MouseAxis:%s", mouseAxisName(static_cast<MouseAxis>(s.code)));
        break;
    case SourceKind::MouseDelta:
        std::snprintf(buf, sizeof(buf), "MouseDelta");
        break;
    case SourceKind::MouseWheel:
        std::snprintf(buf, sizeof(buf), "MouseWheel");
        break;
    case SourceKind::GamepadButton:
        std::snprintf(buf, sizeof(buf), "Gamepad:%s", gamepadButtonName(static_cast<GamepadButton>(s.code)));
        break;
    case SourceKind::GamepadAxis:
        std::snprintf(buf, sizeof(buf), "GamepadAxis:%s%s", gamepadAxisName(static_cast<GamepadAxis>(s.code)),
                      halfSuffix(s.component));
        break;
    case SourceKind::GamepadStick:
        std::snprintf(buf, sizeof(buf), "GamepadStick:%s", s.code == 0 ? "Left" : "Right");
        break;
    case SourceKind::GamepadSensor:
        std::snprintf(buf, sizeof(buf), "GamepadSensor:%s", s.code == 0 ? "Gyro" : "Accelerometer");
        break;
    case SourceKind::GamepadTouchpad:
        std::snprintf(buf, sizeof(buf), "GamepadTouchpad:%u", static_cast<unsigned>(s.code));
        break;
    case SourceKind::JoystickAxis:
        std::snprintf(buf, sizeof(buf), "JoyAxis:%u%s", static_cast<unsigned>(s.code), halfSuffix(s.component));
        break;
    case SourceKind::JoystickButton:
        std::snprintf(buf, sizeof(buf), "JoyButton:%u", static_cast<unsigned>(s.code));
        break;
    case SourceKind::JoystickHat: {
        char dir[32];
        hatText(s.component, dir, sizeof(dir));
        std::snprintf(buf, sizeof(buf), "JoyHat:%u:%s", static_cast<unsigned>(s.code), dir);
        break;
    }
    case SourceKind::Gesture:
        std::snprintf(buf, sizeof(buf), "Gesture:%s",
                      s.code < static_cast<std::uint16_t>(GestureType::Count) ? gestureNames[s.code] : "None");
        break;
    case SourceKind::TouchPosition:
        std::snprintf(buf, sizeof(buf), "TouchPosition");
        break;
    case SourceKind::XrAxis:
        std::snprintf(buf, sizeof(buf), "XrAxis:%s:%s", handName(hand), xrAxisName(static_cast<XrAxis>(low)));
        break;
    case SourceKind::XrThumbstick:
        std::snprintf(buf, sizeof(buf), "XrStick:%s", handName(s.code));
        break;
    case SourceKind::XrButton:
        std::snprintf(buf, sizeof(buf), "XrButton:%s:%s", handName(hand), xrButtonName(static_cast<XrButton>(low)));
        break;
    case SourceKind::XrPosePosition:
        std::snprintf(buf, sizeof(buf), "XrPose:%s:%s", handName(hand), low == 0 ? "Grip" : "Aim");
        break;
    case SourceKind::None:
    case SourceKind::Count:
        std::snprintf(buf, sizeof(buf), "None");
        break;
    }
    const std::size_t len = std::strlen(buf);
    const std::size_t n = len < out.size() - 1 ? len : out.size() - 1;
    std::memcpy(out.data(), buf, n);
    out[n] = '\0';
    return n == len ? n : 0;
}

bool parseInputSource(std::string_view text, InputSource& out) noexcept {
    std::string_view rest = text;
    const std::string_view head = nextToken(rest);
    InputSource s;

    if (head == "None") {
        out = InputSource{};
        return true;
    }
    if (head == "MouseDelta") {
        out = InputSource::mouseDelta();
        return true;
    }
    if (head == "MouseWheel") {
        out = InputSource::mouseWheel();
        return true;
    }
    if (head == "TouchPosition") {
        out = InputSource::touchPosition();
        return true;
    }

    const std::string_view a = nextToken(rest);
    if (a.empty()) {
        return false;
    }

    if (head == "Key") {
        KeyCode k = keyCodeFromName(a);
        if (a.front() == '#') {
            unsigned code = 0;
            if (!parseUInt(a.substr(1), code) || code >= kKeyCodeCount) {
                return false;
            }
            k = static_cast<KeyCode>(code);
        }
        if (k == KeyCode::Unknown) {
            return false;
        }
        s = InputSource::key(k);
    } else if (head == "Mouse") {
        MouseButton b{};
        if (!mouseButtonFromName(a, b)) {
            return false;
        }
        s = InputSource::mouseButton(b);
    } else if (head == "MouseAxis") {
        MouseAxis ax{};
        if (!mouseAxisFromName(a, ax)) {
            return false;
        }
        s = InputSource::mouseAxis(ax);
    } else if (head == "Gamepad") {
        GamepadButton b{};
        if (!gamepadButtonFromName(a, b)) {
            return false;
        }
        s = InputSource::gamepadButton(b);
    } else if (head == "GamepadAxis") {
        std::string_view name = a;
        std::uint8_t half = 0;
        splitHalf(name, half);
        GamepadAxis ax{};
        if (!gamepadAxisFromName(name, ax)) {
            return false;
        }
        s = InputSource::gamepadAxis(ax, static_cast<AxisHalf>(half));
    } else if (head == "GamepadStick") {
        if (a != "Left" && a != "Right") {
            return false;
        }
        s = InputSource::gamepadStick(a == "Left" ? GamepadStick::Left : GamepadStick::Right);
    } else if (head == "GamepadSensor") {
        if (a == "Gyro") {
            s = InputSource::gamepadGyro();
        } else if (a == "Accelerometer") {
            s = InputSource::gamepadAccelerometer();
        } else {
            return false;
        }
    } else if (head == "GamepadTouchpad") {
        unsigned finger = 0;
        if (!parseUInt(a, finger) || finger >= kMaxTouchpadFingers) {
            return false;
        }
        s = InputSource::gamepadTouchpad(static_cast<std::uint8_t>(finger));
    } else if (head == "JoyAxis") {
        std::string_view num = a;
        std::uint8_t half = 0;
        splitHalf(num, half);
        unsigned axis = 0;
        if (!parseUInt(num, axis) || axis >= kMaxJoystickAxes) {
            return false;
        }
        s = InputSource::joystickAxis(static_cast<std::uint8_t>(axis), static_cast<AxisHalf>(half));
    } else if (head == "JoyButton") {
        unsigned button = 0;
        if (!parseUInt(a, button) || button >= kMaxJoystickButtons) {
            return false;
        }
        s = InputSource::joystickButton(static_cast<std::uint8_t>(button));
    } else if (head == "JoyHat") {
        unsigned hat = 0;
        if (!parseUInt(a, hat) || hat >= kMaxJoystickHats) {
            return false;
        }
        std::string_view dirs = nextToken(rest);
        std::uint8_t mask = 0;
        while (!dirs.empty()) {
            const auto plus = dirs.find('+');
            const std::string_view d = dirs.substr(0, plus);
            dirs = plus == std::string_view::npos ? std::string_view{} : dirs.substr(plus + 1);
            if (d == "Up") {
                mask |= kHatUp;
            } else if (d == "Right") {
                mask |= kHatRight;
            } else if (d == "Down") {
                mask |= kHatDown;
            } else if (d == "Left") {
                mask |= kHatLeft;
            } else if (d != "Centered") {
                return false;
            }
        }
        s = InputSource::joystickHat(static_cast<std::uint8_t>(hat), mask);
    } else if (head == "Gesture") {
        bool found = false;
        for (std::uint16_t i = 1; i < static_cast<std::uint16_t>(GestureType::Count); ++i) {
            if (a == gestureNames[i]) {
                s = InputSource::gesture(static_cast<GestureType>(i));
                found = true;
                break;
            }
        }
        if (!found) {
            return false;
        }
    } else if (head == "XrStick") {
        unsigned hand = 0;
        if (!parseHand(a, hand)) {
            return false;
        }
        s = InputSource::xrThumbstick(static_cast<XrHand>(hand));
    } else if (head == "XrAxis" || head == "XrButton" || head == "XrPose") {
        unsigned hand = 0;
        if (!parseHand(a, hand)) {
            return false;
        }
        const std::string_view b = nextToken(rest);
        bool found = false;
        if (head == "XrAxis") {
            for (std::uint8_t i = 0; i < kXrAxisCount && !found; ++i) {
                if (b == xrAxisName(static_cast<XrAxis>(i))) {
                    s = InputSource::xrAxis(static_cast<XrHand>(hand), static_cast<XrAxis>(i));
                    found = true;
                }
            }
        } else if (head == "XrButton") {
            for (std::uint8_t i = 0; i < kXrButtonCount && !found; ++i) {
                if (b == xrButtonName(static_cast<XrButton>(i))) {
                    s = InputSource::xrButton(static_cast<XrHand>(hand), static_cast<XrButton>(i));
                    found = true;
                }
            }
        } else if (b == "Grip" || b == "Aim") {
            s = InputSource::xrPosition(static_cast<XrHand>(hand), b == "Grip" ? XrPoseKind::Grip : XrPoseKind::Aim);
            found = true;
        }
        if (!found) {
            return false;
        }
    } else {
        return false;
    }

    if (!rest.empty()) {
        return false;
    }
    out = s;
    return true;
}

} // namespace cypylor
