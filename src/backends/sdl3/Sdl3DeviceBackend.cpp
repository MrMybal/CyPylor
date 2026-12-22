// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
//
// Private SDL3 backend. This is the ONLY translation unit of CyPylor that includes SDL3.
#include "core/Insight.h"
#include "cypylor/backends/Sdl3Devices.h"

#include <SDL3/SDL.h>

#include <array>
#include <cstdio>
#include <mutex>

#include <cyskalyr/conventions/CoordinateSystems.h>
#include <cyskalyr/core/Scalar.h>

namespace cypylor {

static_assert(SDL_GAMEPAD_BUTTON_COUNT == kGamepadButtonCount, "GamepadButton must mirror SDL_GamepadButton");
static_assert(SDL_GAMEPAD_AXIS_COUNT == kGamepadAxisCount, "GamepadAxis must mirror SDL_GamepadAxis");
static_assert(SDL_HAT_UP == kHatUp && SDL_HAT_RIGHT == kHatRight && SDL_HAT_DOWN == kHatDown && SDL_HAT_LEFT == kHatLeft);
static_assert(static_cast<int>(GamepadButton::Touchpad) == SDL_GAMEPAD_BUTTON_TOUCHPAD);
static_assert(static_cast<int>(GamepadAxis::RightTrigger) == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);

namespace {

constexpr std::size_t kMaxSdlDevices = 32;

/// SDL's gamepad sensor frame: +X right, +Y up, +Z toward the player (right-handed), metres
/// (accelerometer in m/s^2, gyroscope in rad/s counter-clockwise about each axis). Same axes as
/// OpenXR. Converted once here: Cyngine frame, cm/s^2, rad/s with Cyngine's rotation sense.
constexpr cyskalyr::FrameConvention kSdlSensorFrame{{1, 2, 0}, {1, 1, -1}, 100.0};
static_assert(kSdlSensorFrame.isValid() && kSdlSensorFrame.handedness() == -1);
constexpr std::size_t kHotplugQueue = 64;

enum class HotplugKind : std::uint8_t { Added, Removed, GamepadAdded };

struct HotplugEvent {
    HotplugKind kind = HotplugKind::Added;
    SDL_JoystickID instance = 0;
};

// Button and hat changes seen by the event watch between two polls. The state is read by
// polling, which only sees what is true at that moment: a button pressed and released between
// two frames was lost. The watch notes each change, and poll() replays them before it reads.
constexpr std::size_t kButtonQueue = 256;

enum class ButtonKind : std::uint8_t {
    Gamepad,  ///< SDL's gamepad numbering
    Joystick, ///< a button of a raw joystick
    Hat,      ///< a hat of a raw joystick
};

struct ButtonEvent {
    SDL_JoystickID instance = 0;
    std::uint8_t index = 0;
    std::uint8_t value = 0; ///< button: down; hat: direction mask
    ButtonKind kind = ButtonKind::Gamepad;
};

struct SdlDevice {
    bool alive = false;
    SDL_JoystickID instance = 0;
    DeviceId id{};
    SDL_Gamepad* gamepad = nullptr;
    SDL_Joystick* joystick = nullptr;
    DeviceInfo info{};
    bool gyro = false;
    bool accel = false;
    bool sensorsOn = false;
    int touchpadFingers = 0;
    // Cached state for change detection (events are only emitted on change).
    std::array<float, kGamepadAxisCount> gpAxes{};
    std::uint32_t gpButtons = 0;
    cyskalyr::Vec3 gyroValue{};
    cyskalyr::Vec3 accelValue{};
    std::array<TouchpadFinger, kMaxTouchpadFingers> fingers{};
    std::array<float, kMaxJoystickAxes> axes{};
    std::array<std::uint64_t, 2> buttons{};
    std::array<std::uint8_t, kMaxJoystickHats> hats{};
};

float normalizeAxis(Sint16 v) noexcept {
    const float f = static_cast<float>(v) / 32767.0f;
    return cyskalyr::clamp(f, -1.0f, 1.0f); // -32768 / 32767 is just below -1
}

Uint16 toMotor(float unit) noexcept {
    if (!(unit > 0.0f)) {
        return 0;
    }
    if (unit >= 1.0f) {
        return 0xFFFF;
    }
    return static_cast<Uint16>(cyskalyr::roundToInt(unit * 65535.0f));
}

ControllerFamily familyOf(SDL_GamepadType type, Uint16 vendor) noexcept {
    if (vendor == 0x28DE) {
        return ControllerFamily::Steam; // Valve: Steam Controller / Steam Deck
    }
    switch (type) {
    case SDL_GAMEPAD_TYPE_XBOX360:
    case SDL_GAMEPAD_TYPE_XBOXONE:
        return ControllerFamily::Xbox;
    case SDL_GAMEPAD_TYPE_PS3:
    case SDL_GAMEPAD_TYPE_PS4:
    case SDL_GAMEPAD_TYPE_PS5:
        return ControllerFamily::PlayStation;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
        return ControllerFamily::Nintendo;
    default:
        return ControllerFamily::Generic;
    }
}

JoystickKind joystickKindOf(SDL_JoystickType type) noexcept {
    switch (type) {
    case SDL_JOYSTICK_TYPE_FLIGHT_STICK: return JoystickKind::FlightStick;
    case SDL_JOYSTICK_TYPE_THROTTLE: return JoystickKind::Throttle;
    case SDL_JOYSTICK_TYPE_WHEEL: return JoystickKind::Wheel;
    case SDL_JOYSTICK_TYPE_ARCADE_STICK: return JoystickKind::ArcadeStick;
    case SDL_JOYSTICK_TYPE_DANCE_PAD: return JoystickKind::DancePad;
    case SDL_JOYSTICK_TYPE_GUITAR: return JoystickKind::Guitar;
    case SDL_JOYSTICK_TYPE_DRUM_KIT: return JoystickKind::DrumKit;
    case SDL_JOYSTICK_TYPE_ARCADE_PAD: return JoystickKind::ArcadePad;
    default: return JoystickKind::Generic;
    }
}

std::uint8_t clampCount(int n, int max) noexcept {
    if (n < 0) {
        return 0;
    }
    return static_cast<std::uint8_t>(n > max ? max : n);
}

RawInputEvent makeRaw(RawEventType type, DeviceId device, std::uint16_t code, std::uint8_t flags,
                      float v0 = 0.0f, float v1 = 0.0f, float v2 = 0.0f) noexcept {
    RawInputEvent e;
    e.type = type;
    e.device = device;
    e.code = code;
    e.flags = flags;
    e.v[0] = v0;
    e.v[1] = v1;
    e.v[2] = v2;
    return e;
}

} // namespace

struct Sdl3DeviceBackend::Impl {
    explicit Impl(const Sdl3BackendConfig& c) : config(c) {}

