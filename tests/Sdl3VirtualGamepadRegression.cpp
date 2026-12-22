// CyPylor - Jalon 2: CyPylor::Sdl3Devices validated 100 % headless with SDL3 virtual joysticks
// (SDL_AttachVirtualJoystick): hot-plug, gamepad mapping, axes, buttons, gyro / accel, touchpad,
// rumble, Impulse Triggers, LED, DualSense adaptive triggers (SDL_SendJoystickEffect), HOTAS,
// cooperative pollOnly mode (no event stolen, no SDL_Quit, discardDeviceEvents) and allocation
// behaviour.
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "support/AllocationTracker.h"
#include "support/TestHarness.h"

#include "cypylor/CyPylor.h"
#include "cypylor/backends/Sdl3Devices.h"

#include <SDL3/SDL.h>

#include <atomic>
#include <cstdlib>
#include <cstring>

using namespace cypylor;
using namespace cypylor::literals;

namespace {

constexpr float kDt = 1.0f / 60.0f;

// --- SDL heap accounting (installed before SDL allocates anything) ------------------------------
std::atomic<std::uint64_t> g_sdlAllocs{0};
void* SDLCALL countingMalloc(size_t size) {
    g_sdlAllocs.fetch_add(1, std::memory_order_relaxed);
    return std::malloc(size);
}
void* SDLCALL countingCalloc(size_t n, size_t size) {
    g_sdlAllocs.fetch_add(1, std::memory_order_relaxed);
    return std::calloc(n, size);
}
void* SDLCALL countingRealloc(void* p, size_t size) {
    g_sdlAllocs.fetch_add(1, std::memory_order_relaxed);
    return std::realloc(p, size);
}
void SDLCALL countingFree(void* p) { std::free(p); }

// --- what the virtual device received ------------------------------------------------------------
struct VirtualOutputs {
    int rumbleCalls = 0;
    Uint16 low = 0;
    Uint16 high = 0;
    int triggerCalls = 0;
    Uint16 leftTrigger = 0;
    Uint16 rightTrigger = 0;
    int ledCalls = 0;
    Uint8 rgb[3] = {0, 0, 0};
    int effectCalls = 0;
    int effectSize = 0;
    Uint8 effect[64] = {};
    int sensorCalls = 0;
    bool sensorsEnabled = false;
};

bool SDLCALL onRumble(void* user, Uint16 low, Uint16 high) {
    auto* o = static_cast<VirtualOutputs*>(user);
    ++o->rumbleCalls;
    o->low = low;
    o->high = high;
    return true;
}
bool SDLCALL onRumbleTriggers(void* user, Uint16 left, Uint16 right) {
    auto* o = static_cast<VirtualOutputs*>(user);
    ++o->triggerCalls;
    o->leftTrigger = left;
    o->rightTrigger = right;
    return true;
}
bool SDLCALL onLed(void* user, Uint8 r, Uint8 g, Uint8 b) {
    auto* o = static_cast<VirtualOutputs*>(user);
    ++o->ledCalls;
    o->rgb[0] = r;
    o->rgb[1] = g;
    o->rgb[2] = b;
    return true;
}
bool SDLCALL onEffect(void* user, const void* data, int size) {
    auto* o = static_cast<VirtualOutputs*>(user);
    ++o->effectCalls;
    o->effectSize = size;
    std::memcpy(o->effect, data, static_cast<size_t>(size) < sizeof(o->effect) ? static_cast<size_t>(size) : sizeof(o->effect));
    return true;
}
bool SDLCALL onSensors(void* user, bool enabled) {
    auto* o = static_cast<VirtualOutputs*>(user);
    ++o->sensorCalls;
    o->sensorsEnabled = enabled;
    return true;
}

struct VirtualDualSense {
    VirtualOutputs out;
    SDL_JoystickID id = 0;
    SDL_Joystick* handle = nullptr;
    SDL_VirtualJoystickTouchpadDesc touchpad{};
    SDL_VirtualJoystickSensorDesc sensors[2]{};

