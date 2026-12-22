// CyPylor - Jalon 1: contexts / priorities / consumption, modifiers, triggers, chords, combos,
// zero allocation in InputSystem::update().
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "support/AllocationTracker.h"
#include "support/TestHarness.h"

#include "cypylor/CyPylor.h"

#include <cyskalyr/core/Math.h>

#include <bit>
#include <cstdint>
#include <limits>

using namespace cypylor;
using namespace cypylor::literals;

namespace {

constexpr float kDt = 1.0f / 60.0f;

void frames(InputSystem& sys, int count) {
    for (int i = 0; i < count; ++i) {
        sys.update(kDt);
    }
}

void tapKey(InputSystem& sys, KeyCode key, int holdFrames) {
    sys.pushKey(key, true);
    frames(sys, holdFrames);
    sys.pushKey(key, false);
    sys.update(kDt);
}

} // namespace

TEST_CASE(downTriggerPhases) {
    InputSystem sys;
    CHECK(sys.registerAction(InputActionDesc::make("Jump", ValueType::Bool)).isOk());
    CHECK(sys.registerAction(InputActionDesc::make("Jump", ValueType::Bool)).code() == StatusCode::AlreadyExists);
    MappingContext ctx("OnFoot");
    ctx.map("Jump"_action, InputSource::key(KeyCode::Space));
    ctx.map("Jump"_action, InputSource::gamepadButton(GamepadButton::South));
    CHECK(sys.addMappingContext(ctx, 0).isOk());

    sys.update(kDt);
    CHECK(sys.actionPhase("Jump"_action) == ActionPhase::None);

    sys.pushKey(KeyCode::Space, true);
    sys.update(kDt);
    const ActionState& s = sys.actionState("Jump"_action);
    CHECK(s.started() && s.triggered());
    CHECK(s.justTriggered);
    CHECK(s.value.asBool());
    sys.update(kDt);
    CHECK(s.triggered() && !s.started());
    CHECK(!s.justTriggered);
    CHECK_EQ(s.triggerCount, 2u);
    sys.pushKey(KeyCode::Space, false);
    sys.update(kDt);
    CHECK(s.completed());
    CHECK(s.phase == ActionPhase::Completed);
    CHECK(!s.value.asBool());
    sys.update(kDt);
    CHECK(s.phase == ActionPhase::None);

    // Press + release inside a single frame is not lost (pressed edge).
    sys.pushKey(KeyCode::Space, true);
    sys.pushKey(KeyCode::Space, false);
    sys.update(kDt);
    CHECK(sys.isTriggered("Jump"_action));
    sys.update(kDt);
    CHECK(sys.wasCompleted("Jump"_action));

    // Unknown action / player queries are safe.
    CHECK(sys.actionPhase("Nope"_action) == ActionPhase::None);
    CHECK(sys.actionPhase("Jump"_action, 9) == ActionPhase::None);
}

TEST_CASE(wasdCompositeAndAccumulation) {
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Move", ValueType::Axis2D).accumulate(Accumulation::Cumulative));
    MappingContext ctx("OnFoot");
    ctx.map("Move"_action, InputSource::key(KeyCode::W)).modifier(Modifier::swizzleAxes(SwizzleOrder::YXZ));
    ctx.map("Move"_action, InputSource::key(KeyCode::S))
        .modifier(Modifier::swizzleAxes(SwizzleOrder::YXZ))
        .modifier(Modifier::negate());
    ctx.map("Move"_action, InputSource::key(KeyCode::D));
    ctx.map("Move"_action, InputSource::key(KeyCode::A)).modifier(Modifier::negate());
    sys.addMappingContext(ctx, 0);

    sys.pushKey(KeyCode::W, true);
    sys.pushKey(KeyCode::D, true);
    sys.update(kDt);
    InputValue v = sys.actionValue("Move"_action);
    CHECK(v.type == ValueType::Axis2D);
    CHECK_NEAR(v.x, 1.0, 1e-6);
    CHECK_NEAR(v.y, 1.0, 1e-6);

    sys.pushKey(KeyCode::S, true);
    sys.update(kDt);
    v = sys.actionValue("Move"_action);
    CHECK_NEAR(v.y, 0.0, 1e-6); // W + S cancel out
    CHECK_NEAR(v.x, 1.0, 1e-6);

    // Triggers are evaluated per binding (Enhanced Input semantics): W and S are both actuated,
    // so the action stays Triggered even though the accumulated value is zero.
    sys.pushKey(KeyCode::D, false);
    sys.update(kDt);
    CHECK(sys.isTriggered("Move"_action));
    CHECK(!sys.actionValue("Move"_action).asBool());
    sys.pushKey(KeyCode::W, false);
    sys.pushKey(KeyCode::S, false);
    sys.update(kDt);
    CHECK(sys.wasCompleted("Move"_action));

    // HighestAbsolute: keyboard and stick on the same action, the strongest wins.
    InputSystem sys2;
    VirtualDeviceBackend pads;
    sys2.addBackend(pads);
    const DeviceId pad = pads.addGamepad(ControllerFamily::Xbox);
    sys2.registerAction(InputActionDesc::make("Steer", ValueType::Axis1D));
    MappingContext c2("Drive");
    c2.map("Steer"_action, InputSource::key(KeyCode::D)).modifier(Modifier::scale(0.5f));
    c2.map("Steer"_action, InputSource::gamepadAxis(GamepadAxis::LeftX));
    sys2.addMappingContext(c2, 0);
    pads.gamepadAxis(pad, GamepadAxis::LeftX, -0.8f);
    sys2.pushKey(KeyCode::D, true);
    sys2.update(kDt);
    CHECK_NEAR(sys2.actionValue("Steer"_action).x, -0.8, 1e-6);
}