    Sdl3BackendConfig config;
    IInputSink* sink = nullptr;
    std::uint8_t slot = 0;
    bool initialized = false;
    SDL_InitFlags initFlags = 0;
    bool watchInstalled = false;
    std::uint32_t nextLocalId = 1;
    std::array<SdlDevice, kMaxSdlDevices> devices{};

    std::mutex hotplugMutex;
    std::array<HotplugEvent, kHotplugQueue> hotplug{};
    std::size_t hotplugHead = 0;
    std::size_t hotplugCount = 0;
    std::array<ButtonEvent, kButtonQueue> buttonQueue{}; // under hotplugMutex
    std::size_t buttonHead = 0;
    std::size_t buttonCount = 0;

    void noteButton(const ButtonEvent& b) noexcept {
        std::lock_guard<std::mutex> lock(hotplugMutex);
        if (buttonCount < buttonQueue.size()) { // full: the polled state still gives the last word
            buttonQueue[(buttonHead + buttonCount) % buttonQueue.size()] = b;
            ++buttonCount;
        }
    }

    // --- hot-plug watch: called by SDL when an event is *added* to the queue. Watchers never
    // remove events, so the host (CySlyn) still receives every event. May run on any thread.
    static bool SDLCALL watch(void* userdata, SDL_Event* event) {
        auto* self = static_cast<Impl*>(userdata);
        HotplugEvent h;
        switch (event->type) {
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            self->noteButton({event->gbutton.which, event->gbutton.button, event->gbutton.down ? std::uint8_t{1} : std::uint8_t{0},
                              ButtonKind::Gamepad});
            return true;
        case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
        case SDL_EVENT_JOYSTICK_BUTTON_UP:
            self->noteButton({event->jbutton.which, event->jbutton.button, event->jbutton.down ? std::uint8_t{1} : std::uint8_t{0},
                              ButtonKind::Joystick});
            return true;
        case SDL_EVENT_JOYSTICK_HAT_MOTION:
            self->noteButton({event->jhat.which, event->jhat.hat, event->jhat.value, ButtonKind::Hat});
            return true;
        case SDL_EVENT_JOYSTICK_ADDED:
            h = {HotplugKind::Added, event->jdevice.which};
            break;
        case SDL_EVENT_JOYSTICK_REMOVED:
            h = {HotplugKind::Removed, event->jdevice.which};
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
            h = {HotplugKind::GamepadAdded, event->gdevice.which};
            break;
        default:
            return true;
        }
        std::lock_guard<std::mutex> lock(self->hotplugMutex);
        if (self->hotplugCount < self->hotplug.size()) {
            self->hotplug[(self->hotplugHead + self->hotplugCount) % self->hotplug.size()] = h;
            ++self->hotplugCount;
        }
        return true;
    }

