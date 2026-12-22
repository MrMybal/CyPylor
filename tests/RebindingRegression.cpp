// CyPylor - Jalon 1: live capture, conflicts, profiles, text / binary codecs (IBindingCodec).
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "support/TestHarness.h"

#include "cypylor/CyPylor.h"

#include <cstring>
#include <string>

using namespace cypylor;
using namespace cypylor::literals;

namespace {
constexpr float kDt = 1.0f / 60.0f;

struct Fixture {
    InputSystem sys;
    VirtualDeviceBackend pads;
    MappingContext onFoot{"OnFoot"};
    MappingContext menu{"Menu"};
    DeviceId pad{};
    DeviceId stick{};

    Fixture() {
        sys.addBackend(pads);
        pad = pads.addGamepad(ControllerFamily::Xbox);
        stick = pads.addJoystick(JoystickKind::Throttle, 4, 16, 0);
        sys.registerAction(InputActionDesc::make("Jump", ValueType::Bool));
        sys.registerAction(InputActionDesc::make("Crouch", ValueType::Bool));
        sys.registerAction(InputActionDesc::make("Fire", ValueType::Bool));
        sys.registerAction(InputActionDesc::make("Accept", ValueType::Bool));
        onFoot.map("Jump"_action, InputSource::key(KeyCode::Space));
        onFoot.map("Jump"_action, InputSource::gamepadButton(GamepadButton::South));
        onFoot.map("Crouch"_action, InputSource::key(KeyCode::C));
        onFoot.map("Fire"_action, InputSource::mouseButton(MouseButton::Left));
        onFoot.map("Fire"_action, InputSource::key(KeyCode::F)).rebindable(false);
        menu.map("Accept"_action, InputSource::key(KeyCode::Return));
        sys.addMappingContext(onFoot, 0);
        sys.update(kDt);
    }
};
} // namespace

TEST_CASE(liveCaptureKeyboard) {
    Fixture f;
    CHECK(f.sys.captureStatus() == CaptureStatus::Idle);
    CHECK(f.sys.beginCapture().isOk());
    CHECK(f.sys.captureStatus() == CaptureStatus::Listening);

    // While listening, actions are blocked.
    f.sys.pushKey(KeyCode::Space, true);
    f.sys.update(kDt);
    CHECK(f.sys.captureStatus() == CaptureStatus::Captured);
    CHECK(f.sys.capturedSource() == InputSource::key(KeyCode::Space));
    CHECK(f.sys.capturedDevice() == kBuiltinKeyboard);
    CHECK(!f.sys.isTriggered("Jump"_action));
    // The captured key stays muted until released.
    f.sys.update(kDt);
    CHECK(!f.sys.isTriggered("Jump"_action));
    f.sys.pushKey(KeyCode::Space, false);
    f.sys.update(kDt);
    f.sys.pushKey(KeyCode::Space, true);
    f.sys.update(kDt);
    CHECK(f.sys.isTriggered("Jump"_action));
    f.sys.pushKey(KeyCode::Space, false);
    f.sys.update(kDt);

    // Escape cancels.
    f.sys.resetCapture();
    f.sys.beginCapture();
    f.sys.pushKey(KeyCode::Escape, true);
    f.sys.update(kDt);
    CHECK(f.sys.captureStatus() == CaptureStatus::Canceled);
    CHECK(!f.sys.capturedSource().valid());
    f.sys.pushKey(KeyCode::Escape, false);
    f.sys.update(kDt);

    // Timeout.
    CaptureOptions quick;
    quick.timeoutSeconds = 0.5f;
    f.sys.beginCapture(quick);
    for (int i = 0; i < 31; ++i) {
        f.sys.update(kDt);
    }
    CHECK(f.sys.captureStatus() == CaptureStatus::TimedOut);

    // Manual cancel.
    f.sys.beginCapture();
    f.sys.cancelCapture();
    CHECK(f.sys.captureStatus() == CaptureStatus::Canceled);
}