TEST_CASE(modifiers) {
    ModifierState st;
    const InputValue stick = InputValue::fromAxis2D(0.6f, 0.0f);
    InputValue r = applyModifier(Modifier::deadZone(0.2f, 1.0f, DeadZoneType::Radial), st, stick, kDt);
    CHECK_NEAR(r.x, 0.5, 1e-6);
    r = applyModifier(Modifier::deadZone(0.2f, 1.0f), st, InputValue::fromAxis2D(0.1f, 0.1f), kDt);
    CHECK(!r.asBool());
    r = applyModifier(Modifier::deadZone(0.2f, 1.0f, DeadZoneType::Axial), st, InputValue::fromAxis2D(0.1f, -0.6f), kDt);
    CHECK_NEAR(r.x, 0.0, 1e-6);
    CHECK_NEAR(r.y, -0.5, 1e-6);
    r = applyModifier(Modifier::deadZone(0.2f, 0.8f, DeadZoneType::UnscaledRadial), st, InputValue::fromAxis2D(0.9f, 0.0f), kDt);
    CHECK_NEAR(r.x, 0.8, 1e-6);

    r = applyModifier(Modifier::negate(true, false, true), st, InputValue::fromAxis3D(1, 2, 3), kDt);
    CHECK(r.x == -1.0f && r.y == 2.0f && r.z == -3.0f);
    r = applyModifier(Modifier::swizzleAxes(SwizzleOrder::ZXY), st, InputValue::fromAxis3D(1, 2, 3), kDt);
    CHECK(r.x == 3.0f && r.y == 1.0f && r.z == 2.0f);
    r = applyModifier(Modifier::sensitivity(2.0f, 3.0f), st, InputValue::fromAxis2D(1, 1), kDt);
    CHECK(r.x == 2.0f && r.y == 3.0f);
    r = applyModifier(Modifier::responseCurve(2.0f), st, InputValue::fromAxis1D(-0.5f), kDt);
    CHECK_NEAR(r.x, -0.25, 1e-6);
    r = applyModifier(Modifier::clamp(-0.5f, 0.5f), st, InputValue::fromAxis2D(2.0f, -2.0f), kDt);
    CHECK(r.x == 0.5f && r.y == -0.5f);
    r = applyModifier(Modifier::scaleByDeltaTime(), st, InputValue::fromAxis1D(60.0f), kDt);
    CHECK_NEAR(r.x, 1.0, 1e-5);
    r = applyModifier(Modifier::swizzleAxes(), st, InputValue::fromAxis1D(1.0f), kDt);
    CHECK(r.x == 0.0f && r.y == 0.0f); // 1D value: swizzled-away components are dropped

    ModifierState smooth;
    const Modifier sm = Modifier::smooth(0.1f);
    r = applyModifier(sm, smooth, InputValue::fromAxis1D(0.0f), kDt);
    float previous = 0.0f;
    bool monotonic = true;
    for (int i = 0; i < 120; ++i) {
        r = applyModifier(sm, smooth, InputValue::fromAxis1D(1.0f), kDt);
        monotonic &= r.x >= previous;
        previous = r.x;
    }
    CHECK(monotonic);
    CHECK(r.x > 0.99f && r.x <= 1.0f);
}

// The memo of ModifierState (pow per component, Smooth's exp) must give the bits that computing
// again gives, whatever the sequence: repeated, changed, signed-zero and NaN inputs, a changed
// exponent or dt, a state that served another modifier type.
TEST_CASE(modifierMemoIsExact) {
    const auto bits = [](float f) { return std::bit_cast<std::uint32_t>(f); };
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inputs[] = {0.6f, 0.6f, 0.6f, -0.6f, 0.0f, -0.0f, -0.0f, 0.0f, 1.0f, nan, nan, 0.25f, 0.25f};
    const Modifier curves[] = {Modifier::responseCurve(1.5f, 2.5f, 0.7f), Modifier::responseCurve(1.5f, 2.5f, 0.7f),
                               Modifier::responseCurve(3.0f, 1.0f, 0.5f)};
    ModifierState memo;
    bool same = true;
    for (const Modifier& curve : curves) {
        for (const float x : inputs) {
            const InputValue in = InputValue::fromAxis3D(x, -x, 0.5f * x);
            ModifierState fresh;
            const InputValue expected = applyModifier(curve, fresh, in, kDt);
            const InputValue got = applyModifier(curve, memo, in, kDt);
            same &= bits(got.x) == bits(expected.x) && bits(got.y) == bits(expected.y) &&
                    bits(got.z) == bits(expected.z);
        }
    }
    CHECK(same);

    // Smooth: same bits as the formula evaluated every frame, through dt and time-constant changes,
    // on a state that held a ResponseCurve memo first.
    float s = 0.0f;
    bool smoothSame = true;
    const float dts[] = {kDt, kDt, kDt, 1.0f / 120.0f, 1.0f / 120.0f, kDt, 0.0f, kDt};
    const float taus[] = {0.05f, 0.05f, 0.1f};
    (void)applyModifier(Modifier::smooth(taus[0]), memo, InputValue::fromAxis1D(s), kDt); // initializes
    int frame = 0;
    for (const float tau : taus) {
        for (const float dt : dts) {
            const float target = (frame++ % 3 == 0) ? 1.0f : -0.5f;
            const float alpha = (tau > 0.0f && dt > 0.0f) ? 1.0f - cyskalyr::exp(-dt / tau) : 1.0f;
            s += (target - s) * alpha;
            const InputValue got = applyModifier(Modifier::smooth(tau), memo, InputValue::fromAxis1D(target), dt);
            smoothSame &= bits(got.x) == bits(s);
        }
    }
    CHECK(smoothSame);
    // ...and a ResponseCurve after Smooth on the same state recomputes instead of reusing Smooth's memo.
    ModifierState fresh;
    const InputValue in = InputValue::fromAxis1D(kDt);
    CHECK(bits(applyModifier(Modifier::responseCurve(0.05f), memo, in, kDt).x) ==
          bits(applyModifier(Modifier::responseCurve(0.05f), fresh, in, kDt).x));
}

