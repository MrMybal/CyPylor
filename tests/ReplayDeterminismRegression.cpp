// CyPylor - Jalon 1: record -> save -> load -> replay, bit-exact over 5000 fixed ticks, with zero
// allocation inside InputSystem::update() while recording.
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "support/AllocationTracker.h"
#include "support/TestHarness.h"

#include "cypylor/CyPylor.h"

#include <vector>

using namespace cypylor;
using namespace cypylor::literals;

namespace {

constexpr float kDt = 1.0f / 60.0f;
constexpr int kTicks = 5000;

/// Deterministic PCG-like generator (no <random>: identical everywhere).
struct Lcg {
    std::uint64_t state;
    std::uint32_t next() noexcept {
        state = state * 6364136223846793005ull + 1442695040888963407ull;
        return static_cast<std::uint32_t>(state >> 33);
    }
    float unit() noexcept { return static_cast<float>(next() % 2001u) / 1000.0f - 1.0f; }
    bool chance(std::uint32_t percent) noexcept { return next() % 100u < percent; }
};

/// Same game setup for the recording and the replaying system.
struct Game {
    MappingContext onFoot{"OnFoot"};
    MappingContext vehicle{"Vehicle"};
    MappingContext touch{"Touch"};
    MappingContext flight{"Flight"};

    void configure(InputSystem& sys) {
        sys.registerAction(InputActionDesc::make("Move", ValueType::Axis2D).accumulate(Accumulation::Cumulative));
        sys.registerAction(InputActionDesc::make("Look", ValueType::Axis2D).modifier(Modifier::smooth(0.05f)));
        sys.registerAction(InputActionDesc::make("Jump", ValueType::Bool));
        sys.registerAction(InputActionDesc::make("Sprint", ValueType::Bool));
        sys.registerAction(InputActionDesc::make("Charge", ValueType::Bool).trigger(Trigger::hold(0.3f)));
        sys.registerAction(InputActionDesc::make("Burst", ValueType::Bool));
        sys.registerAction(InputActionDesc::make("Throttle", ValueType::Axis1D));
        sys.registerAction(InputActionDesc::make("Zoom", ValueType::Axis1D));
        sys.registerAction(InputActionDesc::make("Select", ValueType::Bool));
        sys.registerAction(InputActionDesc::make("Pitch", ValueType::Axis1D).modifier(Modifier::responseCurve(2.0f)));
        sys.registerAction(InputActionDesc::make("Special", ValueType::Bool)
                               .trigger(Trigger::combo().then("Jump"_action).then("Burst"_action, 0.5f)));
        sys.registerAction(InputActionDesc::make("Grab", ValueType::Axis1D));

        onFoot.map("Move"_action, InputSource::key(KeyCode::W)).modifier(Modifier::swizzleAxes());
        onFoot.map("Move"_action, InputSource::key(KeyCode::S)).modifier(Modifier::swizzleAxes()).modifier(Modifier::negate());
        onFoot.map("Move"_action, InputSource::key(KeyCode::D));
        onFoot.map("Move"_action, InputSource::key(KeyCode::A)).modifier(Modifier::negate());
        onFoot.map("Move"_action, InputSource::gamepadStick(GamepadStick::Left)).modifier(Modifier::deadZone(0.15f, 1.0f));
        onFoot.map("Look"_action, InputSource::mouseDelta()).modifier(Modifier::sensitivity(0.02f, -0.02f));
        onFoot.map("Look"_action, InputSource::gamepadStick(GamepadStick::Right)).modifier(Modifier::scaleByDeltaTime());
        onFoot.map("Jump"_action, InputSource::key(KeyCode::Space)).trigger(Trigger::pressed());
        onFoot.map("Jump"_action, InputSource::gamepadButton(GamepadButton::South)).trigger(Trigger::pressed());
        onFoot.map("Sprint"_action, InputSource::key(KeyCode::LeftShift));
        onFoot.map("Charge"_action, InputSource::mouseButton(MouseButton::Right));
        onFoot.map("Burst"_action, InputSource::gamepadButton(GamepadButton::West)).trigger(Trigger::pulse(0.1f, true, 4));
        onFoot.map("Burst"_action, InputSource::key(KeyCode::E)).trigger(Trigger::doubleTap());
        vehicle.map("Throttle"_action, InputSource::key(KeyCode::W));
        vehicle.map("Throttle"_action, InputSource::gamepadAxis(GamepadAxis::RightTrigger));
        touch.map("Zoom"_action, InputSource::gesture(GestureType::Pinch));
        touch.map("Select"_action, InputSource::gesture(GestureType::Tap));
        touch.map("Grab"_action, InputSource::xrAxis(XrHand::Right, XrAxis::Squeeze));
        flight.map("Pitch"_action, InputSource::joystickAxis(1));
        flight.map("Jump"_action, InputSource::joystickHat(0, kHatUp));

        for (PlayerIndex p = 0; p < 4; ++p) {
            sys.addMappingContext(onFoot, 0, p);
            sys.addMappingContext(flight, 1, p);
        }
        sys.addMappingContext(touch, 5, 0);
    }
};

struct Producer {
    VirtualDeviceBackend pads{16384};
    VirtualXrInputSource xr;
    Lcg rng{0xC0FFEEull};
    DeviceId gamepads[4]{};
    DeviceId hotas{};
    bool vehicleOn = false;
    bool touching = false;

