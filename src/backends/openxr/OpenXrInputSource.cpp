// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
//
// Private OpenXR adapter. The only translation unit of CyPylor that includes OpenXR. Built with
// XR_NO_PROTOTYPES: every entry point is resolved through the application's
// xrGetInstanceProcAddr, so CyPylor never references the OpenXR loader.
#include "core/Insight.h"
#include "cypylor/backends/OpenXrInput.h"

#include <openxr/openxr.h>

#include <cstring>
#include <type_traits>
#include <vector>

#include <cyskalyr/conventions/CoordinateSystems.h>

namespace cypylor {

namespace {

/// Zero-initialized OpenXR structure with its `type` set (avoids partial aggregate init).
template <class T>
T xrStruct(XrStructureType type) noexcept {
    T value{};
    value.type = type;
    return value;
}

template <class Handle>
Handle handleFromValue(std::uint64_t value) noexcept {
    if constexpr (std::is_pointer_v<Handle>) {
        return reinterpret_cast<Handle>(static_cast<std::uintptr_t>(value));
    } else {
        return static_cast<Handle>(value);
    }
}

enum ActionIndex : std::uint8_t {
    kTrigger = 0,
    kSqueeze,
    kThumbstick,
    kTrackpad,
    kPrimary,
    kSecondary,
    kMenu,
    kThumbstickClick,
    kTrackpadClick,
    kTriggerTouch,
    kThumbstickTouch,
    kGripPose,
    kAimPose,
    kHaptic,
    kActionCount
};

struct ActionDef {
    const char* name;
    const char* localized;
    XrActionType type;
};

constexpr ActionDef kActions[kActionCount] = {
    {"trigger", "Trigger", XR_ACTION_TYPE_FLOAT_INPUT},
    {"squeeze", "Squeeze", XR_ACTION_TYPE_FLOAT_INPUT},
    {"thumbstick", "Thumbstick", XR_ACTION_TYPE_VECTOR2F_INPUT},
    {"trackpad", "Trackpad", XR_ACTION_TYPE_VECTOR2F_INPUT},
    {"primary", "Primary button", XR_ACTION_TYPE_BOOLEAN_INPUT},
    {"secondary", "Secondary button", XR_ACTION_TYPE_BOOLEAN_INPUT},
    {"menu", "Menu", XR_ACTION_TYPE_BOOLEAN_INPUT},
    {"thumbstick_click", "Thumbstick click", XR_ACTION_TYPE_BOOLEAN_INPUT},
    {"trackpad_click", "Trackpad click", XR_ACTION_TYPE_BOOLEAN_INPUT},
    {"trigger_touch", "Trigger touch", XR_ACTION_TYPE_BOOLEAN_INPUT},
    {"thumbstick_touch", "Thumbstick touch", XR_ACTION_TYPE_BOOLEAN_INPUT},
    {"grip_pose", "Grip pose", XR_ACTION_TYPE_POSE_INPUT},
    {"aim_pose", "Aim pose", XR_ACTION_TYPE_POSE_INPUT},
    {"haptic", "Haptic", XR_ACTION_TYPE_VIBRATION_OUTPUT},
};

/// Boolean actions -> XrButton bits.
struct ButtonMap {
    ActionIndex action;
    XrButton button;
};
constexpr ButtonMap kButtons[] = {
    {kPrimary, XrButton::Primary},
    {kSecondary, XrButton::Secondary},
    {kMenu, XrButton::Menu},
    {kThumbstickClick, XrButton::ThumbstickClick},
    {kTrackpadClick, XrButton::TrackpadClick},
    {kTriggerTouch, XrButton::TriggerTouch},
    {kThumbstickTouch, XrButton::ThumbstickTouch},
};

/// Binding of an action to "<hand><suffix>"; hand: 0 left, 1 right, 2 both.
struct BindingDef {
    ActionIndex action;
    std::uint8_t hand;
    const char* suffix;
};

constexpr BindingDef kTouchBindings[] = {
    {kTrigger, 2, "/input/trigger/value"},
    {kSqueeze, 2, "/input/squeeze/value"},
    {kThumbstick, 2, "/input/thumbstick"},
    {kThumbstickClick, 2, "/input/thumbstick/click"},
    {kTriggerTouch, 2, "/input/trigger/touch"},
    {kThumbstickTouch, 2, "/input/thumbstick/touch"},
    {kPrimary, 0, "/input/x/click"},
    {kSecondary, 0, "/input/y/click"},
    {kMenu, 0, "/input/menu/click"},
    {kPrimary, 1, "/input/a/click"},
    {kSecondary, 1, "/input/b/click"},
    {kGripPose, 2, "/input/grip/pose"},
    {kAimPose, 2, "/input/aim/pose"},
    {kHaptic, 2, "/output/haptic"},
};

constexpr BindingDef kIndexBindings[] = {
    {kTrigger, 2, "/input/trigger/value"},
    {kSqueeze, 2, "/input/squeeze/value"},
    {kThumbstick, 2, "/input/thumbstick"},
    {kTrackpad, 2, "/input/trackpad"},
    {kThumbstickClick, 2, "/input/thumbstick/click"},
    {kTriggerTouch, 2, "/input/trigger/touch"},
    {kThumbstickTouch, 2, "/input/thumbstick/touch"},
    {kPrimary, 2, "/input/a/click"},
    {kSecondary, 2, "/input/b/click"},
    {kGripPose, 2, "/input/grip/pose"},
    {kAimPose, 2, "/input/aim/pose"},
    {kHaptic, 2, "/output/haptic"},
};

constexpr BindingDef kSimpleBindings[] = {
    {kTrigger, 2, "/input/select/click"},
    {kMenu, 2, "/input/menu/click"},
    {kGripPose, 2, "/input/grip/pose"},
    {kAimPose, 2, "/input/aim/pose"},
    {kHaptic, 2, "/output/haptic"},
};

constexpr const char* kHandPaths[kXrHandCount] = {"/user/hand/left", "/user/hand/right"};

struct Functions {
    PFN_xrStringToPath stringToPath = nullptr;
    PFN_xrPathToString pathToString = nullptr;
    PFN_xrCreateActionSet createActionSet = nullptr;
    PFN_xrDestroyActionSet destroyActionSet = nullptr;
    PFN_xrCreateAction createAction = nullptr;
    PFN_xrSuggestInteractionProfileBindings suggestBindings = nullptr;
    PFN_xrAttachSessionActionSets attachActionSets = nullptr;
    PFN_xrCreateActionSpace createActionSpace = nullptr;
    PFN_xrDestroySpace destroySpace = nullptr;
    PFN_xrSyncActions syncActions = nullptr;
    PFN_xrGetActionStateFloat getFloat = nullptr;
    PFN_xrGetActionStateBoolean getBoolean = nullptr;
    PFN_xrGetActionStateVector2f getVector2f = nullptr;
    PFN_xrGetActionStatePose getPose = nullptr;
    PFN_xrLocateSpace locateSpace = nullptr;
    PFN_xrApplyHapticFeedback applyHaptic = nullptr;
    PFN_xrStopHapticFeedback stopHaptic = nullptr;
    PFN_xrGetCurrentInteractionProfile currentProfile = nullptr;
};

void copyName(char* dst, std::size_t size, const char* src) noexcept {
    std::size_t i = 0;
    for (; src && src[i] != '\0' && i + 1 < size; ++i) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

} // namespace

struct OpenXrInputSource::Impl {
    Functions fn{};
    XrInstance instance = XR_NULL_HANDLE;
    XrSession session = XR_NULL_HANDLE;
    XrSpace referenceSpace = XR_NULL_HANDLE;
    XrActionSet actionSet = XR_NULL_HANDLE;
    XrAction actions[kActionCount] = {};
    XrPath handPaths[kXrHandCount] = {XR_NULL_PATH, XR_NULL_PATH};
    XrSpace gripSpaces[kXrHandCount] = {XR_NULL_HANDLE, XR_NULL_HANDLE};
    XrSpace aimSpaces[kXrHandCount] = {XR_NULL_HANDLE, XR_NULL_HANDLE};
    OpenXrInputConfig config{};
    std::array<XrControllerState, kXrHandCount> states{};
    std::array<char, XR_MAX_PATH_LENGTH> profile{};
    std::uint32_t acceptedProfiles = 0;
    bool initialized = false;

