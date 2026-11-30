// CyPylor - Jalon 3: per-frame cost of InputSystem::update() for 256 actions x 4 players, with
// the allocation proof. Opt-in (CYPYLOR_BUILD_MEASUREMENTS=ON).
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "support/AllocationTracker.h"
#include "support/TestHarness.h"

#include "cypylor/CyPylor.h"

#include <cysokl/types/Random.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

using namespace cypylor;

namespace {

constexpr float kDt = 1.0f / 60.0f;
constexpr int kActions = 256;
constexpr int kPlayers = 4;
constexpr int kWarmup = 200;
constexpr int kFrames = 10000;

struct Result {
    double avgUs = 0.0;
    double p50Us = 0.0;
    double p99Us = 0.0;
    double maxUs = 0.0;
    std::uint64_t allocations = 0;
    std::uint32_t bindings = 0;
};

Result run(bool withRecorder) {
    InputSystem sys;
    VirtualDeviceBackend pads(16384);
    sys.addBackend(pads);
    DeviceId gamepads[kPlayers];
    for (auto& g : gamepads) {
        g = pads.addGamepad(ControllerFamily::Xbox);
    }

    MappingContext gameplay("Gameplay", kActions * 3);
    MappingContext overlay("Overlay", 64);
    std::vector<ActionId> ids;
    for (int i = 0; i < kActions; ++i) {
        char name[32];
        std::snprintf(name, sizeof(name), "Action%03d", i);
        const ValueType type = i % 4 == 0 ? ValueType::Axis2D : (i % 4 == 1 ? ValueType::Axis1D : ValueType::Bool);
        InputActionDesc d = InputActionDesc::make(name, type);
        if (i % 16 == 3) {
            d.trigger(Trigger::hold(0.25f));
        }
        if (i % 32 == 5) {
            d.trigger(Trigger::combo().then(makeActionId("Action002")).then(makeActionId("Action006"), 0.4f));
        }
        sys.registerAction(d);
        ids.push_back(d.id);
        const ActionId id = d.id;
        gameplay.map(id, InputSource::key(static_cast<KeyCode>(4 + i % 60)))
            .trigger(i % 3 == 0 ? Trigger::pressed() : Trigger::down());
        if (type == ValueType::Axis2D) {
            gameplay.map(id, InputSource::gamepadStick(i % 8 == 0 ? GamepadStick::Left : GamepadStick::Right))
                .modifier(Modifier::deadZone(0.15f, 1.0f))
                .modifier(Modifier::responseCurve(1.5f, 1.5f));
        } else {
            gameplay.map(id, InputSource::gamepadButton(static_cast<GamepadButton>(i % 15)))
                .trigger(i % 5 == 0 ? Trigger::tap(0.2f) : Trigger::down());
        }
        gameplay.map(id, InputSource::gamepadAxis(GamepadAxis::RightTrigger, AxisHalf::Positive))
            .modifier(Modifier::smooth(0.05f));
        if (i % 8 == 0) {
            overlay.map(id, InputSource::key(static_cast<KeyCode>(4 + (i + 7) % 26)));
        }
    }
    for (PlayerIndex p = 0; p < kPlayers; ++p) {
        sys.addMappingContext(gameplay, 0, p);
        sys.addMappingContext(overlay, 10, p);
    }

    InputRecorder recorder;
    if (withRecorder) {
        recorder.start(kWarmup + kFrames + 8, (kWarmup + kFrames) * 16);
        sys.setRecorder(&recorder);
    }

    // One draw per statement: draws inside one argument list would be unsequenced.
    cysokl::Pcg32 rng(12345u, 0u);
    auto rnd = [&rng](std::uint32_t bound) { return rng.nextBounded(bound); };
    std::vector<double> samples;
    samples.reserve(kFrames);
    std::uint64_t allocations = 0;
    for (int f = 0; f < kWarmup + kFrames; ++f) {
        const auto key = static_cast<KeyCode>(4 + rnd(60));
        const bool keyDown = rnd(2) == 0;
        sys.pushKey(key, keyDown);
        const float dx = static_cast<float>(rnd(21)) - 10.0f;
        const float dy = static_cast<float>(rnd(21)) - 10.0f;
        sys.pushMouseMotion(dx, dy);
        for (const DeviceId g : gamepads) {
            const auto axis = static_cast<GamepadAxis>(rnd(static_cast<std::uint32_t>(kGamepadAxisCount)));
            const float value = static_cast<float>(rnd(2001)) / 1000.0f - 1.0f;
            pads.gamepadAxis(g, axis, value);
            const auto button = static_cast<GamepadButton>(rnd(15));
            const bool down = rnd(2) == 0;
            pads.gamepadButton(g, button, down);
        }
        cypylor_test::AllocationScope scope;
        const auto t0 = std::chrono::steady_clock::now();
        sys.update(kDt);
        const auto t1 = std::chrono::steady_clock::now();
        if (f >= kWarmup) {
            allocations += scope.allocations();
            samples.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
        }
    }
    sys.setRecorder(nullptr);

    Result r;
    double sum = 0.0;
    for (double s : samples) {
        sum += s;
    }
    r.avgUs = sum / static_cast<double>(samples.size());
    std::sort(samples.begin(), samples.end());
    r.p50Us = samples[samples.size() / 2];
    r.p99Us = samples[samples.size() * 99 / 100];
    r.maxUs = samples.back();
    r.allocations = allocations;
    r.bindings = sys.stats().activeBindings;
    return r;
}

} // namespace

int main() {
    std::printf("CyPylor measurements: %d actions x %d players, %d frames (after %d warm-up)\n", kActions,
                kPlayers, kFrames, kWarmup);
    const Result live = run(false);
    const Result rec = run(true);
    std::printf("  update()            : avg %8.2f us | p50 %8.2f us | p99 %8.2f us | max %8.2f us | %u bindings | %llu allocations\n",
                live.avgUs, live.p50Us, live.p99Us, live.maxUs, live.bindings,
                static_cast<unsigned long long>(live.allocations));
    std::printf("  update() + recorder : avg %8.2f us | p50 %8.2f us | p99 %8.2f us | max %8.2f us | %u bindings | %llu allocations\n",
                rec.avgUs, rec.p50Us, rec.p99Us, rec.maxUs, rec.bindings,
                static_cast<unsigned long long>(rec.allocations));
    CHECK_EQ(live.allocations, 0u);
    CHECK_EQ(rec.allocations, 0u);
    CHECK(live.bindings >= static_cast<std::uint32_t>(kActions * 3 * kPlayers));
    // Generous budget (shared CI machines): a 60 Hz frame is 16 667 us.
    CHECK(live.avgUs < 2000.0);
    return cypylor_test::finish("Measurements");
}
