// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "core/Insight.h"
#include "cypylor/engine/InputSystem.h"
#include "cypylor/replay/InputRecorder.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <vector>

#include <cyskalyr/core/Scalar.h>
#include <cyskalyr/linear/Vec2.h>

namespace cypylor {

namespace {

const ActionState kEmptyActionState{};
const XrControllerState kEmptyXrState{};

constexpr std::uint8_t kMaxDevicesPerPlayer = 16;
constexpr std::uint8_t kMaxDependencyDepth = 8;
constexpr std::uint16_t kInvalidSlot = 0xFFFF;
constexpr std::uint16_t kXrActiveCode = 0xFF;
/// Analog motion beyond this marks a device as "last active" (prompt switching).
constexpr float kActivityThreshold = 0.25f;

CYPYLOR_COUNTER_DEFINE(kTraceEvents, "CyPylor.EventsProcessed", "events");
CYPYLOR_COUNTER_DEFINE(kTraceDropped, "CyPylor.DroppedEvents", "events");
CYPYLOR_COUNTER_DEFINE(kTraceBindings, "CyPylor.ActiveBindings", "bindings");
CYPYLOR_COUNTER_DEFINE(kTraceRebuilds, "CyPylor.MappingRebuilds", "rebuilds");
CYPYLOR_VALUE_DEFINE(kTraceTick, "CyPylor.Tick", "ticks", UInt64);
CYPYLOR_VALUE_DEFINE(kTraceDelta, "CyPylor.DeltaTime", "s", Double);

struct BindingInstance {
    const MappingContext* context = nullptr;
    std::uint32_t index = 0;
    std::uint16_t actionSlot = 0;
    bool blocked = false;
    bool wasActive = false; ///< the value was not zero on the previous frame
    std::array<ModifierState, kMaxBindingModifiers> mods{};
    std::array<TriggerRuntime, kMaxBindingTriggers> trig{};
};

struct ActionRuntime {
    ActionState state{};
    std::array<ModifierState, kMaxActionModifiers> mods{};
    std::array<TriggerRuntime, kMaxActionTriggers> trig{};
};

struct ContextEntry {
    const MappingContext* context = nullptr;
    std::int32_t priority = 0;
    std::uint32_t order = 0;
    std::uint32_t revision = 0;
};

struct PlayerData {
    std::vector<ContextEntry> contexts;
    std::vector<BindingInstance> bindings; ///< grouped by action, in evaluation order
    std::vector<std::uint32_t> rangeBegin;  ///< per action slot
    std::vector<std::uint32_t> rangeEnd;
    std::vector<std::uint16_t> evalOrder;   ///< action slots, dependencies first
    std::vector<ActionRuntime> actions;     ///< per action slot
    std::array<std::uint16_t, kMaxDevicesPerPlayer> deviceSlots{};
    std::uint8_t deviceCount = 0;
    bool dirty = true;
    bool needsSettle = false;
};

std::uint32_t consumeKey(InputSource s) noexcept {
    const std::uint32_t component = s.kind == SourceKind::JoystickHat ? s.component : 0u;
    return static_cast<std::uint32_t>(s.kind) | (static_cast<std::uint32_t>(s.code) << 8) | (component << 24);
}

InputValue coerce(InputValue v, ValueType target) noexcept {
    if (target == ValueType::Bool) {
        float m = v.magnitude();
        if (m > 1.0f) {
            m = 1.0f;
        }
        return InputValue{m, 0.0f, 0.0f, ValueType::Bool};
    }
    v.type = target;
    const int dims = valueDimensions(target);
    if (dims < 3) {
        v.z = 0.0f;
    }
    if (dims < 2) {
        v.y = 0.0f;
    }
    return v;
}

void accumulate(InputValue& acc, const InputValue& v, Accumulation mode) noexcept {
    if (mode == Accumulation::Cumulative) {
        acc.x += v.x;
        acc.y += v.y;
        acc.z += v.z;
        return;
    }
    if (cyskalyr::abs(v.x) > cyskalyr::abs(acc.x)) {
        acc.x = v.x;
    }
    if (cyskalyr::abs(v.y) > cyskalyr::abs(acc.y)) {
        acc.y = v.y;
    }
    if (cyskalyr::abs(v.z) > cyskalyr::abs(acc.z)) {
        acc.z = v.z;
    }
}

bool hasExplicitTrigger(const InputBinding& b) noexcept {
    for (std::uint8_t i = 0; i < b.triggerCount; ++i) {
        if (triggerKind(b.triggers[i].type) == TriggerKind::Explicit) {
            return true;
        }
    }
    return false;
}

float halfAxis(float v, std::uint8_t component) noexcept {
    switch (static_cast<AxisHalf>(component)) {
    case AxisHalf::Positive:
        return v > 0.0f ? v : 0.0f;
    case AxisHalf::Negative:
        return v < 0.0f ? -v : 0.0f;
    default:
        return v;
    }
}

void keepHighest(float& best, float v) noexcept {
    if (cyskalyr::abs(v) > cyskalyr::abs(best)) {
        best = v;
    }
}

void setBit64(std::uint64_t* words, std::uint32_t bit, bool value) noexcept {
    const std::uint64_t mask = 1ull << (bit & 63u);
    if (value) {
        words[bit >> 6] |= mask;
    } else {
        words[bit >> 6] &= ~mask;
    }
}

bool testBit64(const std::uint64_t* words, std::uint32_t bit) noexcept {
    return (words[bit >> 6] >> (bit & 63u)) & 1u;
}

/// Notes a press of the frame: the first one in `edges`, the next ones in `repressed` too.
void markPress(std::uint64_t* edges, std::uint64_t* repressed, std::uint32_t bit) noexcept {
    if (testBit64(edges, bit)) {
        setBit64(repressed, bit, true);
    }
    setBit64(edges, bit, true);
}

} // namespace

// ===========================================================================
struct InputSystem::Impl final : IActionStateLookup {
    explicit Impl(const InputSystemConfig& cfg)
        : config(cfg), devices(cfg.maxDevices), gestures(cfg.gestures),
          queue(cfg.eventQueueCapacity == 0 ? 1 : cfg.eventQueueCapacity),
          backends(cfg.maxBackends == 0 ? 1 : cfg.maxBackends, nullptr) {
        devices.setPolicy(cfg.assignPolicy);
        actions.reserve(cfg.maxActions);
        std::size_t mapCap = 16;
        while (mapCap < static_cast<std::size_t>(cfg.maxActions) * 2) {
            mapCap <<= 1;
        }
        mapKeys.assign(mapCap, 0);
        mapValues.assign(mapCap, kInvalidSlot);
        bindingScratch.reserve(cfg.maxBindingsPerPlayer);
        consumedScratch.reserve(cfg.maxBindingsPerPlayer);
        depthScratch.reserve(cfg.maxActions);
        countScratch.reserve(cfg.maxActions);
        for (auto& p : players) {
            p.contexts.reserve(cfg.maxContextsPerPlayer);
            p.actions.reserve(cfg.maxActions);
            p.rangeBegin.reserve(cfg.maxActions);
            p.rangeEnd.reserve(cfg.maxActions);
            p.evalOrder.reserve(cfg.maxActions);
        }
    }

    // --- action id map ---------------------------------------------------------------------
    std::uint16_t findSlot(ActionId id) const noexcept {
        if (!id.valid()) {
            return kInvalidSlot;
        }
        const std::size_t mask = mapKeys.size() - 1;
        std::size_t i = static_cast<std::size_t>(id.value ^ (id.value >> 29)) & mask;
        for (;;) {
            if (mapKeys[i] == id.value) {
                return mapValues[i];
            }
            if (mapKeys[i] == 0) {
                return kInvalidSlot;
            }
            i = (i + 1) & mask;
        }
    }
    void insertSlot(ActionId id, std::uint16_t slot) noexcept {
        const std::size_t mask = mapKeys.size() - 1;
        std::size_t i = static_cast<std::size_t>(id.value ^ (id.value >> 29)) & mask;
        while (mapKeys[i] != 0 && mapKeys[i] != id.value) {
            i = (i + 1) & mask;
        }
        mapKeys[i] = id.value;
        mapValues[i] = slot;
    }

    // --- IActionStateLookup (chords / combos) ------------------------------------------------
    TriggerState triggerState(ActionId action) const noexcept override {
        const std::uint16_t slot = findSlot(action);
        return slot == kInvalidSlot ? TriggerState::None
                                    : players[evalPlayer].actions[slot].state.triggerState;
    }
    bool justTriggered(ActionId action) const noexcept override {
        const std::uint16_t slot = findSlot(action);
        return slot != kInvalidSlot && players[evalPlayer].actions[slot].state.justTriggered;
    }

    // --- event queue -------------------------------------------------------------------------
    void enqueue(const RawInputEvent& e) noexcept {
        // Mouse moves are folded into the move already waiting. A fast mouse during a
        // long frame sends thousands of them (a position and a delta each time): they used to
        // fill the queue, and what came after, a key release for instance, was dropped. Only the
        // two newest events are looked at, so nothing is folded across a button or a key.
        if ((e.type == RawEventType::MouseMotion || e.type == RawEventType::MousePosition) && queueCount != 0) {
            const std::size_t look = queueCount < 2 ? queueCount : 2;
            for (std::size_t back = 1; back <= look; ++back) {
                RawInputEvent& waiting = queue[(queueHead + queueCount - back) % queue.size()];
                if (waiting.type != RawEventType::MouseMotion && waiting.type != RawEventType::MousePosition) {
                    break; // not a move: the order with it must stay
                }
                if (waiting.type != e.type || waiting.device != e.device) {
                    continue;
                }
                if (e.type == RawEventType::MouseMotion) {
                    waiting.v[0] += e.v[0];
                    waiting.v[1] += e.v[1];
                } else {
                    waiting.v[0] = e.v[0];
                    waiting.v[1] = e.v[1];
                }
                return;
            }
        }
        if (queueCount == queue.size()) {
            ++stats.droppedEvents;
            return;
        }
        queue[(queueHead + queueCount) % queue.size()] = e;
        ++queueCount;
    }

