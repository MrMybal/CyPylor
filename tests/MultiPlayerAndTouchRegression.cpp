// CyPylor - Jalon 1: players 0..7, hot-plug, haptic routing, multi-touch gestures, automatic UI
// prompts, HOTAS, motion sensors and OpenXR-style sources.
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "support/TestHarness.h"

#include "cypylor/CyPylor.h"

#include <cstdio>
#include <cstring>
#include <string_view>

using namespace cypylor;
using namespace cypylor::literals;

namespace {
constexpr float kDt = 1.0f / 60.0f;

void frames(InputSystem& sys, int count) {
    for (int i = 0; i < count; ++i) {
        sys.update(kDt);
    }
}

bool hasGesture(const InputSystem& sys, GestureType type, GestureEvent* out = nullptr) {
    for (const GestureEvent& g : sys.gestures()) {
        if (g.type == type) {
            if (out) {
                *out = g;
            }
            return true;
        }
    }
    return false;
}
} // namespace

TEST_CASE(eightPlayersAndHotPlug) {
    InputSystem sys;
    VirtualDeviceBackend pads;
    CHECK(sys.addBackend(pads).isOk());
    CHECK(sys.addBackend(pads).code() == StatusCode::AlreadyExists);
    sys.registerAction(InputActionDesc::make("Jump", ValueType::Bool));
    MappingContext ctx("Party");
    ctx.map("Jump"_action, InputSource::gamepadButton(GamepadButton::South));
    for (PlayerIndex p = 0; p < kMaxPlayers; ++p) {
        CHECK(sys.addMappingContext(ctx, 0, p).isOk());
    }
    CHECK(sys.addMappingContext(ctx, 0, kMaxPlayers).code() == StatusCode::InvalidArgument);

    DeviceId ids[kMaxPlayers];
    for (PlayerIndex p = 0; p < kMaxPlayers; ++p) {
        ids[p] = pads.addGamepad(ControllerFamily::Generic);
    }
    sys.update(kDt);
    CHECK_EQ(sys.devices().connectedCount(DeviceKind::Gamepad), 8u);
    for (PlayerIndex p = 0; p < kMaxPlayers; ++p) {
        CHECK_EQ(sys.devices().playerOf(ids[p]), p);
    }

    pads.gamepadButton(ids[5], GamepadButton::South, true);
    sys.update(kDt);
    for (PlayerIndex p = 0; p < kMaxPlayers; ++p) {
        CHECK(sys.isTriggered("Jump"_action, p) == (p == 5));
    }

    // Unplug player 5's pad: its action completes, a new pad takes the free seat.
    pads.removeDevice(ids[5]);
    sys.update(kDt);
    CHECK(sys.wasCompleted("Jump"_action, 5));
    CHECK(sys.devices().find(ids[5]) == nullptr);
    const DeviceId replacement = pads.addGamepad(ControllerFamily::Xbox);
    sys.update(kDt);
    CHECK_EQ(sys.devices().playerOf(replacement), 5);

    // Manual (recorded) reassignment.
    sys.assignDevice(replacement, 7);
    sys.assignDevice(ids[7], 5);
    sys.update(kDt);
    CHECK_EQ(sys.devices().playerOf(replacement), 7);
    pads.gamepadButton(replacement, GamepadButton::South, true);
    sys.update(kDt);
    CHECK(sys.isTriggered("Jump"_action, 7));
    CHECK(!sys.isTriggered("Jump"_action, 5));
}