    SdlDevice* find(SDL_JoystickID instance) noexcept {
        for (auto& d : devices) {
            if (d.alive && d.instance == instance) {
                return &d;
            }
        }
        return nullptr;
    }
    SdlDevice* find(DeviceId id) noexcept {
        for (auto& d : devices) {
            if (d.alive && d.id == id) {
                return &d;
            }
        }
        return nullptr;
    }

    void open(SDL_JoystickID instance) noexcept {
        if (find(instance)) {
            return;
        }
        SdlDevice* d = nullptr;
        for (auto& candidate : devices) {
            if (!candidate.alive) {
                d = &candidate;
                break;
            }
        }
        if (!d) {
            return;
        }
        *d = SdlDevice{};
        DeviceInfo& info = d->info;
        if (SDL_IsGamepad(instance)) {
            d->gamepad = SDL_OpenGamepad(instance);
            if (!d->gamepad) {
                return;
            }
            d->joystick = SDL_GetGamepadJoystick(d->gamepad);
            info.kind = DeviceKind::Gamepad;
            info.vendorId = SDL_GetGamepadVendor(d->gamepad);
            info.productId = SDL_GetGamepadProduct(d->gamepad);
            const SDL_GamepadType type = SDL_GetGamepadType(d->gamepad);
            info.family = familyOf(type, info.vendorId);
            info.numAxes = kGamepadAxisCount;
            info.numButtons = kGamepadButtonCount;
            const SDL_PropertiesID props = SDL_GetGamepadProperties(d->gamepad);
            std::uint32_t caps = 0;
            if (SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false)) {
                caps |= kCapRumble;
            }
            if (SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_TRIGGER_RUMBLE_BOOLEAN, false)) {
                caps |= kCapTriggerRumble;
            }
            if (SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN, false)) {
                caps |= kCapLed;
            }
            if (SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_PLAYER_LED_BOOLEAN, false)) {
                caps |= kCapPlayerLed;
            }
            d->gyro = SDL_GamepadHasSensor(d->gamepad, SDL_SENSOR_GYRO);
            d->accel = SDL_GamepadHasSensor(d->gamepad, SDL_SENSOR_ACCEL);
            if (d->gyro) {
                caps |= kCapGyro;
            }
            if (d->accel) {
                caps |= kCapAccelerometer;
            }
            const int touchpads = SDL_GetNumGamepadTouchpads(d->gamepad);
            if (touchpads > 0) {
                caps |= kCapTouchpad;
                info.numTouchpads = clampCount(touchpads, 255);
                d->touchpadFingers = SDL_GetNumGamepadTouchpadFingers(d->gamepad, 0);
                if (d->touchpadFingers > kMaxTouchpadFingers) {
                    d->touchpadFingers = kMaxTouchpadFingers;
                }
            }
            if (type == SDL_GAMEPAD_TYPE_PS5) {
                caps |= kCapAdaptiveTriggers; // effect packets go through SDL_SendJoystickEffect
            }
            info.capabilities = caps;
            const char* name = SDL_GetGamepadName(d->gamepad);
            info.setName(name ? name : "Gamepad");
            if (config.enableMotionSensors) {
                setSensors(*d, true);
            }
        } else {
            if (!config.openJoysticks) {
                return;
            }
            d->joystick = SDL_OpenJoystick(instance);
            if (!d->joystick) {
                return;
            }
            info.kind = DeviceKind::Joystick;
            info.joystickKind = joystickKindOf(SDL_GetJoystickType(d->joystick));
            info.family = ControllerFamily::Generic;
            info.vendorId = SDL_GetJoystickVendor(d->joystick);
            info.productId = SDL_GetJoystickProduct(d->joystick);
            info.numAxes = clampCount(SDL_GetNumJoystickAxes(d->joystick), kMaxJoystickAxes);
            info.numButtons = clampCount(SDL_GetNumJoystickButtons(d->joystick), kMaxJoystickButtons);
            info.numHats = clampCount(SDL_GetNumJoystickHats(d->joystick), kMaxJoystickHats);
            const SDL_PropertiesID props = SDL_GetJoystickProperties(d->joystick);
            std::uint32_t caps = 0;
            if (SDL_GetBooleanProperty(props, SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false)) {
                caps |= kCapRumble;
            }
            if (SDL_GetBooleanProperty(props, SDL_PROP_JOYSTICK_CAP_RGB_LED_BOOLEAN, false)) {
                caps |= kCapLed;
            }
            info.capabilities = caps;
            const char* name = SDL_GetJoystickName(d->joystick);
            info.setName(name ? name : "Joystick");
        }
        d->alive = true;
        d->instance = instance;
        d->id = makeDeviceId(slot, nextLocalId++);
        info.id = d->id;
        sink->connectDevice(info);
    }

    void close(SdlDevice& d) noexcept {
        if (!d.alive) {
            return;
        }
        if (d.gamepad) {
            SDL_CloseGamepad(d.gamepad);
        } else if (d.joystick) {
            SDL_CloseJoystick(d.joystick);
        }
        if (sink) {
            sink->disconnectDevice(d.id);
        }
        d = SdlDevice{};
    }

    bool setSensors(SdlDevice& d, bool enabled) noexcept {
        if (!d.gamepad || (!d.gyro && !d.accel)) {
            return false;
        }
        bool ok = true;
        if (d.gyro) {
            ok &= SDL_SetGamepadSensorEnabled(d.gamepad, SDL_SENSOR_GYRO, enabled);
        }
        if (d.accel) {
            ok &= SDL_SetGamepadSensorEnabled(d.gamepad, SDL_SENSOR_ACCEL, enabled);
        }
        d.sensorsOn = enabled && ok;
        return ok;
    }

    void processHotplug() noexcept {
        for (;;) {
            HotplugEvent h;
            {
                std::lock_guard<std::mutex> lock(hotplugMutex);
                if (hotplugCount == 0) {
                    return;
                }
                h = hotplug[hotplugHead];
                hotplugHead = (hotplugHead + 1) % hotplug.size();
                --hotplugCount;
            }
            SdlDevice* existing = find(h.instance);
            switch (h.kind) {
            case HotplugKind::Added:
                open(h.instance);
                break;
            case HotplugKind::Removed:
                if (existing) {
                    close(*existing);
                }
                break;
            case HotplugKind::GamepadAdded:
                // A mapping appeared for a device first opened as a raw joystick: reopen it.
                if (existing && !existing->gamepad) {
                    close(*existing);
                }
                open(h.instance);
                break;
            }
        }
    }

    /// Replays the button and hat changes the watch noted since the last poll, in their order, so
    /// that a press and a release that both fell between two polls reach the sink.
    void replayButtons(IInputSink& out) noexcept {
        for (;;) {
            ButtonEvent b;
            {
                std::lock_guard<std::mutex> lock(hotplugMutex);
                if (buttonCount == 0) {
                    return;
                }
                b = buttonQueue[buttonHead];
                buttonHead = (buttonHead + 1) % buttonQueue.size();
                --buttonCount;
            }
            SdlDevice* d = find(b.instance);
            if (d == nullptr) {
                continue;
            }
            const bool down = b.value != 0;
            if (d->gamepad != nullptr) {
                if (b.kind != ButtonKind::Gamepad || b.index >= SDL_GAMEPAD_BUTTON_COUNT) {
                    continue; // a gamepad is read through its gamepad buttons only
                }
                const std::uint32_t bit = 1u << b.index;
                if (down != ((d->gpButtons & bit) != 0)) {
                    d->gpButtons = down ? (d->gpButtons | bit) : (d->gpButtons & ~bit);
                    out.pushRaw(makeRaw(RawEventType::GamepadButton, d->id, b.index, b.value));
                }
            } else if (d->joystick != nullptr && b.kind == ButtonKind::Joystick && b.index < d->info.numButtons) {
                const std::uint64_t bit = 1ull << (b.index & 63u);
                std::uint64_t& word = d->buttons[b.index >> 6];
                if (down != ((word & bit) != 0)) {
                    word = down ? (word | bit) : (word & ~bit);
                    out.pushRaw(makeRaw(RawEventType::JoystickButton, d->id, b.index, b.value));
                }
            } else if (d->joystick != nullptr && b.kind == ButtonKind::Hat && b.index < d->info.numHats) {
                if (b.value != d->hats[b.index]) {
                    d->hats[b.index] = b.value;
                    out.pushRaw(makeRaw(RawEventType::JoystickHat, d->id, b.index, b.value));
                }
            }
        }
    }

    void readGamepad(SdlDevice& d, IInputSink& out) noexcept {
        for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; ++a) {
            float v = normalizeAxis(SDL_GetGamepadAxis(d.gamepad, static_cast<SDL_GamepadAxis>(a)));
            if (a == SDL_GAMEPAD_AXIS_LEFTY || a == SDL_GAMEPAD_AXIS_RIGHTY) {
                v = -v; // CyPylor convention: +Y = up
            } else if (a >= SDL_GAMEPAD_AXIS_LEFT_TRIGGER && v < 0.0f) {
                v = 0.0f;
            }
            if (v != d.gpAxes[static_cast<std::size_t>(a)]) {
                d.gpAxes[static_cast<std::size_t>(a)] = v;
                out.pushRaw(makeRaw(RawEventType::GamepadAxis, d.id, static_cast<std::uint16_t>(a), 0, v));
            }
        }
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; ++b) {
            const bool down = SDL_GetGamepadButton(d.gamepad, static_cast<SDL_GamepadButton>(b));
            const std::uint32_t bit = 1u << b;
            if (down != ((d.gpButtons & bit) != 0)) {
                d.gpButtons = down ? (d.gpButtons | bit) : (d.gpButtons & ~bit);
                out.pushRaw(makeRaw(RawEventType::GamepadButton, d.id, static_cast<std::uint16_t>(b), down ? 1 : 0));
            }
        }
        if (d.sensorsOn) {
            float data[3] = {0.0f, 0.0f, 0.0f};
            if (d.gyro && SDL_GetGamepadSensorData(d.gamepad, SDL_SENSOR_GYRO, data, 3)) {
                const cyskalyr::Vec3 v =
                    cyskalyr::angularVelocityFromFrame(kSdlSensorFrame, cyskalyr::Vec3{data[0], data[1], data[2]});
                if (!(v == d.gyroValue)) {
                    d.gyroValue = v;
                    out.pushRaw(makeRaw(RawEventType::GamepadSensor, d.id,
                                        static_cast<std::uint16_t>(GamepadSensor::Gyro), 0, v.x, v.y, v.z));
                }
            }
            if (d.accel && SDL_GetGamepadSensorData(d.gamepad, SDL_SENSOR_ACCEL, data, 3)) {
                const cyskalyr::Vec3 v =
                    cyskalyr::pointFromFrame(kSdlSensorFrame, cyskalyr::Vec3{data[0], data[1], data[2]});
                if (!(v == d.accelValue)) {
                    d.accelValue = v;
                    out.pushRaw(makeRaw(RawEventType::GamepadSensor, d.id,
                                        static_cast<std::uint16_t>(GamepadSensor::Accelerometer), 0, v.x, v.y, v.z));
                }
            }
        }
        for (int f = 0; f < d.touchpadFingers; ++f) {
            bool down = false;
            float x = 0.0f;
            float y = 0.0f;
            float pressure = 0.0f;
            if (!SDL_GetGamepadTouchpadFinger(d.gamepad, 0, f, &down, &x, &y, &pressure)) {
                continue;
            }
            TouchpadFinger& cached = d.fingers[static_cast<std::size_t>(f)];
            if (down != cached.down || (down && (x != cached.x || y != cached.y || pressure != cached.pressure))) {
                cached = TouchpadFinger{x, y, pressure, down};
                out.pushRaw(makeRaw(RawEventType::GamepadTouchpad, d.id, static_cast<std::uint16_t>(f),
                                    down ? 1 : 0, x, y, pressure));
            }
        }
    }

    void readJoystick(SdlDevice& d, IInputSink& out) noexcept {
        for (std::uint8_t a = 0; a < d.info.numAxes; ++a) {
            const float v = normalizeAxis(SDL_GetJoystickAxis(d.joystick, a));
            if (v != d.axes[a]) {
                d.axes[a] = v;
                out.pushRaw(makeRaw(RawEventType::JoystickAxis, d.id, a, 0, v));
            }
        }
        for (std::uint8_t b = 0; b < d.info.numButtons; ++b) {
            const bool down = SDL_GetJoystickButton(d.joystick, b);
            const std::uint64_t bit = 1ull << (b & 63u);
            std::uint64_t& word = d.buttons[b >> 6];
            if (down != ((word & bit) != 0)) {
                word = down ? (word | bit) : (word & ~bit);
                out.pushRaw(makeRaw(RawEventType::JoystickButton, d.id, b, down ? 1 : 0));
            }
        }
        for (std::uint8_t h = 0; h < d.info.numHats; ++h) {
            const std::uint8_t mask = SDL_GetJoystickHat(d.joystick, h);
            if (mask != d.hats[h]) {
                d.hats[h] = mask;
                out.pushRaw(makeRaw(RawEventType::JoystickHat, d.id, h, mask));
            }
        }
    }
};