    // --- mapping rebuild (allocation-free: every container is pre-reserved) -----------------
    bool isStale(const PlayerData& p) const noexcept {
        if (p.dirty) {
            return true;
        }
        for (const auto& c : p.contexts) {
            if (c.context->revision() != c.revision) {
                return true;
            }
        }
        return false;
    }

    template <class Fn>
    void forEachDependency(const Trigger* triggers, std::uint8_t count, Fn&& fn) const noexcept {
        for (std::uint8_t i = 0; i < count; ++i) {
            const Trigger& t = triggers[i];
            if (t.type == TriggerType::Chord || t.type == TriggerType::ChordBlocker) {
                fn(t.action);
            } else if (t.type == TriggerType::Combo) {
                for (std::uint8_t s = 0; s < t.comboStepCount; ++s) {
                    fn(t.steps[s].action);
                }
                if (t.action.valid()) {
                    fn(t.action);
                }
            }
        }
    }

    void rebuild(PlayerData& p) noexcept {
        CYPYLOR_SCOPE("CyPylor::InputSystem::RebuildMappings");
        ++stats.rebuilds;
        const std::size_t actionCount = actions.size();
        bindingScratch.clear();
        consumedScratch.clear();

        // 1. Flatten in priority order, computing input consumption.
        for (auto& entry : p.contexts) {
            const std::size_t committed = consumedScratch.size();
            const auto bindings = entry.context->bindings();
            // A context whose bindings did not change keeps the state of its bindings
            // (hold timers, pressed edges, smoothing). Adding or removing another context used
            // to restart every binding of every context: a held key fired Pressed again and its
            // Hold started over.
            const bool sameBindings = entry.revision == entry.context->revision();
            for (std::size_t i = 0; i < bindings.size(); ++i) {
                const InputBinding& b = bindings[i];
                const std::uint16_t slot = findSlot(b.action);
                if (slot == kInvalidSlot || !b.source.valid()) {
                    continue;
                }
                if (bindingScratch.size() == bindingScratch.capacity()) {
                    break; // capacity reached: extra bindings ignored (see stats.activeBindings)
                }
                const std::uint32_t key = consumeKey(b.source);
                bool blocked = false;
                for (std::size_t k = 0; k < committed; ++k) {
                    if (consumedScratch[k] == key) {
                        blocked = true;
                        break;
                    }
                }
                BindingInstance inst;
                if (sameBindings) {
                    for (const BindingInstance& old : p.bindings) {
                        if (old.context == entry.context && old.index == i && old.actionSlot == slot) {
                            if (old.blocked == blocked) {
                                inst = old; // a binding that gets blocked or freed starts afresh
                            }
                            break;
                        }
                    }
                }
                inst.context = entry.context;
                inst.index = static_cast<std::uint32_t>(i);
                inst.actionSlot = slot;
                inst.blocked = blocked;
                bindingScratch.push_back(inst);
                if (actions[slot].consumeInput && consumedScratch.size() < consumedScratch.capacity()) {
                    consumedScratch.push_back(key);
                }
            }
            entry.revision = entry.context->revision();
        }

        // 2. Dependency depth (chord / combo actions evaluated before their dependents).
        depthScratch.assign(actionCount, 0);
        for (std::uint8_t pass = 0; pass < kMaxDependencyDepth; ++pass) {
            bool changed = false;
            auto relax = [&](std::uint16_t slot, ActionId dep) {
                const std::uint16_t d = findSlot(dep);
                if (d == kInvalidSlot || d == slot) {
                    return;
                }
                const std::uint8_t want = static_cast<std::uint8_t>(
                    std::min<int>(depthScratch[d] + 1, kMaxDependencyDepth));
                if (want > depthScratch[slot]) {
                    depthScratch[slot] = want;
                    changed = true;
                }
            };
            for (std::uint16_t a = 0; a < actionCount; ++a) {
                forEachDependency(actions[a].triggers.data(), actions[a].triggerCount,
                                  [&](ActionId dep) { relax(a, dep); });
            }
            for (const auto& inst : bindingScratch) {
                const InputBinding& b = inst.context->bindings()[inst.index];
                forEachDependency(b.triggers.data(), b.triggerCount,
                                  [&](ActionId dep) { relax(inst.actionSlot, dep); });
            }
            if (!changed) {
                break;
            }
        }

        // 3. Evaluation order: stable counting sort by depth.
        p.evalOrder.clear();
        for (std::uint8_t d = 0; d <= kMaxDependencyDepth; ++d) {
            for (std::uint16_t a = 0; a < actionCount; ++a) {
                if (depthScratch[a] == d) {
                    p.evalOrder.push_back(a);
                }
            }
        }

        // 4. Group binding instances per action, keeping priority order inside a group.
        countScratch.assign(actionCount, 0);
        for (const auto& inst : bindingScratch) {
            ++countScratch[inst.actionSlot];
        }
        p.rangeBegin.assign(actionCount, 0);
        p.rangeEnd.assign(actionCount, 0);
        std::uint32_t offset = 0;
        for (const std::uint16_t a : p.evalOrder) {
            p.rangeBegin[a] = offset;
            p.rangeEnd[a] = offset;
            offset += countScratch[a];
        }
        p.bindings.resize(bindingScratch.size());
        for (const auto& inst : bindingScratch) {
            p.bindings[p.rangeEnd[inst.actionSlot]++] = inst;
        }
        p.dirty = false;
    }

    void refreshStats() noexcept {
        std::uint32_t total = 0;
        for (const auto& p : players) {
            total += static_cast<std::uint32_t>(p.bindings.size());
        }
        stats.activeBindings = total;
    }

    // --- devices --------------------------------------------------------------------------------
    void buildPlayerDeviceLists() noexcept {
        for (auto& p : players) {
            p.deviceCount = 0;
        }
        const auto slots = devices.slots();
        for (std::size_t i = 0; i < slots.size(); ++i) {
            const DeviceSlot& s = slots[i];
            if (!s.used || !s.connected || !isValidPlayer(s.player)) {
                continue;
            }
            PlayerData& p = players[s.player];
            if (p.deviceCount < kMaxDevicesPerPlayer) {
                p.deviceSlots[p.deviceCount++] = static_cast<std::uint16_t>(i);
            }
        }
    }

    void applyEvent(const RawInputEvent& e) noexcept;
    /// Records and applies a queued event. Returns the number of events applied.
    std::uint32_t processEvent(const RawInputEvent& e) noexcept;
    void checkCapture(const RawInputEvent& e, const DeviceSlot* slot) noexcept;
    void pollXr() noexcept;
    InputValue read(const PlayerData& p, InputSource s) const noexcept;
    /// Presses of a source since the last update(), 2 at most for one button; 0 when it never was
    /// let go.
    std::uint32_t pressesThisFrame(const PlayerData& p, InputSource s) const noexcept;
    void evaluatePlayer(PlayerIndex index, float dt) noexcept;
    Status routeHaptic(PlayerIndex player, IDeviceBackend*& backend, DeviceId& device) const noexcept;

    IDeviceBackend* backendOf(DeviceId id) const noexcept {
        const std::uint8_t slot = deviceBackendSlot(id);
        if (slot == 0 || slot > backends.size()) {
            return nullptr;
        }
        return backends[slot - 1u];
    }

    // --- data -------------------------------------------------------------------------------
    InputSystemConfig config;
    DeviceManager devices;
    GestureRecognizer gestures;
    std::vector<InputActionDesc> actions;
    std::vector<std::uint64_t> mapKeys;
    std::vector<std::uint16_t> mapValues;
    std::array<PlayerData, kMaxPlayers> players;
    std::vector<RawInputEvent> queue;
    std::size_t queueHead = 0;
    std::size_t queueCount = 0;
    std::vector<IDeviceBackend*> backends;
    IXrInputSource* xr = nullptr;
    std::array<XrControllerState, kXrHandCount> xrState{};
    std::array<XrControllerState, kXrHandCount> xrPolled{};
    InputRecorder* recorder = nullptr;
    std::uint64_t tick = 0;
    Stats stats{};
    std::uint32_t contextOrder = 0;
    PlayerIndex evalPlayer = 0;

    std::vector<BindingInstance> bindingScratch;
    std::vector<std::uint32_t> consumedScratch;
    std::vector<std::uint8_t> depthScratch;
    std::vector<std::uint32_t> countScratch;

    CaptureOptions captureOptions{};
    CaptureStatus captureStatus = CaptureStatus::Idle;
    InputSource captured{};
    DeviceId capturedDevice{};
    float captureTimer = 0.0f;
    std::uint64_t captureEndTick = ~0ull;
    InputSource mutedSource{}; ///< captured source ignored until released