TEST_CASE(hapticRouting) {
    InputSystem sys;
    VirtualDeviceBackend pads;
    sys.addBackend(pads);
    const DeviceId dualSense = pads.addGamepad(ControllerFamily::PlayStation, "DualSense");
    const DeviceId xbox = pads.addGamepad(ControllerFamily::Xbox, "Xbox Series");
    sys.update(kDt);
    CHECK_EQ(sys.devices().playerOf(dualSense), 0);
    CHECK_EQ(sys.devices().playerOf(xbox), 1);

    CHECK(sys.playRumble(1, {0.2f, 0.9f, 250}).isOk());
    CHECK_EQ(pads.haptics(xbox)->rumbleCount, 1u);
    CHECK_EQ(pads.haptics(dualSense)->rumbleCount, 0u);
    CHECK(sys.playTriggerRumble(1, {0.5f, 1.0f, 100}).isOk());
    CHECK_EQ(pads.haptics(xbox)->triggerRumble.right, 1.0f);
    CHECK(sys.playTriggerRumble(0, {0.5f, 1.0f, 100}).code() == StatusCode::Unsupported);

    CHECK(sys.setAdaptiveTriggers(0, AdaptiveTriggerEffect::weapon(0.3f, 0.7f, 0.9f),
                                  AdaptiveTriggerEffect::vibration(0.1f, 40.0f, 0.5f)).isOk());
    const auto* log = pads.haptics(dualSense);
    CHECK_EQ(log->adaptiveTriggerCount, 1u);
    CHECK_EQ(log->lastEffectPacket.bytes[0], 0x0C);
    CHECK_EQ(log->lastEffectPacket.bytes[kDualSenseLeftTriggerOffset], 0x02);
    CHECK_EQ(log->lastEffectPacket.bytes[kDualSenseRightTriggerOffset], 0x06);
    CHECK_EQ(log->lastEffectPacket.bytes[kDualSenseRightTriggerOffset + 1], 40);
    CHECK(sys.setLightColor(0, {0, 64, 255}).isOk());
    CHECK(log->led == (LedColor{0, 64, 255}));
    CHECK(sys.setMotionSensorsEnabled(0, true).isOk());
    CHECK(log->sensorsEnabled);

    CHECK(sys.playRumble(3, {}).code() == StatusCode::NotFound);
    CHECK(sys.hapticDevice(0) == dualSense);
}

