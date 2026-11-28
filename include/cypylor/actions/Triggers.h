// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/core/Hash.h"
#include "cypylor/core/Types.h"

#include <array>
#include <cstdint>

namespace cypylor {

enum class TriggerState : std::uint8_t { None = 0, Ongoing = 1, Triggered = 2 };

enum class TriggerType : std::uint8_t {
    Down = 0,       ///< Triggered every frame while actuated
    Pressed,        ///< Triggered once on actuation
    Released,       ///< Ongoing while actuated, Triggered once on release
    Hold,           ///< Ongoing, then Triggered after `time` seconds (once if oneShot)
    HoldAndRelease, ///< Triggered on release if held at least `time` seconds
    Tap,            ///< Triggered on release if released within `time` seconds
    DoubleTap,      ///< Triggered on the 2nd press: taps <= `time`, gap <= `time2`
    Pulse,          ///< Triggered every `time` seconds while held (limit, triggerOnStart)
    Chord,          ///< implicit: requires `action` to be Triggered this frame
    ChordBlocker,   ///< blocker: forces None while `action` is Triggered
    Combo,          ///< Triggered when `steps` actions trigger in order within their delays
};

/// Explicit: at least one must trigger. Implicit: all must trigger. Blocker: any blocks.
enum class TriggerKind : std::uint8_t { Explicit = 0, Implicit, Blocker };

inline constexpr std::uint8_t kMaxComboSteps = 6;

struct ComboStep {
    ActionId action{};
    float maxDelay = 0.5f; ///< max seconds since previous step (ignored for step 0)
};

struct Trigger {
    TriggerType type = TriggerType::Down;
    bool oneShot = false;
    bool triggerOnStart = true;
    std::uint8_t comboStepCount = 0;
    float actuationThreshold = 0.5f;
    float time = 0.0f;
    float time2 = 0.0f;
    std::uint32_t limit = 0; ///< Pulse: 0 = unlimited
    ActionId action{};       ///< Chord / ChordBlocker action, Combo cancel action
    std::array<ComboStep, kMaxComboSteps> steps{};

    static constexpr Trigger down(float threshold = 0.5f) noexcept {
        Trigger t;
        t.type = TriggerType::Down;
        t.actuationThreshold = threshold;
        return t;
    }
    static constexpr Trigger pressed(float threshold = 0.5f) noexcept {
        Trigger t;
        t.type = TriggerType::Pressed;
        t.actuationThreshold = threshold;
        return t;
    }
    static constexpr Trigger released(float threshold = 0.5f) noexcept {
        Trigger t;
        t.type = TriggerType::Released;
        t.actuationThreshold = threshold;
        return t;
    }
    static constexpr Trigger hold(float seconds, bool oneShot = false) noexcept {
        Trigger t;
        t.type = TriggerType::Hold;
        t.time = seconds;
        t.oneShot = oneShot;
        return t;
    }
    static constexpr Trigger holdAndRelease(float seconds) noexcept {
        Trigger t;
        t.type = TriggerType::HoldAndRelease;
        t.time = seconds;
        return t;
    }
    static constexpr Trigger tap(float maxSeconds = 0.2f) noexcept {
        Trigger t;
        t.type = TriggerType::Tap;
        t.time = maxSeconds;
        return t;
    }
    static constexpr Trigger doubleTap(float maxTapSeconds = 0.2f, float maxGapSeconds = 0.3f) noexcept {
        Trigger t;
        t.type = TriggerType::DoubleTap;
        t.time = maxTapSeconds;
        t.time2 = maxGapSeconds;
        return t;
    }
    static constexpr Trigger pulse(float intervalSeconds, bool onStart = true,
                                   std::uint32_t maxPulses = 0) noexcept {
        Trigger t;
        t.type = TriggerType::Pulse;
        t.time = intervalSeconds;
        t.triggerOnStart = onStart;
        t.limit = maxPulses;
        return t;
    }
    static constexpr Trigger chord(ActionId chordAction) noexcept {
        Trigger t;
        t.type = TriggerType::Chord;
        t.action = chordAction;
        return t;
    }
    static constexpr Trigger chordBlocker(ActionId chordAction) noexcept {
        Trigger t;
        t.type = TriggerType::ChordBlocker;
        t.action = chordAction;
        return t;
    }
    /// Combo built step by step: Trigger::combo().then(a).then(b, 0.4f)...
    static constexpr Trigger combo(ActionId cancelAction = ActionId{}) noexcept {
        Trigger t;
        t.type = TriggerType::Combo;
        t.action = cancelAction;
        return t;
    }
    constexpr Trigger& then(ActionId stepAction, float maxDelay = 0.5f) noexcept {
        if (comboStepCount < kMaxComboSteps) {
            steps[comboStepCount++] = ComboStep{stepAction, maxDelay};
        }
        return *this;
    }
};

constexpr TriggerKind triggerKind(TriggerType type) noexcept {
    switch (type) {
    case TriggerType::Chord:
        return TriggerKind::Implicit;
    case TriggerType::ChordBlocker:
        return TriggerKind::Blocker;
    default:
        return TriggerKind::Explicit;
    }
}

struct TriggerRuntime {
    float held = 0.0f;
    float timer = 0.0f;
    std::uint32_t count = 0;
    std::uint8_t stage = 0;
    bool wasActuated = false;
    bool fired = false;
};

/// Read access to the other actions of the same player for Chord / Combo evaluation.
class IActionStateLookup {
public:
    [[nodiscard]] virtual TriggerState triggerState(ActionId action) const noexcept = 0;
    /// True if `action` entered the Triggered state this frame.
    [[nodiscard]] virtual bool justTriggered(ActionId action) const noexcept = 0;

protected:
    ~IActionStateLookup() = default;
};

TriggerState evaluateTrigger(const Trigger& trigger, TriggerRuntime& runtime,
                             const InputValue& value, float dt,
                             const IActionStateLookup* lookup) noexcept;

/// Combines a trigger list with Enhanced Input semantics:
///  - no explicit trigger => implicit "any actuation" trigger;
///  - Triggered iff (one explicit Triggered) and (all implicit Triggered) and (no blocker);
///  - otherwise Ongoing if any trigger is Ongoing, else None.
TriggerState evaluateTriggerSet(const Trigger* triggers, TriggerRuntime* runtimes,
                                std::uint8_t count, const InputValue& value, float dt,
                                const IActionStateLookup* lookup) noexcept;

const char* triggerTypeName(TriggerType type) noexcept;

} // namespace cypylor
