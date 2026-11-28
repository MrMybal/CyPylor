// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/core/Status.h"
#include "cypylor/replay/InputRecorder.h"

#include <cstddef>
#include <cstdint>

namespace cypylor {

class InputSystem;

/// Replays an InputRecording into an InputSystem configured like the recorded one (same
/// actions and contexts, no live backend attached). Every tick re-injects the recorded raw
/// events, calls update() with the recorded dt and compares the action-state hash.
/// Couple it with Cyphys by calling step() from the same fixed-step loop as the physics.
class InputPlayer {
public:
    explicit InputPlayer(const InputRecording& recording) noexcept : recording_(&recording) {}

    /// Plays one tick. Returns false when the recording is finished.
    bool step(InputSystem& system) noexcept;
    /// Plays every remaining tick. Returns ChecksumMismatch on the first divergence.
    Status playAll(InputSystem& system) noexcept;

    void rewind() noexcept {
        cursor_ = 0;
        divergentTick_ = -1;
    }
    [[nodiscard]] bool finished() const noexcept { return cursor_ >= recording_->ticks.size(); }
    [[nodiscard]] std::size_t cursor() const noexcept { return cursor_; }
    /// Index (in the recording) of the first tick whose hash differed, or -1.
    [[nodiscard]] std::int64_t firstDivergentTick() const noexcept { return divergentTick_; }
    [[nodiscard]] bool verified() const noexcept { return divergentTick_ < 0; }

private:
    const InputRecording* recording_;
    std::size_t cursor_ = 0;
    std::int64_t divergentTick_ = -1;
};

} // namespace cypylor