TEST_CASE(touchGestures) {
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Select", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Zoom", ValueType::Axis1D));
    sys.registerAction(InputActionDesc::make("Turn", ValueType::Axis1D));
    sys.registerAction(InputActionDesc::make("Pan", ValueType::Axis2D));
    sys.registerAction(InputActionDesc::make("Page", ValueType::Axis2D));
    sys.registerAction(InputActionDesc::make("Menu", ValueType::Bool));
    MappingContext ctx("Touch");
    ctx.map("Select"_action, InputSource::gesture(GestureType::Tap));
    ctx.map("Zoom"_action, InputSource::gesture(GestureType::Pinch));
    ctx.map("Turn"_action, InputSource::gesture(GestureType::Rotate));
    ctx.map("Pan"_action, InputSource::gesture(GestureType::Drag));
    ctx.map("Page"_action, InputSource::gesture(GestureType::Swipe));
    ctx.map("Menu"_action, InputSource::gesture(GestureType::LongPress));
    sys.addMappingContext(ctx, 0);

    // Tap then DoubleTap.
    sys.pushTouch(TouchPhase::Down, 7, 0.5f, 0.5f);
    sys.update(kDt);
    sys.pushTouch(TouchPhase::Up, 7, 0.5f, 0.5f);
    sys.update(kDt);
    CHECK(hasGesture(sys, GestureType::Tap));
    CHECK(sys.isTriggered("Select"_action));
    CHECK(!hasGesture(sys, GestureType::DoubleTap));
    frames(sys, 3);
    sys.pushTouch(TouchPhase::Down, 8, 0.51f, 0.5f);
    sys.update(kDt);
    sys.pushTouch(TouchPhase::Up, 8, 0.51f, 0.5f);
    sys.update(kDt);
    CHECK(hasGesture(sys, GestureType::DoubleTap));

    // Long press.
    frames(sys, 30);
    sys.pushTouch(TouchPhase::Down, 9, 0.2f, 0.2f);
    bool longPress = false;
    for (int i = 0; i < 40; ++i) {
        sys.update(kDt);
        longPress |= sys.isTriggered("Menu"_action);
    }
    CHECK(longPress);
    sys.pushTouch(TouchPhase::Up, 9, 0.2f, 0.2f);
    sys.update(kDt);
    CHECK(!hasGesture(sys, GestureType::Tap));

    // Swipe left (fast).
    sys.pushTouch(TouchPhase::Down, 10, 0.8f, 0.5f);
    sys.update(kDt);
    sys.pushTouch(TouchPhase::Move, 10, 0.6f, 0.5f);
    sys.update(kDt);
    sys.pushTouch(TouchPhase::Up, 10, 0.4f, 0.5f);
    sys.update(kDt);
    GestureEvent swipe;
    CHECK(hasGesture(sys, GestureType::Swipe, &swipe));
    CHECK(swipe.direction == SwipeDirection::Left);
    CHECK_NEAR(sys.actionValue("Page"_action).x, -1.0, 1e-5);

    // Drag: Began / Changed / Ended.
    frames(sys, 2);
    sys.pushTouch(TouchPhase::Down, 11, 0.1f, 0.1f);
    sys.update(kDt);
    sys.pushTouch(TouchPhase::Move, 11, 0.15f, 0.1f);
    sys.update(kDt);
    GestureEvent drag;
    CHECK(hasGesture(sys, GestureType::Drag, &drag) && drag.phase == GesturePhase::Began);
    sys.pushTouch(TouchPhase::Move, 11, 0.2f, 0.12f);
    sys.update(kDt);
    CHECK(hasGesture(sys, GestureType::Drag, &drag) && drag.phase == GesturePhase::Changed);
    CHECK_NEAR(sys.actionValue("Pan"_action).x, 0.05, 1e-5);
    CHECK_NEAR(sys.actionValue("Pan"_action).y, 0.02, 1e-5);
    cyskalyr::Vec2 primary;
    CHECK(sys.readSource(0, InputSource::touchPosition()).asBool());
    (void)primary;
    sys.pushTouch(TouchPhase::Up, 11, 0.2f, 0.12f);
    sys.update(kDt);
    CHECK(hasGesture(sys, GestureType::Drag, &drag) && drag.phase == GesturePhase::Ended);

    // Pinch (spread) + rotate with two fingers.
    frames(sys, 2);
    sys.pushTouch(TouchPhase::Down, 20, 0.4f, 0.5f);
    sys.pushTouch(TouchPhase::Down, 21, 0.6f, 0.5f);
    sys.update(kDt);
    sys.pushTouch(TouchPhase::Move, 20, 0.3f, 0.5f);
    sys.pushTouch(TouchPhase::Move, 21, 0.7f, 0.5f);
    sys.update(kDt);
    GestureEvent pinch;
    CHECK(hasGesture(sys, GestureType::Pinch, &pinch));
    CHECK_NEAR(pinch.scale, 2.0, 1e-5);
    CHECK_NEAR(sys.actionValue("Zoom"_action).x, 1.0, 1e-5);
    CHECK(!hasGesture(sys, GestureType::Drag)); // multi-finger never drags
    // Rotate 90 degrees counter-clockwise around the center (0.5, 0.5).
    sys.pushTouch(TouchPhase::Move, 20, 0.5f, 0.7f);
    sys.pushTouch(TouchPhase::Move, 21, 0.5f, 0.3f);
    sys.update(kDt);
    GestureEvent rot;
    CHECK(hasGesture(sys, GestureType::Rotate, &rot));
    CHECK_NEAR(rot.rotation, 3.14159265 / 2.0, 1e-4);
    CHECK(sys.actionValue("Turn"_action).x > 1.5f);
    sys.pushTouch(TouchPhase::Up, 20, 0.5f, 0.7f);
    sys.pushTouch(TouchPhase::Up, 21, 0.5f, 0.3f);
    sys.update(kDt);
    CHECK(!hasGesture(sys, GestureType::Tap));

    // Focus loss cancels active touches without producing gestures.
    sys.pushTouch(TouchPhase::Down, 30, 0.5f, 0.5f);
    sys.update(kDt);
    sys.releaseAll();
    sys.update(kDt);
    CHECK(!hasGesture(sys, GestureType::Tap));
    CHECK(!sys.readSource(0, InputSource::touchPosition()).asBool());

    // Ten simultaneous fingers are tracked, the eleventh is ignored.
    GestureRecognizer recognizer;
    recognizer.beginFrame(kDt);
    for (std::uint32_t f = 0; f < 11; ++f) {
        recognizer.onTouch(TouchPhase::Down, f, 0.1f, 0.1f, 1.0f);
    }
    recognizer.endFrame();
    CHECK_EQ(recognizer.activeTouchCount(), kMaxTouches);
}