TEST_CASE(liveCaptureFilteredDevicesAndAxes) {
    Fixture f;
    CaptureOptions gamepadOnly;
    gamepadOnly.allowedKinds = deviceKindBit(DeviceKind::Gamepad) | deviceKindBit(DeviceKind::Joystick);
    f.sys.beginCapture(gamepadOnly);
    f.sys.pushKey(KeyCode::G, true); // keyboard is ignored
    f.sys.update(kDt);
    CHECK(f.sys.captureStatus() == CaptureStatus::Listening);

    // An axis resting beyond the threshold (throttle at -1) must cross it to be captured.
    f.pads.joystickAxis(f.stick, 1, -1.0f);
    f.sys.update(kDt);
    CHECK(f.sys.captureStatus() == CaptureStatus::Captured);
    CHECK(f.sys.capturedSource() == InputSource::joystickAxis(1, AxisHalf::Negative));
    f.sys.resetCapture();
    f.sys.beginCapture(gamepadOnly);
    f.pads.joystickAxis(f.stick, 1, -0.95f); // still beyond the threshold: no crossing
    f.sys.update(kDt);
    CHECK(f.sys.captureStatus() == CaptureStatus::Listening);

    f.pads.gamepadAxis(f.pad, GamepadAxis::RightTrigger, 0.3f);
    f.sys.update(kDt);
    CHECK(f.sys.captureStatus() == CaptureStatus::Listening);
    f.pads.gamepadAxis(f.pad, GamepadAxis::RightTrigger, 0.8f);
    f.sys.update(kDt);
    CHECK(f.sys.captureStatus() == CaptureStatus::Captured);
    CHECK(f.sys.capturedSource() == InputSource::gamepadAxis(GamepadAxis::RightTrigger, AxisHalf::Positive));
    CHECK(f.sys.capturedDevice() == f.pad);

    // Player filter: player 1 has no device here, so nothing is captured.
    f.sys.resetCapture();
    CaptureOptions player1;
    player1.player = 1;
    f.sys.beginCapture(player1);
    f.pads.gamepadButton(f.pad, GamepadButton::North, true);
    f.sys.update(kDt);
    CHECK(f.sys.captureStatus() == CaptureStatus::Listening);
    f.sys.cancelCapture();

    // Gamepad Start cancels by default.
    f.sys.resetCapture();
    f.sys.beginCapture();
    f.pads.gamepadButton(f.pad, GamepadButton::Start, true);
    f.sys.update(kDt);
    CHECK(f.sys.captureStatus() == CaptureStatus::Canceled);
}

