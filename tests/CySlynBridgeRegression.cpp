// CyPylor - Jalon 3: CySlyn bridge (window input -> InputSystem): HID scancodes, repeats, focus
// loss, mouse, 64-bit touch ids, zero allocation.
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "support/AllocationTracker.h"
#include "support/TestHarness.h"

#include "cypylor/CyPylor.h"
#include "cypylor/bridge/CySlynBridge.h"

using namespace cypylor;
using namespace cypylor::bridge;
using namespace cypylor::literals;

namespace {
constexpr float kDt = 1.0f / 60.0f;

struct Fixture {
    InputSystem sys;
    MappingContext ctx{"Desktop"};
    Fixture() {
        sys.registerAction(InputActionDesc::make("Jump", ValueType::Bool));
        sys.registerAction(InputActionDesc::make("Charge", ValueType::Bool).trigger(Trigger::pressed()));
        sys.registerAction(InputActionDesc::make("Look", ValueType::Axis2D));
        sys.registerAction(InputActionDesc::make("Fire", ValueType::Bool));
        sys.registerAction(InputActionDesc::make("Zoom", ValueType::Axis1D));
        sys.registerAction(InputActionDesc::make("Pinch", ValueType::Axis1D));
        ctx.map("Jump"_action, InputSource::key(KeyCode::Space));
        ctx.map("Charge"_action, InputSource::key(KeyCode::E));
        ctx.map("Look"_action, InputSource::mouseDelta());
        ctx.map("Fire"_action, InputSource::mouseButton(MouseButton::Left));
        ctx.map("Zoom"_action, InputSource::mouseAxis(MouseAxis::WheelY));
        ctx.map("Pinch"_action, InputSource::gesture(GestureType::Pinch));
        sys.addMappingContext(ctx, 0);
    }
};
} // namespace

TEST_CASE(keyboardAndRepeats) {
    Fixture f;
    CySlynBridge bridge(f.sys);
    bridge.onKey(44 /* HID Space */, true);
    f.sys.update(kDt);
    CHECK(f.sys.isTriggered("Jump"_action));

    // Auto-repeat must not re-trigger a Pressed action.
    bridge.onKey(8 /* HID E */, true);
    f.sys.update(kDt);
    CHECK(f.sys.isTriggered("Charge"_action));
    for (int i = 0; i < 5; ++i) {
        bridge.onKey(8, true, true);
        f.sys.update(kDt);
        CHECK(!f.sys.isTriggered("Charge"_action));
    }
    CHECK_EQ(bridge.stats().ignoredRepeats, 5u);
    bridge.onKey(8, false);
    bridge.onKey(0, true);   // invalid scancodes are ignored
    bridge.onKey(600, true);
    f.sys.update(kDt);
}

TEST_CASE(focusLossReleasesEverything) {
    Fixture f;
    CySlynBridge bridge(f.sys);
    bridge.onKey(44, true);
    bridge.onMouseButton(1, true);
    bridge.onTouch(TouchPhase::Down, 0xDEADBEEFCAFEull, 0.5f, 0.5f);
    f.sys.update(kDt);
    CHECK(f.sys.isTriggered("Jump"_action));
    CHECK(f.sys.isTriggered("Fire"_action));

    bridge.onFocusChanged(false); // Alt+Tab: the OS will never send the key-up
    f.sys.update(kDt);
    CHECK(f.sys.wasCompleted("Jump"_action));
    CHECK(f.sys.wasCompleted("Fire"_action));
    CHECK(!bridge.focused());
    CHECK_EQ(bridge.stats().focusReleases, 1u);

    bridge.onKey(44, true); // ignored while unfocused
    f.sys.update(kDt);
    CHECK(!f.sys.isTriggered("Jump"_action));
    CHECK_EQ(bridge.stats().ignoredUnfocused, 1u);

    WindowInputEvent gained;
    gained.type = WindowInputType::FocusGained;
    bridge.dispatch(gained);
    bridge.onKey(44, true);
    f.sys.update(kDt);
    CHECK(f.sys.isTriggered("Jump"_action));
}