// A drag that has begun always ends, whatever stops it.
TEST_CASE(dragAlwaysEnds) {
    for (const char* stop : {"up", "second finger", "cancel", "focus loss", "down again"}) {
        InputSystem sys;
        sys.update(kDt);
        int began = 0, ended = 0;
        bool endedLast = false;
        const auto step = [&] {
            sys.update(kDt);
            for (const GestureEvent& g : sys.gestures()) {
                if (g.type == GestureType::Drag) {
                    began += g.phase == GesturePhase::Began ? 1 : 0;
                    ended += g.phase == GesturePhase::Ended ? 1 : 0;
                    endedLast = g.phase == GesturePhase::Ended;
                    CHECK_EQ(g.fingerCount, 1);
                }
            }
        };
        sys.pushTouch(TouchPhase::Down, 1, 0.1f, 0.1f);
        step();
        sys.pushTouch(TouchPhase::Move, 1, 0.2f, 0.1f);
        step();
        CHECK_EQ(began, 1);
        CHECK_EQ(ended, 0);

        const std::string_view how = stop;
        if (how == "up") {
            sys.pushTouch(TouchPhase::Up, 1, 0.3f, 0.1f);
        } else if (how == "second finger") {
            sys.pushTouch(TouchPhase::Move, 1, 0.3f, 0.1f);
            sys.pushTouch(TouchPhase::Down, 2, 0.5f, 0.5f);
        } else if (how == "cancel") {
            sys.pushTouch(TouchPhase::Cancel, 1, 0.3f, 0.1f);
        } else if (how == "focus loss") {
            sys.pushTouch(TouchPhase::Move, 1, 0.3f, 0.1f);
            sys.releaseAll();
        } else {
            sys.pushTouch(TouchPhase::Move, 1, 0.3f, 0.1f);
            sys.pushTouch(TouchPhase::Down, 1, 0.8f, 0.8f); // its Up was lost
        }
        step();
        if (ended != 1) {
            std::printf("    no end when stopped by: %s\n", stop);
        }
        CHECK_EQ(ended, 1);
        GestureEvent end;
        CHECK(hasGesture(sys, GestureType::Drag, &end) && end.phase == GesturePhase::Ended);
        CHECK_NEAR(end.position.x, 0.3, 1e-6);
        CHECK_NEAR(end.delta.x, 0.1, 1e-6); // the last motion is not lost

        // It ends once, and does not begin again before a new touch.
        sys.pushTouch(TouchPhase::Move, 1, 0.35f, 0.1f);
        if (how != "down again") {
            step();
            step();
            sys.pushTouch(TouchPhase::Up, 2, 0.5f, 0.5f);
            sys.pushTouch(TouchPhase::Up, 1, 0.4f, 0.1f);
            step();
            step();
            CHECK_EQ(began, 1);
            CHECK_EQ(ended, 1);
        }
        CHECK(endedLast);
    }
}