    template <class Pfn>
    bool load(PFN_xrGetInstanceProcAddr gipa, const char* name, Pfn& out) noexcept {
        PFN_xrVoidFunction f = nullptr;
        if (XR_FAILED(gipa(instance, name, &f)) || !f) {
            return false;
        }
        out = reinterpret_cast<Pfn>(f);
        return true;
    }

    bool loadAll(PFN_xrGetInstanceProcAddr gipa) noexcept {
        return load(gipa, "xrStringToPath", fn.stringToPath) && load(gipa, "xrPathToString", fn.pathToString) &&
               load(gipa, "xrCreateActionSet", fn.createActionSet) &&
               load(gipa, "xrDestroyActionSet", fn.destroyActionSet) && load(gipa, "xrCreateAction", fn.createAction) &&
               load(gipa, "xrSuggestInteractionProfileBindings", fn.suggestBindings) &&
               load(gipa, "xrAttachSessionActionSets", fn.attachActionSets) &&
               load(gipa, "xrCreateActionSpace", fn.createActionSpace) && load(gipa, "xrDestroySpace", fn.destroySpace) &&
               load(gipa, "xrSyncActions", fn.syncActions) && load(gipa, "xrGetActionStateFloat", fn.getFloat) &&
               load(gipa, "xrGetActionStateBoolean", fn.getBoolean) &&
               load(gipa, "xrGetActionStateVector2f", fn.getVector2f) && load(gipa, "xrGetActionStatePose", fn.getPose) &&
               load(gipa, "xrLocateSpace", fn.locateSpace) && load(gipa, "xrApplyHapticFeedback", fn.applyHaptic) &&
               load(gipa, "xrStopHapticFeedback", fn.stopHaptic) &&
               load(gipa, "xrGetCurrentInteractionProfile", fn.currentProfile);
    }