Sdl3DeviceBackend::Sdl3DeviceBackend(const Sdl3BackendConfig& config)
    : impl_(std::make_unique<Impl>(config)) {}

Sdl3DeviceBackend::~Sdl3DeviceBackend() { shutdown(); }

const Sdl3BackendConfig& Sdl3DeviceBackend::config() const noexcept { return impl_->config; }
bool Sdl3DeviceBackend::initialized() const noexcept { return impl_->initialized; }

Status Sdl3DeviceBackend::initialize(IInputSink& sink, std::uint8_t backendSlot) {
    CYPYLOR_SCOPE("CyPylor::Sdl3DeviceBackend::initialize");
    Impl& m = *impl_;
    if (m.initialized) {
        return Status{StatusCode::AlreadyExists, "SDL3 backend already initialized"};
    }
    if (backendSlot == 0) {
        return Status{StatusCode::InvalidArgument, "backend slot 0 is reserved"};
    }
    m.sink = &sink;
    m.slot = backendSlot;

    if (m.config.allowBackgroundEvents) {
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    }
    if (m.config.initSubsystems) {
        // Reference counted: cohabits with CySlyn, which owns SDL_INIT_VIDEO / SDL_INIT_EVENTS.
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD | SDL_INIT_JOYSTICK)) {
            m.sink = nullptr;
            return Status{StatusCode::BackendError, "SDL_InitSubSystem(GAMEPAD | JOYSTICK) failed"};
        }
        m.initFlags = SDL_INIT_GAMEPAD | SDL_INIT_JOYSTICK;
        if (SDL_InitSubSystem(SDL_INIT_HAPTIC)) {
            m.initFlags |= SDL_INIT_HAPTIC; // optional: force-feedback wheels
        }
    } else if (!(SDL_WasInit(SDL_INIT_GAMEPAD) & SDL_INIT_GAMEPAD)) {
        m.sink = nullptr;
        return Status{StatusCode::NotInitialized, "initSubsystems=false but SDL_INIT_GAMEPAD is not initialized"};
    }

    m.watchInstalled = SDL_AddEventWatch(&Impl::watch, &m);
    m.initialized = true;

    int count = 0;
    SDL_JoystickID* ids = SDL_GetJoysticks(&count); // init-time allocation (SDL side)
    if (ids) {
        for (int i = 0; i < count; ++i) {
            m.open(ids[i]);
        }
        SDL_free(ids);
    }
    return Status::ok();
}