TEST_CASE(promptsFollowLastActiveDevice) {
    InputSystem sys;
    VirtualDeviceBackend pads;
    sys.addBackend(pads);
    sys.registerAction(InputActionDesc::make("Jump", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Fire", ValueType::Axis1D));
    sys.registerAction(InputActionDesc::make("Forward", ValueType::Bool));
    MappingContext ctx("Prompts");
    ctx.map("Jump"_action, InputSource::key(KeyCode::Space));
    ctx.map("Jump"_action, InputSource::gamepadButton(GamepadButton::South));
    ctx.map("Jump"_action, InputSource::joystickButton(4));
    ctx.map("Fire"_action, InputSource::mouseButton(MouseButton::Left));
    ctx.map("Fire"_action, InputSource::gamepadAxis(GamepadAxis::RightTrigger));
    ctx.map("Forward"_action, InputSource::key(KeyCode::W));
    sys.addMappingContext(ctx, 0);
    const DeviceId ps = pads.addGamepad(ControllerFamily::PlayStation);
    const DeviceId hotas = pads.addJoystick(JoystickKind::FlightStick, 4, 32, 1);
    sys.update(kDt);

    PromptResolver prompts(sys);
    CHECK(prompts.activeFamily(0) == PromptFamily::KeyboardMouse);
    sys.pushKey(KeyCode::Space, true);
    sys.update(kDt);
    InputPrompt p = prompts.resolve(0, "Jump"_action);
    CHECK(p.valid && p.family == PromptFamily::KeyboardMouse);
    CHECK(std::strcmp(p.label.data(), "Space") == 0);
    CHECK(std::strcmp(p.iconId.data(), "kbm_key_space") == 0);
    CHECK(std::strcmp(prompts.resolve(0, "Fire"_action).label.data(), "Mouse Left") == 0);

    pads.gamepadButton(ps, GamepadButton::East, true);
    sys.update(kDt);
    CHECK(prompts.activeFamily(0) == PromptFamily::PlayStation);
    p = prompts.resolve(0, "Jump"_action);
    CHECK(std::strcmp(p.label.data(), "Cross") == 0);
    CHECK(std::strcmp(p.iconId.data(), "ps_cross") == 0);
    CHECK(std::strcmp(prompts.resolve(0, "Fire"_action).label.data(), "R2") == 0);
    // No gamepad binding for Forward: falls back to the first binding.
    p = prompts.resolve(0, "Forward"_action);
    CHECK(p.valid && p.family == PromptFamily::KeyboardMouse);

    pads.joystickButton(hotas, 4, true);
    sys.update(kDt);
    CHECK(prompts.activeFamily(0) == PromptFamily::Hotas);
    CHECK(std::strcmp(prompts.resolve(0, "Jump"_action).label.data(), "Button 5") == 0);

    CHECK(std::strcmp(prompts.describe(InputSource::gamepadButton(GamepadButton::South), PromptFamily::Nintendo).label.data(), "B") == 0);
    CHECK(std::strcmp(prompts.describe(InputSource::gamepadButton(GamepadButton::South), PromptFamily::Xbox).iconId.data(), "xbox_a") == 0);
    CHECK(std::strcmp(prompts.describe(InputSource::gamepadAxis(GamepadAxis::RightTrigger), PromptFamily::Nintendo).iconId.data(), "switch_zr") == 0);
    CHECK(std::strcmp(prompts.describe(InputSource::gamepadButton(GamepadButton::Start), PromptFamily::Nintendo).iconId.data(), "switch_plus") == 0);
    prompts.setKeyboardLayout(KeyboardLayout::Azerty);
    CHECK(std::strcmp(prompts.describe(InputSource::key(KeyCode::W), PromptFamily::KeyboardMouse).label.data(), "Z") == 0);
    CHECK(std::strcmp(prompts.describe(InputSource::key(KeyCode::Q), PromptFamily::KeyboardMouse).iconId.data(), "kbm_key_a") == 0);
    prompts.setKeyboardLayout(KeyboardLayout::Qwertz);
    CHECK(std::strcmp(prompts.describe(InputSource::key(KeyCode::Y), PromptFamily::KeyboardMouse).label.data(), "Z") == 0);
    CHECK(std::strcmp(prompts.describe(InputSource::joystickHat(0, kHatUp), PromptFamily::Hotas).iconId.data(), "hotas_hat_1_up") == 0);
    CHECK(!prompts.resolve(0, "Unknown"_action).valid);
}

TEST_CASE(hotasAndMotion) {
    InputSystem sys;
    VirtualDeviceBackend pads;
    sys.addBackend(pads);
    const DeviceId stick = pads.addJoystick(JoystickKind::FlightStick, 16, 128, 4, "HOTAS Stick");
    const DeviceId throttle = pads.addJoystick(JoystickKind::Throttle, 8, 64, 1, "HOTAS Throttle");
    const DeviceId pad = pads.addGamepad(ControllerFamily::PlayStation);
    sys.registerAction(InputActionDesc::make("Pitch", ValueType::Axis1D));
    sys.registerAction(InputActionDesc::make("Thrust", ValueType::Axis1D));
    sys.registerAction(InputActionDesc::make("Reverse", ValueType::Axis1D));
    sys.registerAction(InputActionDesc::make("Countermeasure", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("LookUpRight", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Aim", ValueType::Axis3D));
    MappingContext ctx("Flight");
    ctx.map("Pitch"_action, InputSource::joystickAxis(15));
    ctx.map("Thrust"_action, InputSource::joystickAxis(2, AxisHalf::Positive));
    ctx.map("Reverse"_action, InputSource::joystickAxis(2, AxisHalf::Negative));
    ctx.map("Countermeasure"_action, InputSource::joystickButton(127));
    ctx.map("LookUpRight"_action, InputSource::joystickHat(3, kHatUp | kHatRight));
    ctx.map("Aim"_action, InputSource::gamepadGyro()).modifier(Modifier::scale(2.0f, 2.0f, 2.0f));
    sys.addMappingContext(ctx, 0);
    sys.update(kDt);
    CHECK_EQ(sys.devices().playerOf(stick), 0);
    CHECK_EQ(sys.devices().playerOf(throttle), 0);

    pads.joystickAxis(stick, 15, -0.75f);
    pads.joystickAxis(throttle, 2, -0.4f);
    pads.joystickButton(stick, 127, true);
    pads.joystickHat(stick, 3, kHatUp);
    pads.gamepadSensor(pad, GamepadSensor::Gyro, cyskalyr::Vec3{0.1f, -0.2f, 0.3f});
    sys.update(kDt);
    CHECK_NEAR(sys.actionValue("Pitch"_action).x, -0.75, 1e-6);
    CHECK(!sys.isTriggered("Thrust"_action));
    CHECK_NEAR(sys.actionValue("Reverse"_action).x, 0.4, 1e-6);
    CHECK(sys.isTriggered("Countermeasure"_action));
    CHECK(!sys.isTriggered("LookUpRight"_action)); // needs Up AND Right
    const InputValue aim = sys.actionValue("Aim"_action);
    CHECK(aim.type == ValueType::Axis3D);
    CHECK_NEAR(aim.y, -0.4, 1e-6);
    CHECK_NEAR(aim.z, 0.6, 1e-6);

    pads.joystickHat(stick, 3, kHatUp | kHatRight);
    pads.joystickAxis(throttle, 2, 0.9f);
    sys.update(kDt);
    CHECK(sys.isTriggered("LookUpRight"_action));
    CHECK_NEAR(sys.actionValue("Thrust"_action).x, 0.9, 1e-6);
    CHECK(!sys.isTriggered("Reverse"_action));
    // Accelerometer stays separate from the gyro.
    CHECK(!sys.readSource(0, InputSource::gamepadAccelerometer()).asBool());
}

TEST_CASE(xrSource) {
    InputSystem sys;
    VirtualXrInputSource xr;
    CHECK(sys.playXrHaptic(XrHand::Right, {}).code() == StatusCode::NotInitialized);
    sys.attachXrSource(xr);
    sys.registerAction(InputActionDesc::make("Grab", ValueType::Axis1D));
    sys.registerAction(InputActionDesc::make("Teleport", ValueType::Axis2D));
    sys.registerAction(InputActionDesc::make("Menu", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Pointer", ValueType::Axis3D));
    MappingContext ctx("VR");
    ctx.map("Grab"_action, InputSource::xrAxis(XrHand::Right, XrAxis::Squeeze));
    ctx.map("Teleport"_action, InputSource::xrThumbstick(XrHand::Left));
    ctx.map("Menu"_action, InputSource::xrButton(XrHand::Left, XrButton::Menu));
    ctx.map("Pointer"_action, InputSource::xrPosition(XrHand::Right, XrPoseKind::Aim));
    sys.addMappingContext(ctx, 0);

    XrControllerState right;
    right.active = true;
    right.axes[static_cast<int>(XrAxis::Squeeze)] = 0.7f;
    right.aim.valid = true;
    right.aim.position = cyskalyr::Vec3{30.0f, 10.0f, 150.0f}; // cm, Cyngine frame (passed through as is)
    right.aim.orientation = cyskalyr::Quat{0.0f, 0.7071f, 0.0f, 0.7071f};
    xr.setState(XrHand::Right, right);
    XrControllerState left;
    left.active = true;
    left.axes[static_cast<int>(XrAxis::ThumbstickX)] = 0.0f;
    left.axes[static_cast<int>(XrAxis::ThumbstickY)] = 1.0f;
    left.buttons = 1u << static_cast<int>(XrButton::Menu);
    xr.setState(XrHand::Left, left);
    sys.update(kDt);

    CHECK_NEAR(sys.actionValue("Grab"_action).x, 0.7, 1e-6);
    CHECK_NEAR(sys.actionValue("Teleport"_action).y, 1.0, 1e-6);
    CHECK(sys.isTriggered("Menu"_action));
    CHECK_NEAR(sys.actionValue("Pointer"_action).x, 30.0, 1e-6);
    CHECK_NEAR(sys.actionValue("Pointer"_action).z, 150.0, 1e-6);
    CHECK_NEAR(sys.xrState(XrHand::Right).aim.orientation.w, 0.7071, 1e-6);

    CHECK(sys.playXrHaptic(XrHand::Right, {0.8f, 0.0f, 20000000}).isOk());
    CHECK_EQ(xr.lastHaptic(XrHand::Right).amplitude, 0.8f);

    xr.state(XrHand::Left).active = false;
    sys.update(kDt);
    CHECK(sys.wasCompleted("Menu"_action));
    CHECK(!sys.xrState(XrHand::Left).active);
    sys.detachXrSource();
    sys.update(kDt);
    CHECK(!sys.xrState(XrHand::Right).active);
}

int main() {
    RUN_TEST(eightPlayersAndHotPlug);
    RUN_TEST(hapticRouting);
    RUN_TEST(touchGestures);
    RUN_TEST(dragAlwaysEnds);
    RUN_TEST(promptsFollowLastActiveDevice);
    RUN_TEST(hotasAndMotion);
    RUN_TEST(xrSource);
    return cypylor_test::finish("MultiPlayerAndTouchRegression");
}