// What is pressed in the very frame of the focus loss is still in the queue: its release will not
// come either.
TEST_CASE(focusLossReleasesWhatWasJustPressed) {
    Fixture f;
    CySlynBridge bridge(f.sys);
    InputRecorder recorder;
    recorder.start(16, 256);
    f.sys.setRecorder(&recorder);
    f.sys.update(kDt);
    bridge.onKey(44, true);
    bridge.onMouseButton(1, true);
    bridge.onTouch(TouchPhase::Down, 0xDEADBEEFCAFEull, 0.5f, 0.5f);
    bridge.onFocusChanged(false);
    f.sys.update(kDt);
    CHECK(f.sys.wasStarted("Fire"_action)); // the click did happen
    f.sys.update(kDt);
    CHECK(!f.sys.isTriggered("Jump"_action));
    CHECK(!f.sys.isTriggered("Fire"_action));
    CHECK(f.sys.wasCompleted("Fire"_action));
    CHECK_EQ(f.sys.readSource(0, InputSource::touchPosition()).x, 0.0f);

    // A press that comes after the release is a new press.
    f.sys.pushKey(KeyCode::Space, true);
    f.sys.releaseAll();
    f.sys.pushKey(KeyCode::Space, true);
    f.sys.update(kDt);
    f.sys.update(kDt);
    CHECK(f.sys.isTriggered("Jump"_action));
    f.sys.setRecorder(nullptr);

    // The replay sees plain releases: same format, same result.
    std::vector<std::uint8_t> file;
    recorder.recording().save(file);
    InputRecording loaded;
    CHECK(loaded.load(file).isOk());
    Fixture g;
    CHECK(InputPlayer(loaded).playAll(g.sys).isOk());
    CHECK_EQ(g.sys.stateHash(), f.sys.stateHash());
}

// Same thing when the host declares its own devices instead of the built-in ones.
TEST_CASE(focusLossReleasesHostDevices) {
    InputSystemConfig config;
    config.createBuiltinDevices = false;
    InputSystem sys(config);
    DeviceInfo screen;
    screen.id = makeDeviceId(1, 7);
    screen.kind = DeviceKind::Touch;
    sys.connectDevice(screen);
    CySlynBridge bridge(sys, CySlynBridgeConfig{.touch = screen.id});
    sys.update(kDt);
    bridge.onTouch(TouchPhase::Down, 5, 0.5f, 0.5f);
    sys.update(kDt);
    CHECK_EQ(sys.readSource(0, InputSource::touchPosition()).x, 0.5f);
    bridge.onFocusChanged(false);
    sys.update(kDt);
    CHECK_EQ(sys.readSource(0, InputSource::touchPosition()).x, 0.0f);
}

// A long rumble must not go on after Alt+Tab, whoever is playing and whichever motors run.
TEST_CASE(focusLossStopsRumble) {
    InputSystem sys;
    VirtualDeviceBackend pads;
    sys.addBackend(pads);
    const DeviceId dualSense = pads.addGamepad(ControllerFamily::PlayStation, "DualSense");
    const DeviceId xbox = pads.addGamepad(ControllerFamily::Xbox, "Xbox Series");
    CySlynBridge bridge(sys);
    sys.update(kDt);

    const auto play = [&] {
        CHECK(sys.playRumble(0, {0.5f, 0.5f, 60000}).isOk());
        CHECK(sys.playRumble(1, {0.2f, 0.9f, 60000}).isOk());
        CHECK(sys.playTriggerRumble(1, {0.5f, 1.0f, 60000}).isOk());
    };
    play();
    CHECK(sys.setAdaptiveTriggers(0, AdaptiveTriggerEffect::weapon(0.3f, 0.7f, 0.9f), {}).isOk());
    bridge.onFocusChanged(false); // stops at once: the game may not call update() in background
    for (const DeviceId pad : {dualSense, xbox}) {
        const RumbleRequest& r = pads.haptics(pad)->rumble;
        CHECK(r.lowFrequency == 0.0f && r.highFrequency == 0.0f && r.durationMs == 0u);
    }
    const TriggerRumbleRequest& t = pads.haptics(xbox)->triggerRumble;
    CHECK(t.left == 0.0f && t.right == 0.0f && t.durationMs == 0u);
    // Adaptive triggers are a setting, not a vibration that runs: the game would have to know it
    // must send them again.
    CHECK_EQ(pads.haptics(dualSense)->adaptiveTriggerCount, 1u);

    // The game can keep them.
    CySlynBridge keeps(sys, CySlynBridgeConfig{.stopRumbleOnFocusLoss = false});
    play();
    keeps.onFocusChanged(false);
    CHECK_EQ(pads.haptics(dualSense)->rumble.durationMs, 60000u);
    CHECK_EQ(pads.haptics(xbox)->triggerRumble.durationMs, 60000u);
}

