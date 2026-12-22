// CyPylor - CyPylor::OpenXr validated against a fake OpenXR runtime (no loader, no headset):
// entry-point resolution, action set / actions / suggested bindings per interaction profile,
// session attach, sync, float / bool / vector2 / pose reads, haptics, cooperative modes,
// teardown and zero allocation per frame.
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "support/AllocationTracker.h"
#include "support/TestHarness.h"

#include "cypylor/CyPylor.h"
#include "cypylor/backends/OpenXrInput.h"

#include <openxr/openxr.h>

#include <cstring>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using namespace cypylor;
using namespace cypylor::literals;

namespace {

/// Zero-initialized OpenXR structure with its `type` set (avoids partial aggregate init).
template <class T>
T xrStruct(XrStructureType type) noexcept {
    T value{};
    value.type = type;
    return value;
}

template <class Handle>
Handle makeHandle(std::uint64_t value) {
    if constexpr (std::is_pointer_v<Handle>) {
        return reinterpret_cast<Handle>(static_cast<std::uintptr_t>(value));
    } else {
        return static_cast<Handle>(value);
    }
}

constexpr std::uint64_t kInstance = 0x1000;
constexpr std::uint64_t kSession = 0x2000;
constexpr std::uint64_t kStage = 0x3000;
constexpr std::uint64_t kActionSetValue = 0x4000;
constexpr std::uint64_t kSpaceBase = 0x10000;

struct FakeRuntime {
    struct Action {
        std::string name;
        XrActionType type = XR_ACTION_TYPE_FLOAT_INPUT;
    };
    struct Value {
        bool active = true;
        float f = 0.0f;
        bool b = false;
        XrVector2f v{0.0f, 0.0f};
    };
    struct Space {
        std::uint32_t action = 0;
        int hand = 0;
        bool alive = true;
    };

    std::vector<std::string> paths;
    std::vector<Action> actions;
    std::vector<Space> spaces;
    std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>> suggested;
    std::vector<std::string> unsupportedProfiles{"/interaction_profiles/valve/index_controller"};
    std::string hiddenFunction;
    std::string actionSetName;
    std::string currentProfile = "/interaction_profiles/oculus/touch_controller";
    Value values[32][2]{};
    XrPosef pose[32][2]{};
    bool poseValid = true;
    XrResult syncResult = XR_SUCCESS;
    int actionSetsCreated = 0;
    int actionSetsDestroyed = 0;
    int attachCalls = 0;
    int syncCalls = 0;
    int stopCalls = 0;
    XrTime lastLocateTime = 0;
    XrSpace lastBaseSpace = XR_NULL_HANDLE;
    XrHapticVibration lastVibration = xrStruct<XrHapticVibration>(XR_TYPE_HAPTIC_VIBRATION);
    int lastHapticHand = -1;
    int hapticCalls = 0;