    bool attach() {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.vendor_id = 0x054C;  // Sony
        desc.product_id = 0x0CE6; // DualSense
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.name = "CyPylor Virtual DualSense";
        touchpad.nfingers = 2;
        desc.ntouchpads = 1;
        desc.touchpads = &touchpad;
        sensors[0].type = SDL_SENSOR_GYRO;
        sensors[0].rate = 250.0f;
        sensors[1].type = SDL_SENSOR_ACCEL;
        sensors[1].rate = 250.0f;
        desc.nsensors = 2;
        desc.sensors = sensors;
        desc.userdata = &out;
        desc.Rumble = onRumble;
        desc.RumbleTriggers = onRumbleTriggers;
        desc.SetLED = onLed;
        desc.SendEffect = onEffect;
        desc.SetSensorsEnabled = onSensors;
        id = SDL_AttachVirtualJoystick(&desc);
        if (id == 0) {
            std::printf("    SDL_AttachVirtualJoystick failed: %s\n", SDL_GetError());
            return false;
        }
        handle = SDL_OpenJoystick(id); // test-side handle used to drive the virtual state
        return handle != nullptr;
    }
    void detach() {
        if (handle) {
            SDL_CloseJoystick(handle);
            handle = nullptr;
        }
        if (id) {
            SDL_DetachVirtualJoystick(id);
            id = 0;
        }
    }
};

struct VirtualHotas {
    SDL_JoystickID id = 0;
    SDL_Joystick* handle = nullptr;
    bool attach() {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_FLIGHT_STICK;
        desc.vendor_id = 0x044F; // Thrustmaster-like ids, not in the gamepad database
        desc.product_id = 0xB10A;
        desc.naxes = 16;
        desc.nbuttons = 128;
        desc.nhats = 4;
        desc.name = "CyPylor Virtual HOTAS";
        id = SDL_AttachVirtualJoystick(&desc);
        handle = id ? SDL_OpenJoystick(id) : nullptr;
        return handle != nullptr;
    }
    void detach() {
        if (handle) {
            SDL_CloseJoystick(handle);
        }
        if (id) {
            SDL_DetachVirtualJoystick(id);
        }
        handle = nullptr;
        id = 0;
    }
};

void hermeticHints() {
    // Only virtual devices: no physical pad of the build machine can interfere.
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_WGI, "0");
    SDL_SetHint(SDL_HINT_XINPUT_ENABLED, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_DIRECTINPUT, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_LINUX_CLASSIC, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "0");
}

void frames(InputSystem& sys, int n) {
    for (int i = 0; i < n; ++i) {
        sys.update(kDt);
    }
}

} // namespace

