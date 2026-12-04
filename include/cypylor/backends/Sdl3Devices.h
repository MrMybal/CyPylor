// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
//
// CyPylor::Sdl3Devices - hardware backend built on SDL3 (zlib). This header is SDL-free: SDL3 is
// a private, link-only dependency of the static library (pImpl), so consumers never see
// <SDL3/...>.
#pragma once

#include "cypylor/devices/DeviceBackend.h"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace cypylor {

struct Sdl3BackendConfig {
    /// Cooperative mode for a host that already owns the SDL3 event loop (CySlyn): the backend
    /// never calls SDL_PumpEvents / SDL_PollEvent (nor SDL_FlushEvents, unless
    /// discardDeviceEvents), so window events are never stolen. Hot-plug is observed through
    /// SDL_AddEventWatch (watchers do not consume events).
    bool pollOnly = false;
    /// pollOnly only: call SDL_UpdateJoysticks() every poll (set false if the host pumps events
    /// right before InputSystem::update()).
    bool updateJoysticks = true;
    /// pollOnly only: after the state is read, drop the joystick, gamepad and sensor events from
    /// SDL's queue, as the standalone mode does. For a host whose event loop gives back the
    /// events it does not read (CySlyn does) when nobody else reads them: without this they pile
    /// up in SDL's queue, frame after frame. Other event types are left alone. Hot-plug is not
    /// lost: it comes through the event watch.
    bool discardDeviceEvents = false;
    /// Initialize SDL_INIT_GAMEPAD | SDL_INIT_JOYSTICK (+ SDL_INIT_HAPTIC when available) with
    /// reference-counted SDL_InitSubSystem, released with SDL_QuitSubSystem. SDL_Quit() is never
    /// called by CyPylor.
    bool initSubsystems = true;
    /// Keep receiving controller input while the window is unfocused / in headless processes.
    bool allowBackgroundEvents = true;
    /// Enable gyroscope and accelerometer streaming on gamepads that have them.
    bool enableMotionSensors = true;
    /// Open non-gamepad joysticks (HOTAS, throttles, pedals, wheels...).
    bool openJoysticks = true;
};

/// 1 500+ gamepads through SDL_Gamepad's mapping database (Xbox, DualShock / DualSense,
/// Switch Pro / Joy-Con, Steam Controller / Deck, 8BitDo...), raw SDL_Joystick for HOTAS
/// (16 axes, 4 POV hats, 128 buttons), gyro / accelerometer, touchpads, LEDs, rumble, Impulse
/// Triggers and DualSense adaptive triggers (SDL_SendJoystickEffect). poll() is allocation-free
/// on CyPylor's side; hot-plug opens / closes SDL handles.
class Sdl3DeviceBackend final : public IDeviceBackend {
public:
    explicit Sdl3DeviceBackend(const Sdl3BackendConfig& config = {});
    ~Sdl3DeviceBackend() override;
    Sdl3DeviceBackend(const Sdl3DeviceBackend&) = delete;
    Sdl3DeviceBackend& operator=(const Sdl3DeviceBackend&) = delete;

    [[nodiscard]] const char* name() const noexcept override { return "SDL3"; }
    Status initialize(IInputSink& sink, std::uint8_t backendSlot) override;
    void shutdown() noexcept override;
    void poll(IInputSink& sink) noexcept override;

    Status setRumble(DeviceId device, const RumbleRequest& request) noexcept override;
    Status setTriggerRumble(DeviceId device, const TriggerRumbleRequest& request) noexcept override;
    Status setLed(DeviceId device, LedColor color) noexcept override;
    Status setAdaptiveTriggers(DeviceId device, const AdaptiveTriggerEffect& left,
                               const AdaptiveTriggerEffect& right) noexcept override;
    Status setSensorsEnabled(DeviceId device, bool enabled) noexcept override;

    [[nodiscard]] const Sdl3BackendConfig& config() const noexcept;
    [[nodiscard]] bool initialized() const noexcept;
    [[nodiscard]] std::size_t openDeviceCount() const noexcept;
    /// SDL_JoystickID <-> DeviceId (tools, tests, diagnostics).
    [[nodiscard]] std::uint32_t sdlInstanceId(DeviceId device) const noexcept;
    [[nodiscard]] DeviceId deviceForInstance(std::uint32_t sdlInstanceId) const noexcept;
    /// Version of the SDL3 library actually linked, e.g. "3.4.20".
    static const char* linkedSdlVersion() noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace cypylor