TEST_CASE(timedTriggers) {
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Pressed", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Released", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Hold", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("HoldOnce", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("HoldRelease", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Tap", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("DoubleTap", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Pulse", ValueType::Bool));
    MappingContext ctx("Timers");
    ctx.map("Pressed"_action, InputSource::key(KeyCode::Num1)).trigger(Trigger::pressed());
    ctx.map("Released"_action, InputSource::key(KeyCode::Num2)).trigger(Trigger::released());
    ctx.map("Hold"_action, InputSource::key(KeyCode::Num3)).trigger(Trigger::hold(0.5f));
    ctx.map("HoldOnce"_action, InputSource::key(KeyCode::Num3)).trigger(Trigger::hold(0.5f, true));
    ctx.map("HoldRelease"_action, InputSource::key(KeyCode::Num4)).trigger(Trigger::holdAndRelease(0.25f));
    ctx.map("Tap"_action, InputSource::key(KeyCode::Num5)).trigger(Trigger::tap(0.2f));
    ctx.map("DoubleTap"_action, InputSource::key(KeyCode::Num6)).trigger(Trigger::doubleTap(0.2f, 0.3f));
    ctx.map("Pulse"_action, InputSource::key(KeyCode::Num7)).trigger(Trigger::pulse(0.25f, true, 3));
    sys.addMappingContext(ctx, 0);

    // Pressed: exactly one Triggered frame.
    sys.pushKey(KeyCode::Num1, true);
    sys.update(kDt);
    CHECK(sys.isTriggered("Pressed"_action));
    sys.update(kDt);
    CHECK(!sys.isTriggered("Pressed"_action));
    CHECK(sys.wasCompleted("Pressed"_action));
    sys.pushKey(KeyCode::Num1, false);
    sys.update(kDt);

    // Released: Ongoing while held, Triggered on release.
    sys.pushKey(KeyCode::Num2, true);
    sys.update(kDt);
    CHECK(sys.wasStarted("Released"_action) && !sys.isTriggered("Released"_action));
    frames(sys, 3);
    CHECK(sys.actionPhase("Released"_action) == ActionPhase::Ongoing);
    sys.pushKey(KeyCode::Num2, false);
    sys.update(kDt);
    CHECK(sys.isTriggered("Released"_action));
    sys.update(kDt);
    CHECK(sys.wasCompleted("Released"_action));

    // Hold 0.5 s at 60 Hz: Triggered from frame 30, oneShot only once.
    sys.pushKey(KeyCode::Num3, true);
    int firstTrigger = -1;
    int onceCount = 0;
    for (int f = 1; f <= 45; ++f) {
        sys.update(kDt);
        if (firstTrigger < 0 && sys.isTriggered("Hold"_action)) {
            firstTrigger = f;
        }
        onceCount += sys.isTriggered("HoldOnce"_action) ? 1 : 0;
        if (f < 30) {
            CHECK(sys.actionPhase("Hold"_action) == (f == 1 ? ActionPhase::Started : ActionPhase::Ongoing));
        }
    }
    CHECK_EQ(firstTrigger, 30);
    CHECK_EQ(onceCount, 1);
    CHECK(sys.isTriggered("Hold"_action));
    CHECK_NEAR(sys.actionState("Hold"_action).elapsedSeconds, 44.0 / 60.0, 1e-4);
    sys.pushKey(KeyCode::Num3, false);
    sys.update(kDt);
    CHECK(sys.wasCompleted("Hold"_action));
    // Hold released early -> Canceled.
    tapKey(sys, KeyCode::Num3, 10);
    CHECK(sys.wasCanceled("Hold"_action));

    // HoldAndRelease.
    tapKey(sys, KeyCode::Num4, 5);
    CHECK(!sys.isTriggered("HoldRelease"_action));
    CHECK(sys.wasCanceled("HoldRelease"_action));
    tapKey(sys, KeyCode::Num4, 20);
    CHECK(sys.isTriggered("HoldRelease"_action));

    // Tap: quick release triggers, long hold cancels.
    tapKey(sys, KeyCode::Num5, 6);
    CHECK(sys.isTriggered("Tap"_action));
    sys.update(kDt);
    sys.pushKey(KeyCode::Num5, true);
    frames(sys, 20);
    CHECK(sys.actionPhase("Tap"_action) == ActionPhase::None);
    sys.pushKey(KeyCode::Num5, false);
    sys.update(kDt);
    CHECK(!sys.isTriggered("Tap"_action));

    // DoubleTap: two quick taps; slow second tap fails.
    tapKey(sys, KeyCode::Num6, 3);
    frames(sys, 5);
    sys.pushKey(KeyCode::Num6, true);
    sys.update(kDt);
    CHECK(sys.isTriggered("DoubleTap"_action));
    sys.pushKey(KeyCode::Num6, false);
    frames(sys, 3);
    tapKey(sys, KeyCode::Num6, 3);
    frames(sys, 30); // gap > 0.3 s
    sys.pushKey(KeyCode::Num6, true);
    sys.update(kDt);
    CHECK(!sys.isTriggered("DoubleTap"_action));
    sys.pushKey(KeyCode::Num6, false);
    frames(sys, 2);

    // Pulse every 0.25 s with triggerOnStart and a limit of 3.
    sys.pushKey(KeyCode::Num7, true);
    int pulses = 0;
    for (int f = 0; f < 120; ++f) {
        sys.update(kDt);
        pulses += sys.isTriggered("Pulse"_action) ? 1 : 0;
    }
    CHECK_EQ(pulses, 3);
    sys.pushKey(KeyCode::Num7, false);
    sys.update(kDt);
}

TEST_CASE(contextPriorityAndConsumption) {
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("MoveForward", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Throttle", ValueType::Axis1D));
    sys.registerAction(InputActionDesc::make("Look", ValueType::Bool).consume(false));
    sys.registerAction(InputActionDesc::make("Horn", ValueType::Bool));
    MappingContext onFoot("OnFoot");
    onFoot.map("MoveForward"_action, InputSource::key(KeyCode::W));
    onFoot.map("Look"_action, InputSource::key(KeyCode::L));
    MappingContext vehicle("Vehicle");
    vehicle.map("Throttle"_action, InputSource::key(KeyCode::W));
    vehicle.map("Horn"_action, InputSource::key(KeyCode::L)); // Horn consumes L ...
    MappingContext overlay("Overlay");
    overlay.map("Look"_action, InputSource::key(KeyCode::K)); // non-consuming action

    sys.addMappingContext(onFoot, 0);
    sys.pushKey(KeyCode::W, true);
    sys.update(kDt);
    CHECK(sys.isTriggered("MoveForward"_action));

    sys.addMappingContext(vehicle, 10);
    CHECK(sys.hasMappingContext("Vehicle"_context));
    CHECK_EQ(sys.mappingContextCount(0), 2u);
    sys.update(kDt);
    CHECK(sys.isTriggered("Throttle"_action));
    CHECK(!sys.isTriggered("MoveForward"_action)); // W consumed by the higher-priority context
    CHECK(sys.wasCompleted("MoveForward"_action));

    sys.pushKey(KeyCode::L, true);
    sys.update(kDt);
    CHECK(sys.isTriggered("Horn"_action));
    CHECK(!sys.isTriggered("Look"_action));

    // A non-consuming action in a higher context lets the key pass through.
    sys.addMappingContext(overlay, 100);
    sys.pushKey(KeyCode::K, true);
    sys.update(kDt);
    CHECK(sys.isTriggered("Look"_action));
    const MappingContext* active[4];
    CHECK_EQ(sys.activeContexts(0, active), 3u);
    CHECK(active[0]->id() == "Overlay"_context && active[2]->id() == "OnFoot"_context);

    CHECK(sys.removeMappingContext("Vehicle"_context).isOk());
    CHECK(sys.removeMappingContext("Vehicle"_context).code() == StatusCode::NotFound);
    sys.update(kDt);
    CHECK(sys.isTriggered("MoveForward"_action));
    CHECK(sys.wasCompleted("Throttle"_action));

    // Re-adding updates the priority instead of duplicating.
    sys.addMappingContext(onFoot, 5);
    CHECK_EQ(sys.mappingContextCount(0), 2u);

    // Removing every context settles all actions to None.
    sys.clearMappingContexts(0);
    sys.update(kDt);
    CHECK(sys.wasCompleted("MoveForward"_action));
    sys.update(kDt);
    CHECK(sys.actionPhase("MoveForward"_action) == ActionPhase::None);
}

TEST_CASE(chordsAndBlockers) {
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Modifier", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Interact", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Inspect", ValueType::Bool));
    MappingContext ctx("Chords");
    // Declared in "wrong" order on purpose: evaluation order follows dependencies.
    ctx.map("Inspect"_action, InputSource::key(KeyCode::F)).trigger(Trigger::chord("Modifier"_action));
    ctx.map("Interact"_action, InputSource::key(KeyCode::F)).trigger(Trigger::chordBlocker("Modifier"_action));
    ctx.map("Modifier"_action, InputSource::key(KeyCode::LeftShift));
    sys.addMappingContext(ctx, 0);

    sys.pushKey(KeyCode::F, true);
    sys.update(kDt);
    CHECK(sys.isTriggered("Interact"_action));
    CHECK(!sys.isTriggered("Inspect"_action));
    sys.pushKey(KeyCode::F, false);
    frames(sys, 2);

    sys.pushKey(KeyCode::LeftShift, true);
    sys.update(kDt);
    CHECK(!sys.isTriggered("Inspect"_action)); // shift alone
    sys.pushKey(KeyCode::F, true);
    sys.update(kDt);
    CHECK(sys.isTriggered("Inspect"_action));
    CHECK(!sys.isTriggered("Interact"_action));
    sys.pushKey(KeyCode::LeftShift, false);
    sys.update(kDt);
    CHECK(!sys.isTriggered("Inspect"_action));
    CHECK(sys.isTriggered("Interact"_action));
}

TEST_CASE(combos) {
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Light", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Heavy", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Dodge", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Finisher", ValueType::Bool)
                           .trigger(Trigger::combo("Dodge"_action)
                                        .then("Light"_action)
                                        .then("Light"_action, 0.4f)
                                        .then("Heavy"_action, 0.4f)));
    MappingContext ctx("Combat");
    ctx.map("Light"_action, InputSource::gamepadButton(GamepadButton::West));
    ctx.map("Heavy"_action, InputSource::gamepadButton(GamepadButton::North));
    ctx.map("Dodge"_action, InputSource::gamepadButton(GamepadButton::East));
    sys.addMappingContext(ctx, 0);
    VirtualDeviceBackend pads;
    sys.addBackend(pads);
    const DeviceId pad = pads.addGamepad(ControllerFamily::PlayStation);
    sys.update(kDt);

    auto press = [&](GamepadButton b, int gapFrames) {
        pads.gamepadButton(pad, b, true);
        sys.update(kDt);
        const bool fired = sys.isTriggered("Finisher"_action);
        pads.gamepadButton(pad, b, false);
        frames(sys, gapFrames);
        return fired;
    };

    CHECK(!press(GamepadButton::West, 5));
    CHECK(sys.actionPhase("Finisher"_action) == ActionPhase::Ongoing);
    CHECK(!press(GamepadButton::West, 5));
    CHECK(press(GamepadButton::North, 5)); // L, L, H within delays
    CHECK(sys.actionPhase("Finisher"_action) == ActionPhase::None);

    // Too slow between steps.
    CHECK(!press(GamepadButton::West, 5));
    CHECK(!press(GamepadButton::West, 40));
    CHECK(!press(GamepadButton::North, 5));

    // Wrong order resets; the cancel action resets.
    CHECK(!press(GamepadButton::West, 3));
    CHECK(!press(GamepadButton::North, 3));
    CHECK(!press(GamepadButton::West, 3));
    CHECK(!press(GamepadButton::East, 3)); // Dodge cancels
    CHECK(!press(GamepadButton::West, 3));
    CHECK(!press(GamepadButton::West, 3));
    CHECK(press(GamepadButton::North, 3));
}

