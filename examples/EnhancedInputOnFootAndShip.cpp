// CyPylor example - stacked mapping contexts: walking on foot, then boarding a ship.
// Headless: input is injected the way a CySlyn bridge or a backend would do it.
#include <cypylor/CyPylor.h>

#include <cstdio>

using namespace cypylor;
using namespace cypylor::literals;

int main() {
    InputSystem input;

    // 1. Actions: what the game understands.
    input.registerAction(InputActionDesc::make("Move", ValueType::Axis2D).accumulate(Accumulation::Cumulative));
    input.registerAction(InputActionDesc::make("Jump", ValueType::Bool));
    input.registerAction(InputActionDesc::make("Interact", ValueType::Bool).trigger(Trigger::hold(0.4f, true)));
    input.registerAction(InputActionDesc::make("Throttle", ValueType::Axis1D));
    input.registerAction(InputActionDesc::make("Yaw", ValueType::Axis1D));
    input.registerAction(InputActionDesc::make("Boost", ValueType::Bool).trigger(Trigger::pulse(0.25f)));

    // 2. Contexts: how devices map to actions in each situation.
    MappingContext onFoot("OnFoot");
    onFoot.map("Move"_action, InputSource::key(KeyCode::W)).modifier(Modifier::swizzleAxes());
    onFoot.map("Move"_action, InputSource::key(KeyCode::S)).modifier(Modifier::swizzleAxes()).modifier(Modifier::negate());
    onFoot.map("Move"_action, InputSource::key(KeyCode::D));
    onFoot.map("Move"_action, InputSource::key(KeyCode::A)).modifier(Modifier::negate());
    onFoot.map("Move"_action, InputSource::gamepadStick(GamepadStick::Left)).modifier(Modifier::deadZone(0.2f, 1.0f));
    onFoot.map("Jump"_action, InputSource::key(KeyCode::Space)).trigger(Trigger::pressed());
    onFoot.map("Jump"_action, InputSource::gamepadButton(GamepadButton::South)).trigger(Trigger::pressed());
    onFoot.map("Interact"_action, InputSource::key(KeyCode::E));

    MappingContext ship("Ship");
    ship.map("Throttle"_action, InputSource::key(KeyCode::W));           // consumes W from OnFoot
    ship.map("Throttle"_action, InputSource::gamepadAxis(GamepadAxis::RightTrigger));
    ship.map("Yaw"_action, InputSource::key(KeyCode::D));
    ship.map("Yaw"_action, InputSource::key(KeyCode::A)).modifier(Modifier::negate());
    ship.map("Boost"_action, InputSource::key(KeyCode::LeftShift));

    input.addMappingContext(onFoot, 0);

    const float dt = 1.0f / 60.0f;
    auto frame = [&](int index) {
        input.update(dt);
        const InputValue move = input.actionValue("Move"_action);
        std::printf("[%03d] move=(%+.2f,%+.2f) jump=%d interact=%s throttle=%.2f yaw=%+.2f boost=%d\n", index, move.x,
                    move.y, input.isTriggered("Jump"_action), actionPhaseName(input.actionPhase("Interact"_action)),
                    input.actionValue("Throttle"_action).x, input.actionValue("Yaw"_action).x,
                    input.isTriggered("Boost"_action));
    };

    std::printf("-- on foot --\n");
    input.pushKey(KeyCode::W, true);
    input.pushKey(KeyCode::D, true);
    frame(0);
    input.pushKey(KeyCode::Space, true);
    frame(1);
    frame(2); // Pressed fires once
    input.pushKey(KeyCode::Space, false);
    input.pushKey(KeyCode::E, true); // hold 0.4 s to board
    for (int i = 3; i < 30; ++i) {
        input.update(dt);
        if (input.isTriggered("Interact"_action)) {
            std::printf("[%03d] Interact held 0.4 s -> boarding the ship\n", i);
            input.addMappingContext(ship, 10); // higher priority: W/A/D now fly the ship
        }
    }
    input.pushKey(KeyCode::E, false);

    std::printf("-- in the ship (W and D are consumed by the Ship context) --\n");
    frame(30);
    input.pushKey(KeyCode::LeftShift, true);
    for (int i = 31; i < 50; ++i) {
        input.update(dt);
        if (input.isTriggered("Boost"_action)) {
            std::printf("[%03d] boost pulse\n", i);
        }
    }
    input.pushKey(KeyCode::LeftShift, false);

    std::printf("-- leaving the ship --\n");
    input.removeMappingContext("Ship"_context);
    frame(50);
    return 0;
}