void Sdl3DeviceBackend::shutdown() noexcept {
    CYPYLOR_SCOPE("CyPylor::Sdl3DeviceBackend::shutdown");
    Impl& m = *impl_;
    if (!m.initialized) {
        return;
    }
    if (m.watchInstalled) {
        SDL_RemoveEventWatch(&Impl::watch, &m);
        m.watchInstalled = false;
    }
    for (auto& d : m.devices) {
        m.close(d);
    }
    if (m.initFlags != 0) {
        SDL_QuitSubSystem(m.initFlags); // never SDL_Quit(): the host may still use SDL
        m.initFlags = 0;
    }
    {
        std::lock_guard<std::mutex> lock(m.hotplugMutex);
        m.hotplugHead = 0;
        m.hotplugCount = 0;
        m.buttonHead = 0;
        m.buttonCount = 0;
    }
    m.initialized = false;
    m.sink = nullptr;
}

void Sdl3DeviceBackend::poll(IInputSink& sink) noexcept {
    CYPYLOR_SCOPE("CyPylor::Sdl3DeviceBackend::poll");
    Impl& m = *impl_;
    if (!m.initialized) {
        return;
    }
    m.sink = &sink;
    if (!m.config.pollOnly) {
        SDL_PumpEvents(); // standalone: CyPylor owns the (window-less) SDL loop
    } else if (m.config.updateJoysticks) {
        SDL_UpdateJoysticks(); // cooperative: joystick state only, the event queue is untouched
    }
    m.processHotplug();
    m.replayButtons(sink);
    for (auto& d : m.devices) {
        if (!d.alive) {
            continue;
        }
        if (d.gamepad) {
            m.readGamepad(d, sink);
        } else if (d.joystick) {
            m.readJoystick(d, sink);
        }
    }
    if (!m.config.pollOnly || m.config.discardDeviceEvents) {
        // State is read by polling, so drop the controller events SDL queued to keep the queue
        // bounded: always when standalone, on request (discardDeviceEvents) when cooperative.
        // Other event types are left alone.
        SDL_FlushEvents(SDL_EVENT_JOYSTICK_AXIS_MOTION, SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED);
        SDL_FlushEvent(SDL_EVENT_SENSOR_UPDATE);
    }
}

