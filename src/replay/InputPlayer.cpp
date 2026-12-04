// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "core/Insight.h"
#include "cypylor/replay/InputPlayer.h"
#include "cypylor/engine/InputSystem.h"

namespace cypylor {

bool InputPlayer::step(InputSystem& system) noexcept {
    CYPYLOR_SCOPE("CyPylor::InputPlayer::step");
    if (finished()) {
        return false;
    }
    const InputRecording::Tick& tick = recording_->ticks[cursor_];
    for (const RawInputEvent& e : recording_->eventsOf(tick)) {
        system.pushRaw(e);
    }
    system.update(tick.dt);
    if (divergentTick_ < 0 && system.stateHash() != tick.stateHash) {
        divergentTick_ = static_cast<std::int64_t>(cursor_);
        CYPYLOR_LOG(Error, "CyPylor::Replay", "Action-state hash differs from the recording");
    }
    ++cursor_;
    return true;
}

Status InputPlayer::playAll(InputSystem& system) noexcept {
    CYPYLOR_SCOPE("CyPylor::InputPlayer::playAll");
    while (step(system)) {
        if (divergentTick_ >= 0) {
            return Status{StatusCode::ChecksumMismatch, "replay diverged from the recording"};
        }
    }
    return Status::ok();
}

} // namespace cypylor