TEST_CASE(actionLevelTriggersAndRuntimeEdits) {
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Charge", ValueType::Axis1D)
                           .modifier(Modifier::deadZone(0.1f, 1.0f))
                           .trigger(Trigger::hold(0.25f)));
    MappingContext ctx("Ctx");
    ctx.map("Charge"_action, InputSource::key(KeyCode::C));
    sys.addMappingContext(ctx, 0);
    sys.pushKey(KeyCode::C, true);
    sys.update(kDt);
    CHECK(sys.actionPhase("Charge"_action) == ActionPhase::Started);
    CHECK(sys.actionValue("Charge"_action).x == 1.0f);
    frames(sys, 14);
    CHECK(sys.isTriggered("Charge"_action));
    sys.pushKey(KeyCode::C, false);
    sys.update(kDt);
    CHECK(sys.wasCompleted("Charge"_action));

    // Edits to an active context are picked up automatically (revision tracking).
    const std::uint32_t rebuilds = sys.stats().rebuilds;
    ctx.map("Charge"_action, InputSource::key(KeyCode::V));
    sys.pushKey(KeyCode::V, true);
    frames(sys, 16);
    CHECK(sys.isTriggered("Charge"_action));
    CHECK(sys.stats().rebuilds == rebuilds + 1);
    InputSource sources[4];
    CHECK_EQ(sys.findBindings(0, "Charge"_action, sources), 2u);
    CHECK(sources[1] == InputSource::key(KeyCode::V));
    CHECK_EQ(ctx.unmap("Charge"_action), 2u);
    sys.update(kDt);
    CHECK(sys.wasCompleted("Charge"_action));
}