    std::array<DeviceInfo, 16> pendingInfos{};
    std::uint8_t pendingCount = 0;
};

// ---------------------------------------------------------------------------
// Event application
// ---------------------------------------------------------------------------
namespace {
/// In the queue only: "release everything at this point". update() turns it into plain release
/// events, so neither a recording nor a replay ever contains it.
constexpr auto kReleaseAllMarker = static_cast<RawEventType>(0xFF);

RawInputEvent makeEvent(RawEventType type, DeviceId device, std::uint16_t code, std::uint8_t flags,
                        float v0 = 0.0f, float v1 = 0.0f, float v2 = 0.0f, std::uint32_t aux = 0) noexcept {
    RawInputEvent e;
    e.type = type;
    e.device = device;
    e.code = code;
    e.flags = flags;
    e.aux = aux;
    e.v[0] = v0;
    e.v[1] = v1;
    e.v[2] = v2;
    return e;
}
} // namespace

void InputSystem::Impl::checkCapture(const RawInputEvent& e, const DeviceSlot* slot) noexcept {
    if (captureStatus != CaptureStatus::Listening || !slot || !slot->connected) {
        return;
    }
    if (isValidPlayer(captureOptions.player) && slot->player != captureOptions.player) {
        return;
    }
    const float th = captureOptions.axisThreshold;
    auto axisCandidate = [&](float before, float after, auto make) -> bool {
        if (cyskalyr::abs(after) >= th && cyskalyr::abs(before) < th) {
            const AxisHalf half = !captureOptions.captureHalfAxes ? AxisHalf::Full
                                  : after > 0.0f                  ? AxisHalf::Positive
                                                                  : AxisHalf::Negative;
            captured = make(half);
            return true;
        }
        return false;
    };

    bool have = false;
    const bool down = e.flags != 0;
    switch (e.type) {
    case RawEventType::Key:
        if (down && !slot->keyboard.isDown(static_cast<KeyCode>(e.code))) {
            captured = InputSource::key(static_cast<KeyCode>(e.code));
            have = true;
        }
        break;
    case RawEventType::MouseButton:
        if (down) {
            captured = InputSource::mouseButton(static_cast<MouseButton>(e.code));
            have = true;
        }
        break;
    case RawEventType::MouseWheel:
        if (e.v[1] != 0.0f || e.v[0] != 0.0f) {
            captured = InputSource::mouseAxis(cyskalyr::abs(e.v[1]) >= cyskalyr::abs(e.v[0]) ? MouseAxis::WheelY
                                                                                     : MouseAxis::WheelX);
            have = true;
        }
        break;
    case RawEventType::MouseMotion:
        if (captureOptions.allowMouseMotion) {
            captured = InputSource::mouseDelta();
            have = true;
        }
        break;
    case RawEventType::GamepadButton:
        if (down && !slot->gamepad.isDown(static_cast<GamepadButton>(e.code))) {
            captured = InputSource::gamepadButton(static_cast<GamepadButton>(e.code));
            have = true;
        }
        break;
    case RawEventType::GamepadAxis:
        if (e.code < kGamepadAxisCount) {
            have = axisCandidate(slot->gamepad.axes[e.code], e.v[0], [&](AxisHalf h) {
                return InputSource::gamepadAxis(static_cast<GamepadAxis>(e.code), h);
            });
        }
        break;
    case RawEventType::JoystickButton:
        if (down && !slot->joystick.isDown(static_cast<std::uint8_t>(e.code))) {
            captured = InputSource::joystickButton(static_cast<std::uint8_t>(e.code));
            have = true;
        }
        break;
    case RawEventType::JoystickAxis:
        if (e.code < kMaxJoystickAxes) {
            have = axisCandidate(slot->joystick.axes[e.code], e.v[0], [&](AxisHalf h) {
                return InputSource::joystickAxis(static_cast<std::uint8_t>(e.code), h);
            });
        }
        break;
    case RawEventType::JoystickHat:
        if (e.code < kMaxJoystickHats && e.flags != 0 && slot->joystick.hats[e.code] == 0) {
            captured = InputSource::joystickHat(static_cast<std::uint8_t>(e.code), e.flags);
            have = true;
        }
        break;
    case RawEventType::XrButton:
        if (down && (e.code & 0xFFu) < kXrButtonCount) {
            captured = InputSource::xrButton(static_cast<XrHand>(e.code >> 8), static_cast<XrButton>(e.code & 0xFFu));
            have = true;
        }
        break;
    default:
        break;
    }
    if (!have) {
        return;
    }
    if (!(captureOptions.allowedKinds & deviceKindBit(sourceDeviceKind(captured)))) {
        captured = InputSource{};
        return;
    }
    for (const InputSource& cancel : captureOptions.cancelSources) {
        if (cancel.valid() && cancel == captured) {
            captureStatus = CaptureStatus::Canceled;
            mutedSource = captured;
            captured = InputSource{};
            captureEndTick = tick;
            return;
        }
    }
    captureStatus = CaptureStatus::Captured;
    capturedDevice = e.device;
    mutedSource = captured;
    captureEndTick = tick;
}

void InputSystem::Impl::applyEvent(const RawInputEvent& e) noexcept {
    DeviceSlot* slot = devices.find(e.device);

    switch (e.type) {
    case RawEventType::DeviceConnected: {
        // Full description from connectDevice() when available, compact summary otherwise
        // (replays). Slots are acquired here, in queue order, so recording and replay agree.
        DeviceInfo info;
        bool havePending = false;
        for (std::uint8_t i = 0; i < pendingCount; ++i) {
            if (pendingInfos[i].id == e.device) {
                info = pendingInfos[i];
                pendingInfos[i] = pendingInfos[--pendingCount];
                havePending = true;
                break;
            }
        }
        if (!havePending) {
            unpackDeviceSummary(e, info);
            info.setName("Replayed device");
        }
        if (!slot || havePending) {
            slot = devices.acquire(info);
        }
        if (slot) {
            devices.markConnected(*slot);
        }
        return;
    }
    case RawEventType::DeviceDisconnected:
        devices.release(e.device);
        return;
    case RawEventType::AssignPlayer:
        devices.assign(e.device, static_cast<PlayerIndex>(e.code));
        return;
    default:
        break;
    }

    if (!slot || !slot->connected) {
        return;
    }
    checkCapture(e, slot);
    const bool down = e.flags != 0;

    switch (e.type) {
    case RawEventType::Key: {
        if (e.code >= kKeyCodeCount) {
            return;
        }
        if (down && !testBit64(slot->keyboard.down.data(), e.code)) {
            markPress(slot->keyboard.pressedEdges.data(), slot->keyboard.repressedEdges.data(), e.code);
        }
        setBit64(slot->keyboard.down.data(), e.code, down);
        if (down) {
            devices.markActive(*slot, tick);
        }
        break;
    }
    case RawEventType::MouseMotion:
        slot->mouse.deltaX += e.v[0];
        slot->mouse.deltaY += e.v[1];
        devices.markActive(*slot, tick);
        break;
    case RawEventType::MousePosition:
        slot->mouse.x = e.v[0];
        slot->mouse.y = e.v[1];
        break;
    case RawEventType::MouseButton: {
        if (e.code == 0 || e.code > kMaxMouseButtons) {
            return;
        }
        const auto bit = static_cast<std::uint8_t>(1u << (e.code - 1u));
        if (down && !(slot->mouse.buttons & bit)) {
            slot->mouse.repressedEdges = static_cast<std::uint8_t>(slot->mouse.repressedEdges | (slot->mouse.pressedEdges & bit));
            slot->mouse.pressedEdges = static_cast<std::uint8_t>(slot->mouse.pressedEdges | bit);
        }
        slot->mouse.buttons = static_cast<std::uint8_t>(down ? (slot->mouse.buttons | bit) : (slot->mouse.buttons & ~bit));
        if (down) {
            devices.markActive(*slot, tick);
        }
        break;
    }
    case RawEventType::MouseWheel:
        slot->mouse.wheelX += e.v[0];
        slot->mouse.wheelY += e.v[1];
        devices.markActive(*slot, tick);
        break;
    case RawEventType::GamepadButton: {
        if (e.code >= kGamepadButtonCount) {
            return;
        }
        const std::uint32_t bit = 1u << e.code;
        if (down && !(slot->gamepad.buttons & bit)) {
            slot->gamepad.repressedEdges |= slot->gamepad.pressedEdges & bit;
            slot->gamepad.pressedEdges |= bit;
        }
        slot->gamepad.buttons = down ? (slot->gamepad.buttons | bit) : (slot->gamepad.buttons & ~bit);
        if (down) {
            devices.markActive(*slot, tick);
        }
        break;
    }
    case RawEventType::GamepadAxis:
        if (e.code >= kGamepadAxisCount) {
            return;
        }
        slot->gamepad.axes[e.code] = e.v[0];
        if (cyskalyr::abs(e.v[0]) >= kActivityThreshold) {
            devices.markActive(*slot, tick);
        }
        break;
    case RawEventType::GamepadSensor:
        if (e.code == static_cast<std::uint16_t>(GamepadSensor::Gyro)) {
            slot->gamepad.gyro = cyskalyr::Vec3{e.v[0], e.v[1], e.v[2]};
        } else {
            slot->gamepad.accel = cyskalyr::Vec3{e.v[0], e.v[1], e.v[2]};
        }
        break;
    case RawEventType::GamepadTouchpad:
        if (e.code < kMaxTouchpadFingers) {
            slot->gamepad.touchpad[e.code] = TouchpadFinger{e.v[0], e.v[1], e.v[2], down};
            if (down) {
                devices.markActive(*slot, tick);
            }
        }
        break;
    case RawEventType::JoystickAxis:
        if (e.code >= kMaxJoystickAxes) {
            return;
        }
        if (cyskalyr::abs(e.v[0] - slot->joystick.axes[e.code]) >= kActivityThreshold) {
            devices.markActive(*slot, tick);
        }
        slot->joystick.axes[e.code] = e.v[0];
        break;
    case RawEventType::JoystickButton:
        if (e.code >= kMaxJoystickButtons) {
            return;
        }
        if (down && !testBit64(slot->joystick.buttons.data(), e.code)) {
            markPress(slot->joystick.pressedEdges.data(), slot->joystick.repressedEdges.data(), e.code);
        }
        setBit64(slot->joystick.buttons.data(), e.code, down);
        if (down) {
            devices.markActive(*slot, tick);
        }
        break;
    case RawEventType::JoystickHat: {
        if (e.code >= kMaxJoystickHats) {
            return;
        }
        std::uint8_t& edges = slot->joystick.hatEdges[e.code];
        std::uint8_t& repressed = slot->joystick.hatRepressedEdges[e.code];
        const auto pressed = static_cast<std::uint8_t>(e.flags & ~slot->joystick.hats[e.code]);
        repressed = static_cast<std::uint8_t>(repressed | (edges & pressed));
        edges = static_cast<std::uint8_t>(edges | pressed);
        slot->joystick.hats[e.code] = e.flags;
        if (e.flags) {
            devices.markActive(*slot, tick);
        }
        break;
    }
    case RawEventType::Touch:
        gestures.onTouch(static_cast<TouchPhase>(e.flags), e.aux, e.v[0], e.v[1], e.v[2]);
        devices.markActive(*slot, tick);
        break;
    case RawEventType::XrAxis:
    case RawEventType::XrButton:
    case RawEventType::XrPosePosition:
    case RawEventType::XrPoseRotation: {
        const unsigned hand = e.code >> 8;
        const unsigned index = e.code & 0xFFu;
        if (hand >= kXrHandCount) {
            return;
        }
        XrControllerState& xs = xrState[hand];
        if (e.type == RawEventType::XrButton && index == kXrActiveCode) {
            if (!down) {
                xs = XrControllerState{};
            }
            xs.active = down;
            return;
        }
        xs.active = true;
        if (e.type == RawEventType::XrAxis && index < kXrAxisCount) {
            xs.axes[index] = e.v[0];
            if (cyskalyr::abs(e.v[0]) >= kActivityThreshold) {
                devices.markActive(*slot, tick);
            }
        } else if (e.type == RawEventType::XrButton && index < kXrButtonCount) {
            xs.buttons = down ? (xs.buttons | (1u << index)) : (xs.buttons & ~(1u << index));
            if (down) {
                devices.markActive(*slot, tick);
            }
        } else if (e.type == RawEventType::XrPosePosition) {
            XrPose& pose = index == 0 ? xs.grip : xs.aim;
            pose.position = cyskalyr::Vec3{e.v[0], e.v[1], e.v[2]};
            pose.valid = down;
        } else if (e.type == RawEventType::XrPoseRotation) {
            XrPose& pose = index == 0 ? xs.grip : xs.aim;
            pose.orientation = cyskalyr::Quat{e.v[0], e.v[1], e.v[2], std::bit_cast<float>(e.aux)};
        }
        break;
    }
    default:
        break;
    }
}

std::uint32_t InputSystem::Impl::processEvent(const RawInputEvent& e) noexcept {
    if (e.type != kReleaseAllMarker) {
        if (recorder) {
            recorder->onEvent(e);
        }
        applyEvent(e);
        return 1;
    }
    std::uint32_t released = 0;
    DeviceId touchDevice = kInvalidDevice; // touch points are not kept per device
    for (const DeviceSlot& s : devices.slots()) {
        if (!s.used || !s.connected) {
            continue;
        }
        const DeviceId id = s.info.id;
        if (id == kBuiltinTouch || (s.info.kind == DeviceKind::Touch && !touchDevice.valid())) {
            touchDevice = id;
        }
        for (std::uint16_t k = 0; k < kKeyCodeCount; ++k) {
            if (testBit64(s.keyboard.down.data(), k)) {
                released += processEvent(makeEvent(RawEventType::Key, id, k, 0));
            }
        }
        for (std::uint16_t b = 1; b <= kMaxMouseButtons; ++b) {
            if (s.mouse.buttons & (1u << (b - 1u))) {
                released += processEvent(makeEvent(RawEventType::MouseButton, id, b, 0));
            }
        }
        for (std::uint16_t b = 0; b < kGamepadButtonCount; ++b) {
            if (s.gamepad.buttons & (1u << b)) {
                released += processEvent(makeEvent(RawEventType::GamepadButton, id, b, 0));
            }
        }
        for (std::uint16_t b = 0; b < kMaxJoystickButtons; ++b) {
            if (testBit64(s.joystick.buttons.data(), b)) {
                released += processEvent(makeEvent(RawEventType::JoystickButton, id, b, 0));
            }
        }
        for (std::uint16_t h = 0; h < kMaxJoystickHats; ++h) {
            if (s.joystick.hats[h]) {
                released += processEvent(makeEvent(RawEventType::JoystickHat, id, h, 0));
            }
        }
    }
    for (const TouchPoint& t : gestures.touches()) {
        if (t.active) {
            released += processEvent(makeEvent(RawEventType::Touch, touchDevice, 0,
                                               static_cast<std::uint8_t>(TouchPhase::Cancel), t.position.x,
                                               t.position.y, 0.0f, t.fingerId));
        }
    }
    return released;
}

void InputSystem::Impl::pollXr() noexcept {
    CYPYLOR_SCOPE("CyPylor::InputSystem::Impl::pollXr");
    if (!xr) {
        return;
    }
    for (std::uint8_t h = 0; h < kXrHandCount; ++h) {
        XrControllerState s;
        if (!xr->pollState(static_cast<XrHand>(h), s)) {
            s = XrControllerState{};
        }
        XrControllerState& prev = xrPolled[h];
        const auto code = [h](unsigned index) { return static_cast<std::uint16_t>((h << 8) | index); };
        RawInputEvent e;
        e.device = kBuiltinXr;
        if (s.active != prev.active) {
            e.type = RawEventType::XrButton;
            e.code = code(kXrActiveCode);
            e.flags = s.active ? 1 : 0;
            enqueue(e);
            if (!s.active) {
                prev = XrControllerState{};
                continue;
            }
        }
        if (!s.active) {
            continue;
        }
        for (std::uint8_t a = 0; a < kXrAxisCount; ++a) {
            if (s.axes[a] != prev.axes[a]) {
                e = RawInputEvent{};
                e.device = kBuiltinXr;
                e.type = RawEventType::XrAxis;
                e.code = code(a);
                e.v[0] = s.axes[a];
                enqueue(e);
            }
        }
        const std::uint32_t changed = s.buttons ^ prev.buttons;
        for (std::uint8_t b = 0; b < kXrButtonCount; ++b) {
            if (changed & (1u << b)) {
                e = RawInputEvent{};
                e.device = kBuiltinXr;
                e.type = RawEventType::XrButton;
                e.code = code(b);
                e.flags = (s.buttons >> b) & 1u ? 1 : 0;
                enqueue(e);
            }
        }
        const XrPose* poses[2] = {&s.grip, &s.aim};
        const XrPose* prevPoses[2] = {&prev.grip, &prev.aim};
        for (std::uint8_t k = 0; k < 2; ++k) {
            const XrPose& p = *poses[k];
            const XrPose& q = *prevPoses[k];
            if (p.valid != q.valid || !(p.position == q.position)) {
                e = RawInputEvent{};
                e.device = kBuiltinXr;
                e.type = RawEventType::XrPosePosition;
                e.code = code(k);
                e.flags = p.valid ? 1 : 0;
                e.v[0] = p.position.x;
                e.v[1] = p.position.y;
                e.v[2] = p.position.z;
                enqueue(e);
            }
            if (!(p.orientation == q.orientation)) {
                e = RawInputEvent{};
                e.device = kBuiltinXr;
                e.type = RawEventType::XrPoseRotation;
                e.code = code(k);
                e.v[0] = p.orientation.x;
                e.v[1] = p.orientation.y;
                e.v[2] = p.orientation.z;
                e.aux = std::bit_cast<std::uint32_t>(p.orientation.w);
                enqueue(e);
            }
        }
        prev = s;
    }
}

// ---------------------------------------------------------------------------
// Source reading
// ---------------------------------------------------------------------------
InputValue InputSystem::Impl::read(const PlayerData& p, InputSource s) const noexcept {
    const auto slots = devices.slots();
    const ValueType type = naturalValueType(s);
    InputValue out = InputValue::zero(type);
    const DeviceKind kind = sourceDeviceKind(s);
    const DeviceSlot* recent = nullptr; // most recently active matching device

    for (std::uint8_t i = 0; i < p.deviceCount; ++i) {
        const DeviceSlot& d = slots[p.deviceSlots[i]];
        if (d.info.kind != kind) {
            continue;
        }
        if (!recent || d.activitySequence > recent->activitySequence) {
            recent = &d;
        }
        switch (s.kind) {
        case SourceKind::Key:
            if (d.keyboard.isActive(static_cast<KeyCode>(s.code))) {
                out.x = 1.0f;
            }
            break;
        case SourceKind::MouseButton:
            if (s.code >= 1 && s.code <= kMaxMouseButtons && d.mouse.isActive(static_cast<MouseButton>(s.code))) {
                out.x = 1.0f;
            }
            break;
        case SourceKind::MouseAxis:
            switch (static_cast<MouseAxis>(s.code)) {
            case MouseAxis::DeltaX: out.x += d.mouse.deltaX; break;
            case MouseAxis::DeltaY: out.x += d.mouse.deltaY; break;
            case MouseAxis::WheelX: out.x += d.mouse.wheelX; break;
            case MouseAxis::WheelY: out.x += d.mouse.wheelY; break;
            default: break;
            }
            break;
        case SourceKind::MouseDelta:
            out.x += d.mouse.deltaX;
            out.y += d.mouse.deltaY;
            break;
        case SourceKind::MouseWheel:
            out.x += d.mouse.wheelX;
            out.y += d.mouse.wheelY;
            break;
        case SourceKind::GamepadButton:
            if (s.code < kGamepadButtonCount && d.gamepad.isActive(static_cast<GamepadButton>(s.code))) {
                out.x = 1.0f;
            }
            break;
        case SourceKind::GamepadAxis:
            if (s.code < kGamepadAxisCount) {
                keepHighest(out.x, halfAxis(d.gamepad.axes[s.code], s.component));
            }
            break;
        case SourceKind::GamepadStick: {
            const std::size_t base = s.code == 0 ? 0 : 2;
            const float x = d.gamepad.axes[base];
            const float y = d.gamepad.axes[base + 1];
            if (cyskalyr::lengthSquared(cyskalyr::Vec2{x, y}) > cyskalyr::lengthSquared(cyskalyr::Vec2{out.x, out.y})) {
                out.x = x;
                out.y = y;
            }
            break;
        }
        case SourceKind::GamepadTouchpad:
            if (s.code < kMaxTouchpadFingers && d.gamepad.touchpad[s.code].down) {
                out.x = d.gamepad.touchpad[s.code].x;
                out.y = d.gamepad.touchpad[s.code].y;
            }
            break;
        case SourceKind::JoystickAxis:
            if (s.code < kMaxJoystickAxes) {
                keepHighest(out.x, halfAxis(d.joystick.axes[s.code], s.component));
            }
            break;
        case SourceKind::JoystickButton:
            if (d.joystick.isActive(static_cast<std::uint8_t>(s.code))) {
                out.x = 1.0f;
            }
            break;
        case SourceKind::JoystickHat:
            if (s.code < kMaxJoystickHats && s.component != 0) {
                const std::uint8_t h = static_cast<std::uint8_t>(d.joystick.hats[s.code] | d.joystick.hatEdges[s.code]);
                if ((h & s.component) == s.component) {
                    out.x = 1.0f;
                }
            }
            break;
        default:
            break;
        }
    }

    if (!recent) {
        return out;
    }

    switch (s.kind) {
    case SourceKind::MouseAxis:
        if (s.code == static_cast<std::uint16_t>(MouseAxis::PositionX)) {
            out.x = recent->mouse.x;
        } else if (s.code == static_cast<std::uint16_t>(MouseAxis::PositionY)) {
            out.x = recent->mouse.y;
        }
        break;
    case SourceKind::GamepadSensor: {
        const cyskalyr::Vec3 v = s.code == static_cast<std::uint16_t>(GamepadSensor::Gyro) ? recent->gamepad.gyro
                                                                                   : recent->gamepad.accel;
        out.x = v.x;
        out.y = v.y;
        out.z = v.z;
        break;
    }
    case SourceKind::Gesture: {
        const auto gestureType = static_cast<GestureType>(s.code);
        float scale = 1.0f;
        for (const GestureEvent& g : gestures.events()) {
            if (g.type != gestureType) {
                continue;
            }
            switch (gestureType) {
            case GestureType::Swipe: {
                // A zero (or non-finite) delta keeps the current value.
                const cyskalyr::Vec2 dir = cyskalyr::normalizeOr(g.delta, cyskalyr::Vec2{out.x, out.y});
                out.x = dir.x;
                out.y = dir.y;
                break;
            }
            case GestureType::Drag:
                out.x += g.delta.x;
                out.y += g.delta.y;
                break;
            case GestureType::Pinch:
                scale *= g.scale;
                out.x = scale - 1.0f;
                break;
            case GestureType::Rotate:
                out.x += g.rotation;
                break;
            default:
                out.x = 1.0f;
                break;
            }
        }
        break;
    }
    case SourceKind::TouchPosition: {
        cyskalyr::Vec2 pos;
        if (gestures.primaryPosition(pos)) {
            out.x = pos.x;
            out.y = pos.y;
        }
        break;
    }
    case SourceKind::XrAxis:
    case SourceKind::XrButton:
    case SourceKind::XrThumbstick:
    case SourceKind::XrPosePosition: {
        const unsigned hand = s.kind == SourceKind::XrThumbstick ? s.code : (s.code >> 8);
        const unsigned index = s.code & 0xFFu;
        if (hand >= kXrHandCount) {
            break;
        }
        const XrControllerState& xs = xrState[hand];
        if (!xs.active) {
            break;
        }
        if (s.kind == SourceKind::XrAxis && index < kXrAxisCount) {
            out.x = xs.axes[index];
        } else if (s.kind == SourceKind::XrButton && index < kXrButtonCount) {
            out.x = (xs.buttons >> index) & 1u ? 1.0f : 0.0f;
        } else if (s.kind == SourceKind::XrThumbstick) {
            out.x = xs.axes[static_cast<std::size_t>(XrAxis::ThumbstickX)];
            out.y = xs.axes[static_cast<std::size_t>(XrAxis::ThumbstickY)];
        } else if (s.kind == SourceKind::XrPosePosition) {
            const XrPose& pose = index == 0 ? xs.grip : xs.aim;
            if (pose.valid) {
                out.x = pose.position.x;
                out.y = pose.position.y;
                out.z = pose.position.z;
            }
        }
        break;
    }
    default:
        break;
    }
    return out;
}

std::uint32_t InputSystem::Impl::pressesThisFrame(const PlayerData& p, InputSource s) const noexcept {
    std::uint32_t presses = 0;
    if (s.kind == SourceKind::Gesture) {
        for (const GestureEvent& g : gestures.events()) { // a tap, a swipe...: each one is a press
            presses += static_cast<std::uint16_t>(g.type) == s.code && g.phase == GesturePhase::Instant ? 1u : 0u;
        }
        return presses;
    }
    const auto slots = devices.slots();
    const DeviceKind kind = sourceDeviceKind(s);
    for (std::uint8_t i = 0; i < p.deviceCount; ++i) {
        const DeviceSlot& d = slots[p.deviceSlots[i]];
        if (d.info.kind != kind) {
            continue;
        }
        bool down = false;
        bool once = false;
        bool twice = false;
        switch (s.kind) {
        case SourceKind::Key:
            if (s.code < kKeyCodeCount) {
                down = testBit64(d.keyboard.down.data(), s.code);
                once = testBit64(d.keyboard.pressedEdges.data(), s.code);
                twice = testBit64(d.keyboard.repressedEdges.data(), s.code);
            }
            break;
        case SourceKind::MouseButton:
            if (s.code >= 1 && s.code <= kMaxMouseButtons) {
                const std::uint32_t bit = 1u << (s.code - 1u);
                down = (d.mouse.buttons & bit) != 0;
                once = (d.mouse.pressedEdges & bit) != 0;
                twice = (d.mouse.repressedEdges & bit) != 0;
            }
            break;
        case SourceKind::GamepadButton:
            if (s.code < kGamepadButtonCount) {
                const std::uint32_t bit = 1u << s.code;
                down = (d.gamepad.buttons & bit) != 0;
                once = (d.gamepad.pressedEdges & bit) != 0;
                twice = (d.gamepad.repressedEdges & bit) != 0;
            }
            break;
        case SourceKind::JoystickButton:
            if (s.code < kMaxJoystickButtons) {
                down = testBit64(d.joystick.buttons.data(), s.code);
                once = testBit64(d.joystick.pressedEdges.data(), s.code);
                twice = testBit64(d.joystick.repressedEdges.data(), s.code);
            }
            break;
        case SourceKind::JoystickHat:
            if (s.code < kMaxJoystickHats) {
                down = (d.joystick.hats[s.code] & s.component) == s.component;
                once = (d.joystick.hatEdges[s.code] & s.component) != 0;
                twice = (d.joystick.hatRepressedEdges[s.code] & s.component) != 0;
            }
            break;
        default:
            return 0; // analog, or read once per frame
        }
        if (down && !once) {
            return 0; // held all along by this device: the source was never let go
        }
        presses += (once ? 1u : 0u) + (twice ? 1u : 0u);
    }
    return presses;
}

// ---------------------------------------------------------------------------
// Evaluation
// ---------------------------------------------------------------------------
namespace {
/// What the triggers may look up at an instant inside the frame: the chords, but not the steps of
/// a combo, which would count twice.
struct InstantLookup final : IActionStateLookup {
    explicit InstantLookup(const IActionStateLookup& l) noexcept : lookup(l) {}
    TriggerState triggerState(ActionId action) const noexcept override { return lookup.triggerState(action); }
    bool justTriggered(ActionId) const noexcept override { return false; }
    const IActionStateLookup& lookup;
};
} // namespace

void InputSystem::Impl::evaluatePlayer(PlayerIndex index, float dt) noexcept {
    CYPYLOR_SCOPE("CyPylor::InputSystem::Impl::evaluatePlayer");
    PlayerData& p = players[index];
    evalPlayer = index;
    const bool suppress = (captureStatus == CaptureStatus::Listening && captureOptions.blockActionsWhileListening) ||
                          captureEndTick == tick;
    bool anyActive = false;
    const InstantLookup instantLookup(*this);

    for (const std::uint16_t slot : p.evalOrder) {
        const InputActionDesc& desc = actions[slot];
        ActionRuntime& rt = p.actions[slot];
        InputValue acc = InputValue::zero(desc.valueType);
        TriggerState mapping = TriggerState::None;
        TriggerState gate = TriggerState::None; // what the bindings let the action's triggers do
        bool bindingTriggers = false;
        // A source let go and pressed again since the last update() is one more press. The triggers
        // see the instant between the two presses first ("between"), then the end of the frame.
        InputValue betweenAcc;
        TriggerState betweenMapping = TriggerState::None;
        TriggerState betweenGate = TriggerState::None;
        bool pressedAgain = false; // the three above are only filled from there on
        bool firstPressToo = false; // both presses are in this frame

        for (std::uint32_t i = p.rangeBegin[slot]; i < p.rangeEnd[slot]; ++i) {
            BindingInstance& inst = p.bindings[i];
            if (inst.blocked) {
                continue;
            }
            const InputBinding& b = inst.context->bindings()[inst.index];
            InputValue raw = InputValue::zero(naturalValueType(b.source));
            if (!suppress && !(mutedSource.valid() && mutedSource == b.source)) {
                raw = read(p, b.source);
            }
            InputValue v = coerce(raw, desc.valueType);
            for (std::uint8_t k = 0; k < b.modifierCount; ++k) {
                v = applyModifier(b.modifiers[k], inst.mods[k], v, dt);
            }
            const auto instant = [&](const InputValue& value) {
                return evaluateTriggerSet(b.triggers.data(), inst.trig.data(), b.triggerCount, value, 0.0f, &instantLookup);
            };
            // A binding with an explicit trigger passes its own result on. One without only reads
            // its source, and the frame it is let go still belongs to it: Released, Tap and
            // HoldAndRelease on the action trigger on that very frame.
            const auto passed = [&](TriggerState state, bool letGo) {
                return state == TriggerState::None && letGo && !hasExplicitTrigger(b) ? instant(InputValue::fromBool(true))
                                                                                       : state;
            };
            const bool again = raw.asBool() && pressesThisFrame(p, b.source) > (inst.wasActive ? 0u : 1u);
            if (again) {
                if (!pressedAgain) {
                    betweenAcc = acc; // the bindings before this one
                    betweenMapping = mapping;
                    betweenGate = gate;
                    pressedAgain = true;
                }
                if (!inst.wasActive) {
                    (void)instant(v);
                    firstPressToo = true;
                }
                const TriggerState between = instant(InputValue::zero(desc.valueType));
                betweenMapping = std::max(betweenMapping, between);
                betweenGate = std::max(betweenGate, passed(between, true));
            }
            const TriggerState st = evaluateTriggerSet(b.triggers.data(), inst.trig.data(), b.triggerCount, v, dt, this);
            const TriggerState pass = passed(st, inst.wasActive);
            mapping = std::max(mapping, st);
            gate = std::max(gate, pass);
            if (pressedAgain && !again) {
                betweenMapping = std::max(betweenMapping, st);
                betweenGate = std::max(betweenGate, pass);
                accumulate(betweenAcc, v, desc.accumulation);
            }
            bindingTriggers |= b.triggerCount > 0;
            inst.wasActive = v.asBool();
            accumulate(acc, v, desc.accumulation);
        }

        for (std::uint8_t k = 0; k < desc.modifierCount; ++k) {
            acc = applyModifier(desc.modifiers[k], rt.mods[k], acc, dt);
        }
        TriggerState between = betweenMapping; // meaningful when pressedAgain
        if (pressedAgain && desc.triggerCount > 0) {
            const auto instant = [&](const InputValue& value) {
                return evaluateTriggerSet(desc.triggers.data(), rt.trig.data(), desc.triggerCount, value, 0.0f, &instantLookup);
            };
            if (firstPressToo) {
                (void)instant(acc);
            }
            if (betweenAcc.asBool()) { // still held by another binding
                for (std::uint8_t k = 0; k < desc.modifierCount; ++k) {
                    ModifierState copy = rt.mods[k];
                    betweenAcc = applyModifier(desc.modifiers[k], copy, betweenAcc, dt);
                }
            }
            const TriggerState actionLevel = instant(betweenAcc);
            between = bindingTriggers ? std::min(betweenGate, actionLevel) : actionLevel;
        }
        TriggerState final = mapping;
        if (desc.triggerCount > 0) {
            const TriggerState actionLevel =
                evaluateTriggerSet(desc.triggers.data(), rt.trig.data(), desc.triggerCount, acc, dt, this);
            // The bindings filter the action's triggers only when one of them has triggers.
            final = bindingTriggers ? std::min(gate, actionLevel) : actionLevel;
        }
        if (pressedAgain) {
            if (between == TriggerState::None) {
                advanceActionState(rt.state, TriggerState::None, 0.0f); // let go: the action starts again
            }
            final = std::max(final, between); // a trigger that fires on the release fires this frame
        }

        advanceActionState(rt.state, final, dt);
        if (final == TriggerState::None) {
            rt.state.value = InputValue::zero(desc.valueType);
        } else if (desc.valueType == ValueType::Bool) {
            rt.state.value = InputValue::fromBool(acc.x != 0.0f || final == TriggerState::Triggered);
        } else {
            rt.state.value = acc;
        }
        anyActive |= rt.state.triggerState != TriggerState::None || rt.state.events != 0;
    }
    p.needsSettle = anyActive;
}

Status InputSystem::Impl::routeHaptic(PlayerIndex player, IDeviceBackend*& backend,
                                      DeviceId& device) const noexcept {
    if (!isValidPlayer(player)) {
        return Status{StatusCode::InvalidArgument, "invalid player"};
    }
    device = devices.lastActiveDevice(player, DeviceKind::Gamepad);
    if (!device.valid()) {
        device = devices.lastActiveDevice(player, DeviceKind::Joystick);
    }
    if (!device.valid()) {
        return Status{StatusCode::NotFound, "player has no haptic-capable device"};
    }
    backend = backendOf(device);
    if (!backend) {
        return Status{StatusCode::Unsupported, "device has no hardware backend"};
    }
    return Status::ok();
}

// ===========================================================================
// Public API
// ===========================================================================
InputSystem::InputSystem(const InputSystemConfig& config) : impl_(std::make_unique<Impl>(config)) {
    if (config.createBuiltinDevices) {
        const struct {
            DeviceId id;
            DeviceKind kind;
            const char* name;
        } builtins[] = {{kBuiltinKeyboard, DeviceKind::Keyboard, "Keyboard"},
                        {kBuiltinMouse, DeviceKind::Mouse, "Mouse"},
                        {kBuiltinTouch, DeviceKind::Touch, "Touch"},
                        {kBuiltinXr, DeviceKind::Xr, "XR"}};
        for (const auto& b : builtins) {
            DeviceInfo info;
            info.id = b.id;
            info.kind = b.kind;
            info.setName(b.name);
            if (DeviceSlot* slot = impl_->devices.acquire(info)) {
                impl_->devices.markConnected(*slot);
                if (b.kind == DeviceKind::Xr) {
                    slot->player = isValidPlayer(config.xrPlayer) ? config.xrPlayer : 0;
                }
            }
        }
    }
}

InputSystem::~InputSystem() {
    for (IDeviceBackend*& b : impl_->backends) {
        if (b) {
            IDeviceBackend* backend = b;
            b = nullptr;
            backend->shutdown();
            backend->host_ = nullptr;
        }
    }
}

void detail::releaseBackendFromHost(InputSystem& host, IDeviceBackend& backend) noexcept {
    // Runs from ~IDeviceBackend(): only forget the pointer, never call virtuals here.
    for (IDeviceBackend*& b : host.impl_->backends) {
        if (b == &backend) {
            b = nullptr;
        }
    }
}

const InputSystemConfig& InputSystem::config() const noexcept { return impl_->config; }

Status InputSystem::registerAction(const InputActionDesc& desc) {
    CYPYLOR_SCOPE("CyPylor::InputSystem::registerAction");
    Impl& m = *impl_;
    if (!desc.id.valid()) {
        return Status{StatusCode::InvalidArgument, "action id is zero"};
    }
    if (m.findSlot(desc.id) != kInvalidSlot) {
        return Status{StatusCode::AlreadyExists, "action already registered"};
    }
    if (m.actions.size() >= m.config.maxActions) {
        return Status{StatusCode::CapacityExceeded, "maxActions reached"};
    }
    const auto slot = static_cast<std::uint16_t>(m.actions.size());
    m.actions.push_back(desc);
    m.insertSlot(desc.id, slot);
    for (auto& p : m.players) {
        p.actions.emplace_back();
        p.dirty = true;
    }
    return Status::ok();
}

const InputActionDesc* InputSystem::findAction(ActionId id) const noexcept {
    const std::uint16_t slot = impl_->findSlot(id);
    return slot == kInvalidSlot ? nullptr : &impl_->actions[slot];
}

std::size_t InputSystem::actionCount() const noexcept { return impl_->actions.size(); }

Status InputSystem::addMappingContext(const MappingContext& context, std::int32_t priority,
                                      PlayerIndex player) {
    if (!isValidPlayer(player)) {
        return Status{StatusCode::InvalidArgument, "invalid player"};
    }
    Impl& m = *impl_;
    PlayerData& p = m.players[player];
    auto it = std::find_if(p.contexts.begin(), p.contexts.end(),
                           [&](const ContextEntry& e) { return e.context->id() == context.id(); });
    if (it != p.contexts.end()) {
        it->priority = priority;
        it->context = &context;
    } else {
        if (p.contexts.size() >= m.config.maxContextsPerPlayer) {
            return Status{StatusCode::CapacityExceeded, "maxContextsPerPlayer reached"};
        }
        if (p.bindings.capacity() == 0) {
            p.bindings.reserve(m.config.maxBindingsPerPlayer); // first context of this player
        }
        p.contexts.push_back(ContextEntry{&context, priority, ++m.contextOrder, 0});
    }
    std::stable_sort(p.contexts.begin(), p.contexts.end(), [](const ContextEntry& a, const ContextEntry& b) {
        return a.priority != b.priority ? a.priority > b.priority : a.order < b.order;
    });
    p.dirty = true;
    return Status::ok();
}

Status InputSystem::removeMappingContext(ContextId context, PlayerIndex player) {
    if (!isValidPlayer(player)) {
        return Status{StatusCode::InvalidArgument, "invalid player"};
    }
    PlayerData& p = impl_->players[player];
    auto it = std::find_if(p.contexts.begin(), p.contexts.end(),
                           [&](const ContextEntry& e) { return e.context->id() == context; });
    if (it == p.contexts.end()) {
        return Status{StatusCode::NotFound, "context not active for this player"};
    }
    p.contexts.erase(it);
    p.dirty = true;
    return Status::ok();
}

void InputSystem::clearMappingContexts(PlayerIndex player) noexcept {
    if (isValidPlayer(player)) {
        impl_->players[player].contexts.clear();
        impl_->players[player].dirty = true;
    }
}

bool InputSystem::hasMappingContext(ContextId context, PlayerIndex player) const noexcept {
    if (!isValidPlayer(player)) {
        return false;
    }
    for (const auto& e : impl_->players[player].contexts) {
        if (e.context->id() == context) {
            return true;
        }
    }
    return false;
}

std::size_t InputSystem::mappingContextCount(PlayerIndex player) const noexcept {
    return isValidPlayer(player) ? impl_->players[player].contexts.size() : 0;
}

std::size_t InputSystem::activeContexts(PlayerIndex player,
                                        std::span<const MappingContext*> out) const noexcept {
    if (!isValidPlayer(player)) {
        return 0;
    }
    const auto& contexts = impl_->players[player].contexts;
    const std::size_t n = std::min(out.size(), contexts.size());
    for (std::size_t i = 0; i < n; ++i) {
        out[i] = contexts[i].context;
    }
    return contexts.size();
}

void InputSystem::refreshMappings() noexcept {
    for (auto& p : impl_->players) {
        p.dirty = true;
    }
}

Status InputSystem::addBackend(IDeviceBackend& backend) {
    CYPYLOR_SCOPE("CyPylor::InputSystem::addBackend");
    Impl& m = *impl_;
    for (std::size_t i = 0; i < m.backends.size(); ++i) {
        if (m.backends[i] == &backend) {
            return Status{StatusCode::AlreadyExists, "backend already added"};
        }
    }
    for (std::size_t i = 0; i < m.backends.size(); ++i) {
        if (!m.backends[i]) {
            if (backend.host_ && backend.host_ != this) {
                return Status{StatusCode::AlreadyExists, "backend is attached to another InputSystem"};
            }
            m.backends[i] = &backend;
            backend.host_ = this;
            const Status s = backend.initialize(*this, static_cast<std::uint8_t>(i + 1));
            if (!s.isOk()) {
                m.backends[i] = nullptr;
                backend.host_ = nullptr;
            }
            return s;
        }
    }
    return Status{StatusCode::CapacityExceeded, "maxBackends reached"};
}

void InputSystem::removeBackend(IDeviceBackend& backend) noexcept {
    for (auto& b : impl_->backends) {
        if (b == &backend) {
            b = nullptr;
            backend.shutdown();
            backend.host_ = nullptr;
        }
    }
}

IDeviceBackend* InputSystem::backendFor(DeviceId device) const noexcept { return impl_->backendOf(device); }

Status InputSystem::attachXrSource(IXrInputSource& source) noexcept {
    impl_->xr = &source;
    return Status::ok();
}

void InputSystem::detachXrSource() noexcept {
    Impl& m = *impl_;
    for (std::uint8_t h = 0; h < kXrHandCount; ++h) {
        if (m.xrPolled[h].active) {
            RawInputEvent e;
            e.type = RawEventType::XrButton;
            e.device = kBuiltinXr;
            e.code = static_cast<std::uint16_t>((h << 8) | kXrActiveCode);
            m.enqueue(e);
        }
        m.xrPolled[h] = XrControllerState{};
    }
    m.xr = nullptr;
}

DeviceManager& InputSystem::devices() noexcept { return impl_->devices; }
const DeviceManager& InputSystem::devices() const noexcept { return impl_->devices; }

void InputSystem::assignDevice(DeviceId device, PlayerIndex player) noexcept {
    RawInputEvent e;
    e.type = RawEventType::AssignPlayer;
    e.device = device;
    e.code = player;
    impl_->enqueue(e);
}

void InputSystem::pushRaw(const RawInputEvent& event) noexcept { impl_->enqueue(event); }

void InputSystem::connectDevice(const DeviceInfo& info) noexcept {
    if (!info.id.valid()) {
        return;
    }
    Impl& m = *impl_;
    bool stored = false;
    for (std::uint8_t i = 0; i < m.pendingCount; ++i) {
        if (m.pendingInfos[i].id == info.id) {
            m.pendingInfos[i] = info;
            stored = true;
        }
    }
    if (!stored && m.pendingCount < m.pendingInfos.size()) {
        m.pendingInfos[m.pendingCount++] = info;
    }
    RawInputEvent e;
    e.type = RawEventType::DeviceConnected;
    e.device = info.id;
    e.code = static_cast<std::uint16_t>(info.kind);
    e.aux = packDeviceSummary(info);
    impl_->enqueue(e);
}

void InputSystem::disconnectDevice(DeviceId device) noexcept {
    RawInputEvent e;
    e.type = RawEventType::DeviceDisconnected;
    e.device = device;
    impl_->enqueue(e);
}

void InputSystem::pushKey(KeyCode key, bool down, DeviceId device) noexcept {
    impl_->enqueue(makeEvent(RawEventType::Key, device, static_cast<std::uint16_t>(key), down ? 1 : 0));
}
void InputSystem::pushMouseMotion(float dx, float dy, DeviceId device) noexcept {
    impl_->enqueue(makeEvent(RawEventType::MouseMotion, device, 0, 0, dx, dy));
}
void InputSystem::pushMousePosition(float x, float y, DeviceId device) noexcept {
    impl_->enqueue(makeEvent(RawEventType::MousePosition, device, 0, 0, x, y));
}
void InputSystem::pushMouseButton(MouseButton button, bool down, DeviceId device) noexcept {
    impl_->enqueue(makeEvent(RawEventType::MouseButton, device, static_cast<std::uint16_t>(button), down ? 1 : 0));
}
void InputSystem::pushMouseWheel(float x, float y, DeviceId device) noexcept {
    impl_->enqueue(makeEvent(RawEventType::MouseWheel, device, 0, 0, x, y));
}
void InputSystem::pushGamepadButton(DeviceId device, GamepadButton button, bool down) noexcept {
    impl_->enqueue(makeEvent(RawEventType::GamepadButton, device, static_cast<std::uint16_t>(button), down ? 1 : 0));
}
void InputSystem::pushGamepadAxis(DeviceId device, GamepadAxis axis, float value) noexcept {
    impl_->enqueue(makeEvent(RawEventType::GamepadAxis, device, static_cast<std::uint16_t>(axis), 0, value));
}
void InputSystem::pushGamepadSensor(DeviceId device, GamepadSensor sensor, cyskalyr::Vec3 value) noexcept {
    impl_->enqueue(makeEvent(RawEventType::GamepadSensor, device, static_cast<std::uint16_t>(sensor), 0, value.x,
                             value.y, value.z));
}
void InputSystem::pushGamepadTouchpad(DeviceId device, std::uint8_t finger, bool down, float x, float y,
                                      float pressure) noexcept {
    impl_->enqueue(makeEvent(RawEventType::GamepadTouchpad, device, finger, down ? 1 : 0, x, y, pressure));
}
void InputSystem::pushJoystickAxis(DeviceId device, std::uint8_t axis, float value) noexcept {
    impl_->enqueue(makeEvent(RawEventType::JoystickAxis, device, axis, 0, value));
}
void InputSystem::pushJoystickButton(DeviceId device, std::uint8_t button, bool down) noexcept {
    impl_->enqueue(makeEvent(RawEventType::JoystickButton, device, button, down ? 1 : 0));
}
void InputSystem::pushJoystickHat(DeviceId device, std::uint8_t hat, std::uint8_t mask) noexcept {
    impl_->enqueue(makeEvent(RawEventType::JoystickHat, device, hat, mask));
}
void InputSystem::pushTouch(TouchPhase phase, std::uint32_t fingerId, float x, float y, float pressure,
                            DeviceId device) noexcept {
    impl_->enqueue(makeEvent(RawEventType::Touch, device, 0, static_cast<std::uint8_t>(phase), x, y, pressure, fingerId));
}

void InputSystem::releaseAll() noexcept {
    // Queued: what is still waiting in the queue (a click in the same frame) is released too.
    impl_->enqueue(makeEvent(kReleaseAllMarker, kInvalidDevice, 0, 0));
}

void InputSystem::update(float dt) noexcept {
    CYPYLOR_SCOPE("CyPylor::InputSystem::update");
    Impl& m = *impl_;
    m.devices.beginFrame();
    m.gestures.beginFrame(dt);

    {
        CYPYLOR_SCOPE("CyPylor::InputSystem::PollBackends");
        for (IDeviceBackend* b : m.backends) {
            if (b) {
                b->poll(*this);
            }
        }
        m.pollXr();
    }

    if (m.captureStatus == CaptureStatus::Listening) {
        m.captureTimer += dt;
        if (m.captureOptions.timeoutSeconds > 0.0f && m.captureTimer >= m.captureOptions.timeoutSeconds) {
            m.captureStatus = CaptureStatus::TimedOut;
            m.captureEndTick = m.tick;
            CYPYLOR_LOG(Warning, "CyPylor::Capture", "Input capture timed out");
        }
    }

    std::uint32_t processed = 0;
    {
        CYPYLOR_SCOPE("CyPylor::InputSystem::ProcessEvents");
        while (m.queueCount > 0) {
            const RawInputEvent e = m.queue[m.queueHead];
            m.queueHead = (m.queueHead + 1) % m.queue.size();
            --m.queueCount;
            processed += m.processEvent(e);
        }
        m.gestures.endFrame();
    }

    {
        CYPYLOR_SCOPE("CyPylor::InputSystem::PrepareMappings");
        bool rebuilt = false;
        for (auto& p : m.players) {
            if (m.isStale(p)) {
                m.rebuild(p);
                rebuilt = true;
            }
        }
        if (rebuilt) {
            m.refreshStats();
        }
        m.buildPlayerDeviceLists();
    }

    {
        CYPYLOR_SCOPE("CyPylor::InputSystem::EvaluateActions");
        for (PlayerIndex i = 0; i < kMaxPlayers; ++i) {
            PlayerData& p = m.players[i];
            if (!p.contexts.empty() || p.needsSettle) {
                m.evaluatePlayer(i, dt);
            }
        }
    }

    // A captured / cancel source stays muted until it is released.
    if (m.mutedSource.valid() && m.captureEndTick != m.tick) {
        bool held = false;
        for (PlayerIndex i = 0; i < kMaxPlayers && !held; ++i) {
            held = m.read(m.players[i], m.mutedSource).asBool();
        }
        if (!held) {
            m.mutedSource = InputSource{};
        }
    }

    m.stats.lastFrameEvents = processed;
    if (m.recorder) {
        CYPYLOR_SCOPE("CyPylor::InputSystem::RecordTick");
        m.recorder->onTickEnd(m.tick, dt, stateHash());
    }
    CYPYLOR_COUNTER_SET(kTraceEvents, processed);
    CYPYLOR_COUNTER_SET(kTraceDropped, m.stats.droppedEvents);
    CYPYLOR_COUNTER_SET(kTraceBindings, m.stats.activeBindings);
    CYPYLOR_COUNTER_SET(kTraceRebuilds, m.stats.rebuilds);
    CYPYLOR_VALUE_SET(kTraceTick, m.tick);
    CYPYLOR_VALUE_SET(kTraceDelta, dt);
    ++m.tick;
}

std::uint64_t InputSystem::tickIndex() const noexcept { return impl_->tick; }

const ActionState& InputSystem::actionState(ActionId action, PlayerIndex player) const noexcept {
    if (!isValidPlayer(player)) {
        return kEmptyActionState;
    }
    const std::uint16_t slot = impl_->findSlot(action);
    if (slot == kInvalidSlot) {
        return kEmptyActionState;
    }
    return impl_->players[player].actions[slot].state;
}

InputValue InputSystem::actionValue(ActionId action, PlayerIndex player) const noexcept {
    return actionState(action, player).value;
}
ActionPhase InputSystem::actionPhase(ActionId action, PlayerIndex player) const noexcept {
    return actionState(action, player).phase;
}
bool InputSystem::isTriggered(ActionId action, PlayerIndex player) const noexcept {
    return actionState(action, player).triggered();
}
bool InputSystem::wasStarted(ActionId action, PlayerIndex player) const noexcept {
    return actionState(action, player).started();
}
bool InputSystem::wasCompleted(ActionId action, PlayerIndex player) const noexcept {
    return actionState(action, player).completed();
}
bool InputSystem::wasCanceled(ActionId action, PlayerIndex player) const noexcept {
    return actionState(action, player).canceled();
}

std::span<const GestureEvent> InputSystem::gestures() const noexcept { return impl_->gestures.events(); }

const XrControllerState& InputSystem::xrState(XrHand hand) const noexcept {
    const auto h = static_cast<std::size_t>(hand);
    return h < kXrHandCount ? impl_->xrState[h] : kEmptyXrState;
}

InputValue InputSystem::readSource(PlayerIndex player, InputSource source) const noexcept {
    if (!isValidPlayer(player)) {
        return InputValue::zero(naturalValueType(source));
    }
    Impl& m = *impl_;
    m.buildPlayerDeviceLists();
    return m.read(m.players[player], source);
}

std::size_t InputSystem::findBindings(PlayerIndex player, ActionId action,
                                      std::span<InputSource> out) const noexcept {
    if (!isValidPlayer(player)) {
        return 0;
    }
    Impl& m = *impl_;
    PlayerData& p = m.players[player];
    if (m.isStale(p)) {
        m.rebuild(p);
        m.refreshStats();
    }
    const std::uint16_t slot = m.findSlot(action);
    if (slot == kInvalidSlot || slot >= p.rangeBegin.size()) {
        return 0;
    }
    std::size_t found = 0;
    for (std::uint32_t i = p.rangeBegin[slot]; i < p.rangeEnd[slot]; ++i) {
        const BindingInstance& inst = p.bindings[i];
        if (inst.blocked) {
            continue;
        }
        if (found < out.size()) {
            out[found] = inst.context->bindings()[inst.index].source;
        }
        ++found;
    }
    return found;
}

DeviceId InputSystem::hapticDevice(PlayerIndex player) const noexcept {
    IDeviceBackend* backend = nullptr;
    DeviceId device{};
    return impl_->routeHaptic(player, backend, device).isOk() ? device : kInvalidDevice;
}

Status InputSystem::playRumble(PlayerIndex player, const RumbleRequest& request) noexcept {
    IDeviceBackend* backend = nullptr;
    DeviceId device{};
    const Status s = impl_->routeHaptic(player, backend, device);
    return s.isOk() ? backend->setRumble(device, request) : s;
}

Status InputSystem::playTriggerRumble(PlayerIndex player, const TriggerRumbleRequest& request) noexcept {
    IDeviceBackend* backend = nullptr;
    DeviceId device{};
    const Status s = impl_->routeHaptic(player, backend, device);
    return s.isOk() ? backend->setTriggerRumble(device, request) : s;
}

void InputSystem::stopRumble() noexcept {
    for (const DeviceSlot& s : impl_->devices.slots()) {
        IDeviceBackend* backend = s.used && s.connected ? impl_->backendOf(s.info.id) : nullptr;
        if (backend) {
            (void)backend->setRumble(s.info.id, RumbleRequest{}); // Unsupported: nothing to stop
            (void)backend->setTriggerRumble(s.info.id, TriggerRumbleRequest{});
        }
    }
}

Status InputSystem::setLightColor(PlayerIndex player, LedColor color) noexcept {
    IDeviceBackend* backend = nullptr;
    DeviceId device{};
    const Status s = impl_->routeHaptic(player, backend, device);
    return s.isOk() ? backend->setLed(device, color) : s;
}

Status InputSystem::setAdaptiveTriggers(PlayerIndex player, const AdaptiveTriggerEffect& left,
                                        const AdaptiveTriggerEffect& right) noexcept {
    IDeviceBackend* backend = nullptr;
    DeviceId device{};
    const Status s = impl_->routeHaptic(player, backend, device);
    return s.isOk() ? backend->setAdaptiveTriggers(device, left, right) : s;
}

Status InputSystem::setMotionSensorsEnabled(PlayerIndex player, bool enabled) noexcept {
    IDeviceBackend* backend = nullptr;
    DeviceId device{};
    const Status s = impl_->routeHaptic(player, backend, device);
    return s.isOk() ? backend->setSensorsEnabled(device, enabled) : s;
}

Status InputSystem::playXrHaptic(XrHand hand, const XrHapticRequest& request) noexcept {
    if (!impl_->xr) {
        return Status{StatusCode::NotInitialized, "no XR source attached"};
    }
    return impl_->xr->applyHaptic(hand, request);
}

Status InputSystem::beginCapture(const CaptureOptions& options) noexcept {
    CYPYLOR_SCOPE("CyPylor::InputSystem::beginCapture");
    Impl& m = *impl_;
    m.captureOptions = options;
    m.captureStatus = CaptureStatus::Listening;
    m.captured = InputSource{};
    m.capturedDevice = kInvalidDevice;
    m.captureTimer = 0.0f;
    m.captureEndTick = ~0ull;
    return Status::ok();
}

void InputSystem::cancelCapture() noexcept {
    if (impl_->captureStatus == CaptureStatus::Listening) {
        impl_->captureStatus = CaptureStatus::Canceled;
        impl_->captureEndTick = impl_->tick;
    }
}

void InputSystem::resetCapture() noexcept {
    impl_->captureStatus = CaptureStatus::Idle;
    impl_->captured = InputSource{};
    impl_->capturedDevice = kInvalidDevice;
}

CaptureStatus InputSystem::captureStatus() const noexcept { return impl_->captureStatus; }
InputSource InputSystem::capturedSource() const noexcept { return impl_->captured; }
DeviceId InputSystem::capturedDevice() const noexcept { return impl_->capturedDevice; }

void InputSystem::setRecorder(InputRecorder* recorder) noexcept { impl_->recorder = recorder; }

std::uint64_t InputSystem::stateHash() const noexcept {
    const Impl& m = *impl_;
    std::uint64_t h = kFnv1a64Offset;
    for (PlayerIndex i = 0; i < kMaxPlayers; ++i) {
        for (const ActionRuntime& rt : m.players[i].actions) {
            const ActionState& s = rt.state;
            const std::uint32_t words[5] = {
                std::bit_cast<std::uint32_t>(s.value.x), std::bit_cast<std::uint32_t>(s.value.y),
                std::bit_cast<std::uint32_t>(s.value.z),
                static_cast<std::uint32_t>(s.triggerState) | (static_cast<std::uint32_t>(s.events) << 8) |
                    (static_cast<std::uint32_t>(s.phase) << 16),
                s.triggerCount};
            h = fnv1a64Bytes(words, sizeof(words), h);
        }
    }
    return h;
}

const InputSystem::Stats& InputSystem::stats() const noexcept { return impl_->stats; }

} // namespace cypylor
