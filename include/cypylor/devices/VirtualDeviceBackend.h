// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/devices/DeviceBackend.h"
#include "cypylor/devices/KeyCode.h"
#include "cypylor/devices/MouseState.h"
#include "cypylor/devices/Touch.h"

#include <cstdint>
#include <string_view>
#include <vector>

namespace cypylor {

/// 100 % headless backend: scripts virtual keyboards, mice, gamepads, HOTAS and touch screens.
/// Calls are queued and delivered in order at the next poll(), exactly like a hardware backend.
/// Haptic requests are recorded so tests can assert rumble / LED / adaptive trigger output.
class VirtualDeviceBackend final : public IDeviceBackend {
public:
    struct HapticLog {
        RumbleRequest rumble{};
        TriggerRumbleRequest triggerRumble{};
        LedColor led{};
        AdaptiveTriggerEffect leftTrigger{};
        AdaptiveTriggerEffect rightTrigger{};
        DualSenseEffectPacket lastEffectPacket{};
        bool sensorsEnabled = false;
        std::uint32_t rumbleCount = 0;
        std::uint32_t triggerRumbleCount = 0;
        std::uint32_t ledCount = 0;
        std::uint32_t adaptiveTriggerCount = 0;
    };

    explicit VirtualDeviceBackend(std::uint32_t queueCapacity = 4096, std::uint16_t maxDevices = 64);
    ~VirtualDeviceBackend() override { shutdown(); }

    [[nodiscard]] const char* name() const noexcept override { return "Virtual"; }
    Status initialize(IInputSink& sink, std::uint8_t backendSlot) override;
    void shutdown() noexcept override;
    void poll(IInputSink& sink) noexcept override;

    Status setRumble(DeviceId device, const RumbleRequest& request) noexcept override;
    Status setTriggerRumble(DeviceId device, const TriggerRumbleRequest& request) noexcept override;
    Status setLed(DeviceId device, LedColor color) noexcept override;
    Status setAdaptiveTriggers(DeviceId device, const AdaptiveTriggerEffect& left,
                               const AdaptiveTriggerEffect& right) noexcept override;
    Status setSensorsEnabled(DeviceId device, bool enabled) noexcept override;

    // --- hot-plug -------------------------------------------------------------------------
    /// Devices can only be created once the backend has been added to an InputSystem.
    DeviceId addKeyboard(std::string_view name = "Virtual Keyboard") noexcept;
    DeviceId addMouse(std::string_view name = "Virtual Mouse") noexcept;
    DeviceId addTouchScreen(std::string_view name = "Virtual Touch Screen") noexcept;
    DeviceId addGamepad(ControllerFamily family, std::string_view name = "Virtual Gamepad",
                        std::uint32_t capabilities = 0xFFFFFFFFu) noexcept;
    DeviceId addJoystick(JoystickKind kind, std::uint8_t axes, std::uint8_t buttons,
                         std::uint8_t hats, std::string_view name = "Virtual Joystick") noexcept;
    void removeDevice(DeviceId device) noexcept;

    // --- input scripting ------------------------------------------------------------------
    void key(DeviceId device, KeyCode key, bool down) noexcept;
    void mouseMotion(DeviceId device, float dx, float dy) noexcept;
    void mouseButton(DeviceId device, MouseButton button, bool down) noexcept;
    void mouseWheel(DeviceId device, float x, float y) noexcept;
    void gamepadButton(DeviceId device, GamepadButton button, bool down) noexcept;
    void gamepadAxis(DeviceId device, GamepadAxis axis, float value) noexcept;
    void gamepadSensor(DeviceId device, GamepadSensor sensor, cyskalyr::Vec3 value) noexcept;
    void gamepadTouchpad(DeviceId device, std::uint8_t finger, bool down, float x, float y,
                         float pressure) noexcept;
    void joystickAxis(DeviceId device, std::uint8_t axis, float value) noexcept;
    void joystickButton(DeviceId device, std::uint8_t button, bool down) noexcept;
    void joystickHat(DeviceId device, std::uint8_t hat, std::uint8_t mask) noexcept;
    void touch(DeviceId device, TouchPhase phase, std::uint32_t fingerId, float x, float y,
               float pressure = 1.0f) noexcept;

    [[nodiscard]] const HapticLog* haptics(DeviceId device) const noexcept;
    [[nodiscard]] std::uint32_t droppedOperations() const noexcept { return dropped_; }
    [[nodiscard]] bool initialized() const noexcept { return sink_ != nullptr; }
    [[nodiscard]] std::uint8_t backendSlot() const noexcept { return slot_; }

private:
    enum class OpType : std::uint8_t { Raw, Connect, Disconnect };
    struct Op {
        OpType type = OpType::Raw;
        std::uint16_t deviceIndex = 0;
        RawInputEvent event{};
    };
    struct VirtualDevice {
        DeviceInfo info{};
        HapticLog haptics{};
        bool alive = false;
    };

    DeviceId addDevice(DeviceInfo info) noexcept;
    void enqueue(const Op& op) noexcept;
    void raw(DeviceId device, RawEventType type, std::uint16_t code, std::uint8_t flags,
             float v0 = 0.0f, float v1 = 0.0f, float v2 = 0.0f, std::uint32_t aux = 0) noexcept;
    VirtualDevice* findDevice(DeviceId device) noexcept;
    const VirtualDevice* findDevice(DeviceId device) const noexcept;

    IInputSink* sink_ = nullptr;
    std::uint8_t slot_ = 0;
    std::vector<Op> queue_;
    std::size_t head_ = 0;
    std::size_t count_ = 0;
    std::vector<VirtualDevice> devices_;
    std::uint32_t nextLocalId_ = 1;
    std::uint32_t dropped_ = 0;
};

} // namespace cypylor
