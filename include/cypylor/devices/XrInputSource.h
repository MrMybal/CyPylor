// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/core/Status.h"
#include "cypylor/core/Types.h"

#include <array>
#include <cstdint>

namespace cypylor {

/// XR (OpenXR / CyVR_UI) controller abstraction. CyPylor never links OpenXR itself: an
/// application-side adapter implements IXrInputSource on top of xrSyncActions /
/// xrGetActionState* / xrLocateSpace and hands the resulting state to InputSystem.
enum class XrHand : std::uint8_t { Left = 0, Right = 1 };
inline constexpr std::uint8_t kXrHandCount = 2;

enum class XrAxis : std::uint8_t {
    Trigger = 0,
    Squeeze,
    ThumbstickX,
    ThumbstickY,
    TrackpadX,
    TrackpadY,
    Count
};
inline constexpr std::uint8_t kXrAxisCount = static_cast<std::uint8_t>(XrAxis::Count);

enum class XrButton : std::uint8_t {
    Primary = 0, ///< A / X
    Secondary,   ///< B / Y
    Menu,
    System,
    ThumbstickClick,
    TrackpadClick,
    TriggerTouch,
    ThumbstickTouch,
    Count
};
inline constexpr std::uint8_t kXrButtonCount = static_cast<std::uint8_t>(XrButton::Count);

enum class XrPoseKind : std::uint8_t { Grip = 0, Aim = 1 };

/// Pose in Cyngine's frame (left-handed, +X forward, +Y right, +Z up), position in centimetres,
/// relative to the XR reference space (tracking space, a few metres across: f32 is enough; the
/// application places that space in the world). Members are ordered from the most aligned
/// (cyskalyr::Quat, 16 bytes) to the least.
struct XrPose {
    cyskalyr::Quat orientation{};
    cyskalyr::Vec3 position{};
    bool valid = false;
};

struct XrControllerState {
    XrPose grip{};
    XrPose aim{};
    std::array<float, kXrAxisCount> axes{};
    std::uint32_t buttons = 0; ///< bit per XrButton
    bool active = false;
};

struct XrHapticRequest {
    float amplitude = 0.0f;     ///< [0, 1]
    float frequencyHz = 0.0f;   ///< 0 = runtime default (XR_FREQUENCY_UNSPECIFIED)
    std::int64_t durationNs = 0; ///< -1 = minimal pulse (XR_MIN_HAPTIC_DURATION)
};

class IXrInputSource {
public:
    virtual ~IXrInputSource() = default;

    [[nodiscard]] virtual const char* name() const noexcept = 0;
    /// Current OpenXR interaction profile path (e.g. "/interaction_profiles/oculus/touch_controller").
    [[nodiscard]] virtual const char* interactionProfile() const noexcept {
        return "/interaction_profiles/khr/simple_controller";
    }
    /// Called once per InputSystem::update(). Must not allocate. Return false if unavailable.
    virtual bool pollState(XrHand hand, XrControllerState& out) noexcept = 0;
    virtual Status applyHaptic(XrHand hand, const XrHapticRequest& request) noexcept {
        (void)hand;
        (void)request;
        return Status{StatusCode::Unsupported, "XR haptics not supported by this source"};
    }
};

/// Scriptable XR source for headless tests and tools.
class VirtualXrInputSource final : public IXrInputSource {
public:
    [[nodiscard]] const char* name() const noexcept override { return "VirtualXr"; }

    void setState(XrHand hand, const XrControllerState& state) noexcept {
        states_[static_cast<std::size_t>(hand)] = state;
    }
    [[nodiscard]] XrControllerState& state(XrHand hand) noexcept {
        return states_[static_cast<std::size_t>(hand)];
    }
    bool pollState(XrHand hand, XrControllerState& out) noexcept override {
        out = states_[static_cast<std::size_t>(hand)];
        return out.active;
    }
    Status applyHaptic(XrHand hand, const XrHapticRequest& request) noexcept override {
        lastHaptic_[static_cast<std::size_t>(hand)] = request;
        ++hapticCount_;
        return Status::ok();
    }
    [[nodiscard]] const XrHapticRequest& lastHaptic(XrHand hand) const noexcept {
        return lastHaptic_[static_cast<std::size_t>(hand)];
    }
    [[nodiscard]] std::uint32_t hapticCount() const noexcept { return hapticCount_; }

private:
    std::array<XrControllerState, kXrHandCount> states_{};
    std::array<XrHapticRequest, kXrHandCount> lastHaptic_{};
    std::uint32_t hapticCount_ = 0;
};

const char* xrAxisName(XrAxis axis) noexcept;
const char* xrButtonName(XrButton button) noexcept;

} // namespace cypylor
