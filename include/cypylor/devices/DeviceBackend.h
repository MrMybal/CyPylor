// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/core/Status.h"
#include "cypylor/core/Types.h"
#include "cypylor/devices/Gamepad.h"
#include "cypylor/devices/Haptics.h"
#include "cypylor/devices/Hotas.h"

#include <array>
#include <cstdint>
#include <string_view>

namespace cypylor {

// ---------------------------------------------------------------------------
// Raw events: the single, fixed-size (24 bytes), POD currency between backends, the
// InputSystem, the recorder and the player. Everything that influences action evaluation goes
// through a RawInputEvent, which is what makes replays bit-exact.
// ---------------------------------------------------------------------------
enum class RawEventType : std::uint8_t {
    None = 0,
    Key,             ///< code = KeyCode, flags = down
    MouseMotion,     ///< v0,v1 = relative delta (pixels)
    MousePosition,   ///< v0,v1 = absolute position (pixels)
    MouseButton,     ///< code = MouseButton, flags = down
    MouseWheel,      ///< v0,v1 = wheel x,y ticks
    GamepadButton,   ///< code = GamepadButton, flags = down
    GamepadAxis,     ///< code = GamepadAxis, v0 = value
    GamepadSensor,   ///< code = GamepadSensor, v0..v2
    GamepadTouchpad, ///< code = finger, flags = down, v0,v1 = x,y, v2 = pressure
    JoystickAxis,    ///< code = axis, v0 = value
    JoystickButton,  ///< code = button, flags = down
    JoystickHat,     ///< code = hat, flags = HatDirection mask
    Touch,           ///< flags = TouchPhase, aux = finger id, v0,v1 = x,y, v2 = pressure
    XrAxis,          ///< code = hand << 8 | XrAxis, v0 = value
    XrButton,        ///< code = hand << 8 | XrButton, flags = down
    XrPosePosition,  ///< code = hand << 8 | XrPoseKind, flags = valid, v = position
    XrPoseRotation,  ///< code = hand << 8 | XrPoseKind, v = quat xyz, aux = bit_cast(w)
    DeviceConnected, ///< code = DeviceKind, aux = packed DeviceInfo summary
    DeviceDisconnected,
    AssignPlayer,    ///< code = PlayerIndex (recorded so replays reproduce assignments)
    Count
};

struct RawInputEvent {
    RawEventType type = RawEventType::None;
    std::uint8_t flags = 0;
    std::uint16_t code = 0;
    DeviceId device{};
    std::uint32_t aux = 0;
    float v[3] = {0.0f, 0.0f, 0.0f};
};

// ---------------------------------------------------------------------------
// Device description
// ---------------------------------------------------------------------------
struct DeviceInfo {
    DeviceId id{};
    DeviceKind kind = DeviceKind::Unknown;
    ControllerFamily family = ControllerFamily::Unknown;
    JoystickKind joystickKind = JoystickKind::Generic;
    std::uint8_t numAxes = 0;
    std::uint8_t numButtons = 0;
    std::uint8_t numHats = 0;
    std::uint8_t numTouchpads = 0;
    std::uint16_t vendorId = 0;
    std::uint16_t productId = 0;
    std::uint32_t capabilities = 0; ///< DeviceCapability bits
    std::array<char, 64> name{};

    void setName(std::string_view text) noexcept {
        const std::size_t n = text.size() < name.size() - 1 ? text.size() : name.size() - 1;
        for (std::size_t i = 0; i < n; ++i) {
            name[i] = text[i];
        }
        name[n] = '\0';
    }
    [[nodiscard]] bool hasCapability(std::uint32_t cap) const noexcept {
        return (capabilities & cap) == cap;
    }
};

/// Packs the fields of DeviceInfo that influence evaluation into RawInputEvent::aux.
constexpr std::uint32_t packDeviceSummary(const DeviceInfo& info) noexcept {
    return static_cast<std::uint32_t>(info.family) |
           (static_cast<std::uint32_t>(info.joystickKind) << 8) |
           (static_cast<std::uint32_t>(info.numAxes) << 16) |
           (static_cast<std::uint32_t>(info.numButtons) << 24);
}
void unpackDeviceSummary(const RawInputEvent& event, DeviceInfo& out) noexcept;

// ---------------------------------------------------------------------------
// Backend <-> InputSystem contract
// ---------------------------------------------------------------------------
/// Implemented by InputSystem. Backends call it from IDeviceBackend::poll() (same thread as
/// InputSystem::update()). Every call is O(1) and allocation-free.
class IInputSink {
public:
    virtual void pushRaw(const RawInputEvent& event) noexcept = 0;
    virtual void connectDevice(const DeviceInfo& info) noexcept = 0;
    virtual void disconnectDevice(DeviceId device) noexcept = 0;

protected:
    ~IInputSink() = default;
};

class InputSystem;
class IDeviceBackend;

namespace detail {
/// Called by ~IDeviceBackend(): forgets a backend destroyed while still attached to a system.
void releaseBackendFromHost(InputSystem& host, IDeviceBackend& backend) noexcept;
} // namespace detail

/// A source of physical devices: VirtualDeviceBackend (headless, Core), Sdl3DeviceBackend
/// (CyPylor::Sdl3Devices), or any custom platform backend.
///
/// Lifetime: a backend may be destroyed before or after the InputSystem it was added to.
/// InputSystem shuts attached backends down in its destructor; a backend destroyed first
/// detaches itself (derived destructors must call their own shutdown()).
class IDeviceBackend {
public:
    IDeviceBackend() = default;
    IDeviceBackend(const IDeviceBackend&) = delete;
    IDeviceBackend& operator=(const IDeviceBackend&) = delete;
    virtual ~IDeviceBackend() {
        if (host_) {
            detail::releaseBackendFromHost(*host_, *this);
        }
    }

    [[nodiscard]] virtual const char* name() const noexcept = 0;
    /// `backendSlot` (1..15) must be used as the high byte of every DeviceId (makeDeviceId).
    virtual Status initialize(IInputSink& sink, std::uint8_t backendSlot) = 0;
    virtual void shutdown() noexcept = 0;
    /// Called at the start of every InputSystem::update(). Must not allocate.
    virtual void poll(IInputSink& sink) noexcept = 0;

    virtual Status setRumble(DeviceId device, const RumbleRequest& request) noexcept {
        (void)device, (void)request;
        return Status{StatusCode::Unsupported, "rumble not supported"};
    }
    virtual Status setTriggerRumble(DeviceId device, const TriggerRumbleRequest& request) noexcept {
        (void)device, (void)request;
        return Status{StatusCode::Unsupported, "trigger rumble not supported"};
    }
    virtual Status setLed(DeviceId device, LedColor color) noexcept {
        (void)device, (void)color;
        return Status{StatusCode::Unsupported, "LED not supported"};
    }
    virtual Status setAdaptiveTriggers(DeviceId device, const AdaptiveTriggerEffect& left,
                                       const AdaptiveTriggerEffect& right) noexcept {
        (void)device, (void)left, (void)right;
        return Status{StatusCode::Unsupported, "adaptive triggers not supported"};
    }
    virtual Status setSensorsEnabled(DeviceId device, bool enabled) noexcept {
        (void)device, (void)enabled;
        return Status{StatusCode::Unsupported, "sensors not supported"};
    }

    /// InputSystem this backend is attached to (nullptr if none).
    [[nodiscard]] InputSystem* host() const noexcept { return host_; }

private:
    friend class InputSystem;
    InputSystem* host_ = nullptr;
};

} // namespace cypylor