    XrPath pathOf(const std::string& text) {
        for (std::size_t i = 0; i < paths.size(); ++i) {
            if (paths[i] == text) {
                return static_cast<XrPath>(i + 1);
            }
        }
        paths.push_back(text);
        return static_cast<XrPath>(paths.size());
    }
    int handOf(XrPath p) const {
        if (p == XR_NULL_PATH || p > paths.size()) {
            return -1;
        }
        const std::string& s = paths[static_cast<std::size_t>(p) - 1];
        return s == "/user/hand/left" ? 0 : (s == "/user/hand/right" ? 1 : -1);
    }
    std::uint32_t actionIndex(XrAction a) const { return static_cast<std::uint32_t>(xrHandleValue(a) - 1); }
    std::uint32_t find(const char* name) const {
        for (std::uint32_t i = 0; i < actions.size(); ++i) {
            if (actions[i].name == name) {
                return i;
            }
        }
        return 31;
    }
    Value& value(const char* action, XrHand hand) { return values[find(action)][static_cast<int>(hand)]; }
    bool hasBinding(const char* profile, const char* action, const char* path) const {
        for (const auto& p : suggested) {
            if (p.first != profile) {
                continue;
            }
            for (const auto& b : p.second) {
                if (b.first == action && b.second == path) {
                    return true;
                }
            }
        }
        return false;
    }
};

FakeRuntime* g = nullptr;

XrResult XRAPI_CALL fakeStringToPath(XrInstance, const char* text, XrPath* out) {
    *out = g->pathOf(text);
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakePathToString(XrInstance, XrPath path, uint32_t capacity, uint32_t* count, char* buffer) {
    if (path == XR_NULL_PATH || path > g->paths.size()) {
        return XR_ERROR_PATH_INVALID;
    }
    const std::string& s = g->paths[static_cast<std::size_t>(path) - 1];
    *count = static_cast<uint32_t>(s.size() + 1);
    if (capacity < s.size() + 1) {
        return XR_ERROR_SIZE_INSUFFICIENT;
    }
    std::memcpy(buffer, s.c_str(), s.size() + 1);
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakeCreateActionSet(XrInstance, const XrActionSetCreateInfo* info, XrActionSet* out) {
    g->actionSetName = info->actionSetName;
    ++g->actionSetsCreated;
    *out = makeHandle<XrActionSet>(kActionSetValue);
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakeDestroyActionSet(XrActionSet) {
    ++g->actionSetsDestroyed;
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakeCreateAction(XrActionSet, const XrActionCreateInfo* info, XrAction* out) {
    if (info->countSubactionPaths != 2) {
        return XR_ERROR_VALIDATION_FAILURE;
    }
    g->actions.push_back({info->actionName, info->actionType});
    *out = makeHandle<XrAction>(g->actions.size());
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakeSuggest(XrInstance, const XrInteractionProfileSuggestedBinding* info) {
    const std::string profile = g->paths[static_cast<std::size_t>(info->interactionProfile) - 1];
    for (const auto& u : g->unsupportedProfiles) {
        if (u == profile) {
            return XR_ERROR_PATH_UNSUPPORTED;
        }
    }
    std::vector<std::pair<std::string, std::string>> list;
    for (uint32_t i = 0; i < info->countSuggestedBindings; ++i) {
        const XrActionSuggestedBinding& b = info->suggestedBindings[i];
        list.emplace_back(g->actions[g->actionIndex(b.action)].name,
                          g->paths[static_cast<std::size_t>(b.binding) - 1]);
    }
    g->suggested.emplace_back(profile, std::move(list));
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakeAttach(XrSession, const XrSessionActionSetsAttachInfo* info) {
    ++g->attachCalls;
    return info->countActionSets == 1 ? XR_SUCCESS : XR_ERROR_VALIDATION_FAILURE;
}
XrResult XRAPI_CALL fakeCreateActionSpace(XrSession, const XrActionSpaceCreateInfo* info, XrSpace* out) {
    g->spaces.push_back({g->actionIndex(info->action), g->handOf(info->subactionPath), true});
    *out = makeHandle<XrSpace>(kSpaceBase + g->spaces.size());
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakeDestroySpace(XrSpace space) {
    g->spaces[static_cast<std::size_t>(xrHandleValue(space) - kSpaceBase - 1)].alive = false;
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakeSync(XrSession, const XrActionsSyncInfo* info) {
    ++g->syncCalls;
    if (XR_FAILED(g->syncResult)) {
        return g->syncResult;
    }
    return info->countActiveActionSets == 1 ? XR_SUCCESS : XR_ERROR_VALIDATION_FAILURE;
}
const FakeRuntime::Value* lookup(const XrActionStateGetInfo* gi) {
    const int hand = g->handOf(gi->subactionPath);
    return hand < 0 ? nullptr : &g->values[g->actionIndex(gi->action)][hand];
}
XrResult XRAPI_CALL fakeGetFloat(XrSession, const XrActionStateGetInfo* gi, XrActionStateFloat* st) {
    const auto* v = lookup(gi);
    st->isActive = v && v->active;
    st->currentState = v ? v->f : 0.0f;
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakeGetBool(XrSession, const XrActionStateGetInfo* gi, XrActionStateBoolean* st) {
    const auto* v = lookup(gi);
    st->isActive = v && v->active;
    st->currentState = v && v->b;
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakeGetVec2(XrSession, const XrActionStateGetInfo* gi, XrActionStateVector2f* st) {
    const auto* v = lookup(gi);
    st->isActive = v && v->active;
    st->currentState = v ? v->v : XrVector2f{0.0f, 0.0f};
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakeGetPose(XrSession, const XrActionStateGetInfo* gi, XrActionStatePose* st) {
    const auto* v = lookup(gi);
    st->isActive = v && v->active;
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakeLocate(XrSpace space, XrSpace base, XrTime time, XrSpaceLocation* loc) {
    const FakeRuntime::Space& s = g->spaces[static_cast<std::size_t>(xrHandleValue(space) - kSpaceBase - 1)];
    g->lastLocateTime = time;
    g->lastBaseSpace = base;
    loc->locationFlags = g->poseValid ? (XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT) : 0;
    loc->pose = g->pose[s.action][s.hand];
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakeApplyHaptic(XrSession, const XrHapticActionInfo* info, const XrHapticBaseHeader* header) {
    ++g->hapticCalls;
    g->lastHapticHand = g->handOf(info->subactionPath);
    g->lastVibration = *reinterpret_cast<const XrHapticVibration*>(header);
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakeStopHaptic(XrSession, const XrHapticActionInfo*) {
    ++g->stopCalls;
    return XR_SUCCESS;
}
XrResult XRAPI_CALL fakeCurrentProfile(XrSession, XrPath, XrInteractionProfileState* st) {
    st->interactionProfile = g->currentProfile.empty() ? XR_NULL_PATH : g->pathOf(g->currentProfile);
    return XR_SUCCESS;
}

XrResult XRAPI_CALL fakeGetInstanceProcAddr(XrInstance, const char* name, PFN_xrVoidFunction* out) {
    struct Entry {
        const char* name;
        PFN_xrVoidFunction fn;
    };
    const Entry table[] = {
        {"xrStringToPath", reinterpret_cast<PFN_xrVoidFunction>(&fakeStringToPath)},
        {"xrPathToString", reinterpret_cast<PFN_xrVoidFunction>(&fakePathToString)},
        {"xrCreateActionSet", reinterpret_cast<PFN_xrVoidFunction>(&fakeCreateActionSet)},
        {"xrDestroyActionSet", reinterpret_cast<PFN_xrVoidFunction>(&fakeDestroyActionSet)},
        {"xrCreateAction", reinterpret_cast<PFN_xrVoidFunction>(&fakeCreateAction)},
        {"xrSuggestInteractionProfileBindings", reinterpret_cast<PFN_xrVoidFunction>(&fakeSuggest)},
        {"xrAttachSessionActionSets", reinterpret_cast<PFN_xrVoidFunction>(&fakeAttach)},
        {"xrCreateActionSpace", reinterpret_cast<PFN_xrVoidFunction>(&fakeCreateActionSpace)},
        {"xrDestroySpace", reinterpret_cast<PFN_xrVoidFunction>(&fakeDestroySpace)},
        {"xrSyncActions", reinterpret_cast<PFN_xrVoidFunction>(&fakeSync)},
        {"xrGetActionStateFloat", reinterpret_cast<PFN_xrVoidFunction>(&fakeGetFloat)},
        {"xrGetActionStateBoolean", reinterpret_cast<PFN_xrVoidFunction>(&fakeGetBool)},
        {"xrGetActionStateVector2f", reinterpret_cast<PFN_xrVoidFunction>(&fakeGetVec2)},
        {"xrGetActionStatePose", reinterpret_cast<PFN_xrVoidFunction>(&fakeGetPose)},
        {"xrLocateSpace", reinterpret_cast<PFN_xrVoidFunction>(&fakeLocate)},
        {"xrApplyHapticFeedback", reinterpret_cast<PFN_xrVoidFunction>(&fakeApplyHaptic)},
        {"xrStopHapticFeedback", reinterpret_cast<PFN_xrVoidFunction>(&fakeStopHaptic)},
        {"xrGetCurrentInteractionProfile", reinterpret_cast<PFN_xrVoidFunction>(&fakeCurrentProfile)},
    };
    *out = nullptr;
    for (const Entry& e : table) {
        if (std::strcmp(e.name, name) == 0 && g->hiddenFunction != name) {
            *out = e.fn;
            return XR_SUCCESS;
        }
    }
    return XR_ERROR_FUNCTION_UNSUPPORTED;
}

OpenXrHandles handles() {
    OpenXrHandles h;
    h.instance = kInstance;
    h.session = kSession;
    h.referenceSpace = kStage;
    h.getInstanceProcAddr = reinterpret_cast<OpenXrHandles::VoidFunction>(&fakeGetInstanceProcAddr);
    return h;
}

} // namespace

TEST_CASE(initializationAndBindings) {
    FakeRuntime rt;
    g = &rt;
    OpenXrInputSource xr;
    CHECK(xr.initialize(OpenXrHandles{}).code() == StatusCode::InvalidArgument);
    rt.hiddenFunction = "xrLocateSpace";
    CHECK(xr.initialize(handles()).code() == StatusCode::BackendError);
    rt.hiddenFunction.clear();

    CHECK(xr.initialize(handles()).isOk());
    CHECK(xr.initialized());
    CHECK(xr.initialize(handles()).code() == StatusCode::AlreadyExists);
    CHECK(rt.actionSetName == "cypylor");
    CHECK_EQ(rt.actions.size(), 14u);
    CHECK_EQ(xr.acceptedProfiles(), 2u); // Index rejected by this runtime, Touch + Simple accepted
    CHECK_EQ(rt.suggested.size(), 2u);
    const char* touch = "/interaction_profiles/oculus/touch_controller";
    CHECK(rt.hasBinding(touch, "primary", "/user/hand/right/input/a/click"));
    CHECK(rt.hasBinding(touch, "primary", "/user/hand/left/input/x/click"));
    CHECK(rt.hasBinding(touch, "menu", "/user/hand/left/input/menu/click"));
    CHECK(!rt.hasBinding(touch, "menu", "/user/hand/right/input/menu/click"));
    CHECK(rt.hasBinding(touch, "thumbstick", "/user/hand/left/input/thumbstick"));
    CHECK(rt.hasBinding(touch, "aim_pose", "/user/hand/right/input/aim/pose"));
    CHECK(rt.hasBinding(touch, "haptic", "/user/hand/left/output/haptic"));
    CHECK(rt.hasBinding("/interaction_profiles/khr/simple_controller", "trigger", "/user/hand/right/input/select/click"));
    CHECK_EQ(rt.spaces.size(), 4u);
    CHECK_EQ(rt.attachCalls, 1);
    CHECK(std::strcmp(xr.interactionProfile(), touch) == 0);
    CHECK_EQ(xr.actionSet(), kActionSetValue);

    xr.shutdown();
    CHECK(!xr.initialized());
    CHECK_EQ(rt.actionSetsDestroyed, 1);
    bool anyAlive = false;
    for (const auto& s : rt.spaces) {
        anyAlive |= s.alive;
    }
    CHECK(!anyAlive);
    CHECK(xr.beginFrame(0).code() == StatusCode::NotInitialized);
    g = nullptr;
}

TEST_CASE(framesDriveInputSystem) {
    FakeRuntime rt;
    g = &rt;
    OpenXrInputSource xr;
    CHECK(xr.initialize(handles()).isOk());

    InputSystem input;
    input.attachXrSource(xr);
    input.registerAction(InputActionDesc::make("Grab", ValueType::Axis1D));
    input.registerAction(InputActionDesc::make("Move", ValueType::Axis2D));
    input.registerAction(InputActionDesc::make("Jump", ValueType::Bool));
    input.registerAction(InputActionDesc::make("Point", ValueType::Axis3D));
    MappingContext ctx("VR");
    ctx.map("Grab"_action, InputSource::xrAxis(XrHand::Right, XrAxis::Trigger));
    ctx.map("Move"_action, InputSource::xrThumbstick(XrHand::Left));
    ctx.map("Jump"_action, InputSource::xrButton(XrHand::Right, XrButton::Primary));
    ctx.map("Point"_action, InputSource::xrPosition(XrHand::Right, XrPoseKind::Aim));
    input.addMappingContext(ctx, 0);

    rt.value("trigger", XrHand::Right).f = 0.75f;
    rt.value("thumbstick", XrHand::Left).v = XrVector2f{0.25f, -0.5f};
    rt.value("primary", XrHand::Right).b = true;
    XrPosef aim{};
    aim.orientation = XrQuaternionf{0.0f, 0.70710678f, 0.0f, 0.70710678f}; // 90 deg about +Y up: turned left
    aim.position = XrVector3f{0.1f, 1.4f, -0.3f};
    rt.pose[rt.find("aim_pose")][1] = aim;

    CHECK(xr.beginFrame(123456789).isOk());
    CHECK_EQ(rt.syncCalls, 1);
    CHECK_EQ(rt.lastLocateTime, 123456789);
    CHECK(rt.lastBaseSpace == makeHandle<XrSpace>(kStage));
    XrControllerState right;
    CHECK(xr.pollState(XrHand::Right, right));
    CHECK_NEAR(right.axes[static_cast<int>(XrAxis::Trigger)], 0.75, 1e-6);
    CHECK((right.buttons >> static_cast<int>(XrButton::Primary)) & 1u);
    CHECK(right.aim.valid);
    // OpenXR (+X right, +Y up, -Z forward, metres) -> Cyngine (+X forward, +Y right, +Z up, cm).
    CHECK_NEAR(right.aim.position.x, 30.0, 1e-4);
    CHECK_NEAR(right.aim.position.y, 10.0, 1e-4);
    CHECK_NEAR(right.aim.position.z, 140.0, 1e-4);
    // Turned left: about Cyngine's +Z up, negative in Cyngine's left-handed rotation sense.
    CHECK_NEAR(right.aim.orientation.x, 0.0, 1e-6);
    CHECK_NEAR(right.aim.orientation.y, 0.0, 1e-6);
    CHECK_NEAR(right.aim.orientation.z, -0.70710678, 1e-6);
    CHECK_NEAR(right.aim.orientation.w, 0.70710678, 1e-6);
    CHECK_NEAR(cyskalyr::rotate(right.aim.orientation, cyskalyr::Vec3{1.0f, 0.0f, 0.0f}).y, -1.0, 1e-5); // forward -> left

    input.update(1.0f / 72.0f);
    CHECK_NEAR(input.actionValue("Grab"_action).x, 0.75, 1e-6);
    CHECK_NEAR(input.actionValue("Move"_action).x, 0.25, 1e-6);
    CHECK_NEAR(input.actionValue("Move"_action).y, -0.5, 1e-6);
    CHECK(input.isTriggered("Jump"_action));
    CHECK_NEAR(input.actionValue("Point"_action).x, 30.0, 1e-4);

    // Invalid tracking: the pose is reported invalid, the position source reads zero.
    rt.poseValid = false;
    xr.beginFrame(2);
    input.update(1.0f / 72.0f);
    CHECK(!input.xrState(XrHand::Right).aim.valid);
    CHECK(!input.actionValue("Point"_action).asBool());
    rt.poseValid = true;

    // A hand whose every action is inactive (controller off / session unfocused).
    for (auto& v : rt.values) {
        v[0].active = false;
    }
    xr.beginFrame(3);
    XrControllerState left;
    CHECK(!xr.pollState(XrHand::Left, left));
    input.update(1.0f / 72.0f);
    CHECK(!input.xrState(XrHand::Left).active);
    CHECK(input.wasCompleted("Move"_action));

    // Haptics: XR_MIN_HAPTIC_DURATION / XR_FREQUENCY_UNSPECIFIED defaults, amplitude clamp.
    CHECK(input.playXrHaptic(XrHand::Right, {0.6f, 160.0f, 20000000}).isOk());
    CHECK_EQ(rt.lastHapticHand, 1);
    CHECK_NEAR(rt.lastVibration.amplitude, 0.6, 1e-6);
    CHECK_EQ(rt.lastVibration.duration, 20000000);
    CHECK_NEAR(rt.lastVibration.frequency, 160.0, 1e-6);
    CHECK(xr.applyHaptic(XrHand::Left, {1.5f, 0.0f, 0}).isOk());
    CHECK_EQ(rt.lastHapticHand, 0);
    CHECK_NEAR(rt.lastVibration.amplitude, 1.0, 1e-6);
    CHECK_EQ(rt.lastVibration.duration, XR_MIN_HAPTIC_DURATION);
    CHECK_NEAR(rt.lastVibration.frequency, XR_FREQUENCY_UNSPECIFIED, 1e-6);
    CHECK(xr.stopHaptic(XrHand::Left).isOk());
    CHECK_EQ(rt.stopCalls, 1);

    // Steady state: zero allocation for beginFrame() + update().
    for (auto& v : rt.values) {
        v[0].active = true;
    }
    for (int i = 0; i < 10; ++i) {
        xr.beginFrame(10 + i);
        input.update(1.0f / 72.0f);
    }
    cypylor_test::AllocationScope scope;
    for (int i = 0; i < 1000; ++i) {
        rt.value("trigger", XrHand::Right).f = static_cast<float>(i % 100) / 100.0f;
        rt.value("primary", XrHand::Right).b = (i & 1) != 0;
        xr.beginFrame(1000 + i);
        input.update(1.0f / 72.0f);
    }
    CHECK_EQ(scope.allocations(), 0u);
    input.detachXrSource();
    xr.shutdown(); // the fake runtime must outlive the source's teardown calls
    g = nullptr;
}

// Session lost with the trigger pulled: nothing will ever say it was let go.
TEST_CASE(syncFailureReleasesEverything) {
    FakeRuntime rt;
    g = &rt;
    OpenXrInputSource xr;
    CHECK(xr.initialize(handles()).isOk());
    InputSystem input;
    input.attachXrSource(xr);
    input.registerAction(InputActionDesc::make("Fire", ValueType::Bool));
    MappingContext ctx("VR");
    ctx.map("Fire"_action, InputSource::xrAxis(XrHand::Right, XrAxis::Trigger));
    input.addMappingContext(ctx, 0);
    rt.value("trigger", XrHand::Right).f = 1.0f;
    CHECK(xr.beginFrame(1).isOk());
    input.update(1.0f / 72.0f);
    CHECK(input.isTriggered("Fire"_action));

    rt.syncResult = XR_ERROR_SESSION_LOST;
    CHECK(xr.beginFrame(2).code() == StatusCode::BackendError);
    XrControllerState right;
    CHECK(!xr.pollState(XrHand::Right, right));
    input.update(1.0f / 72.0f);
    CHECK(input.wasCompleted("Fire"_action));
    CHECK(!input.xrState(XrHand::Right).active);
    CHECK(xr.beginFrame(3).code() == StatusCode::BackendError);
    input.update(1.0f / 72.0f);
    CHECK(!input.isTriggered("Fire"_action));

    // A failure that does not last: the state comes back with the next sync that succeeds.
    rt.syncResult = XR_SUCCESS;
    CHECK(xr.beginFrame(4).isOk());
    input.update(1.0f / 72.0f);
    CHECK(input.isTriggered("Fire"_action));
    input.detachXrSource();
    xr.shutdown();
    g = nullptr;
}

TEST_CASE(cooperativeAndUnsupported) {
    FakeRuntime rt;
    g = &rt;
    OpenXrInputConfig cfg;
    cfg.attachToSession = false; // the application attaches its own sets together with ours
    cfg.syncActions = false;     // ... and syncs them itself
    cfg.actionSetName = "game_input";
    {
        OpenXrInputSource xr;
        CHECK(xr.initialize(handles(), cfg).isOk());
        CHECK_EQ(rt.attachCalls, 0);
        CHECK(rt.actionSetName == "game_input");
        CHECK(xr.beginFrame(1).isOk());
        CHECK_EQ(rt.syncCalls, 0);
    } // destructor shuts down
    CHECK_EQ(rt.actionSetsDestroyed, 1);

    FakeRuntime strict;
    strict.unsupportedProfiles = {"/interaction_profiles/oculus/touch_controller",
                                  "/interaction_profiles/valve/index_controller",
                                  "/interaction_profiles/khr/simple_controller"};
    strict.currentProfile.clear();
    g = &strict;
    OpenXrInputSource none;
    CHECK(none.initialize(handles()).code() == StatusCode::Unsupported);
    CHECK(!none.initialized());
    CHECK_EQ(strict.actionSetsDestroyed, 1);
    CHECK(std::strcmp(none.interactionProfile(), "") == 0);
    g = nullptr;
}

int main() {
    RUN_TEST(initializationAndBindings);
    RUN_TEST(framesDriveInputSystem);
    RUN_TEST(syncFailureReleasesEverything);
    RUN_TEST(cooperativeAndUnsupported);
    return cypylor_test::finish("OpenXrInputRegression");
}