TEST_CASE(mouseAndTouch) {
    Fixture f;
    CySlynBridge bridge(f.sys);
    const WindowInputEvent events[] = {
        {WindowInputType::MouseMotion, false, false, 0, 0, TouchPhase::Down, 0, 100.0f, 50.0f, 4.0f, -2.0f, 1.0f},
        {WindowInputType::MouseMotion, false, false, 0, 0, TouchPhase::Down, 0, 104.0f, 48.0f, 4.0f, -2.0f, 1.0f},
        {WindowInputType::MouseWheel, false, false, 0, 0, TouchPhase::Down, 0, 0.0f, 0.0f, 0.0f, 3.0f, 1.0f},
        {WindowInputType::MouseButton, true, false, 1, 0, TouchPhase::Down, 0, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f},
    };
    CHECK_EQ(bridge.dispatch(events), 4u);
    f.sys.update(kDt);
    CHECK_NEAR(f.sys.actionValue("Look"_action).x, 8.0, 1e-6);
    CHECK_NEAR(f.sys.actionValue("Look"_action).y, -4.0, 1e-6);
    CHECK_NEAR(f.sys.actionValue("Zoom"_action).x, 3.0, 1e-6);
    CHECK(f.sys.isTriggered("Fire"_action));
    CHECK_NEAR(f.sys.readSource(0, InputSource::mouseAxis(MouseAxis::PositionX)).x, 104.0, 1e-6);

    // Two 64-bit OS finger ids -> pinch.
    const std::uint64_t a = 0x1000000000000001ull;
    const std::uint64_t b = 0x2000000000000002ull;
    bridge.onTouch(TouchPhase::Down, a, 0.4f, 0.5f);
    bridge.onTouch(TouchPhase::Down, b, 0.6f, 0.5f);
    f.sys.update(kDt);
    bridge.onTouch(TouchPhase::Move, a, 0.35f, 0.5f);
    bridge.onTouch(TouchPhase::Move, b, 0.65f, 0.5f);
    f.sys.update(kDt);
    CHECK_NEAR(f.sys.actionValue("Pinch"_action).x, 0.5, 1e-5);
    bridge.onTouch(TouchPhase::Up, a, 0.35f, 0.5f);
    bridge.onTouch(TouchPhase::Up, b, 0.65f, 0.5f);
    bridge.onTouch(TouchPhase::Move, a, 0.1f, 0.1f); // unknown finger after release: ignored
    f.sys.update(kDt);
}

TEST_CASE(bridgeDoesNotAllocate) {
    Fixture f;
    CySlynBridge bridge(f.sys);
    f.sys.update(kDt);
    cypylor_test::AllocationScope scope;
    for (int i = 0; i < 1000; ++i) {
        bridge.onKey(static_cast<std::uint16_t>(4 + i % 26), (i & 1) == 0, (i % 7) == 0);
        bridge.onMouseMotion(static_cast<float>(i), 10.0f, 1.0f, -1.0f);
        bridge.onTouch(i % 10 == 0 ? TouchPhase::Down : (i % 10 == 9 ? TouchPhase::Up : TouchPhase::Move),
                       0xABCDEF0000ull + static_cast<std::uint64_t>(i / 10), 0.5f, 0.5f);
        if (i % 100 == 50) {
            bridge.onFocusChanged(false);
            bridge.onFocusChanged(true);
        }
        f.sys.update(kDt);
    }
    CHECK_EQ(scope.allocations(), 0u);
}

int main() {
    RUN_TEST(keyboardAndRepeats);
    RUN_TEST(focusLossReleasesEverything);
    RUN_TEST(focusLossReleasesWhatWasJustPressed);
    RUN_TEST(focusLossReleasesHostDevices);
    RUN_TEST(focusLossStopsRumble);
    RUN_TEST(mouseAndTouch);
    RUN_TEST(bridgeDoesNotAllocate);
    return cypylor_test::finish("CySlynBridgeRegression");
}