    XrPath path(const char* text) noexcept {
        XrPath p = XR_NULL_PATH;
        return XR_SUCCEEDED(fn.stringToPath(instance, text, &p)) ? p : XR_NULL_PATH;
    }

    /// Suggests one profile. Returns true if the runtime accepted it.
    template <std::size_t N>
    bool suggest(const char* profilePath, const BindingDef (&defs)[N]) {
        std::vector<XrActionSuggestedBinding> bindings; // init-time allocation
        bindings.reserve(N * 2);
        char full[XR_MAX_PATH_LENGTH];
        for (const BindingDef& d : defs) {
            for (std::uint8_t h = 0; h < kXrHandCount; ++h) {
                if (d.hand != 2 && d.hand != h) {
                    continue;
                }
                std::size_t n = 0;
                for (const char* s = kHandPaths[h]; *s && n + 1 < sizeof(full); ++s) {
                    full[n++] = *s;
                }
                for (const char* s = d.suffix; *s && n + 1 < sizeof(full); ++s) {
                    full[n++] = *s;
                }
                full[n] = '\0';
                const XrPath p = path(full);
                if (p != XR_NULL_PATH) {
                    bindings.push_back(XrActionSuggestedBinding{actions[d.action], p});
                }
            }
        }
        auto info = xrStruct<XrInteractionProfileSuggestedBinding>(XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING);
        info.interactionProfile = path(profilePath);
        info.countSuggestedBindings = static_cast<std::uint32_t>(bindings.size());
        info.suggestedBindings = bindings.data();
        if (info.interactionProfile == XR_NULL_PATH) {
            return false;
        }
        return XR_SUCCEEDED(fn.suggestBindings(instance, &info));
    }