Status Sdl3DeviceBackend::setRumble(DeviceId device, const RumbleRequest& r) noexcept {
    CYPYLOR_SCOPE("CyPylor::Sdl3DeviceBackend::setRumble");
    SdlDevice* d = impl_->find(device);
    if (!d) {
        return Status{StatusCode::NotFound, "unknown SDL3 device"};
    }
    const bool ok = d->gamepad ? SDL_RumbleGamepad(d->gamepad, toMotor(r.lowFrequency), toMotor(r.highFrequency), r.durationMs)
                               : SDL_RumbleJoystick(d->joystick, toMotor(r.lowFrequency), toMotor(r.highFrequency), r.durationMs);
    return ok ? Status::ok() : Status{StatusCode::Unsupported, "SDL rumble failed"};
}

Status Sdl3DeviceBackend::setTriggerRumble(DeviceId device, const TriggerRumbleRequest& r) noexcept {
    CYPYLOR_SCOPE("CyPylor::Sdl3DeviceBackend::setTriggerRumble");
    SdlDevice* d = impl_->find(device);
    if (!d) {
        return Status{StatusCode::NotFound, "unknown SDL3 device"};
    }
    const bool ok = d->gamepad ? SDL_RumbleGamepadTriggers(d->gamepad, toMotor(r.left), toMotor(r.right), r.durationMs)
                               : SDL_RumbleJoystickTriggers(d->joystick, toMotor(r.left), toMotor(r.right), r.durationMs);
    return ok ? Status::ok() : Status{StatusCode::Unsupported, "SDL trigger rumble failed"};
}