    void tick(InputSystem& sys, Game& game, int t) {
        // Hot-plug schedule.
        if (t == 0) {
            for (auto& g : gamepads) {
                g = pads.addGamepad(ControllerFamily::PlayStation);
            }
            hotas = pads.addJoystick(JoystickKind::FlightStick, 4, 32, 1);
        }
        if (t == 1500) {
            pads.removeDevice(gamepads[2]);
        }
        if (t == 1800) {
            gamepads[2] = pads.addGamepad(ControllerFamily::Xbox);
        }
        if (t == 2500) {
            sys.assignDevice(hotas, 3);
        }
        // Context switches are part of the deterministic schedule (same calls at replay).
        if (t % 700 == 350) {
            vehicleOn = !vehicleOn;
            if (vehicleOn) {
                sys.addMappingContext(game.vehicle, 10, 0);
            } else {
                sys.removeMappingContext(game.vehicle.id(), 0);
            }
        }

        static const KeyCode keys[] = {KeyCode::W, KeyCode::A, KeyCode::S, KeyCode::D,
                                       KeyCode::Space, KeyCode::LeftShift, KeyCode::E};
        for (const KeyCode k : keys) {
            if (rng.chance(4)) {
                sys.pushKey(k, rng.chance(50));
            }
        }
        if (rng.chance(30)) {
            sys.pushMouseMotion(rng.unit() * 20.0f, rng.unit() * 20.0f);
        }
        if (rng.chance(3)) {
            sys.pushMouseButton(MouseButton::Right, rng.chance(50));
        }
        for (const DeviceId g : gamepads) {
            if (rng.chance(20)) {
                pads.gamepadAxis(g, static_cast<GamepadAxis>(rng.next() % kGamepadAxisCount), rng.unit());
            }
            if (rng.chance(5)) {
                pads.gamepadButton(g, rng.chance(50) ? GamepadButton::South : GamepadButton::West, rng.chance(50));
            }
        }
        if (rng.chance(15)) {
            pads.joystickAxis(hotas, 1, rng.unit());
        }
        if (rng.chance(3)) {
            pads.joystickHat(hotas, 0, rng.chance(50) ? kHatUp : kHatCentered);
        }
        // Pinches and taps.
        if (!touching && rng.chance(2)) {
            sys.pushTouch(TouchPhase::Down, 1, 0.4f, 0.5f);
            if (rng.chance(50)) {
                sys.pushTouch(TouchPhase::Down, 2, 0.6f, 0.5f);
            }
            touching = true;
        } else if (touching) {
            if (rng.chance(20)) {
                sys.pushTouch(TouchPhase::Up, 1, 0.4f, 0.5f);
                sys.pushTouch(TouchPhase::Up, 2, 0.6f, 0.5f);
                touching = false;
            } else {
                const float spread = 0.1f + 0.05f * (rng.unit() + 1.0f);
                sys.pushTouch(TouchPhase::Move, 1, 0.5f - spread, 0.5f);
                sys.pushTouch(TouchPhase::Move, 2, 0.5f + spread, 0.5f);
            }
        }
        // XR controller.
        XrControllerState& right = xr.state(XrHand::Right);
        right.active = t > 100 && t < 4000;
        if (rng.chance(10)) {
            right.axes[static_cast<int>(XrAxis::Squeeze)] = (rng.unit() + 1.0f) * 0.5f;
            right.aim.valid = true;
            right.aim.position = Vec3{rng.unit(), 1.5f, rng.unit()};
        }
    }
};

} // namespace