TEST_CASE(conflictsAndPolicies) {
    Fixture f;
    MappingContext* scope[] = {&f.onFoot, &f.menu};
    const MappingContext* constScope[] = {&f.onFoot, &f.menu};
    BindingConflict conflicts[4];
    CHECK_EQ(Rebinder::findConflicts(constScope, InputSource::key(KeyCode::C), "Jump"_action, 0, conflicts), 1u);
    CHECK(conflicts[0].action == "Crouch"_action);
    CHECK_EQ(Rebinder::findConflicts(constScope, InputSource::key(KeyCode::C), "Crouch"_action, 0, conflicts), 0u);

    BindingProfile profile("Player");
    BindingConflict first;
    Status s = Rebinder::rebind(f.onFoot, "Jump"_action, 0, InputSource::key(KeyCode::C), ConflictPolicy::Reject,
                                scope, &profile, &first);
    CHECK(s.code() == StatusCode::Conflict);
    CHECK(first.action == "Crouch"_action);
    CHECK_EQ(profile.size(), 0u);

    s = Rebinder::rebind(f.onFoot, "Jump"_action, 0, InputSource::key(KeyCode::C), ConflictPolicy::Swap, scope, &profile);
    CHECK(s.isOk());
    CHECK(f.onFoot.binding(static_cast<std::size_t>(f.onFoot.findBinding("Jump"_action, 0)))->source ==
          InputSource::key(KeyCode::C));
    CHECK(f.onFoot.binding(static_cast<std::size_t>(f.onFoot.findBinding("Crouch"_action, 0)))->source ==
          InputSource::key(KeyCode::Space));
    CHECK_EQ(profile.size(), 2u);

    // The live system picks the change up.
    f.sys.pushKey(KeyCode::C, true);
    f.sys.update(kDt);
    CHECK(f.sys.isTriggered("Jump"_action));
    CHECK(!f.sys.isTriggered("Crouch"_action));
    f.sys.pushKey(KeyCode::C, false);

    s = Rebinder::rebind(f.onFoot, "Crouch"_action, 0, InputSource::key(KeyCode::Return), ConflictPolicy::UnbindOther,
                         scope, &profile);
    CHECK(s.isOk());
    CHECK(!f.menu.binding(0)->source.valid());
    s = Rebinder::rebind(f.onFoot, "Jump"_action, 1, InputSource::mouseButton(MouseButton::Left),
                         ConflictPolicy::Allow, scope, &profile);
    CHECK(s.isOk());
    CHECK_EQ(Rebinder::findConflicts(constScope, InputSource::mouseButton(MouseButton::Left), ActionId{}, 0, conflicts), 2u);

    // Locked bindings.
    CHECK(Rebinder::rebind(f.onFoot, "Fire"_action, 1, InputSource::key(KeyCode::G), ConflictPolicy::Allow, scope)
              .code() == StatusCode::InvalidArgument);
    CHECK(Rebinder::rebind(f.onFoot, "Fire"_action, 0, InputSource::key(KeyCode::F), ConflictPolicy::Swap, scope)
              .code() == StatusCode::Conflict);
    CHECK(Rebinder::rebind(f.onFoot, "Fire"_action, 7, InputSource::key(KeyCode::G), ConflictPolicy::Allow, scope)
              .code() == StatusCode::NotFound);

    // Applying the profile to pristine contexts reproduces the user layout.
    MappingContext freshFoot("OnFoot");
    freshFoot.map("Jump"_action, InputSource::key(KeyCode::Space));
    freshFoot.map("Jump"_action, InputSource::gamepadButton(GamepadButton::South));
    freshFoot.map("Crouch"_action, InputSource::key(KeyCode::C));
    MappingContext freshMenu("Menu");
    freshMenu.map("Accept"_action, InputSource::key(KeyCode::Return));
    CHECK_EQ(profile.applyTo(freshFoot), 3u);
    CHECK_EQ(profile.applyTo(freshMenu), 1u);
    CHECK(freshFoot.binding(1)->source == InputSource::mouseButton(MouseButton::Left));
    CHECK(freshFoot.binding(2)->source == InputSource::key(KeyCode::Return));
    CHECK(!freshMenu.binding(0)->source.valid());
    CHECK(profile.remove("Menu"_context, "Accept"_action, 0));
    CHECK(!profile.remove("Menu"_context, "Accept"_action, 0));
}

