// CyPylor - Jalon 0 contracts: sizes, stable IDs, USB HID scancodes, device model, zero SDL3 leak.
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "support/TestHarness.h"

#include "cypylor/core/Hash.h"
#include "cypylor/core/Status.h"
#include "cypylor/core/Types.h"
#include "cypylor/core/Version.h"
#include "cypylor/devices/DeviceBackend.h"
#include "cypylor/devices/DeviceManager.h"
#include "cypylor/devices/Gamepad.h"
#include "cypylor/devices/Haptics.h"
#include "cypylor/devices/Hotas.h"
#include "cypylor/devices/KeyCode.h"
#include "cypylor/devices/MouseState.h"
#include "cypylor/devices/Touch.h"
#include "cypylor/devices/VirtualDeviceBackend.h"
#include "cypylor/devices/XrInputSource.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <type_traits>
#include <vector>

using namespace cypylor;
using namespace cypylor::literals;

// ---------------------------------------------------------------------------
// Compile-time contracts
// ---------------------------------------------------------------------------
static_assert(sizeof(RawInputEvent) == 24, "RawInputEvent must stay a compact 24-byte POD");
static_assert(std::is_trivially_copyable_v<RawInputEvent>);
static_assert(sizeof(InputValue) == 16);
static_assert(std::is_trivially_copyable_v<InputValue>);
static_assert(sizeof(ActionId) == 8 && sizeof(ContextId) == 8 && sizeof(DeviceId) == 4);
static_assert(std::is_trivially_copyable_v<DeviceInfo>);
static_assert(kMaxPlayers == 8);
static_assert(makeActionId("Jump") == "Jump"_action, "IDs are constexpr and literal-friendly");
static_assert(makeContextId("OnFoot") == "OnFoot"_context);
static_assert(fnv1a64("") == 0xcbf29ce484222325ull, "FNV-1a 64 reference vector");
static_assert(fnv1a64("a") == 0xaf63dc4c8601ec8cull, "FNV-1a 64 reference vector");
static_assert(fnv1a64("foobar") == 0x85944171f73967e8ull, "FNV-1a 64 reference vector");

// USB HID Usage Page 0x07 == SDL_Scancode == CySlyn scancodes.
static_assert(static_cast<int>(KeyCode::A) == 4 && static_cast<int>(KeyCode::Z) == 29);
static_assert(static_cast<int>(KeyCode::Num1) == 30 && static_cast<int>(KeyCode::Num0) == 39);
static_assert(static_cast<int>(KeyCode::Return) == 40 && static_cast<int>(KeyCode::Escape) == 41);
static_assert(static_cast<int>(KeyCode::Space) == 44 && static_cast<int>(KeyCode::F1) == 58);
static_assert(static_cast<int>(KeyCode::F12) == 69 && static_cast<int>(KeyCode::Right) == 79);
static_assert(static_cast<int>(KeyCode::Up) == 82 && static_cast<int>(KeyCode::KpEnter) == 88);
static_assert(static_cast<int>(KeyCode::NonUsBackslash) == 100);
static_assert(static_cast<int>(KeyCode::F24) == 115);
static_assert(static_cast<int>(KeyCode::LeftCtrl) == 224 && static_cast<int>(KeyCode::RightGui) == 231);
static_assert(kKeyCodeCount == 512);

// Gamepad layout == SDL_GamepadButton / SDL_GamepadAxis order.
static_assert(static_cast<int>(GamepadButton::South) == 0 && static_cast<int>(GamepadButton::North) == 3);
static_assert(static_cast<int>(GamepadButton::Start) == 6 && static_cast<int>(GamepadButton::DpadRight) == 14);
static_assert(static_cast<int>(GamepadButton::Touchpad) == 20 && kGamepadButtonCount == 26);
static_assert(static_cast<int>(GamepadAxis::RightTrigger) == 5 && kGamepadAxisCount == 6);
static_assert(static_cast<int>(MouseButton::Left) == 1 && static_cast<int>(MouseButton::X2) == 5);
static_assert(kHatUp == 1 && kHatRight == 2 && kHatDown == 4 && kHatLeft == 8);
static_assert(kMaxJoystickAxes >= 16 && kMaxJoystickButtons >= 64);
static_assert(kDualSenseEffectsSize == 47);

