// CyPylor example - fixed-step loop with InputRecorder / InputPlayer. The same loop drives the
// simulation (e.g. Cyphys PhysicsWorld::step(dt)) from the replayed actions: identical inputs and
// dt give identical action states, verified tick by tick with stateHash().
#include <cypylor/CyPylor.h>

#include <cstdio>
#include <vector>

using namespace cypylor;
using namespace cypylor::literals;

namespace {
constexpr float kFixedDt = 1.0f / 120.0f;

struct Body { // stand-in for a physics body driven by input
    float x = 0.0f;
    float vx = 0.0f;
    void step(float thrust, bool jump, float dt) {
        vx += (thrust * 20.0f - vx * 2.0f) * dt;
        if (jump) {
            vx += 5.0f;
        }
        x += vx * dt;
    }
};

void configure(InputSystem& input, MappingContext& ctx) {
    input.registerAction(InputActionDesc::make("Thrust", ValueType::Axis1D).modifier(Modifier::smooth(0.1f)));
    input.registerAction(InputActionDesc::make("Jump", ValueType::Bool));
    ctx.map("Thrust"_action, InputSource::key(KeyCode::D));
    ctx.map("Thrust"_action, InputSource::key(KeyCode::A)).modifier(Modifier::negate());
    ctx.map("Jump"_action, InputSource::key(KeyCode::Space)).trigger(Trigger::pressed());
    input.addMappingContext(ctx, 0);
}
} // namespace

int main() {
    // ---- live session, recorded -----------------------------------------------------------------
    InputSystem live;
    MappingContext liveCtx("Game");
    configure(live, liveCtx);
    InputRecorder recorder;
    recorder.start(1200, 4096);
    live.setRecorder(&recorder);
    Body liveBody;
    for (int tick = 0; tick < 1200; ++tick) {
        if (tick % 240 == 10) live.pushKey(KeyCode::D, true);
        if (tick % 240 == 130) live.pushKey(KeyCode::D, false);
        if (tick % 240 == 150) live.pushKey(KeyCode::A, true);
        if (tick % 240 == 200) live.pushKey(KeyCode::A, false);
        if (tick % 300 == 77) live.pushKey(KeyCode::Space, true);
        if (tick % 300 == 80) live.pushKey(KeyCode::Space, false);
        live.update(kFixedDt);
        liveBody.step(live.actionValue("Thrust"_action).x, live.isTriggered("Jump"_action), kFixedDt);
    }
    live.setRecorder(nullptr);

    std::vector<std::uint8_t> file;
    recorder.recording().save(file);
    std::printf("recorded %zu ticks, %zu raw events, %zu bytes, body.x = %.6f\n", recorder.recording().ticks.size(),
                recorder.recording().events.size(), file.size(), static_cast<double>(liveBody.x));

    // ---- replay into a fresh system ---------------------------------------------------------------
    InputRecording loaded;
    if (!loaded.load(file).isOk()) {
        std::printf("load failed\n");
        return 1;
    }
    InputSystem replay;
    MappingContext replayCtx("Game");
    configure(replay, replayCtx);
    InputPlayer player(loaded);
    Body replayBody;
    while (player.step(replay)) {
        replayBody.step(replay.actionValue("Thrust"_action).x, replay.isTriggered("Jump"_action), kFixedDt);
    }
    std::printf("replayed: verified=%s, body.x = %.6f, bit-exact=%s\n", player.verified() ? "yes" : "no",
                static_cast<double>(replayBody.x), replayBody.x == liveBody.x ? "yes" : "no");
    return player.verified() && replayBody.x == liveBody.x ? 0 : 1;
}