Status Sdl3DeviceBackend::setLed(DeviceId device, LedColor c) noexcept {
    CYPYLOR_SCOPE("CyPylor::Sdl3DeviceBackend::setLed");
    SdlDevice* d = impl_->find(device);
    if (!d) {
        return Status{StatusCode::NotFound, "unknown SDL3 device"};
    }
    const bool ok = d->gamepad ? SDL_SetGamepadLED(d->gamepad, c.r, c.g, c.b) : SDL_SetJoystickLED(d->joystick, c.r, c.g, c.b);
    return ok ? Status::ok() : Status{StatusCode::Unsupported, "SDL LED failed"};
}

Status Sdl3DeviceBackend::setAdaptiveTriggers(DeviceId device, const AdaptiveTriggerEffect& left,
                                              const AdaptiveTriggerEffect& right) noexcept {
    SdlDevice* d = impl_->find(device);
    if (!d) {
        return Status{StatusCode::NotFound, "unknown SDL3 device"};
    }
    if (!d->info.hasCapability(kCapAdaptiveTriggers)) {
        return Status{StatusCode::Unsupported, "device has no adaptive triggers"};
    }
    const DualSenseEffectPacket packet = encodeDualSenseTriggerEffects(left, right);
    if (!SDL_SendJoystickEffect(d->joystick, packet.bytes.data(), static_cast<int>(packet.bytes.size()))) {
        return Status{StatusCode::BackendError, "SDL_SendJoystickEffect failed"};
    }
    return Status::ok();
}