// ---------------------------------------------------------------------------
namespace {

struct RecordingSink final : IInputSink {
    std::vector<RawInputEvent> events;
    std::vector<DeviceInfo> connected;
    std::vector<DeviceId> disconnected;
    void pushRaw(const RawInputEvent& e) noexcept override { events.push_back(e); }
    void connectDevice(const DeviceInfo& i) noexcept override { connected.push_back(i); }
    void disconnectDevice(DeviceId d) noexcept override { disconnected.push_back(d); }
};

DeviceInfo makeInfo(std::uint8_t backend, std::uint32_t local, DeviceKind kind) {
    DeviceInfo info;
    info.id = makeDeviceId(backend, local);
    info.kind = kind;
    return info;
}

} // namespace

TEST_CASE(hashesAndChecksums) {
    const char* digits = "123456789";
    CHECK_EQ(crc32(digits, 9), 0xCBF43926u);
    CHECK_EQ(fnv1a64Bytes("foobar", 6), fnv1a64("foobar"));
    CHECK(makeActionId("Jump") != makeActionId("jump"));
    CHECK(!ActionId{}.valid());
    CHECK(makeActionId("Fire").valid());
    CHECK(std::strcmp(versionString(), "0.3.1") == 0);
    CHECK(std::strcmp(toString(StatusCode::Conflict), "Conflict") == 0);
    Status s{StatusCode::NotFound, "missing"};
    CHECK(!s.isOk());
    CHECK(Status::ok().isOk());
}

TEST_CASE(inputValues) {
    const InputValue b = InputValue::fromBool(true);
    CHECK(b.asBool());
    CHECK_EQ(b.x, 1.0f);
    const InputValue v2 = InputValue::fromAxis2D(3.0f, 4.0f);
    CHECK_NEAR(v2.magnitude(), 5.0, 1e-6);
    CHECK_EQ(valueDimensions(ValueType::Axis3D), 3);
    CHECK(!InputValue::zero(ValueType::Axis2D).asBool());
}

TEST_CASE(keyNamesRoundTrip) {
    int named = 0;
    for (std::uint16_t k = 0; k < kKeyCodeCount; ++k) {
        const auto key = static_cast<KeyCode>(k);
        const char* name = keyCodeName(key);
        if (std::strcmp(name, "Unknown") == 0) {
            continue;
        }
        ++named;
        CHECK(keyCodeFromName(name) == key);
    }
    CHECK(named >= 120);
    CHECK(std::strcmp(keyCodeName(KeyCode::Space), "Space") == 0);
    CHECK(keyCodeFromName("LeftShift") == KeyCode::LeftShift);
    CHECK(keyCodeFromName("NotAKey") == KeyCode::Unknown);
    CHECK(isModifierKey(KeyCode::RightAlt));
    CHECK(!isModifierKey(KeyCode::A));

    GamepadButton b{};
    CHECK(gamepadButtonFromName("RightShoulder", b) && b == GamepadButton::RightShoulder);
    GamepadAxis a{};
    CHECK(gamepadAxisFromName("LeftTrigger", a) && a == GamepadAxis::LeftTrigger);
    MouseButton mb{};
    CHECK(mouseButtonFromName("X1", mb) && mb == MouseButton::X1);
}

TEST_CASE(deviceIds) {
    const DeviceId id = makeDeviceId(3, 42);
    CHECK_EQ(deviceBackendSlot(id), 3);
    CHECK_EQ(id.value & 0xFFFFFFu, 42u);
    CHECK_EQ(deviceBackendSlot(kBuiltinKeyboard), 0);
    CHECK(!kInvalidDevice.valid());
    DeviceInfo info;
    info.setName("A very long name that will definitely be truncated because it exceeds sixty-four chars");
    CHECK_EQ(std::strlen(info.name.data()), 63u);

    DeviceInfo pad = makeInfo(2, 7, DeviceKind::Joystick);
    pad.family = ControllerFamily::Generic;
    pad.joystickKind = JoystickKind::Throttle;
    pad.numAxes = 16;
    pad.numButtons = 128;
    RawInputEvent ev;
    ev.type = RawEventType::DeviceConnected;
    ev.device = pad.id;
    ev.code = static_cast<std::uint16_t>(pad.kind);
    ev.aux = packDeviceSummary(pad);
    DeviceInfo decoded;
    unpackDeviceSummary(ev, decoded);
    CHECK(decoded.id == pad.id);
    CHECK(decoded.kind == DeviceKind::Joystick);
    CHECK(decoded.joystickKind == JoystickKind::Throttle);
    CHECK_EQ(decoded.numAxes, 16);
    CHECK_EQ(decoded.numButtons, 128);
}

