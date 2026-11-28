// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/actions/Modifiers.h"
#include "cypylor/actions/Triggers.h"
#include "cypylor/core/Hash.h"
#include "cypylor/core/Types.h"

#include <array>
#include <cstdint>
#include <string_view>

namespace cypylor {

/// Per-frame events of an action (bitmask), following Enhanced Input transition rules:
///   None->Ongoing: Started            None->Triggered: Started|Triggered
///   Ongoing->Ongoing: Ongoing         Ongoing->Triggered: Triggered   Ongoing->None: Canceled
///   Triggered->Triggered: Triggered   Triggered->Ongoing: Ongoing     Triggered->None: Completed
enum ActionEvent : std::uint8_t {
    kActionStarted = 1u << 0,
    kActionOngoing = 1u << 1,
    kActionTriggered = 1u << 2,
    kActionCompleted = 1u << 3,
    kActionCanceled = 1u << 4,
};

/// Dominant event of the frame (Triggered > Completed > Canceled > Ongoing > Started > None).
enum class ActionPhase : std::uint8_t { None = 0, Started, Ongoing, Triggered, Completed, Canceled };

/// How several bindings of the same action combine their values (per component).
enum class Accumulation : std::uint8_t {
    HighestAbsolute = 0, ///< keep the value with the largest magnitude
    Cumulative,          ///< sum (WASD composites: W + S cancel out)
};

inline constexpr std::uint8_t kMaxActionModifiers = 4;
inline constexpr std::uint8_t kMaxActionTriggers = 4;

struct InputActionDesc {
    ActionId id{};
    std::array<char, 32> name{};
    ValueType valueType = ValueType::Bool;
    /// Higher-priority contexts binding this action swallow the same sources for lower contexts.
    bool consumeInput = true;
    Accumulation accumulation = Accumulation::HighestAbsolute;
    std::uint8_t modifierCount = 0;
    std::uint8_t triggerCount = 0;
    std::array<Modifier, kMaxActionModifiers> modifiers{};
    std::array<Trigger, kMaxActionTriggers> triggers{};

    static InputActionDesc make(std::string_view actionName, ValueType type) noexcept {
        InputActionDesc d;
        d.id = makeActionId(actionName);
        d.valueType = type;
        const std::size_t n = actionName.size() < d.name.size() - 1 ? actionName.size() : d.name.size() - 1;
        for (std::size_t i = 0; i < n; ++i) {
            d.name[i] = actionName[i];
        }
        return d;
    }
    InputActionDesc& modifier(const Modifier& m) noexcept {
        if (modifierCount < kMaxActionModifiers) {
            modifiers[modifierCount++] = m;
        }
        return *this;
    }
    InputActionDesc& trigger(const Trigger& t) noexcept {
        if (triggerCount < kMaxActionTriggers) {
            triggers[triggerCount++] = t;
        }
        return *this;
    }
    InputActionDesc& consume(bool value) noexcept {
        consumeInput = value;
        return *this;
    }
    InputActionDesc& accumulate(Accumulation mode) noexcept {
        accumulation = mode;
        return *this;
    }
};

struct ActionState {
    InputValue value{};
    TriggerState triggerState = TriggerState::None;
    ActionPhase phase = ActionPhase::None;
    std::uint8_t events = 0;       ///< ActionEvent bits of this frame
    bool justTriggered = false;    ///< entered Triggered this frame
    float elapsedSeconds = 0.0f;   ///< time since Started (while Ongoing / Triggered)
    float triggeredSeconds = 0.0f; ///< time spent Triggered since Started
    std::uint32_t triggerCount = 0; ///< frames Triggered since Started

    [[nodiscard]] constexpr bool started() const noexcept { return events & kActionStarted; }
    [[nodiscard]] constexpr bool ongoing() const noexcept { return events & kActionOngoing; }
    [[nodiscard]] constexpr bool triggered() const noexcept { return events & kActionTriggered; }
    [[nodiscard]] constexpr bool completed() const noexcept { return events & kActionCompleted; }
    [[nodiscard]] constexpr bool canceled() const noexcept { return events & kActionCanceled; }
};

/// Applies the transition table above to `state` for a new trigger state.
void advanceActionState(ActionState& state, TriggerState next, float dt) noexcept;

const char* actionPhaseName(ActionPhase phase) noexcept;

} // namespace cypylor