// A refused rebind changes nothing, neither in the contexts nor in the profile.
TEST_CASE(refusedRebindChangesNothing) {
    for (const ConflictPolicy policy : {ConflictPolicy::Swap, ConflictPolicy::UnbindOther}) {
        MappingContext game("Game");
        MappingContext menu("Menu");
        game.map("Jump"_action, InputSource::key(KeyCode::Space));
        game.map("Use"_action, InputSource::key(KeyCode::E));
        menu.map("Confirm"_action, InputSource::key(KeyCode::E)).rebindable(false);
        MappingContext* scope[] = {&game, nullptr, &menu};
        BindingProfile profile("Player");
        BindingConflict first;
        const std::uint32_t revision = game.revision();
        const Status s = Rebinder::rebind(game, "Jump"_action, 0, InputSource::key(KeyCode::E), policy, scope,
                                          &profile, &first);
        CHECK(s.code() == StatusCode::Conflict);
        CHECK(game.binding(0)->source == InputSource::key(KeyCode::Space));
        CHECK(game.binding(1)->source == InputSource::key(KeyCode::E));
        CHECK(menu.binding(0)->source == InputSource::key(KeyCode::E));
        CHECK_EQ(game.revision(), revision);
        CHECK_EQ(profile.size(), 0u);
        // The conflict reported is the one that refused.
        CHECK(first.context == "Menu"_context && first.action == "Confirm"_action);
    }

    // No limit on the number of conflicts: every one is resolved, or the locked one is found.
    for (const bool locked : {false, true}) {
        MappingContext many("Many");
        many.map("Jump"_action, InputSource::key(KeyCode::Space));
        for (int i = 0; i < 40; ++i) {
            const std::string name = "Other" + std::to_string(i);
            many.map(makeActionId(name), InputSource::key(KeyCode::E)).rebindable(!locked || i != 39);
        }
        MappingContext* scope[] = {&many};
        const MappingContext* constScope[] = {&many};
        BindingProfile profile("Player");
        const Status s = Rebinder::rebind(many, "Jump"_action, 0, InputSource::key(KeyCode::E),
                                          ConflictPolicy::UnbindOther, scope, &profile);
        CHECK(s.code() == (locked ? StatusCode::Conflict : StatusCode::Ok));
        CHECK_EQ(Rebinder::findConflicts(constScope, InputSource::key(KeyCode::E), "Jump"_action, 0, {}),
                 locked ? 40u : 0u);
        CHECK_EQ(profile.size(), locked ? 0u : 41u);
    }

    // The same context given twice in the scope is one context.
    MappingContext twice("Twice");
    twice.map("Jump"_action, InputSource::key(KeyCode::Space));
    twice.map("Use"_action, InputSource::key(KeyCode::E));
    MappingContext* scope[] = {&twice, &twice};
    CHECK(Rebinder::rebind(twice, "Jump"_action, 0, InputSource::key(KeyCode::E), ConflictPolicy::Swap, scope).isOk());
    CHECK(twice.binding(0)->source == InputSource::key(KeyCode::E));
    CHECK(twice.binding(1)->source == InputSource::key(KeyCode::Space));
}

// A profile edited by hand cannot move a locked binding.
TEST_CASE(profileLeavesLockedBindingsAlone) {
    MappingContext menu("Menu");
    menu.map("Confirm"_action, InputSource::key(KeyCode::Return)).rebindable(false);
    menu.map("Back"_action, InputSource::key(KeyCode::Backspace));
    BindingProfile profile("Edited");
    profile.set({"Menu"_context, "Confirm"_action, 0, InputSource::key(KeyCode::F)});
    profile.set({"Menu"_context, "Back"_action, 0, InputSource::key(KeyCode::B)});
    CHECK_EQ(profile.applyTo(menu), 1u);
    CHECK(menu.binding(0)->source == InputSource::key(KeyCode::Return));
    CHECK(menu.binding(1)->source == InputSource::key(KeyCode::B));
}

TEST_CASE(sourceTextRoundTrip) {
    const InputSource sources[] = {
        InputSource::key(KeyCode::Space), InputSource::key(KeyCode::RightGui),
        InputSource::mouseButton(MouseButton::X2), InputSource::mouseAxis(MouseAxis::WheelY),
        InputSource::mouseDelta(), InputSource::mouseWheel(),
        InputSource::gamepadButton(GamepadButton::LeftPaddle2),
        InputSource::gamepadAxis(GamepadAxis::LeftY, AxisHalf::Negative),
        InputSource::gamepadAxis(GamepadAxis::RightTrigger), InputSource::gamepadStick(GamepadStick::Right),
        InputSource::gamepadGyro(), InputSource::gamepadAccelerometer(), InputSource::gamepadTouchpad(1),
        InputSource::joystickAxis(15, AxisHalf::Positive), InputSource::joystickButton(127),
        InputSource::joystickHat(3, kHatUp | kHatLeft), InputSource::gesture(GestureType::Pinch),
        InputSource::touchPosition(), InputSource::xrAxis(XrHand::Right, XrAxis::Squeeze),
        InputSource::xrThumbstick(XrHand::Left), InputSource::xrButton(XrHand::Left, XrButton::Menu),
        InputSource::xrPosition(XrHand::Right, XrPoseKind::Grip), InputSource{},
    };
    for (const InputSource& s : sources) {
        char text[96];
        CHECK(formatInputSource(s, text) > 0);
        InputSource parsed;
        const bool ok = parseInputSource(text, parsed);
        if (!ok || !(parsed == s)) {
            std::printf("    round-trip failed for '%s'\n", text);
        }
        CHECK(ok && parsed == s);
    }
    char small[4];
    CHECK_EQ(formatInputSource(InputSource::key(KeyCode::Space), small), 0u);
    InputSource junk;
    CHECK(!parseInputSource("Key:NotAKey", junk));
    CHECK(!parseInputSource("JoyAxis:99", junk));
    CHECK(!parseInputSource("Gamepad:South:extra", junk));
    CHECK(!parseInputSource("Banana", junk));
    CHECK(!parseInputSource("JoyHat:0:Sideways", junk));
}

