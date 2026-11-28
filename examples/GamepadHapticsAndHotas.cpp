// CyPylor example - real hardware through CyPylor::Sdl3Devices (when built with SDL3): lists
// gamepads / HOTAS, shows live values, plays rumble, Impulse Triggers, LED and DualSense adaptive
// triggers. Without SDL3 (or with --virtual) it runs the same code on VirtualDeviceBackend.
//
//   cypylor_example_GamepadHapticsAndHotas [--virtual] [--seconds N]
#include <cypylor/CyPylor.h>
#if defined(CYPYLOR_HAS_SDL3_DEVICES)
#include <cypylor/backends/Sdl3Devices.h>
#endif

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <thread>

using namespace cypylor;
using namespace cypylor::literals;

int main(int argc, char** argv) {
    bool forceVirtual = false;
    double seconds = 3.0;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--virtual") == 0) {
            forceVirtual = true;
        } else if (std::strcmp(argv[i], "--seconds") == 0 && i + 1 < argc) {
            seconds = std::atof(argv[++i]);
        }
    }

    InputSystem input;
    std::unique_ptr<IDeviceBackend> backend;
    VirtualDeviceBackend* virtualDevices = nullptr;
#if !defined(CYPYLOR_HAS_SDL3_DEVICES)
    (void)forceVirtual; // built without SDL3: the virtual backend is the only option
#else
    if (!forceVirtual) {
        backend = std::make_unique<Sdl3DeviceBackend>(); // standalone: no window needed
        std::printf("backend: SDL3 %s\n", Sdl3DeviceBackend::linkedSdlVersion());
    }
#endif
    if (!backend) {
        auto v = std::make_unique<VirtualDeviceBackend>();
        virtualDevices = v.get();
        backend = std::move(v);
        std::printf("backend: Virtual (headless)\n");
    }
    if (!input.addBackend(*backend).isOk()) {
        std::printf("backend initialization failed\n");
        return 1;
    }
    if (virtualDevices) {
        virtualDevices->addGamepad(ControllerFamily::PlayStation, "Virtual DualSense");
        virtualDevices->addJoystick(JoystickKind::FlightStick, 16, 64, 1, "Virtual HOTAS");
    }

    input.registerAction(InputActionDesc::make("Move", ValueType::Axis2D).modifier(Modifier::deadZone(0.15f, 1.0f)));
    input.registerAction(InputActionDesc::make("Fire", ValueType::Axis1D));
    input.registerAction(InputActionDesc::make("Aim", ValueType::Axis3D));
    input.registerAction(InputActionDesc::make("Pitch", ValueType::Axis1D));
    input.registerAction(InputActionDesc::make("Trigger", ValueType::Bool));
    MappingContext ctx("Demo");
    ctx.map("Move"_action, InputSource::gamepadStick(GamepadStick::Left));
    ctx.map("Fire"_action, InputSource::gamepadAxis(GamepadAxis::RightTrigger));
    ctx.map("Aim"_action, InputSource::gamepadGyro());
    ctx.map("Pitch"_action, InputSource::joystickAxis(1));
    ctx.map("Trigger"_action, InputSource::joystickButton(0));
    ctx.map("Trigger"_action, InputSource::gamepadButton(GamepadButton::South));
    input.addMappingContext(ctx, 0);

    const float dt = 1.0f / 60.0f;
    input.update(dt);
    std::printf("devices:\n");
    for (const DeviceSlot& slot : input.devices().slots()) {
        if (slot.used && slot.connected && deviceBackendSlot(slot.info.id) != 0) {
            std::printf("  #%06x %-9s %-12s player %u  '%s' axes=%u buttons=%u hats=%u caps=0x%02x\n",
                        slot.info.id.value, slot.info.kind == DeviceKind::Gamepad ? "gamepad" : "joystick",
                        slot.info.kind == DeviceKind::Gamepad ? controllerFamilyName(slot.info.family)
                                                              : joystickKindName(slot.info.joystickKind),
                        static_cast<unsigned>(slot.player), slot.info.name.data(), slot.info.numAxes,
                        slot.info.numButtons, slot.info.numHats, slot.info.capabilities);
        }
    }

    // Haptics on player 0's gamepad (each call reports Unsupported when the hardware lacks it).
    std::printf("rumble          : %s\n", toString(input.playRumble(0, {0.4f, 0.8f, 300}).code()));
    std::printf("impulse triggers: %s\n", toString(input.playTriggerRumble(0, {0.0f, 0.6f, 300}).code()));
    std::printf("light bar       : %s\n", toString(input.setLightColor(0, {0, 120, 255}).code()));
    std::printf("adaptive L2/R2  : %s\n",
                toString(input.setAdaptiveTriggers(0, AdaptiveTriggerEffect::feedback(0.2f, 0.5f),
                                                   AdaptiveTriggerEffect::weapon(0.3f, 0.6f, 1.0f)).code()));

    PromptResolver prompts(input);
    const auto start = std::chrono::steady_clock::now();
    int frame = 0;
    while (std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < seconds) {
        input.update(dt);
        if (frame++ % 30 == 0) {
            const InputValue move = input.actionValue("Move"_action);
            const InputValue aim = input.actionValue("Aim"_action);
            const InputPrompt fire = prompts.resolve(0, "Trigger"_action);
            std::printf("move=(%+.2f,%+.2f) fire=%.2f gyro=(%+.2f,%+.2f,%+.2f) pitch=%+.2f  press [%s] (%s)\n", move.x,
                        move.y, input.actionValue("Fire"_action).x, aim.x, aim.y, aim.z,
                        input.actionValue("Pitch"_action).x, fire.label.data(), fire.iconId.data());
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    input.setAdaptiveTriggers(0, AdaptiveTriggerEffect::off(), AdaptiveTriggerEffect::off());
    input.removeBackend(*backend);
    return 0;
}