TEST_CASE(standaloneVirtualDualSense) {
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Jump", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("Move", ValueType::Axis2D));
    sys.registerAction(InputActionDesc::make("Fire", ValueType::Axis1D));
    sys.registerAction(InputActionDesc::make("Aim", ValueType::Axis3D));
    sys.registerAction(InputActionDesc::make("Cursor", ValueType::Axis2D));
    sys.registerAction(InputActionDesc::make("Pause", ValueType::Bool));
    MappingContext ctx("Gamepad");
    ctx.map("Jump"_action, InputSource::gamepadButton(GamepadButton::South));
    ctx.map("Move"_action, InputSource::gamepadStick(GamepadStick::Left));
    ctx.map("Fire"_action, InputSource::gamepadAxis(GamepadAxis::RightTrigger));
    ctx.map("Aim"_action, InputSource::gamepadGyro());
    ctx.map("Cursor"_action, InputSource::gamepadTouchpad(0));
    ctx.map("Pause"_action, InputSource::gamepadButton(GamepadButton::Touchpad));
    sys.addMappingContext(ctx, 0);

    Sdl3DeviceBackend backend; // standalone: CyPylor pumps the (window-less) SDL loop
    CHECK(sys.addBackend(backend).isOk());
    CHECK(backend.initialized());
    CHECK((SDL_WasInit(SDL_INIT_GAMEPAD) & SDL_INIT_GAMEPAD) != 0);
    std::printf("    linked SDL %s\n", Sdl3DeviceBackend::linkedSdlVersion());
    sys.update(kDt);
    CHECK_EQ(backend.openDeviceCount(), 0u);

    // ---- hot-plug ----------------------------------------------------------------------------
    VirtualDualSense pad;
    CHECK(pad.attach());
    CHECK(SDL_IsGamepad(pad.id));
    sys.update(kDt);
    const DeviceId dev = backend.deviceForInstance(pad.id);
    CHECK(dev.valid());
    CHECK_EQ(backend.sdlInstanceId(dev), static_cast<std::uint32_t>(pad.id));
    const DeviceSlot* slot = sys.devices().find(dev);
    CHECK(slot != nullptr && slot->connected);
    if (!slot) {
        pad.detach();
        return;
    }
    CHECK(slot->info.kind == DeviceKind::Gamepad);
    CHECK(slot->info.family == ControllerFamily::PlayStation);
    CHECK(slot->info.vendorId == 0x054C && slot->info.productId == 0x0CE6);
    CHECK(slot->info.hasCapability(kCapRumble | kCapTriggerRumble | kCapLed));
    CHECK(slot->info.hasCapability(kCapGyro | kCapAccelerometer | kCapTouchpad | kCapAdaptiveTriggers));
    CHECK(std::strcmp(slot->info.name.data(), "CyPylor Virtual DualSense") == 0);
    CHECK_EQ(slot->player, 0);
    CHECK(pad.out.sensorsEnabled); // backend enabled gyro + accel

    // ---- buttons & axes ------------------------------------------------------------------------
    SDL_SetJoystickVirtualButton(pad.handle, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_SetJoystickVirtualAxis(pad.handle, SDL_GAMEPAD_AXIS_LEFTX, 16384);
    SDL_SetJoystickVirtualAxis(pad.handle, SDL_GAMEPAD_AXIS_LEFTY, -32768); // SDL: up is negative
    SDL_SetJoystickVirtualAxis(pad.handle, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
    sys.update(kDt);
    CHECK(sys.isTriggered("Jump"_action));
    const InputValue move = sys.actionValue("Move"_action);
    CHECK_NEAR(move.x, 16384.0 / 32767.0, 1e-4);
    CHECK_NEAR(move.y, 1.0, 1e-4); // CyPylor: up is positive
    CHECK_NEAR(sys.actionValue("Fire"_action).x, 1.0, 1e-4);
    SDL_SetJoystickVirtualButton(pad.handle, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_SetJoystickVirtualAxis(pad.handle, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
    sys.update(kDt);
    CHECK(sys.wasCompleted("Jump"_action));
    CHECK(sys.wasCompleted("Fire"_action));

    // ---- motion sensors & touchpad ------------------------------------------------------------
    const float gyro[3] = {0.5f, -1.25f, 2.0f};
    const float accel[3] = {0.0f, 9.81f, 0.0f};
    SDL_SendJoystickVirtualSensorData(pad.handle, SDL_SENSOR_GYRO, SDL_GetTicksNS(), gyro, 3);
    SDL_SendJoystickVirtualSensorData(pad.handle, SDL_SENSOR_ACCEL, SDL_GetTicksNS(), accel, 3);
    SDL_SetJoystickVirtualTouchpad(pad.handle, 0, 0, true, 0.25f, 0.75f, 1.0f);
    SDL_SetJoystickVirtualButton(pad.handle, SDL_GAMEPAD_BUTTON_TOUCHPAD, true);
    sys.update(kDt);
    const InputValue aim = sys.actionValue("Aim"_action);
    // SDL's sensor frame (+X right, +Y up, +Z toward the player, right-handed, metres) is converted
    // to Cyngine's: gyro (wx, wy, wz) -> (wz, -wx, -wy) rad/s; accelerometer in cm/s^2.
    CHECK_NEAR(aim.x, 2.0, 1e-6);
    CHECK_NEAR(aim.y, -0.5, 1e-6);
    CHECK_NEAR(aim.z, 1.25, 1e-6);
    const InputValue accelerometer = sys.readSource(0, InputSource::gamepadAccelerometer());
    CHECK_NEAR(accelerometer.x, 0.0, 1e-6);
    CHECK_NEAR(accelerometer.y, 0.0, 1e-6);
    CHECK_NEAR(accelerometer.z, 981.0, 1e-3);
    CHECK_NEAR(sys.actionValue("Cursor"_action).x, 0.25, 1e-6);
    CHECK_NEAR(sys.actionValue("Cursor"_action).y, 0.75, 1e-6);
    CHECK(sys.isTriggered("Pause"_action));
    SDL_SetJoystickVirtualTouchpad(pad.handle, 0, 0, false, 0.0f, 0.0f, 0.0f);
    SDL_SetJoystickVirtualButton(pad.handle, SDL_GAMEPAD_BUTTON_TOUCHPAD, false);
    sys.update(kDt);
    CHECK(sys.wasCompleted("Cursor"_action));

    // ---- haptics through InputSystem routing --------------------------------------------------
    CHECK(sys.playRumble(0, {0.5f, 1.0f, 200}).isOk());
    CHECK_EQ(pad.out.rumbleCalls, 1);
    CHECK_EQ(pad.out.low, 32768);
    CHECK_EQ(pad.out.high, 65535);
    CHECK(sys.playTriggerRumble(0, {0.25f, 0.75f, 100}).isOk());
    CHECK_EQ(pad.out.triggerCalls, 1);
    CHECK_EQ(pad.out.leftTrigger, 16384);
    CHECK_EQ(pad.out.rightTrigger, 49151);
    CHECK(sys.setLightColor(0, {255, 32, 8}).isOk());
    CHECK(pad.out.ledCalls >= 1 && pad.out.rgb[0] == 255 && pad.out.rgb[1] == 32 && pad.out.rgb[2] == 8);
    const AdaptiveTriggerEffect l2 = AdaptiveTriggerEffect::weapon(0.25f, 0.6f, 1.0f);
    const AdaptiveTriggerEffect r2 = AdaptiveTriggerEffect::vibration(0.1f, 30.0f, 0.8f);
    CHECK(sys.setAdaptiveTriggers(0, l2, r2).isOk());
    CHECK_EQ(pad.out.effectCalls, 1);
    CHECK_EQ(pad.out.effectSize, static_cast<int>(kDualSenseEffectsSize));
    const DualSenseEffectPacket expected = encodeDualSenseTriggerEffects(l2, r2);
    CHECK(std::memcmp(pad.out.effect, expected.bytes.data(), kDualSenseEffectsSize) == 0);
    CHECK_EQ(pad.out.effect[0], 0x0C);
    CHECK(sys.setMotionSensorsEnabled(0, false).isOk());
    CHECK(!pad.out.sensorsEnabled);
    CHECK(sys.setMotionSensorsEnabled(0, true).isOk());

    // ---- steady-state allocations --------------------------------------------------------------
    frames(sys, 30);
    const std::uint64_t sdlBefore = g_sdlAllocs.load();
    cypylor_test::AllocationScope scope;
    for (int i = 0; i < 600; ++i) {
        SDL_SetJoystickVirtualAxis(pad.handle, SDL_GAMEPAD_AXIS_RIGHTX, static_cast<Sint16>((i * 977) % 65535 - 32767));
        SDL_SetJoystickVirtualButton(pad.handle, SDL_GAMEPAD_BUTTON_WEST, (i & 1) != 0);
        sys.update(kDt);
    }
    const std::uint64_t cxxAllocs = scope.allocations();
    const std::uint64_t sdlAllocs = g_sdlAllocs.load() - sdlBefore;
    std::printf("    600 updates with SDL3 backend: %llu C++ allocations, %llu SDL allocations\n",
                static_cast<unsigned long long>(cxxAllocs), static_cast<unsigned long long>(sdlAllocs));
    CHECK_EQ(cxxAllocs, 0u);

    // ---- hot-unplug ------------------------------------------------------------------------------
    SDL_SetJoystickVirtualButton(pad.handle, SDL_GAMEPAD_BUTTON_SOUTH, true);
    sys.update(kDt);
    CHECK(sys.isTriggered("Jump"_action));
    pad.detach();
    sys.update(kDt);
    CHECK(sys.devices().find(dev) == nullptr);
    CHECK_EQ(backend.openDeviceCount(), 0u);
    CHECK(sys.wasCompleted("Jump"_action));
    CHECK(sys.playRumble(0, {}).code() == StatusCode::NotFound);

    sys.removeBackend(backend);
    CHECK(!backend.initialized());
}

TEST_CASE(virtualHotas) {
    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Roll", ValueType::Axis1D));
    sys.registerAction(InputActionDesc::make("Throttle", ValueType::Axis1D));
    sys.registerAction(InputActionDesc::make("Eject", ValueType::Bool));
    sys.registerAction(InputActionDesc::make("LookLeft", ValueType::Bool));
    MappingContext ctx("Flight");
    ctx.map("Roll"_action, InputSource::joystickAxis(0));
    ctx.map("Throttle"_action, InputSource::joystickAxis(15, AxisHalf::Positive));
    ctx.map("Eject"_action, InputSource::joystickButton(127));
    ctx.map("LookLeft"_action, InputSource::joystickHat(3, kHatLeft));
    sys.addMappingContext(ctx, 0);

    VirtualHotas hotas;
    Sdl3DeviceBackend backend;
    sys.addBackend(backend);
    CHECK(hotas.attach());
    CHECK(!SDL_IsGamepad(hotas.id));
    sys.update(kDt);
    const DeviceId dev = backend.deviceForInstance(hotas.id);
    const DeviceSlot* slot = sys.devices().find(dev);
    CHECK(slot != nullptr);
    if (!slot) {
        hotas.detach();
        return;
    }
    CHECK(slot->info.kind == DeviceKind::Joystick);
    CHECK(slot->info.joystickKind == JoystickKind::FlightStick);
    CHECK_EQ(slot->info.numAxes, 16);
    CHECK_EQ(slot->info.numButtons, 128);
    CHECK_EQ(slot->info.numHats, 4);

    SDL_SetJoystickVirtualAxis(hotas.handle, 0, -16384);
    SDL_SetJoystickVirtualAxis(hotas.handle, 15, 32767);
    SDL_SetJoystickVirtualButton(hotas.handle, 127, true);
    SDL_SetJoystickVirtualHat(hotas.handle, 3, SDL_HAT_LEFTUP);
    sys.update(kDt);
    CHECK_NEAR(sys.actionValue("Roll"_action).x, -16384.0 / 32767.0, 1e-4);
    CHECK_NEAR(sys.actionValue("Throttle"_action).x, 1.0, 1e-4);
    CHECK(sys.isTriggered("Eject"_action));
    CHECK(sys.isTriggered("LookLeft"_action));

    // The hat flicked and back to its center between two updates still counts, like a button.
    SDL_SetJoystickVirtualHat(hotas.handle, 3, SDL_HAT_CENTERED);
    frames(sys, 2);
    CHECK(!sys.isTriggered("LookLeft"_action));
    SDL_SetJoystickVirtualHat(hotas.handle, 3, SDL_HAT_LEFT);
    SDL_UpdateJoysticks();
    SDL_SetJoystickVirtualHat(hotas.handle, 3, SDL_HAT_CENTERED);
    SDL_UpdateJoysticks();
    sys.update(kDt);
    CHECK(sys.isTriggered("LookLeft"_action));
    sys.update(kDt);
    CHECK(!sys.isTriggered("LookLeft"_action));

    // Held, back to the center and flicked again between two updates: a new press.
    SDL_SetJoystickVirtualHat(hotas.handle, 3, SDL_HAT_LEFT);
    frames(sys, 2);
    CHECK(!sys.wasStarted("LookLeft"_action));
    SDL_SetJoystickVirtualHat(hotas.handle, 3, SDL_HAT_CENTERED);
    SDL_UpdateJoysticks();
    SDL_SetJoystickVirtualHat(hotas.handle, 3, SDL_HAT_LEFT);
    SDL_UpdateJoysticks();
    sys.update(kDt);
    CHECK(sys.wasStarted("LookLeft"_action));

    PromptResolver prompts(sys);
    CHECK(prompts.activeFamily(0) == PromptFamily::Hotas);
    CHECK(std::strcmp(prompts.resolve(0, "Eject"_action).label.data(), "Button 128") == 0);

    hotas.detach();
    sys.update(kDt);
    CHECK(sys.devices().find(dev) == nullptr);
}

TEST_CASE(cooperativePollOnlyMode) {
    // The host (CySlyn) owns SDL: it initialized events and pumps the queue itself.
    CHECK(SDL_InitSubSystem(SDL_INIT_EVENTS));
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);

    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Jump", ValueType::Bool));
    MappingContext ctx("Gamepad");
    ctx.map("Jump"_action, InputSource::gamepadButton(GamepadButton::South));
    sys.addMappingContext(ctx, 0);

    Sdl3BackendConfig cfg;
    cfg.pollOnly = true;
    Sdl3DeviceBackend backend(cfg);
    CHECK(sys.addBackend(backend).isOk());

    // A host event already waiting in the queue (e.g. a CySlyn window event).
    SDL_Event user{};
    user.type = SDL_EVENT_USER;
    user.user.code = 4242;
    CHECK(SDL_PushEvent(&user));

    VirtualDualSense pad;
    CHECK(pad.attach());
    frames(sys, 3);
    const DeviceId dev = backend.deviceForInstance(pad.id);
    CHECK(dev.valid()); // hot-plug seen through SDL_AddEventWatch, without consuming events
    SDL_SetJoystickVirtualButton(pad.handle, SDL_GAMEPAD_BUTTON_SOUTH, true);
    frames(sys, 2);
    CHECK(sys.isTriggered("Jump"_action));

    // A press and a release that both fall between two updates (the host pumped twice in a long
    // frame): polling alone sees a button that is up before and after. The press still counts.
    SDL_SetJoystickVirtualButton(pad.handle, SDL_GAMEPAD_BUTTON_SOUTH, false);
    frames(sys, 3);
    CHECK(!sys.isTriggered("Jump"_action));
    SDL_SetJoystickVirtualButton(pad.handle, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    SDL_SetJoystickVirtualButton(pad.handle, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_UpdateJoysticks();
    sys.update(1.0f / 60.0f);
    CHECK(sys.isTriggered("Jump"_action));
    sys.update(1.0f / 60.0f);
    CHECK(!sys.isTriggered("Jump"_action));
    SDL_SetJoystickVirtualButton(pad.handle, SDL_GAMEPAD_BUTTON_SOUTH, true);
    frames(sys, 2);

    // Nothing was stolen: the host still finds its event and the controller events.
    SDL_Event peek[8];
    CHECK_EQ(SDL_PeepEvents(peek, 8, SDL_PEEKEVENT, SDL_EVENT_USER, SDL_EVENT_USER), 1);
    CHECK_EQ(peek[0].user.code, 4242);
    CHECK(SDL_PeepEvents(peek, 8, SDL_PEEKEVENT, SDL_EVENT_JOYSTICK_ADDED, SDL_EVENT_JOYSTICK_ADDED) >= 1);
    CHECK(SDL_PeepEvents(peek, 8, SDL_PEEKEVENT, SDL_EVENT_GAMEPAD_BUTTON_DOWN, SDL_EVENT_GAMEPAD_BUTTON_DOWN) >= 1);

    pad.detach();
    frames(sys, 2);
    CHECK(sys.devices().find(dev) == nullptr);

    // Subsystems are reference counted and SDL_Quit() is never called.
    sys.removeBackend(backend);
    CHECK((SDL_WasInit(SDL_INIT_EVENTS) & SDL_INIT_EVENTS) != 0);
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
}

// Controller events left in SDL's queue after N cooperative updates (discardDeviceEvents on or
// off). The host keeps an event of its own in the queue; hot-plug and unplug must still be seen.
static int cooperativeDeviceEventsLeft(bool discard) {
    constexpr int kUpdates = 40;
    CHECK(SDL_InitSubSystem(SDL_INIT_EVENTS));
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);

    InputSystem sys;
    sys.registerAction(InputActionDesc::make("Move", ValueType::Axis2D));
    MappingContext ctx("Gamepad");
    ctx.map("Move"_action, InputSource::gamepadStick(GamepadStick::Left));
    sys.addMappingContext(ctx, 0);

    Sdl3BackendConfig cfg;
    cfg.pollOnly = true;
    cfg.discardDeviceEvents = discard;
    Sdl3DeviceBackend backend(cfg);
    CHECK(sys.addBackend(backend).isOk());

    SDL_Event user{};
    user.type = SDL_EVENT_USER;
    user.user.code = 4343;
    CHECK(SDL_PushEvent(&user));

    VirtualDualSense pad;
    CHECK(pad.attach());
    frames(sys, 2);
    const DeviceId dev = backend.deviceForInstance(pad.id);
    CHECK(dev.valid()); // hot-plug seen through the watch, with or without the discard
    for (int i = 1; i <= kUpdates; ++i) {
        SDL_SetJoystickVirtualAxis(pad.handle, SDL_GAMEPAD_AXIS_LEFTX, static_cast<Sint16>(i * 800));
        sys.update(kDt);
    }
    CHECK_NEAR(sys.actionValue("Move"_action).x, (kUpdates * 800) / 32767.0, 1e-4); // state still read

    const int left = SDL_PeepEvents(nullptr, 4096, SDL_PEEKEVENT, SDL_EVENT_JOYSTICK_AXIS_MOTION,
                                    SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED) +
                     SDL_PeepEvents(nullptr, 4096, SDL_PEEKEVENT, SDL_EVENT_SENSOR_UPDATE, SDL_EVENT_SENSOR_UPDATE);
    const int axisEvents = SDL_PeepEvents(nullptr, 4096, SDL_PEEKEVENT, SDL_EVENT_GAMEPAD_AXIS_MOTION,
                                          SDL_EVENT_GAMEPAD_AXIS_MOTION);
    std::printf("    pollOnly, discardDeviceEvents=%d: %d controller events left after %d updates (%d gamepad axis)\n",
                discard ? 1 : 0, left, kUpdates, axisEvents);
    if (!discard) {
        CHECK(axisEvents >= kUpdates); // one per update at least: they pile up
    }

    // The host's own event is never touched.
    SDL_Event peek[4];
    CHECK_EQ(SDL_PeepEvents(peek, 4, SDL_PEEKEVENT, SDL_EVENT_USER, SDL_EVENT_USER), 1);
    CHECK_EQ(peek[0].user.code, 4343);

    pad.detach();
    frames(sys, 2);
    CHECK(sys.devices().find(dev) == nullptr); // unplug seen as well

    sys.removeBackend(backend);
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    return left;
}

TEST_CASE(cooperativeDiscardDeviceEvents) {
    CHECK(cooperativeDeviceEventsLeft(false) > 0);
    CHECK_EQ(cooperativeDeviceEventsLeft(true), 0);
}

TEST_CASE(hostInitializedSubsystems) {
    // initSubsystems=false: the host already initialized the gamepad subsystem.
    Sdl3BackendConfig cfg;
    cfg.initSubsystems = false;
    cfg.pollOnly = true;
    {
        InputSystem sys;
        Sdl3DeviceBackend backend(cfg);
        CHECK(sys.addBackend(backend).code() == StatusCode::NotInitialized);
    }
    CHECK(SDL_InitSubSystem(SDL_INIT_GAMEPAD));
    {
        InputSystem sys;
        Sdl3DeviceBackend backend(cfg);
        CHECK(sys.addBackend(backend).isOk());
        VirtualDualSense pad;
        CHECK(pad.attach());
        sys.update(kDt);
        CHECK(backend.deviceForInstance(pad.id).valid());
        pad.detach();
        sys.update(kDt);
    } // InputSystem shuts the backend down; the host's subsystem stays alive
    CHECK((SDL_WasInit(SDL_INIT_GAMEPAD) & SDL_INIT_GAMEPAD) != 0);
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

int main() {
    if (!SDL_SetMemoryFunctions(countingMalloc, countingCalloc, countingRealloc, countingFree)) {
        std::printf("SDL_SetMemoryFunctions failed (SDL already allocated)\n");
    }
    hermeticHints();
    RUN_TEST(standaloneVirtualDualSense);
    RUN_TEST(virtualHotas);
    RUN_TEST(cooperativePollOnlyMode);
    RUN_TEST(cooperativeDiscardDeviceEvents);
    RUN_TEST(hostInitializedSubsystems);
    const SDL_InitFlags leftover = SDL_WasInit(SDL_INIT_GAMEPAD | SDL_INIT_JOYSTICK | SDL_INIT_HAPTIC);
    CHECK_EQ(leftover, 0u); // every SDL_InitSubSystem was balanced by SDL_QuitSubSystem
    SDL_Quit();             // the *test* owns SDL here, so it may shut it down
    return cypylor_test::finish("Sdl3VirtualGamepadRegression");
}