    void destroy() noexcept {
        for (std::uint8_t h = 0; h < kXrHandCount; ++h) {
            if (gripSpaces[h] != XR_NULL_HANDLE && fn.destroySpace) {
                fn.destroySpace(gripSpaces[h]);
            }
            if (aimSpaces[h] != XR_NULL_HANDLE && fn.destroySpace) {
                fn.destroySpace(aimSpaces[h]);
            }
            gripSpaces[h] = XR_NULL_HANDLE;
            aimSpaces[h] = XR_NULL_HANDLE;
        }
        if (actionSet != XR_NULL_HANDLE && fn.destroyActionSet) {
            fn.destroyActionSet(actionSet); // also destroys its actions
        }
        actionSet = XR_NULL_HANDLE;
        for (auto& a : actions) {
            a = XR_NULL_HANDLE;
        }
        states = {};
        profile = {};
        acceptedProfiles = 0;
        initialized = false;
    }

    void readPose(XrAction action, XrSpace space, std::uint8_t hand, XrTime time, XrPose& out, bool& active) noexcept {
        auto gi = xrStruct<XrActionStateGetInfo>(XR_TYPE_ACTION_STATE_GET_INFO);
        gi.action = action;
        gi.subactionPath = handPaths[hand];
        auto ps = xrStruct<XrActionStatePose>(XR_TYPE_ACTION_STATE_POSE);
        out = XrPose{};
        if (XR_FAILED(fn.getPose(session, &gi, &ps)) || !ps.isActive) {
            return;
        }
        active = true;
        auto loc = xrStruct<XrSpaceLocation>(XR_TYPE_SPACE_LOCATION);
        if (XR_FAILED(fn.locateSpace(space, referenceSpace, time, &loc))) {
            return;
        }
        constexpr XrSpaceLocationFlags kValid = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
        out.valid = (loc.locationFlags & kValid) == kValid;
        // OpenXR poses are right-handed (+X right, +Y up, -Z forward) in metres: converted once,
        // here, to Cyngine's frame in centimetres.
        out.position = cyskalyr::pointFromFrame(
            cyskalyr::kOpenXrFrame, cyskalyr::Vec3{loc.pose.position.x, loc.pose.position.y, loc.pose.position.z});
        out.orientation = cyskalyr::rotationFromFrame(
            cyskalyr::kOpenXrFrame, cyskalyr::Quat{loc.pose.orientation.x, loc.pose.orientation.y,
                                                   loc.pose.orientation.z, loc.pose.orientation.w});
    }
};

OpenXrInputSource::OpenXrInputSource() : impl_(std::make_unique<Impl>()) {}
OpenXrInputSource::~OpenXrInputSource() { shutdown(); }

bool OpenXrInputSource::initialized() const noexcept { return impl_->initialized; }

Status OpenXrInputSource::initialize(const OpenXrHandles& handles, const OpenXrInputConfig& config) {
    CYPYLOR_SCOPE("CyPylor::OpenXrInputSource::initialize");
    Impl& m = *impl_;
    if (m.initialized) {
        return Status{StatusCode::AlreadyExists, "OpenXR input source already initialized"};
    }
    if (!handles.instance || !handles.session || !handles.referenceSpace || !handles.getInstanceProcAddr) {
        return Status{StatusCode::InvalidArgument, "instance, session, reference space and xrGetInstanceProcAddr are required"};
    }
    m.instance = handleFromValue<XrInstance>(handles.instance);
    m.session = handleFromValue<XrSession>(handles.session);
    m.referenceSpace = handleFromValue<XrSpace>(handles.referenceSpace);
    m.config = config;
    if (!m.loadAll(reinterpret_cast<PFN_xrGetInstanceProcAddr>(handles.getInstanceProcAddr))) {
        return Status{StatusCode::BackendError, "missing OpenXR entry point"};
    }

    for (std::uint8_t h = 0; h < kXrHandCount; ++h) {
        m.handPaths[h] = m.path(kHandPaths[h]);
        if (m.handPaths[h] == XR_NULL_PATH) {
            return Status{StatusCode::BackendError, "xrStringToPath failed for /user/hand/*"};
        }
    }

    auto setInfo = xrStruct<XrActionSetCreateInfo>(XR_TYPE_ACTION_SET_CREATE_INFO);
    copyName(setInfo.actionSetName, sizeof(setInfo.actionSetName), config.actionSetName);
    copyName(setInfo.localizedActionSetName, sizeof(setInfo.localizedActionSetName), config.actionSetLocalizedName);
    setInfo.priority = config.actionSetPriority;
    if (XR_FAILED(m.fn.createActionSet(m.instance, &setInfo, &m.actionSet))) {
        return Status{StatusCode::BackendError, "xrCreateActionSet failed"};
    }

    for (std::uint8_t a = 0; a < kActionCount; ++a) {
        auto info = xrStruct<XrActionCreateInfo>(XR_TYPE_ACTION_CREATE_INFO);
        copyName(info.actionName, sizeof(info.actionName), kActions[a].name);
        copyName(info.localizedActionName, sizeof(info.localizedActionName), kActions[a].localized);
        info.actionType = kActions[a].type;
        info.countSubactionPaths = kXrHandCount;
        info.subactionPaths = m.handPaths;
        if (XR_FAILED(m.fn.createAction(m.actionSet, &info, &m.actions[a]))) {
            m.destroy();
            return Status{StatusCode::BackendError, "xrCreateAction failed"};
        }
    }

    // Unsupported profiles (XR_ERROR_PATH_UNSUPPORTED...) are simply skipped.
    if (config.suggestTouchController && m.suggest("/interaction_profiles/oculus/touch_controller", kTouchBindings)) {
        ++m.acceptedProfiles;
    }
    if (config.suggestIndexController && m.suggest("/interaction_profiles/valve/index_controller", kIndexBindings)) {
        ++m.acceptedProfiles;
    }
    if (config.suggestSimpleController && m.suggest("/interaction_profiles/khr/simple_controller", kSimpleBindings)) {
        ++m.acceptedProfiles;
    }
    if (m.acceptedProfiles == 0) {
        m.destroy();
        return Status{StatusCode::Unsupported, "the runtime accepted no suggested interaction profile"};
    }

    for (std::uint8_t h = 0; h < kXrHandCount; ++h) {
        auto spaceInfo = xrStruct<XrActionSpaceCreateInfo>(XR_TYPE_ACTION_SPACE_CREATE_INFO);
        spaceInfo.subactionPath = m.handPaths[h];
        spaceInfo.poseInActionSpace.orientation.w = 1.0f;
        spaceInfo.action = m.actions[kGripPose];
        const bool gripOk = XR_SUCCEEDED(m.fn.createActionSpace(m.session, &spaceInfo, &m.gripSpaces[h]));
        spaceInfo.action = m.actions[kAimPose];
        const bool aimOk = XR_SUCCEEDED(m.fn.createActionSpace(m.session, &spaceInfo, &m.aimSpaces[h]));
        if (!gripOk || !aimOk) {
            m.destroy();
            return Status{StatusCode::BackendError, "xrCreateActionSpace failed"};
        }
    }

    if (config.attachToSession) {
        auto attach = xrStruct<XrSessionActionSetsAttachInfo>(XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO);
        attach.countActionSets = 1;
        attach.actionSets = &m.actionSet;
        if (XR_FAILED(m.fn.attachActionSets(m.session, &attach))) {
            m.destroy();
            return Status{StatusCode::BackendError, "xrAttachSessionActionSets failed (already attached?)"};
        }
    }
    m.initialized = true;
    refreshInteractionProfile();
    return Status::ok();
}

void OpenXrInputSource::shutdown() noexcept {
    CYPYLOR_SCOPE("CyPylor::OpenXrInputSource::shutdown");
    if (impl_ && impl_->initialized) {
        impl_->destroy();
    }
}

Status OpenXrInputSource::beginFrame(std::int64_t displayTime) noexcept {
    CYPYLOR_SCOPE("CyPylor::OpenXrInputSource::beginFrame");
    Impl& m = *impl_;
    if (!m.initialized) {
        return Status{StatusCode::NotInitialized, "OpenXR input source not initialized"};
    }
    if (m.config.syncActions) {
        XrActiveActionSet active{m.actionSet, XR_NULL_PATH};
        auto sync = xrStruct<XrActionsSyncInfo>(XR_TYPE_ACTIONS_SYNC_INFO);
        sync.countActiveActionSets = 1;
        sync.activeActionSets = &active;
        const XrResult r = m.fn.syncActions(m.session, &sync);
        if (XR_FAILED(r)) {
            m.states = {}; // session lost: what was held is let go
            return Status{StatusCode::BackendError, "xrSyncActions failed"};
        }
        // XR_SESSION_NOT_FOCUSED is a success code: every action then reports isActive = false.
    }

    const XrTime time = static_cast<XrTime>(displayTime);
    for (std::uint8_t h = 0; h < kXrHandCount; ++h) {
        XrControllerState s{};
        bool active = false;
        auto gi = xrStruct<XrActionStateGetInfo>(XR_TYPE_ACTION_STATE_GET_INFO);
        gi.subactionPath = m.handPaths[h];

        const struct {
            ActionIndex action;
            XrAxis axis;
        } floats[] = {{kTrigger, XrAxis::Trigger}, {kSqueeze, XrAxis::Squeeze}};
        for (const auto& f : floats) {
            gi.action = m.actions[f.action];
            auto st = xrStruct<XrActionStateFloat>(XR_TYPE_ACTION_STATE_FLOAT);
            if (XR_SUCCEEDED(m.fn.getFloat(m.session, &gi, &st)) && st.isActive) {
                s.axes[static_cast<std::size_t>(f.axis)] = st.currentState;
                active = true;
            }
        }
        const struct {
            ActionIndex action;
            XrAxis x;
            XrAxis y;
        } vectors[] = {{kThumbstick, XrAxis::ThumbstickX, XrAxis::ThumbstickY},
                       {kTrackpad, XrAxis::TrackpadX, XrAxis::TrackpadY}};
        for (const auto& v : vectors) {
            gi.action = m.actions[v.action];
            auto st = xrStruct<XrActionStateVector2f>(XR_TYPE_ACTION_STATE_VECTOR2F);
            if (XR_SUCCEEDED(m.fn.getVector2f(m.session, &gi, &st)) && st.isActive) {
                s.axes[static_cast<std::size_t>(v.x)] = st.currentState.x;
                s.axes[static_cast<std::size_t>(v.y)] = st.currentState.y;
                active = true;
            }
        }
        for (const ButtonMap& b : kButtons) {
            gi.action = m.actions[b.action];
            auto st = xrStruct<XrActionStateBoolean>(XR_TYPE_ACTION_STATE_BOOLEAN);
            if (XR_SUCCEEDED(m.fn.getBoolean(m.session, &gi, &st)) && st.isActive) {
                active = true;
                if (st.currentState) {
                    s.buttons |= 1u << static_cast<std::uint32_t>(b.button);
                }
            }
        }
        m.readPose(m.actions[kGripPose], m.gripSpaces[h], h, time, s.grip, active);
        m.readPose(m.actions[kAimPose], m.aimSpaces[h], h, time, s.aim, active);
        s.active = active;
        m.states[h] = s;
    }
    return Status::ok();
}

void OpenXrInputSource::refreshInteractionProfile() noexcept {
    Impl& m = *impl_;
    m.profile = {};
    if (!m.initialized) {
        return;
    }
    for (std::uint8_t h = kXrHandCount; h-- > 0;) { // right hand first
        auto st = xrStruct<XrInteractionProfileState>(XR_TYPE_INTERACTION_PROFILE_STATE);
        if (XR_FAILED(m.fn.currentProfile(m.session, m.handPaths[h], &st)) || st.interactionProfile == XR_NULL_PATH) {
            continue;
        }
        std::uint32_t count = 0;
        if (XR_SUCCEEDED(m.fn.pathToString(m.instance, st.interactionProfile,
                                           static_cast<std::uint32_t>(m.profile.size()), &count, m.profile.data()))) {
            return;
        }
        m.profile = {};
    }
}

const char* OpenXrInputSource::interactionProfile() const noexcept { return impl_->profile.data(); }

bool OpenXrInputSource::pollState(XrHand hand, XrControllerState& out) noexcept {
    CYPYLOR_SCOPE("CyPylor::OpenXrInputSource::pollState");
    const auto h = static_cast<std::size_t>(hand);
    if (!impl_->initialized || h >= kXrHandCount) {
        out = XrControllerState{};
        return false;
    }
    out = impl_->states[h];
    return out.active;
}

Status OpenXrInputSource::applyHaptic(XrHand hand, const XrHapticRequest& request) noexcept {
    CYPYLOR_SCOPE("CyPylor::OpenXrInputSource::applyHaptic");
    Impl& m = *impl_;
    const auto h = static_cast<std::size_t>(hand);
    if (!m.initialized || h >= kXrHandCount) {
        return Status{StatusCode::NotInitialized, "OpenXR input source not initialized"};
    }
    auto info = xrStruct<XrHapticActionInfo>(XR_TYPE_HAPTIC_ACTION_INFO);
    info.action = m.actions[kHaptic];
    info.subactionPath = m.handPaths[h];
    auto vibration = xrStruct<XrHapticVibration>(XR_TYPE_HAPTIC_VIBRATION);
    vibration.duration = request.durationNs > 0 ? static_cast<XrDuration>(request.durationNs) : XR_MIN_HAPTIC_DURATION;
    vibration.frequency = request.frequencyHz > 0.0f ? request.frequencyHz : XR_FREQUENCY_UNSPECIFIED;
    vibration.amplitude = request.amplitude < 0.0f ? 0.0f : (request.amplitude > 1.0f ? 1.0f : request.amplitude);
    if (XR_FAILED(m.fn.applyHaptic(m.session, &info, reinterpret_cast<const XrHapticBaseHeader*>(&vibration)))) {
        return Status{StatusCode::BackendError, "xrApplyHapticFeedback failed"};
    }
    return Status::ok();
}

Status OpenXrInputSource::stopHaptic(XrHand hand) noexcept {
    CYPYLOR_SCOPE("CyPylor::OpenXrInputSource::stopHaptic");
    Impl& m = *impl_;
    const auto h = static_cast<std::size_t>(hand);
    if (!m.initialized || h >= kXrHandCount) {
        return Status{StatusCode::NotInitialized, "OpenXR input source not initialized"};
    }
    auto info = xrStruct<XrHapticActionInfo>(XR_TYPE_HAPTIC_ACTION_INFO);
    info.action = m.actions[kHaptic];
    info.subactionPath = m.handPaths[h];
    return XR_SUCCEEDED(m.fn.stopHaptic(m.session, &info)) ? Status::ok()
                                                           : Status{StatusCode::BackendError, "xrStopHapticFeedback failed"};
}

std::uint64_t OpenXrInputSource::actionSet() const noexcept { return xrHandleValue(impl_->actionSet); }
std::uint32_t OpenXrInputSource::acceptedProfiles() const noexcept { return impl_->acceptedProfiles; }

} // namespace cypylor