// Released, Tap and HoldAndRelease trigger on the frame the source is let go. On an action whose
// bindings have no trigger of their own, they must behave exactly as on the binding.
TEST_CASE(releaseTriggersOnTheAction) {
    const Trigger triggers[] = {Trigger::released(),         Trigger::tap(0.2f),
                                Trigger::holdAndRelease(0.1f), Trigger::doubleTap(0.2f, 0.3f),
                                Trigger::down(),             Trigger::pressed(),
                                Trigger::hold(0.1f),         Trigger::pulse(0.05f)};
    for (const Trigger& t : triggers) {
        InputSystem sys;
        sys.registerAction(InputActionDesc::make("OnBinding", ValueType::Bool));
        sys.registerAction(InputActionDesc::make("OnAction", ValueType::Bool).trigger(t));
        MappingContext ctx("Ctx");
        ctx.map("OnBinding"_action, InputSource::key(KeyCode::E)).trigger(t);
        ctx.map("OnAction"_action, InputSource::key(KeyCode::E));
        sys.addMappingContext(ctx, 0);
        int fired = 0;
        bool same = true;
        const auto step = [&] {
            sys.update(kDt);
            const ActionState& b = sys.actionState("OnBinding"_action);
            const ActionState& a = sys.actionState("OnAction"_action);
            same = same && a.events == b.events && a.phase == b.phase && a.value == b.value;
            fired += a.triggered() ? 1 : 0;
        };
        for (const int held : {4, 12, 30, 4, 4}) {
            sys.pushKey(KeyCode::E, true);
            for (int i = 0; i < held; ++i) {
                step();
            }
            sys.pushKey(KeyCode::E, false);
            for (int i = 0; i < 6; ++i) {
                step();
            }
        }
        CHECK(same);
        CHECK(fired > 0);
        if (!same || fired == 0) {
            std::printf("    %s on the action: %d triggered frames\n", triggerTypeName(t.type), fired);
        }
    }

    // One binding with its own trigger does not silence the others: each one filters its own source.
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Shift", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Dodge", ValueType::Bool).trigger(Trigger::tap(0.2f)));
    MappingContext ctx("Ctx");
    ctx.map("Shift"_action, InputSource::key(KeyCode::LeftShift));
    ctx.map("Dodge"_action, InputSource::key(KeyCode::Space));
    ctx.map("Dodge"_action, InputSource::key(KeyCode::Q)).trigger(Trigger::chord("Shift"_action));
    ctx.map("Dodge"_action, InputSource::key(KeyCode::R)).trigger(Trigger::pressed());
    sys.addMappingContext(ctx, 0);
    tapKey(sys, KeyCode::Space, 4);
    CHECK(sys.isTriggered("Dodge"_action));
    frames(sys, 2);
    // The chord is part of the binding: Q alone is refused, Shift + Q is a tap.
    tapKey(sys, KeyCode::Q, 4);
    CHECK(!sys.isTriggered("Dodge"_action));
    frames(sys, 2);
    sys.pushKey(KeyCode::LeftShift, true);
    tapKey(sys, KeyCode::Q, 4);
    CHECK(sys.isTriggered("Dodge"_action));
    sys.pushKey(KeyCode::LeftShift, false);
    frames(sys, 2);
    // Both levels must agree on the same frame: Pressed on the binding and Tap on the action never do.
    tapKey(sys, KeyCode::R, 4);
    CHECK(!sys.isTriggered("Dodge"_action));
}