TEST_CASE(codecs) {
    BindingProfile profile("Pilot 1");
    profile.set({"Flight"_context, "Pitch"_action, 0, InputSource::joystickAxis(1)});
    profile.set({"Flight"_context, "Fire"_action, 2, InputSource::joystickButton(99)});
    profile.set({"OnFoot"_context, "Jump"_action, 0, InputSource::key(KeyCode::Space)});
    profile.set({"OnFoot"_context, "Look"_action, 1, InputSource::gamepadStick(GamepadStick::Right)});
    profile.set({"OnFoot"_context, "Look"_action, 1, InputSource::mouseDelta()}); // replaces
    CHECK_EQ(profile.size(), 4u);

    const TextBindingCodec text;
    const BinaryBindingCodec binary;
    const IBindingCodec* codecs[] = {&text, &binary};
    for (const IBindingCodec* codec : codecs) {
        std::vector<std::uint8_t> blob;
        CHECK(codec->encode(profile, blob).isOk());
        BindingProfile decoded;
        CHECK(codec->decode(blob, decoded).isOk());
        CHECK(decoded == profile);
        CHECK(std::strcmp(decoded.name(), "Pilot 1") == 0);
    }

    std::vector<std::uint8_t> blob;
    text.encode(profile, blob);
    const std::string doc(blob.begin(), blob.end());
    CHECK(doc.rfind("cypylor-bindings 1\nprofile Pilot 1\n", 0) == 0);
    CHECK(doc.find("JoyButton:99") != std::string::npos);

    // Comments and blank lines are accepted; garbage is rejected.
    const std::string edited = "# user edited\n\n" + doc + "\n";
    BindingProfile decoded;
    CHECK(text.decode(std::span(reinterpret_cast<const std::uint8_t*>(edited.data()), edited.size()), decoded).isOk());
    const std::string bad = "cypylor-bindings 1\nbind 0xzz 0x1 0 Key:A\n";
    CHECK(text.decode(std::span(reinterpret_cast<const std::uint8_t*>(bad.data()), bad.size()), decoded).code() ==
          StatusCode::ParseError);
    const std::string future = "cypylor-bindings 9\n";
    CHECK(text.decode(std::span(reinterpret_cast<const std::uint8_t*>(future.data()), future.size()), decoded).code() ==
          StatusCode::VersionMismatch);

    binary.encode(profile, blob);
    CHECK(blob[0] == 'C' && blob[1] == 'Y' && blob[2] == 'P' && blob[3] == 'B');
    blob[20] ^= 0x40;
    CHECK(binary.decode(blob, decoded).code() == StatusCode::ChecksumMismatch);
    blob.resize(6);
    CHECK(binary.decode(blob, decoded).code() == StatusCode::ParseError);
}

namespace {
Status decodeText(const std::string& doc, BindingProfile& out) {
    return TextBindingCodec().decode(std::span(reinterpret_cast<const std::uint8_t*>(doc.data()), doc.size()), out);
}
} // namespace

