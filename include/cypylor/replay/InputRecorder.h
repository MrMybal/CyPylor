// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/core/Status.h"
#include "cypylor/devices/DeviceBackend.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace cypylor {

/// A recorded session: per fixed-step tick, the raw events consumed by InputSystem::update(),
/// the `dt` used and the resulting action-state hash (used to verify bit-exact replays).
struct InputRecording {
    struct Tick {
        std::uint64_t tickIndex = 0;
        float dt = 0.0f;
        std::uint32_t firstEvent = 0;
        std::uint32_t eventCount = 0;
        std::uint64_t stateHash = 0;
    };

    std::vector<Tick> ticks;
    std::vector<RawInputEvent> events;

    void clear() noexcept {
        ticks.clear();
        events.clear();
    }
    [[nodiscard]] std::span<const RawInputEvent> eventsOf(const Tick& tick) const noexcept {
        return {events.data() + tick.firstEvent, tick.eventCount};
    }

    /// Binary format "CYPR": u16 version, u32 tickCount, u32 eventCount, ticks, events, crc32.
    Status save(std::vector<std::uint8_t>& out) const;
    Status load(std::span<const std::uint8_t> data);
};

/// Captures what an InputSystem consumes. Attach with InputSystem::setRecorder().
/// Storage is reserved by start(): recording never allocates inside update() unless
/// `allowGrowth` is true (then capacity overflow grows the buffers instead of truncating).
class InputRecorder {
public:
    void start(std::size_t reserveTicks = 60 * 60, std::size_t reserveEvents = 60 * 60 * 8,
               bool allowGrowth = false);
    void stop() noexcept { recording_ = false; }
    [[nodiscard]] bool isRecording() const noexcept { return recording_; }
    [[nodiscard]] bool overflowed() const noexcept { return overflowed_; }

    [[nodiscard]] const InputRecording& recording() const noexcept { return data_; }
    InputRecording takeRecording() noexcept;

    // --- called by InputSystem -------------------------------------------------------------
    void onEvent(const RawInputEvent& event) noexcept;
    void onTickEnd(std::uint64_t tickIndex, float dt, std::uint64_t stateHash) noexcept;

private:
    InputRecording data_;
    std::uint32_t pendingFirst_ = 0;
    bool recording_ = false;
    bool overflowed_ = false;
    bool allowGrowth_ = false;
};

} // namespace cypylor
