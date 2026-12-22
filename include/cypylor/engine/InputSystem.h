// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/actions/InputAction.h"
#include "cypylor/actions/InputSource.h"
#include "cypylor/actions/MappingContext.h"
#include "cypylor/actions/Rebinding.h"
#include "cypylor/core/Hash.h"
#include "cypylor/core/Status.h"
#include "cypylor/core/Types.h"
#include "cypylor/devices/DeviceBackend.h"
#include "cypylor/devices/DeviceManager.h"
#include "cypylor/devices/Haptics.h"
#include "cypylor/devices/Touch.h"
#include "cypylor/devices/XrInputSource.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace cypylor {

class InputRecorder;

struct InputSystemConfig {
    std::uint32_t eventQueueCapacity = 4096;   ///< raw events buffered between two updates
    std::uint16_t maxDevices = 32;
    std::uint16_t maxActions = 512;
    std::uint32_t maxBindingsPerPlayer = 2048; ///< flattened bindings of all stacked contexts
    std::uint8_t maxContextsPerPlayer = 16;
    std::uint8_t maxBackends = 8;
    AutoAssignPolicy assignPolicy = AutoAssignPolicy::GamepadPerPlayer;
    GestureConfig gestures{};
    PlayerIndex xrPlayer = 0;
    bool createBuiltinDevices = true; ///< keyboard / mouse / touch / XR injection devices
};

/// Enhanced Input façade, 100 % window-independent.
///
/// Frame model (single thread, fixed or variable step):
///   1. push*() / pushRaw() from any producer (CySlyn bridge, tools, tests) - O(1), no alloc
///   2. update(dt): polls backends and XR, drains the raw queue into device state, recognizes
///      gestures, evaluates every action of every player with stacked contexts, modifiers and
///      triggers. update() performs **zero heap allocation** after setup.
///   3. query actionState() / actionValue() / isTriggered() ...
class InputSystem final : public IInputSink {
public:
    explicit InputSystem(const InputSystemConfig& config = {});
    ~InputSystem();
    InputSystem(const InputSystem&) = delete;
    InputSystem& operator=(const InputSystem&) = delete;

    [[nodiscard]] const InputSystemConfig& config() const noexcept;

    // --- actions ---------------------------------------------------------------------------
    Status registerAction(const InputActionDesc& desc);
    [[nodiscard]] const InputActionDesc* findAction(ActionId id) const noexcept;
    [[nodiscard]] std::size_t actionCount() const noexcept;

    // --- mapping contexts (per player, higher priority first) ------------------------------
    /// The context is referenced, not copied: it must outlive its registration. Edits made to
    /// it later are picked up automatically at the next update().
    Status addMappingContext(const MappingContext& context, std::int32_t priority,
                             PlayerIndex player = 0);
    Status removeMappingContext(ContextId context, PlayerIndex player = 0);
    void clearMappingContexts(PlayerIndex player) noexcept;
    [[nodiscard]] bool hasMappingContext(ContextId context, PlayerIndex player = 0) const noexcept;
    [[nodiscard]] std::size_t mappingContextCount(PlayerIndex player) const noexcept;
    /// Copies the active contexts of a player (highest priority first). Returns the count.
    std::size_t activeContexts(PlayerIndex player, std::span<const MappingContext*> out) const noexcept;
    /// Forces a rebuild of the flattened binding tables at the next update().
    void refreshMappings() noexcept;

    // --- backends & XR ---------------------------------------------------------------------
    Status addBackend(IDeviceBackend& backend);
    void removeBackend(IDeviceBackend& backend) noexcept;
    [[nodiscard]] IDeviceBackend* backendFor(DeviceId device) const noexcept;
    Status attachXrSource(IXrInputSource& source) noexcept;
    void detachXrSource() noexcept;

    // --- devices ---------------------------------------------------------------------------
    [[nodiscard]] DeviceManager& devices() noexcept;
    [[nodiscard]] const DeviceManager& devices() const noexcept;
    /// Queued (recorded) player assignment, applied in order during the next update().
    void assignDevice(DeviceId device, PlayerIndex player) noexcept;

    // --- IInputSink --------------------------------------------------------------------------
    void pushRaw(const RawInputEvent& event) noexcept override;
    void connectDevice(const DeviceInfo& info) noexcept override;
    void disconnectDevice(DeviceId device) noexcept override;