TEST_CASE(dualSenseEncoding) {
    std::uint8_t block[kDualSenseTriggerBlockSize];
    encodeDualSenseTriggerBlock(AdaptiveTriggerEffect::off(), block);
    CHECK_EQ(block[0], 0x05);
    // Reference blocks from SDL's testcontroller.
    encodeDualSenseTriggerBlock(AdaptiveTriggerEffect::feedback(0.0f, 110.0f / 255.0f), block);
    CHECK(block[0] == 0x01 && block[1] == 0 && block[2] == 110);
    encodeDualSenseTriggerBlock(AdaptiveTriggerEffect::vibration(128.0f / 255.0f, 15.0f, 63.0f / 255.0f), block);
    CHECK(block[0] == 0x06 && block[1] == 15 && block[2] == 63 && block[3] == 128);
    encodeDualSenseTriggerBlock(AdaptiveTriggerEffect::weapon(0.2f, 0.6f, 1.0f), block);
    CHECK(block[0] == 0x02 && block[1] == 51 && block[2] == 153 && block[3] == 255);

    const DualSenseEffectPacket packet = encodeDualSenseTriggerEffects(
        AdaptiveTriggerEffect::off(), AdaptiveTriggerEffect::feedback(0.5f, 1.0f));
    CHECK_EQ(packet.bytes[0], 0x0C);
    CHECK_EQ(packet.bytes[kDualSenseRightTriggerOffset], 0x01);
    CHECK_EQ(packet.bytes[kDualSenseRightTriggerOffset + 2], 255);
    CHECK_EQ(packet.bytes[kDualSenseLeftTriggerOffset], 0x05);
}

TEST_CASE(deviceManagerAssignment) {
    DeviceManager dm(8);
    CHECK(dm.policy() == AutoAssignPolicy::GamepadPerPlayer);

    DeviceSlot* kb = dm.acquire(makeInfo(1, 1, DeviceKind::Keyboard));
    DeviceSlot* pad1 = dm.acquire(makeInfo(1, 2, DeviceKind::Gamepad));
    DeviceSlot* pad2 = dm.acquire(makeInfo(1, 3, DeviceKind::Gamepad));
    DeviceSlot* stick = dm.acquire(makeInfo(1, 4, DeviceKind::Joystick));
    CHECK(kb && pad1 && pad2 && stick);
    dm.markConnected(*kb);
    dm.markConnected(*pad1);
    dm.markConnected(*pad2);
    dm.markConnected(*stick);
    CHECK_EQ(kb->player, 0);
    CHECK_EQ(pad1->player, 0);
    CHECK_EQ(pad2->player, 1);
    CHECK_EQ(stick->player, 0); // HOTAS stays with the keyboard player
    CHECK_EQ(dm.connectedCount(), 4u);
    CHECK_EQ(dm.connectedCount(DeviceKind::Gamepad), 2u);

    dm.markActive(*pad2, 10);
    CHECK(dm.lastActiveDevice(1) == pad2->info.id);
    dm.markActive(*kb, 11);
    dm.markActive(*pad1, 12);
    CHECK(dm.lastActiveDevice(0) == pad1->info.id);
    CHECK(dm.lastActiveDevice(0, DeviceKind::Keyboard) == kb->info.id);

    const DeviceId pad2Id = pad2->info.id;
    dm.release(pad2Id);
    CHECK(dm.find(pad2Id) == nullptr);
    DeviceSlot* pad3 = dm.acquire(makeInfo(1, 5, DeviceKind::Gamepad));
    dm.markConnected(*pad3);
    CHECK_EQ(pad3->player, 1); // reuses the freed player

    dm.assign(pad3->info.id, 5);
    CHECK_EQ(dm.playerOf(pad3->info.id), 5);

    DeviceManager shared(4);
    shared.setPolicy(AutoAssignPolicy::Manual);
    DeviceSlot* manualPad = shared.acquire(makeInfo(1, 9, DeviceKind::Gamepad));
    shared.markConnected(*manualPad);
    CHECK_EQ(manualPad->player, kInvalidPlayer);
    DeviceSlot* builtin = shared.acquire(makeInfo(0, 1, DeviceKind::Keyboard));
    shared.markConnected(*builtin);
    CHECK_EQ(builtin->player, 0);

    // Capacity is fixed.
    DeviceManager tiny(1);
    CHECK(tiny.acquire(makeInfo(1, 1, DeviceKind::Mouse)) != nullptr);
    CHECK(tiny.acquire(makeInfo(1, 2, DeviceKind::Mouse)) == nullptr);
}

