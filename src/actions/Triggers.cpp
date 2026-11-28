// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "cypylor/actions/InputAction.h"
#include "cypylor/actions/Triggers.h"

namespace cypylor {

namespace {

/// Tolerance absorbing float accumulation of fixed steps (30 x 1/60 must reach 0.5 s).
constexpr float kTimeEpsilon = 1.0e-5f;

bool isActuated(const InputValue& value, float threshold) noexcept {
    const float m2 = value.magnitudeSquared();
    if (threshold <= 0.0f) {
        return m2 > 0.0f;
    }
    return m2 >= threshold * threshold;
}

TriggerState evaluateCombo(const Trigger& t, TriggerRuntime& rt, float dt,
                           const IActionStateLookup* lookup) noexcept {
    if (!lookup || t.comboStepCount == 0) {
        return TriggerState::None;
    }
    if (rt.stage >= t.comboStepCount) {
        rt.stage = 0;
    }
    rt.timer += dt;
    if (rt.stage > 0 && rt.timer > t.steps[rt.stage].maxDelay + kTimeEpsilon) {
        rt.stage = 0; // too slow: combo dropped
    }
    if (t.action.valid() && lookup->justTriggered(t.action)) {
        rt.stage = 0;
        rt.timer = 0.0f;
        return TriggerState::None;
    }

    const ActionId expected = t.steps[rt.stage].action;
    if (lookup->justTriggered(expected)) {
        ++rt.stage;
        rt.timer = 0.0f;
        if (rt.stage >= t.comboStepCount) {
            rt.stage = 0;
            return TriggerState::Triggered;
        }
        return TriggerState::Ongoing;
    }

    // Any other step action out of order breaks the chain (or restarts it at step 1).
    for (std::uint8_t i = 0; i < t.comboStepCount; ++i) {
        const ActionId other = t.steps[i].action;
        if (other == expected || !lookup->justTriggered(other)) {
            continue;
        }
        rt.stage = (other == t.steps[0].action) ? 1 : 0;
        rt.timer = 0.0f;
        break;
    }
    return rt.stage > 0 ? TriggerState::Ongoing : TriggerState::None;
}

} // namespace

TriggerState evaluateTrigger(const Trigger& t, TriggerRuntime& rt, const InputValue& value,
                             float dt, const IActionStateLookup* lookup) noexcept {
    const bool act = isActuated(value, t.actuationThreshold);
    const bool was = rt.wasActuated;
    TriggerState st = TriggerState::None;

    switch (t.type) {
    case TriggerType::Down:
        st = act ? TriggerState::Triggered : TriggerState::None;
        break;

    case TriggerType::Pressed:
        st = (act && !was) ? TriggerState::Triggered : TriggerState::None;
        break;

    case TriggerType::Released:
        st = act ? TriggerState::Ongoing : (was ? TriggerState::Triggered : TriggerState::None);
        break;

    case TriggerType::Hold:
        if (act) {
            rt.held += dt;
            if (rt.held + kTimeEpsilon >= t.time) {
                if (!t.oneShot) {
                    st = TriggerState::Triggered;
                } else if (!rt.fired) {
                    rt.fired = true;
                    st = TriggerState::Triggered;
                }
            } else {
                st = TriggerState::Ongoing;
            }
        } else {
            rt.held = 0.0f;
            rt.fired = false;
        }
        break;

    case TriggerType::HoldAndRelease:
        if (act) {
            rt.held += dt;
            st = TriggerState::Ongoing;
        } else {
            if (was && rt.held + kTimeEpsilon >= t.time) {
                st = TriggerState::Triggered;
            }
            rt.held = 0.0f;
        }
        break;

    case TriggerType::Tap:
        if (act) {
            if (was) {
                rt.held += dt;
            } else {
                rt.held = 0.0f;
            }
            st = rt.held <= t.time + kTimeEpsilon ? TriggerState::Ongoing : TriggerState::None;
        } else {
            if (was && rt.held <= t.time + kTimeEpsilon) {
                st = TriggerState::Triggered;
            }
            rt.held = 0.0f;
        }
        break;

    case TriggerType::DoubleTap:
        // stage 0 idle | 1 first press | 2 waiting 2nd press | 3 wait for release
        switch (rt.stage) {
        case 0:
            if (act && !was) {
                rt.stage = 1;
                rt.held = 0.0f;
                st = TriggerState::Ongoing;
            }
            break;
        case 1:
            if (act) {
                rt.held += dt;
                if (rt.held > t.time + kTimeEpsilon) {
                    rt.stage = 3; // held too long: not a tap
                } else {
                    st = TriggerState::Ongoing;
                }
            } else {
                rt.stage = 2;
                rt.timer = 0.0f;
                st = TriggerState::Ongoing;
            }
            break;
        case 2:
            rt.timer += dt;
            if (act && !was) {
                rt.stage = 3;
                st = TriggerState::Triggered;
            } else if (rt.timer > t.time2 + kTimeEpsilon) {
                rt.stage = 0;
            } else {
                st = TriggerState::Ongoing;
            }
            break;
        default:
            if (!act) {
                rt.stage = 0;
            }
            break;
        }
        break;

    case TriggerType::Pulse:
        if (act) {
            const bool limited = t.limit != 0 && rt.count >= t.limit;
            if (!was) {
                rt.timer = 0.0f;
                rt.count = 0;
                if (t.triggerOnStart) {
                    rt.count = 1;
                    st = TriggerState::Triggered;
                } else {
                    st = TriggerState::Ongoing;
                }
            } else if (limited) {
                st = TriggerState::None;
            } else {
                rt.timer += dt;
                if (rt.timer + kTimeEpsilon >= t.time && t.time > 0.0f) {
                    rt.timer -= t.time;
                    ++rt.count;
                    st = TriggerState::Triggered;
                } else {
                    st = TriggerState::Ongoing;
                }
            }
        } else {
            rt.timer = 0.0f;
            rt.count = 0;
        }
        break;

    case TriggerType::Chord:
    case TriggerType::ChordBlocker:
        st = (lookup && lookup->triggerState(t.action) == TriggerState::Triggered)
                 ? TriggerState::Triggered
                 : TriggerState::None;
        break;

    case TriggerType::Combo:
        st = evaluateCombo(t, rt, dt, lookup);
        break;
    }

    rt.wasActuated = act;
    return st;
}

TriggerState evaluateTriggerSet(const Trigger* triggers, TriggerRuntime* runtimes,
                                std::uint8_t count, const InputValue& value, float dt,
                                const IActionStateLookup* lookup) noexcept {
    bool anyExplicit = false;
    bool explicitTriggered = false;
    bool anyOngoing = false;
    bool implicitAll = true;
    bool blocked = false;

    for (std::uint8_t i = 0; i < count; ++i) {
        const TriggerState st = evaluateTrigger(triggers[i], runtimes[i], value, dt, lookup);
        switch (triggerKind(triggers[i].type)) {
        case TriggerKind::Explicit:
            anyExplicit = true;
            explicitTriggered |= st == TriggerState::Triggered;
            anyOngoing |= st == TriggerState::Ongoing;
            break;
        case TriggerKind::Implicit:
            implicitAll &= st == TriggerState::Triggered;
            anyOngoing |= st == TriggerState::Ongoing;
            break;
        case TriggerKind::Blocker:
            blocked |= st == TriggerState::Triggered;
            break;
        }
    }

    if (!anyExplicit) {
        explicitTriggered = value.magnitudeSquared() > 0.0f; // implicit "any actuation"
    }
    if (blocked) {
        return TriggerState::None;
    }
    if (explicitTriggered && implicitAll) {
        return TriggerState::Triggered;
    }
    return anyOngoing ? TriggerState::Ongoing : TriggerState::None;
}

void advanceActionState(ActionState& s, TriggerState next, float dt) noexcept {
    const TriggerState prev = s.triggerState;
    std::uint8_t ev = 0;
    switch (prev) {
    case TriggerState::None:
        if (next == TriggerState::Ongoing) {
            ev = kActionStarted;
        } else if (next == TriggerState::Triggered) {
            ev = kActionStarted | kActionTriggered;
        }
        break;
    case TriggerState::Ongoing:
        if (next == TriggerState::None) {
            ev = kActionCanceled;
        } else if (next == TriggerState::Ongoing) {
            ev = kActionOngoing;
        } else {
            ev = kActionTriggered;
        }
        break;
    case TriggerState::Triggered:
        if (next == TriggerState::None) {
            ev = kActionCompleted;
        } else if (next == TriggerState::Ongoing) {
            ev = kActionOngoing;
        } else {
            ev = kActionTriggered;
        }
        break;
    }

    if (ev & kActionStarted) {
        s.elapsedSeconds = 0.0f;
        s.triggeredSeconds = 0.0f;
        s.triggerCount = 0;
    } else if (next != TriggerState::None) {
        s.elapsedSeconds += dt;
    }
    if (next == TriggerState::Triggered) {
        if (!(ev & kActionStarted)) {
            s.triggeredSeconds += dt;
        }
        ++s.triggerCount;
    }

    s.justTriggered = next == TriggerState::Triggered && prev != TriggerState::Triggered;
    s.events = ev;
    s.triggerState = next;
    if (ev & kActionTriggered) {
        s.phase = ActionPhase::Triggered;
    } else if (ev & kActionCompleted) {
        s.phase = ActionPhase::Completed;
    } else if (ev & kActionCanceled) {
        s.phase = ActionPhase::Canceled;
    } else if (ev & kActionOngoing) {
        s.phase = ActionPhase::Ongoing;
    } else if (ev & kActionStarted) {
        s.phase = ActionPhase::Started;
    } else {
        s.phase = ActionPhase::None;
    }
}

const char* actionPhaseName(ActionPhase phase) noexcept {
    switch (phase) {
    case ActionPhase::None: return "None";
    case ActionPhase::Started: return "Started";
    case ActionPhase::Ongoing: return "Ongoing";
    case ActionPhase::Triggered: return "Triggered";
    case ActionPhase::Completed: return "Completed";
    case ActionPhase::Canceled: return "Canceled";
    }
    return "Unknown";
}

const char* triggerTypeName(TriggerType type) noexcept {
    switch (type) {
    case TriggerType::Down: return "Down";
    case TriggerType::Pressed: return "Pressed";
    case TriggerType::Released: return "Released";
    case TriggerType::Hold: return "Hold";
    case TriggerType::HoldAndRelease: return "HoldAndRelease";
    case TriggerType::Tap: return "Tap";
    case TriggerType::DoubleTap: return "DoubleTap";
    case TriggerType::Pulse: return "Pulse";
    case TriggerType::Chord: return "Chord";
    case TriggerType::ChordBlocker: return "ChordBlocker";
    case TriggerType::Combo: return "Combo";
    }
    return "Unknown";
}

} // namespace cypylor
