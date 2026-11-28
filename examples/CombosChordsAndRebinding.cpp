// CyPylor example - chords (Shift+F), combos (Light, Light, Heavy), live rebinding with conflict
// resolution, and saving the user profile with the autonomous text codec.
#include <cypylor/CyPylor.h>

#include <cstdio>
#include <string>

using namespace cypylor;
using namespace cypylor::literals;

int main() {
    const float dt = 1.0f / 60.0f;
    InputSystem input;
    VirtualDeviceBackend devices;
    input.addBackend(devices);
    const DeviceId pad = devices.addGamepad(ControllerFamily::PlayStation, "DualSense");

    input.registerAction(InputActionDesc::make("Shift", ValueType::Bool));
    input.registerAction(InputActionDesc::make("Use", ValueType::Bool));
    input.registerAction(InputActionDesc::make("Inspect", ValueType::Bool));
    input.registerAction(InputActionDesc::make("Light", ValueType::Bool));
    input.registerAction(InputActionDesc::make("Heavy", ValueType::Bool));
    input.registerAction(InputActionDesc::make("Finisher", ValueType::Bool)
                             .trigger(Trigger::combo().then("Light"_action).then("Light"_action, 0.4f).then("Heavy"_action, 0.4f)));

    MappingContext ctx("Combat");
    ctx.map("Shift"_action, InputSource::key(KeyCode::LeftShift));
    ctx.map("Use"_action, InputSource::key(KeyCode::F)).trigger(Trigger::chordBlocker("Shift"_action));
    ctx.map("Inspect"_action, InputSource::key(KeyCode::F)).trigger(Trigger::chord("Shift"_action));
    ctx.map("Light"_action, InputSource::gamepadButton(GamepadButton::West)).trigger(Trigger::pressed());
    ctx.map("Heavy"_action, InputSource::gamepadButton(GamepadButton::North)).trigger(Trigger::pressed());
    input.addMappingContext(ctx, 0);
    input.update(dt);

    // --- chord ------------------------------------------------------------------------------
    input.pushKey(KeyCode::F, true);
    input.update(dt);
    std::printf("F       -> Use=%d Inspect=%d\n", input.isTriggered("Use"_action), input.isTriggered("Inspect"_action));
    input.pushKey(KeyCode::LeftShift, true);
    input.update(dt);
    std::printf("Shift+F -> Use=%d Inspect=%d\n", input.isTriggered("Use"_action), input.isTriggered("Inspect"_action));
    input.pushKey(KeyCode::F, false);
    input.pushKey(KeyCode::LeftShift, false);
    input.update(dt);

    // --- combo ------------------------------------------------------------------------------
    const GamepadButton sequence[] = {GamepadButton::West, GamepadButton::West, GamepadButton::North};
    for (const GamepadButton b : sequence) {
        devices.gamepadButton(pad, b, true);
        input.update(dt);
        std::printf("%-6s -> Finisher %s\n", gamepadButtonName(b), actionPhaseName(input.actionPhase("Finisher"_action)));
        devices.gamepadButton(pad, b, false);
        for (int i = 0; i < 6; ++i) {
            input.update(dt);
        }
    }

    // --- live rebinding: "press a key for Use" -----------------------------------------------
    BindingProfile profile("Player One");
    input.beginCapture();
    input.pushKey(KeyCode::LeftShift, true); // the player presses Shift...
    input.update(dt);
    std::printf("captured: ");
    char text[64];
    formatInputSource(input.capturedSource(), text);
    std::printf("%s\n", text);
    MappingContext* scope[] = {&ctx};
    BindingConflict conflict;
    Status s = Rebinder::rebind(ctx, "Use"_action, 0, input.capturedSource(), ConflictPolicy::Reject, scope, &profile, &conflict);
    std::printf("rebind Use -> Shift with Reject: %s\n", toString(s.code()));
    s = Rebinder::rebind(ctx, "Use"_action, 0, input.capturedSource(), ConflictPolicy::Swap, scope, &profile);
    std::printf("rebind Use -> Shift with Swap  : %s (Shift action now on F)\n", toString(s.code()));
    input.pushKey(KeyCode::LeftShift, false);
    input.resetCapture();

    // --- save the profile (diff-friendly text; BinaryBindingCodec for compact saves) ---------
    std::vector<std::uint8_t> blob;
    TextBindingCodec codec;
    codec.encode(profile, blob);
    std::printf("---- saved profile ----\n%s-----------------------\n", std::string(blob.begin(), blob.end()).c_str());
    BindingProfile reloaded;
    const Status loaded = codec.decode(blob, reloaded);
    std::printf("reload: %s, %zu overrides, identical=%s\n", toString(loaded.code()), reloaded.size(),
                reloaded == profile ? "yes" : "no");
    return 0;
}