TEST_CASE(virtualBackendDeliversInOrder) {
    RecordingSink sink; // declared first: it must outlive the backend that reports into it
    VirtualDeviceBackend backend(64);
    CHECK(backend.initialize(sink, 0).code() == StatusCode::InvalidArgument);
    CHECK(backend.initialize(sink, 2).isOk());

    const DeviceId pad = backend.addGamepad(ControllerFamily::PlayStation, "DualSense");
    const DeviceId hotas = backend.addJoystick(JoystickKind::FlightStick, 16, 128, 4, "HOTAS");
    CHECK_EQ(deviceBackendSlot(pad), 2);
    backend.gamepadButton(pad, GamepadButton::South, true);
    backend.gamepadAxis(pad, GamepadAxis::LeftX, -0.5f);
    backend.joystickHat(hotas, 1, kHatUp | kHatRight);
    backend.joystickButton(hotas, 100, true);
    CHECK(sink.events.empty()); // nothing is delivered before poll()

    backend.poll(sink);
    CHECK_EQ(sink.connected.size(), 2u);
    CHECK_EQ(sink.events.size(), 4u);
    CHECK(sink.connected[0].family == ControllerFamily::PlayStation);
    CHECK(sink.connected[0].hasCapability(kCapAdaptiveTriggers));
    CHECK_EQ(sink.connected[1].numAxes, 16);
    CHECK_EQ(sink.connected[1].numButtons, 128);
    CHECK(sink.events[0].type == RawEventType::GamepadButton && sink.events[0].flags == 1);
    CHECK(sink.events[1].type == RawEventType::GamepadAxis && sink.events[1].v[0] == -0.5f);
    CHECK(sink.events[2].type == RawEventType::JoystickHat && sink.events[2].flags == (kHatUp | kHatRight));
    CHECK(sink.events[3].code == 100);

    // Haptics are logged per device and gated by capabilities.
    CHECK(backend.setRumble(pad, {0.25f, 0.75f, 200}).isOk());
    CHECK(backend.setLed(pad, {255, 0, 128}).isOk());
    CHECK(backend.setAdaptiveTriggers(pad, AdaptiveTriggerEffect::weapon(0.2f, 0.6f, 1.0f),
                                      AdaptiveTriggerEffect::feedback(0.1f, 0.5f)).isOk());
    CHECK(backend.setTriggerRumble(pad, {1.0f, 1.0f, 100}).code() == StatusCode::Unsupported);
    const auto* log = backend.haptics(pad);
    CHECK(log != nullptr);
    CHECK_EQ(log->rumbleCount, 1u);
    CHECK_EQ(log->rumble.highFrequency, 0.75f);
    CHECK(log->led == (LedColor{255, 0, 128}));
    CHECK_EQ(log->lastEffectPacket.bytes[kDualSenseLeftTriggerOffset], 0x02);

    const DeviceId xbox = backend.addGamepad(ControllerFamily::Xbox, "Xbox Series");
    CHECK(backend.setTriggerRumble(xbox, {0.5f, 0.5f, 100}).isOk());
    CHECK(backend.setAdaptiveTriggers(xbox, {}, {}).code() == StatusCode::Unsupported);

    backend.removeDevice(hotas);
    backend.poll(sink);
    CHECK_EQ(sink.disconnected.size(), 1u);
    CHECK(sink.disconnected[0] == hotas);
    CHECK(backend.setRumble(hotas, {}).code() == StatusCode::NotFound);

    // Bounded queue: overflow is counted, never reallocated.
    RecordingSink sink2;
    VirtualDeviceBackend small(2);
    CHECK(small.initialize(sink2, 1).isOk());
    const DeviceId kb = small.addKeyboard();
    small.key(kb, KeyCode::A, true);
    small.key(kb, KeyCode::A, false);
    CHECK_EQ(small.droppedOperations(), 1u);
    backend.shutdown();
}