// Let go and pressed again between two updates is a new press, whatever the device, and wherever
// the trigger is.
TEST_CASE(pressedAgainInOneFrame) {
    InputSystem sys;
    VirtualDeviceBackend pads;
    sys.addBackend(pads);
    const DeviceId pad = pads.addGamepad(ControllerFamily::Xbox);
    const DeviceId stick = pads.addJoystick(JoystickKind::FlightStick, 2, 40, 1);
    sys.update(kDt);
    sys.assignDevice(pad, 0);
    sys.assignDevice(stick, 0);
    sys.registerAction(InputActionDesc::make("Plain", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("OnBinding", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("OnAction", ValueType::Bool).trigger(Trigger::pressed()));
    sys.registerAction(InputActionDesc::make("LetGo", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("LetGoAction", ValueType::Bool).trigger(Trigger::released()));
    sys.registerAction(InputActionDesc::make("Double", ValueType::Bool));

    const InputSource sources[] = {InputSource::key(KeyCode::F13), InputSource::mouseButton(MouseButton::Left),
                                   InputSource::gamepadButton(GamepadButton::South),
                                   InputSource::joystickButton(37), InputSource::joystickHat(0, kHatUp)};
    for (const InputSource& source : sources) {
        const auto push = [&](bool down) {
            switch (source.kind) {
            case SourceKind::Key: sys.pushKey(KeyCode::F13, down); break;
            case SourceKind::MouseButton: sys.pushMouseButton(MouseButton::Left, down); break;
            case SourceKind::GamepadButton: sys.pushGamepadButton(pad, GamepadButton::South, down); break;
            case SourceKind::JoystickButton: sys.pushJoystickButton(stick, 37, down); break;
            default: sys.pushJoystickHat(stick, 0, down ? kHatUp : 0); break;
            }
        };
        MappingContext ctx("Ctx");
        ctx.map("Plain"_action, source);
        ctx.map("OnBinding"_action, source).trigger(Trigger::pressed());
        ctx.map("OnAction"_action, source);
        ctx.map("LetGo"_action, source).trigger(Trigger::released());
        ctx.map("LetGoAction"_action, source);
        ctx.map("Double"_action, source).trigger(Trigger::doubleTap(0.2f, 0.3f));
        sys.addMappingContext(ctx, 0);
        int started = 0, onBinding = 0, onAction = 0, letGo = 0, letGoAction = 0, doubles = 0;
        const auto step = [&] {
            sys.update(kDt);
            started += sys.wasStarted("Plain"_action) ? 1 : 0;
            onBinding += sys.isTriggered("OnBinding"_action) ? 1 : 0;
            onAction += sys.isTriggered("OnAction"_action) ? 1 : 0;
            letGo += sys.isTriggered("LetGo"_action) ? 1 : 0;
            letGoAction += sys.isTriggered("LetGoAction"_action) ? 1 : 0;
            doubles += sys.isTriggered("Double"_action) ? 1 : 0;
        };
        const auto expect = [&](int presses, int doubleTaps) {
            CHECK_EQ(started, presses);
            CHECK_EQ(onBinding, presses);
            CHECK_EQ(onAction, presses);
            CHECK_EQ(letGo, presses);
            CHECK_EQ(letGoAction, presses);
            CHECK_EQ(doubles, doubleTaps);
            started = onBinding = onAction = letGo = letGoAction = doubles = 0;
            for (int i = 0; i < 30; ++i) {
                sys.update(kDt);
            }
        };

        // Held, then let go and pressed again in one frame.
        push(true);
        step();
        push(false);
        push(true);
        step();
        CHECK(sys.isTriggered("Plain"_action));
        push(false);
        step();
        step();
        expect(2, 1);

        // A whole click in one frame, the next press in the following one.
        push(true);
        push(false);
        step();
        push(true);
        step();
        push(false);
        step();
        step();
        expect(2, 1);

        // Two whole clicks in one frame: the frame can only trigger once, but it is a double tap.
        push(true);
        push(false);
        push(true);
        push(false);
        step();
        CHECK_EQ(doubles, 1);
        CHECK_EQ(onBinding, 1);
        step();
        step();
        CHECK_EQ(onBinding, 1);
        CHECK_EQ(started, 1);
        CHECK_EQ(letGo, 2);
        CHECK_EQ(letGoAction, 2);
        for (int i = 0; i < 30; ++i) {
            sys.update(kDt);
        }
        sys.removeMappingContext("Ctx"_context, 0);
    }
}

// Same thing for the gestures that last one frame: at 10 frames per second, two quick taps end in
// two frames in a row.
TEST_CASE(tapsInTwoFramesInARow) {
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Select", ValueType::Bool));
    MappingContext ctx("Ctx");
    ctx.map("Select"_action, InputSource::gesture(GestureType::Tap)).trigger(Trigger::pressed());
    sys.addMappingContext(ctx, 0);
    int selected = 0;
    for (int i = 0; i < 4; ++i) {
        if (i < 2) {
            sys.pushTouch(TouchPhase::Down, 1, 0.5f, 0.5f);
            sys.pushTouch(TouchPhase::Up, 1, 0.5f, 0.5f);
        }
        sys.update(0.1f);
        selected += sys.isTriggered("Select"_action) ? 1 : 0;
    }
    CHECK_EQ(selected, 2);
}

TEST_CASE(pressedAgainKeepsTheRest) {
    InputSystem sys;
    VirtualDeviceBackend more;
    sys.addBackend(more);
    const DeviceId second = more.addKeyboard();
    sys.registerAction(InputActionDesc::make("Charge", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Jump", ValueType::Bool).trigger(Trigger::pressed()));
    sys.registerAction(InputActionDesc::make("Step", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Dash", ValueType::Bool)
                           .trigger(Trigger::combo().then("Step"_action).then("Step"_action, 0.3f)));
    MappingContext ctx("Ctx");
    ctx.map("Charge"_action, InputSource::key(KeyCode::C)).trigger(Trigger::hold(0.5f));
    ctx.map("Jump"_action, InputSource::key(KeyCode::Space));
    ctx.map("Jump"_action, InputSource::key(KeyCode::J));
    ctx.map("Step"_action, InputSource::key(KeyCode::D));
    sys.addMappingContext(ctx, 0);
    sys.update(kDt);

    // Hold starts over: the key was let go.
    sys.pushKey(KeyCode::C, true);
    frames(sys, 24);
    sys.pushKey(KeyCode::C, false);
    sys.pushKey(KeyCode::C, true);
    frames(sys, 24);
    CHECK(!sys.isTriggered("Charge"_action));
    frames(sys, 8);
    CHECK(sys.isTriggered("Charge"_action));

    // The action stays held by its other key, or by the same key of another keyboard: not a press.
    sys.pushKey(KeyCode::J, true);
    frames(sys, 2);
    sys.pushKey(KeyCode::Space, true);
    frames(sys, 2);
    sys.pushKey(KeyCode::Space, false);
    sys.pushKey(KeyCode::Space, true);
    sys.update(kDt);
    CHECK(!sys.isTriggered("Jump"_action));
    sys.pushKey(KeyCode::Space, false);
    sys.pushKey(KeyCode::J, true, second);
    frames(sys, 2);
    sys.pushKey(KeyCode::J, false);
    sys.pushKey(KeyCode::J, true);
    sys.update(kDt);
    CHECK(!sys.isTriggered("Jump"_action));
    sys.pushKey(KeyCode::J, false);
    sys.pushKey(KeyCode::J, false, second);
    frames(sys, 2);

    // A combo sees both presses.
    sys.pushKey(KeyCode::D, true);
    sys.update(kDt);
    CHECK(!sys.isTriggered("Dash"_action));
    sys.pushKey(KeyCode::D, false);
    sys.pushKey(KeyCode::D, true);
    sys.update(kDt);
    CHECK(sys.isTriggered("Dash"_action));
}

TEST_CASE(mouseAndStickSources) {
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Look", ValueType::Axis2D));
    sys.registerAction(InputActionDesc::make("Zoom", ValueType::Axis1D));
    sys.registerAction(InputActionDesc::make("Fire", ValueType::Bool));
    MappingContext ctx("Ctx");
    ctx.map("Look"_action, InputSource::mouseDelta()).modifier(Modifier::sensitivity(0.1f, -0.1f));
    ctx.map("Zoom"_action, InputSource::mouseAxis(MouseAxis::WheelY));
    ctx.map("Fire"_action, InputSource::mouseButton(MouseButton::Left));
    sys.addMappingContext(ctx, 0);

    sys.pushMouseMotion(10.0f, 5.0f);
    sys.pushMouseMotion(10.0f, 5.0f); // high-frequency events accumulate in the frame
    sys.pushMouseWheel(0.0f, 2.0f);
    sys.pushMouseButton(MouseButton::Left, true);
    sys.update(kDt);
    CHECK_NEAR(sys.actionValue("Look"_action).x, 2.0, 1e-5);
    CHECK_NEAR(sys.actionValue("Look"_action).y, -1.0, 1e-5);
    CHECK_NEAR(sys.actionValue("Zoom"_action).x, 2.0, 1e-6);
    CHECK(sys.isTriggered("Fire"_action));
    sys.update(kDt);
    CHECK(sys.wasCompleted("Look"_action)); // deltas are per frame
    CHECK(sys.isTriggered("Fire"_action));  // buttons are state
    sys.pushMousePosition(320.0f, 200.0f);
    sys.update(kDt);
    CHECK_NEAR(sys.readSource(0, InputSource::mouseAxis(MouseAxis::PositionX)).x, 320.0, 1e-6);

    // Gamepad stick with dead zone and triggers via half axes.
    VirtualDeviceBackend pads;
    sys.addBackend(pads);
    const DeviceId pad = pads.addGamepad(ControllerFamily::Xbox);
    sys.registerAction(InputActionDesc::make("Move", ValueType::Axis2D));
    sys.registerAction(InputActionDesc::make("Accelerate", ValueType::Axis1D));
    MappingContext gp("Gamepad");
    gp.map("Move"_action, InputSource::gamepadStick(GamepadStick::Left)).modifier(Modifier::deadZone(0.2f, 1.0f));
    gp.map("Accelerate"_action, InputSource::gamepadAxis(GamepadAxis::RightTrigger));
    sys.addMappingContext(gp, 1);
    pads.gamepadAxis(pad, GamepadAxis::LeftX, 0.15f);
    sys.update(kDt);
    CHECK(sys.actionPhase("Move"_action) == ActionPhase::None);
    pads.gamepadAxis(pad, GamepadAxis::LeftX, 0.6f);
    pads.gamepadAxis(pad, GamepadAxis::RightTrigger, 0.75f);
    sys.update(kDt);
    CHECK_NEAR(sys.actionValue("Move"_action).x, 0.5, 1e-6);
    CHECK_NEAR(sys.actionValue("Accelerate"_action).x, 0.75, 1e-6);
}

TEST_CASE(zeroAllocationInUpdate) {
    InputSystem sys;
    VirtualDeviceBackend pads(8192);
    sys.addBackend(pads);
    const DeviceId pad = pads.addGamepad(ControllerFamily::PlayStation);
    const DeviceId stick = pads.addJoystick(JoystickKind::FlightStick, 16, 64, 1);
    for (int i = 0; i < 64; ++i) {
        char name[32];
        std::snprintf(name, sizeof(name), "Action%d", i);
        InputActionDesc d = InputActionDesc::make(name, i % 3 == 0 ? ValueType::Axis2D : ValueType::Bool);
        if (i % 5 == 0) {
            d.trigger(Trigger::hold(0.2f));
        }
        if (i % 7 == 0) {
            d.modifier(Modifier::smooth(0.05f));
        }
        sys.registerAction(d);
    }
    sys.registerAction(InputActionDesc::make("Combo", ValueType::Bool)
                           .trigger(Trigger::combo().then(makeActionId("Action1")).then(makeActionId("Action2"))));
    MappingContext ctx("Bench");
    for (int i = 0; i < 64; ++i) {
        char name[32];
        std::snprintf(name, sizeof(name), "Action%d", i);
        const ActionId id = makeActionId(name);
        ctx.map(id, InputSource::key(static_cast<KeyCode>(4 + (i % 26))))
            .modifier(Modifier::deadZone(0.1f, 1.0f))
            .trigger(i % 2 ? Trigger::pressed() : Trigger::pulse(0.1f));
        ctx.map(id, i % 3 == 0 ? InputSource::gamepadStick(GamepadStick::Left)
                               : InputSource::gamepadButton(static_cast<GamepadButton>(i % 15)));
        ctx.map(id, InputSource::joystickAxis(static_cast<std::uint8_t>(i % 16), AxisHalf::Positive));
    }
    ctx.map(makeActionId("Action3"), InputSource::key(KeyCode::LeftShift)).trigger(Trigger::chord(makeActionId("Action1")));
    sys.addMappingContext(ctx, 0);
    sys.addMappingContext(ctx, 0, 1); // same context, second player
    frames(sys, 4);                   // warm-up: builds the flattened tables

    cypylor_test::AllocationScope scope;
    for (int f = 0; f < 2000; ++f) {
        sys.pushKey(static_cast<KeyCode>(4 + (f % 26)), (f / 26) % 2 == 0);
        sys.pushMouseMotion(1.0f, -1.0f);
        sys.pushTouch(f % 20 == 0 ? TouchPhase::Down : (f % 20 == 10 ? TouchPhase::Up : TouchPhase::Move), 1,
                      0.5f + 0.001f * static_cast<float>(f % 20), 0.5f);
        pads.gamepadAxis(pad, GamepadAxis::LeftX, static_cast<float>((f % 50) - 25) / 25.0f);
        pads.gamepadButton(pad, static_cast<GamepadButton>(f % 15), f % 2 == 0);
        pads.joystickAxis(stick, static_cast<std::uint8_t>(f % 16), static_cast<float>(f % 10) / 10.0f);
        sys.update(kDt);
    }
    const std::uint64_t allocations = scope.allocations();
    std::printf("    allocations during 2000 updates: %llu\n", static_cast<unsigned long long>(allocations));
    CHECK_EQ(allocations, 0u);
    CHECK(sys.stats().activeBindings > 300u);
    CHECK_EQ(sys.stats().droppedEvents, 0u);
}

TEST_CASE(otherContextLeavesHeldKeysAlone) {
    // Adding or removing a context must not restart the bindings of the others: a held key
    // does not fire Pressed again and its Hold keeps counting.
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Fire", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Charge", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Menu", ValueType::Bool));
    MappingContext play("Play");
    play.map("Fire"_action, InputSource::key(KeyCode::Space)).trigger(Trigger::pressed());
    play.map("Charge"_action, InputSource::key(KeyCode::Num3)).trigger(Trigger::hold(0.5f));
    MappingContext menu("Menu");
    menu.map("Menu"_action, InputSource::key(KeyCode::Escape));
    sys.addMappingContext(play, 0);

    sys.pushKey(KeyCode::Space, true);
    sys.pushKey(KeyCode::Num3, true);
    sys.update(kDt);
    CHECK(sys.isTriggered("Fire"_action));
    int fired = 1;
    int firstCharge = -1;
    for (int f = 2; f <= 45; ++f) {
        if (f == 10) {
            CHECK(sys.addMappingContext(menu, 10).isOk());
        }
        if (f == 20) {
            CHECK(sys.removeMappingContext(menu.id()).isOk());
        }
        sys.update(kDt);
        fired += sys.isTriggered("Fire"_action) ? 1 : 0;
        if (firstCharge < 0 && sys.isTriggered("Charge"_action)) {
            firstCharge = f;
        }
    }
    CHECK_EQ(fired, 1);
    CHECK_EQ(firstCharge, 30);
    CHECK(sys.stats().rebuilds >= 3u);
}

TEST_CASE(mouseFloodDoesNotDropTheKeyRelease) {
    // A long frame with a fast mouse: far more moves than the queue holds. They are folded,
    // and the key release that follows is still there.
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Look", ValueType::Axis2D));
    sys.registerAction(InputActionDesc::make("Jump", ValueType::Bool));
    MappingContext ctx("Ctx");
    ctx.map("Look"_action, InputSource::mouseDelta());
    ctx.map("Jump"_action, InputSource::key(KeyCode::Space));
    sys.addMappingContext(ctx, 0);

    sys.pushKey(KeyCode::Space, true);
    sys.update(kDt);
    CHECK(sys.isTriggered("Jump"_action));

    const int moves = 20000;
    for (int i = 0; i < moves; ++i) {
        sys.pushMousePosition(static_cast<float>(i), 1.0f);
        sys.pushMouseMotion(1.0f, 0.5f);
    }
    sys.pushKey(KeyCode::Space, false);
    sys.update(kDt);
    CHECK_EQ(sys.stats().droppedEvents, 0u);
    CHECK_NEAR(sys.actionValue("Look"_action).x, static_cast<double>(moves), 1e-3);
    CHECK_NEAR(sys.actionValue("Look"_action).y, 0.5 * static_cast<double>(moves), 1e-3);
    CHECK(!sys.isTriggered("Jump"_action));

    // The order with a button is kept: a move, a click, a move stay three events.
    sys.pushMouseMotion(1.0f, 0.0f);
    sys.pushMouseButton(MouseButton::Left, true);
    sys.pushMouseMotion(2.0f, 0.0f);
    sys.update(kDt);
    CHECK_NEAR(sys.actionValue("Look"_action).x, 3.0, 1e-5);
}

TEST_CASE(backendLifetime) {
    // Backend destroyed before the system: it detaches itself and its devices disconnect.
    InputSystem sys;
    {
        VirtualDeviceBackend pads;
        CHECK(sys.addBackend(pads).isOk());
        CHECK(pads.host() == &sys);
        pads.addGamepad(ControllerFamily::Xbox);
        sys.update(kDt);
        CHECK_EQ(sys.devices().connectedCount(DeviceKind::Gamepad), 1u);
    }
    sys.update(kDt);
    CHECK_EQ(sys.devices().connectedCount(DeviceKind::Gamepad), 0u);

    // System destroyed before the backend: the backend is shut down and can be reused.
    VirtualDeviceBackend pads;
    {
        InputSystem first;
        CHECK(first.addBackend(pads).isOk());
        InputSystem other;
        CHECK(other.addBackend(pads).code() == StatusCode::AlreadyExists);
    }
    CHECK(!pads.initialized());
    CHECK(pads.host() == nullptr);
    InputSystem second;
    CHECK(second.addBackend(pads).isOk());
    second.removeBackend(pads);
    CHECK(pads.host() == nullptr);
}

int main() {
    RUN_TEST(downTriggerPhases);
    RUN_TEST(wasdCompositeAndAccumulation);
    RUN_TEST(modifiers);
    RUN_TEST(modifierMemoIsExact);
    RUN_TEST(timedTriggers);
    RUN_TEST(contextPriorityAndConsumption);
    RUN_TEST(chordsAndBlockers);
    RUN_TEST(combos);
    RUN_TEST(actionLevelTriggersAndRuntimeEdits);
    RUN_TEST(releaseTriggersOnTheAction);
    RUN_TEST(pressedAgainInOneFrame);
    RUN_TEST(tapsInTwoFramesInARow);
    RUN_TEST(pressedAgainKeepsTheRest);
    RUN_TEST(mouseAndStickSources);
    RUN_TEST(zeroAllocationInUpdate);
    RUN_TEST(otherContextLeavesHeldKeysAlone);
    RUN_TEST(mouseFloodDoesNotDropTheKeyRelease);
    RUN_TEST(backendLifetime);
    return cypylor_test::finish("EnhancedInputRegression");
}