TEST_CASE(recordAndReplayBitExact) {
    // ---- record -------------------------------------------------------------------------------
    Game gameA;
    InputSystem recordSys;
    gameA.configure(recordSys);
    Producer producer;
    recordSys.addBackend(producer.pads);
    recordSys.attachXrSource(producer.xr);
    InputRecorder recorder;
    recorder.start(kTicks + 16, 200000);
    recordSys.setRecorder(&recorder);

    std::vector<std::uint64_t> liveHashes;
    liveHashes.reserve(kTicks);
    std::uint64_t updateAllocations = 0;
    int specials = 0;
    int zooms = 0;
    for (int t = 0; t < kTicks; ++t) {
        producer.tick(recordSys, gameA, t);
        cypylor_test::AllocationScope scope;
        recordSys.update(kDt);
        if (t > 0) {
            updateAllocations += scope.allocations(); // tick 0 builds the binding tables
        }
        liveHashes.push_back(recordSys.stateHash());
        specials += recordSys.isTriggered("Special"_action) ? 1 : 0;
        zooms += recordSys.actionValue("Zoom"_action).asBool() ? 1 : 0;
    }
    recordSys.setRecorder(nullptr);
    std::printf("    recorded %zu ticks, %zu events, %d combos, %d pinch frames, %llu allocations in update()\n",
                recorder.recording().ticks.size(), recorder.recording().events.size(), specials, zooms,
                static_cast<unsigned long long>(updateAllocations));
    CHECK(!recorder.overflowed());
    CHECK_EQ(recorder.recording().ticks.size(), static_cast<std::size_t>(kTicks));
    CHECK(recorder.recording().events.size() > 10000u);
    CHECK_EQ(updateAllocations, 0u);
    CHECK(zooms > 0);

    // ---- save / load ----------------------------------------------------------------------------
    std::vector<std::uint8_t> blob;
    CHECK(recorder.recording().save(blob).isOk());
    InputRecording loaded;
    CHECK(loaded.load(blob).isOk());
    CHECK_EQ(loaded.ticks.size(), recorder.recording().ticks.size());
    CHECK_EQ(loaded.events.size(), recorder.recording().events.size());

    // ---- replay (no backend, no XR source: everything comes from the recording) ---------------
    auto replay = [&](const InputRecording& rec, std::vector<std::uint64_t>* hashes) {
        Game game;
        InputSystem sys;
        game.configure(sys);
        InputPlayer player(rec);
        // Context switches are application calls, not input: the replaying app repeats them.
        bool vehicleOn = false;
        int t = 0;
        while (!player.finished()) {
            if (t % 700 == 350) {
                vehicleOn = !vehicleOn;
                if (vehicleOn) {
                    sys.addMappingContext(game.vehicle, 10, 0);
                } else {
                    sys.removeMappingContext(game.vehicle.id(), 0);
                }
            }
            player.step(sys);
            if (hashes) {
                hashes->push_back(sys.stateHash());
            }
            ++t;
        }
        return player.firstDivergentTick();
    };

    std::vector<std::uint64_t> replayHashes;
    replayHashes.reserve(kTicks);
    CHECK_EQ(replay(loaded, &replayHashes), -1);
    CHECK(replayHashes == liveHashes);
    // A second replay is identical as well.
    std::vector<std::uint64_t> secondHashes;
    CHECK_EQ(replay(loaded, &secondHashes), -1);
    CHECK(secondHashes == liveHashes);

    // ---- tampering is detected ------------------------------------------------------------------
    InputRecording tampered = loaded;
    std::size_t target = 0;
    for (std::size_t i = tampered.events.size() / 2; i < tampered.events.size(); ++i) {
        if (tampered.events[i].type == RawEventType::Key) {
            target = i;
            break;
        }
    }
    tampered.events[target].code = static_cast<std::uint16_t>(KeyCode::Space);
    tampered.events[target].flags = 1;
    const std::int64_t divergence = replay(tampered, nullptr);
    CHECK(divergence > 0);
    std::printf("    tampered event %zu -> divergence detected at tick %lld\n", target,
                static_cast<long long>(divergence));

    blob[blob.size() / 2] ^= 0x01;
    InputRecording corrupted;
    CHECK(corrupted.load(blob).code() == StatusCode::ChecksumMismatch);
}

TEST_CASE(recorderCapacityIsBounded) {
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Jump", ValueType::Bool));
    MappingContext ctx("Ctx");
    ctx.map("Jump"_action, InputSource::key(KeyCode::Space));
    sys.addMappingContext(ctx, 0);
    InputRecorder recorder;
    recorder.start(10, 4);
    sys.setRecorder(&recorder);
    for (int i = 0; i < 8; ++i) {
        sys.pushKey(KeyCode::Space, i % 2 == 0);
        sys.update(kDt);
    }
    CHECK(recorder.overflowed());
    CHECK(!recorder.isRecording());
    CHECK_EQ(recorder.recording().events.size(), 4u);

    InputRecorder growing;
    growing.start(2, 2, true);
    sys.setRecorder(&growing);
    for (int i = 0; i < 8; ++i) {
        sys.pushKey(KeyCode::Space, i % 2 == 0);
        sys.update(kDt);
    }
    CHECK(!growing.overflowed());
    CHECK_EQ(growing.recording().ticks.size(), 8u);
    const InputRecording taken = growing.takeRecording();
    CHECK_EQ(taken.events.size(), 8u);
    CHECK(!growing.isRecording());
    sys.setRecorder(nullptr);
}

int main() {
    RUN_TEST(recordAndReplayBitExact);
    RUN_TEST(recorderCapacityIsBounded);
    return cypylor_test::finish("ReplayDeterminismRegression");
}
