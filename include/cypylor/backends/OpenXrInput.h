// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
//
// CyPylor::OpenXr - IXrInputSource implemented on top of OpenXR actions. This header is
// OpenXR-free: handles are passed as integers and the loader entry point as a type-erased
// function pointer, so consumers include <openxr/openxr.h> only in their own code.
//
// CyPylor never links the OpenXR loader: the application owns XrInstance / XrSession, gives
// its xrGetInstanceProcAddr, and every function is resolved through it.
#pragma once

#include "cypylor/core/Status.h"
#include "cypylor/devices/XrInputSource.h"

#include <array>
#include <cstdint>
#include <memory>
#include <type_traits>

namespace cypylor {

/// Converts an OpenXR handle (a pointer on 64-bit targets, a uint64_t on 32-bit ones).
template <class Handle>
std::uint64_t xrHandleValue(Handle handle) noexcept {
    if constexpr (std::is_pointer_v<Handle>) {
        return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(handle));
    } else {
        return static_cast<std::uint64_t>(handle);
    }
}

struct OpenXrHandles {
    using VoidFunction = void (*)();
    std::uint64_t instance = 0;       ///< XrInstance
    std::uint64_t session = 0;        ///< XrSession (state READY or later)
    std::uint64_t referenceSpace = 0; ///< XrSpace poses are located in (STAGE / LOCAL...)
    /// PFN_xrGetInstanceProcAddr: `reinterpret_cast<OpenXrHandles::VoidFunction>(xrGetInstanceProcAddr)`.
    VoidFunction getInstanceProcAddr = nullptr;
};

struct OpenXrInputConfig {
    const char* actionSetName = "cypylor";
    const char* actionSetLocalizedName = "CyPylor";
    std::uint32_t actionSetPriority = 0;
    /// Suggested bindings (unsupported profiles are skipped; at least one must be accepted).
    bool suggestTouchController = true; ///< /interaction_profiles/oculus/touch_controller (Quest)
    bool suggestIndexController = true; ///< /interaction_profiles/valve/index_controller
    bool suggestSimpleController = true; ///< /interaction_profiles/khr/simple_controller
    /// xrAttachSessionActionSets can only be called once per session. Set false when the
    /// application attaches its own action sets too: it must then attach actionSet() with them.
    bool attachToSession = true;
    /// Set false when the application calls xrSyncActions itself (including actionSet()).
    bool syncActions = true;
};

/// Usage per frame (after xrWaitFrame, before InputSystem::update):
///     xrSource.beginFrame(frameState.predictedDisplayTime);
///     input.update(dt);
/// Poses are converted to Cyngine's frame (left-handed, +X forward, +Y right, +Z up, centimetres)
/// relative to the reference space given at initialization.
class OpenXrInputSource final : public IXrInputSource {
public:
    OpenXrInputSource();
    ~OpenXrInputSource() override;
    OpenXrInputSource(const OpenXrInputSource&) = delete;
    OpenXrInputSource& operator=(const OpenXrInputSource&) = delete;

    /// Resolves functions, creates the action set, actions and pose spaces, suggests bindings
    /// and (by default) attaches the action set. Allocation happens here only.
    Status initialize(const OpenXrHandles& handles, const OpenXrInputConfig& config = {});
    /// Destroys spaces and the action set. Call before xrDestroySession.
    void shutdown() noexcept;
    [[nodiscard]] bool initialized() const noexcept;

    /// Syncs actions (unless syncActions=false) and caches both controllers for `displayTime`
    /// (XrTime, nanoseconds). Allocation-free. If the sync fails (session lost), both controllers
    /// become inactive: everything they held is released.
    Status beginFrame(std::int64_t displayTime) noexcept;
    /// Re-queries the interaction profile; call on XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED.
    void refreshInteractionProfile() noexcept;

    // IXrInputSource
    [[nodiscard]] const char* name() const noexcept override { return "OpenXR"; }
    [[nodiscard]] const char* interactionProfile() const noexcept override;
    bool pollState(XrHand hand, XrControllerState& out) noexcept override;
    Status applyHaptic(XrHand hand, const XrHapticRequest& request) noexcept override;
    /// Stops the vibration of one hand (xrStopHapticFeedback).
    Status stopHaptic(XrHand hand) noexcept;

    /// XrActionSet created by initialize() (to attach / sync with application sets).
    [[nodiscard]] std::uint64_t actionSet() const noexcept;
    /// Number of interaction profiles whose suggested bindings were accepted by the runtime.
    [[nodiscard]] std::uint32_t acceptedProfiles() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace cypylor