Status Sdl3DeviceBackend::setSensorsEnabled(DeviceId device, bool enabled) noexcept {
    CYPYLOR_SCOPE("CyPylor::Sdl3DeviceBackend::setSensorsEnabled");
    SdlDevice* d = impl_->find(device);
    if (!d) {
        return Status{StatusCode::NotFound, "unknown SDL3 device"};
    }
    return impl_->setSensors(*d, enabled) ? Status::ok()
                                          : Status{StatusCode::Unsupported, "device has no motion sensors"};
}

std::size_t Sdl3DeviceBackend::openDeviceCount() const noexcept {
    std::size_t n = 0;
    for (const auto& d : impl_->devices) {
        n += d.alive ? 1u : 0u;
    }
    return n;
}

std::uint32_t Sdl3DeviceBackend::sdlInstanceId(DeviceId device) const noexcept {
    const SdlDevice* d = impl_->find(device);
    return d ? static_cast<std::uint32_t>(d->instance) : 0u;
}

DeviceId Sdl3DeviceBackend::deviceForInstance(std::uint32_t sdlInstanceId) const noexcept {
    const SdlDevice* d = impl_->find(static_cast<SDL_JoystickID>(sdlInstanceId));
    return d ? d->id : kInvalidDevice;
}

const char* Sdl3DeviceBackend::linkedSdlVersion() noexcept {
    static char text[24] = {};
    if (text[0] == '\0') {
        const int v = SDL_GetVersion();
        std::snprintf(text, sizeof(text), "%d.%d.%d", SDL_VERSIONNUM_MAJOR(v), SDL_VERSIONNUM_MINOR(v),
                      SDL_VERSIONNUM_MICRO(v));
    }
    return text;
}

} // namespace cypylor