// Whatever the player can press can be saved and read again, with a name or without.
TEST_CASE(everyKeyAndButtonSurvivesTheTextFile) {
    BindingProfile profile("ABNT2");
    for (std::uint16_t code = 1; code < kKeyCodeCount; ++code) {
        profile.set({"Keys"_context, ActionId{code}, 0, InputSource::key(static_cast<KeyCode>(code))});
    }
    for (std::uint16_t button = 1; button <= kMaxMouseButtons; ++button) {
        profile.set({"Mouse"_context, ActionId{button}, 0, InputSource::mouseButton(static_cast<MouseButton>(button))});
    }
    std::vector<std::uint8_t> blob;
    CHECK(TextBindingCodec().encode(profile, blob).isOk());
    BindingProfile decoded;
    CHECK(TextBindingCodec().decode(blob, decoded).isOk());
    CHECK_EQ(decoded.size(), profile.size());
    CHECK(decoded == profile);
    const std::string doc(blob.begin(), blob.end());
    CHECK(doc.find("Unknown") == std::string::npos);

    // The keys of Brazilian and Japanese keyboards and the media keys have names.
    char text[96];
    CHECK(formatInputSource(InputSource::key(static_cast<KeyCode>(135)), text) > 0);
    CHECK(std::strcmp(text, "Key:International1") == 0);
    CHECK(formatInputSource(InputSource::key(static_cast<KeyCode>(133)), text) > 0);
    CHECK(std::strcmp(text, "Key:KpComma") == 0);
    CHECK(formatInputSource(InputSource::key(static_cast<KeyCode>(271)), text) > 0);
    CHECK(std::strcmp(text, "Key:MediaPlayPause") == 0);
    CHECK(formatInputSource(InputSource::mouseButton(static_cast<MouseButton>(6)), text) > 0);
    CHECK(std::strcmp(text, "Mouse:6") == 0);

    // The others are written by number.
    CHECK(formatInputSource(InputSource::key(static_cast<KeyCode>(300)), text) > 0);
    CHECK(std::strcmp(text, "Key:#300") == 0);
    InputSource s;
    CHECK(parseInputSource("Key:#44", s) && s == InputSource::key(KeyCode::Space));
    for (const char* bad : {"Key:#0", "Key:#512", "Key:#70000", "Key:#", "Key:#12x", "Key:#-1", "Key:Unknown", "Mouse:0", "Mouse:9"}) {
        CHECK(!parseInputSource(bad, s));
    }
}

// One damaged line costs that line, not the whole file.
TEST_CASE(damagedLinesAreIgnored) {
    const std::string doc = "cypylor-bindings 1\n"
                            "profile Player One\n"
                            "bind 0x1 0x1 0 Key:W\n"
                            "bind 0x1 0x2 0 Key:Unknown\n" // what 0.4.0 wrote for a key without a name
                            "bind 0xzz 0x3 0 Key:A\n"
                            "bind 0x1 0x4 999 Key:A\n"
                            "bind 0x1 0x5\n"
                            "future keyword\n"
                            "bind 0x1 0x6 1 Mouse:Left\n";
    BindingProfile decoded;
    const Status s = decodeText(doc, decoded);
    CHECK(s.isOk());
    CHECK(s.message()[0] != '\0'); // says that lines were ignored
    CHECK(std::strcmp(decoded.name(), "Player One") == 0);
    CHECK_EQ(decoded.size(), 2u);
    const BindingOverride* w = decoded.find(ContextId{1}, ActionId{1}, 0);
    const BindingOverride* left = decoded.find(ContextId{1}, ActionId{6}, 1);
    CHECK(w && w->source == InputSource::key(KeyCode::W));
    CHECK(left && left->source == InputSource::mouseButton(MouseButton::Left));

    // A clean file has nothing to say; a file with no readable binding is still an error, and
    // leaves the profile given by the caller alone.
    BindingProfile clean;
    CHECK(decodeText("cypylor-bindings 1\nprofile Empty\n", clean).message()[0] == '\0');
    BindingProfile kept = decoded;
    CHECK(decodeText("cypylor-bindings 1\nbind 0x1 0x2 0 Key:Unknown\n", kept).code() == StatusCode::ParseError);
    CHECK(kept == decoded);
}

int main() {
    RUN_TEST(liveCaptureKeyboard);
    RUN_TEST(liveCaptureFilteredDevicesAndAxes);
    RUN_TEST(conflictsAndPolicies);
    RUN_TEST(refusedRebindChangesNothing);
    RUN_TEST(profileLeavesLockedBindingsAlone);
    RUN_TEST(sourceTextRoundTrip);
    RUN_TEST(codecs);
    RUN_TEST(everyKeyAndButtonSurvivesTheTextFile);
    RUN_TEST(damagedLinesAreIgnored);
    return cypylor_test::finish("RebindingRegression");
}