TEST_CASE(xrVirtualSource) {
    VirtualXrInputSource xr;
    XrControllerState state;
    CHECK(!xr.pollState(XrHand::Left, state));
    XrControllerState right;
    right.active = true;
    right.axes[static_cast<int>(XrAxis::Trigger)] = 0.8f;
    right.buttons = 1u << static_cast<int>(XrButton::Primary);
    xr.setState(XrHand::Right, right);
    CHECK(xr.pollState(XrHand::Right, state));
    CHECK_EQ(state.axes[0], 0.8f);
    CHECK(xr.applyHaptic(XrHand::Right, {0.5f, 0.0f, 1000000}).isOk());
    CHECK_EQ(xr.hapticCount(), 1u);
    CHECK(std::strcmp(xrButtonName(XrButton::Menu), "Menu") == 0);
}

// Zero SDL3 leak: no public header may include SDL (or any third-party header).
TEST_CASE(noSdlLeakInPublicHeaders) {
    namespace fs = std::filesystem;
    const fs::path root = fs::path(CYPYLOR_SOURCE_DIR) / "include" / "cypylor";
    std::error_code ec;
    if (!fs::exists(root, ec)) {
        // Cross-compiled run (e.g. adb on Android): the source tree is not on the target.
        std::printf("    skipped: %s not available on this target\n", root.string().c_str());
        return;
    }
    int headers = 0;
    for (const auto& entry : fs::recursive_directory_iterator(root)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".h") {
            continue;
        }
        ++headers;
        std::ifstream in(entry.path());
        std::string line;
        while (std::getline(in, line)) {
            const auto first = line.find_first_not_of(" \t");
            if (first == std::string::npos || line.compare(first, 8, "#include") != 0) {
                continue; // only real include directives (comments may mention other headers)
            }
            const bool mentionsSdl = line.find("SDL") != std::string::npos;
            if (mentionsSdl) {
                std::printf("    SDL include leaked in %s: %s\n", entry.path().string().c_str(), line.c_str());
            }
            CHECK(!mentionsSdl);
            // Only CyPylor headers ("cypylor/..."), CySkalyr headers (<cyskalyr/...>: its types are
            // part of CyPylor's API) or extension-less standard headers allowed.
            const bool quoted = line.find('"') != std::string::npos;
            if (quoted) {
                CHECK(line.find("\"cypylor/") != std::string::npos);
            } else {
                const bool allowed = line.find("<cypylor/") != std::string::npos ||
                                     line.find("<cyskalyr/") != std::string::npos ||
                                     line.find(".h>") == std::string::npos;
                if (!allowed) {
                    std::printf("    foreign include in %s: %s\n", entry.path().string().c_str(), line.c_str());
                }
                CHECK(allowed);
            }
        }
    }
    CHECK(headers >= 10);
}

int main() {
    RUN_TEST(hashesAndChecksums);
    RUN_TEST(inputValues);
    RUN_TEST(keyNamesRoundTrip);
    RUN_TEST(deviceIds);
    RUN_TEST(dualSenseEncoding);
    RUN_TEST(deviceManagerAssignment);
    RUN_TEST(virtualBackendDeliversInOrder);
    RUN_TEST(xrVirtualSource);
    RUN_TEST(noSdlLeakInPublicHeaders);
    return cypylor_test::finish("Contracts");
}