    // --- injection helpers (default to the built-in devices) -------------------------------
    void pushKey(KeyCode key, bool down, DeviceId device = kBuiltinKeyboard) noexcept;
    void pushMouseMotion(float dx, float dy, DeviceId device = kBuiltinMouse) noexcept;
    void pushMousePosition(float x, float y, DeviceId device = kBuiltinMouse) noexcept;
    void pushMouseButton(MouseButton button, bool down, DeviceId device = kBuiltinMouse) noexcept;
    void pushMouseWheel(float x, float y, DeviceId device = kBuiltinMouse) noexcept;
    void pushGamepadButton(DeviceId device, GamepadButton button, bool down) noexcept;
    void pushGamepadAxis(DeviceId device, GamepadAxis axis, float value) noexcept;
    void pushGamepadSensor(DeviceId device, GamepadSensor sensor, cyskalyr::Vec3 value) noexcept;
    void pushGamepadTouchpad(DeviceId device, std::uint8_t finger, bool down, float x, float y,
                             float pressure) noexcept;
    void pushJoystickAxis(DeviceId device, std::uint8_t axis, float value) noexcept;
    void pushJoystickButton(DeviceId device, std::uint8_t button, bool down) noexcept;
    void pushJoystickHat(DeviceId device, std::uint8_t hat, std::uint8_t mask) noexcept;
    void pushTouch(TouchPhase phase, std::uint32_t fingerId, float x, float y,
                   float pressure = 1.0f, DeviceId device = kBuiltinTouch) noexcept;
    /// Releases every held key / button / hat / touch of every device (window focus loss), those
    /// pressed since the last update() included. Queued: applied in order by the next update().
    void releaseAll() noexcept;

    // --- frame -------------------------------------------------------------------------------
    void update(float dt) noexcept;
    [[nodiscard]] std::uint64_t tickIndex() const noexcept;

    // --- queries ----------------------------------------------------------------------------
    /// Never null: unknown actions / players return a static zero state.
    [[nodiscard]] const ActionState& actionState(ActionId action, PlayerIndex player = 0) const noexcept;
    [[nodiscard]] InputValue actionValue(ActionId action, PlayerIndex player = 0) const noexcept;
    [[nodiscard]] ActionPhase actionPhase(ActionId action, PlayerIndex player = 0) const noexcept;
    [[nodiscard]] bool isTriggered(ActionId action, PlayerIndex player = 0) const noexcept;
    [[nodiscard]] bool wasStarted(ActionId action, PlayerIndex player = 0) const noexcept;
    [[nodiscard]] bool wasCompleted(ActionId action, PlayerIndex player = 0) const noexcept;
    [[nodiscard]] bool wasCanceled(ActionId action, PlayerIndex player = 0) const noexcept;
    [[nodiscard]] std::span<const GestureEvent> gestures() const noexcept;
    [[nodiscard]] const XrControllerState& xrState(XrHand hand) const noexcept;
    /// Raw value of a source for a player this frame (debug UI, calibration screens).
    [[nodiscard]] InputValue readSource(PlayerIndex player, InputSource source) const noexcept;
    /// Sources currently bound to `action` for `player` (unblocked bindings, priority order).
    std::size_t findBindings(PlayerIndex player, ActionId action, std::span<InputSource> out) const noexcept;

    // --- haptics (routed to the player's last active gamepad / joystick) --------------------
    Status playRumble(PlayerIndex player, const RumbleRequest& request) noexcept;
    Status playTriggerRumble(PlayerIndex player, const TriggerRumbleRequest& request) noexcept;
    /// Stops the body and trigger motors of every connected device, of every player, at once
    /// (window focus loss, pause). Adaptive triggers and lights are settings: they stay.
    void stopRumble() noexcept;
    Status setLightColor(PlayerIndex player, LedColor color) noexcept;
    Status setAdaptiveTriggers(PlayerIndex player, const AdaptiveTriggerEffect& left,
                               const AdaptiveTriggerEffect& right) noexcept;
    Status setMotionSensorsEnabled(PlayerIndex player, bool enabled) noexcept;
    Status playXrHaptic(XrHand hand, const XrHapticRequest& request) noexcept;
    [[nodiscard]] DeviceId hapticDevice(PlayerIndex player) const noexcept;

    // --- rebinding capture --------------------------------------------------------------------
    Status beginCapture(const CaptureOptions& options = {}) noexcept;
    void cancelCapture() noexcept;
    void resetCapture() noexcept;
    [[nodiscard]] CaptureStatus captureStatus() const noexcept;
    [[nodiscard]] InputSource capturedSource() const noexcept;
    [[nodiscard]] DeviceId capturedDevice() const noexcept;

    // --- replay / determinism -----------------------------------------------------------------
    void setRecorder(InputRecorder* recorder) noexcept;
    /// FNV-1a hash of every action state of every player (bit-exact comparison).
    [[nodiscard]] std::uint64_t stateHash() const noexcept;

    struct Stats {
        std::uint32_t droppedEvents = 0;      ///< total, queue overflow
        std::uint32_t lastFrameEvents = 0;    ///< raw events processed by the last update()
        std::uint32_t activeBindings = 0;     ///< flattened bindings over all players
        std::uint32_t rebuilds = 0;           ///< binding table rebuilds performed
    };
    [[nodiscard]] const Stats& stats() const noexcept;

private:
    friend void detail::releaseBackendFromHost(InputSystem& host, IDeviceBackend& backend) noexcept;
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace cypylor
