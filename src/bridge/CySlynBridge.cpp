// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "cypylor/bridge/CySlynBridge.h"
#include "cypylor/engine/InputSystem.h"

namespace cypylor::bridge {

CySlynBridge::CySlynBridge(InputSystem& system, const CySlynBridgeConfig& config) noexcept
    : system_(&system), config_(config) {}

void CySlynBridge::onKey(std::uint16_t hidScancode, bool down, bool repeat) noexcept {
    if (!focused_ && config_.ignoreInputWhileUnfocused) {
        ++stats_.ignoredUnfocused;
        return;
    }
    if (repeat && config_.ignoreKeyRepeat) {
        ++stats_.ignoredRepeats;
        return;
    }
    if (hidScancode == 0 || hidScancode >= kKeyCodeCount) {
        return;
    }
    system_->pushKey(static_cast<KeyCode>(hidScancode), down, config_.keyboard); // HID == KeyCode
    ++stats_.forwarded;
}

void CySlynBridge::onMouseMotion(float x, float y, float dx, float dy) noexcept {
    if (!focused_ && config_.ignoreInputWhileUnfocused) {
        ++stats_.ignoredUnfocused;
        return;
    }
    if (config_.forwardMousePosition) {
        system_->pushMousePosition(x, y, config_.mouse);
    }
    if (dx != 0.0f || dy != 0.0f) {
        system_->pushMouseMotion(dx, dy, config_.mouse);
    }
    ++stats_.forwarded;
}

void CySlynBridge::onMouseButton(std::uint8_t button, bool down) noexcept {
    if (!focused_ && config_.ignoreInputWhileUnfocused) {
        ++stats_.ignoredUnfocused;
        return;
    }
    if (button == 0 || button > kMaxMouseButtons) {
        return;
    }
    system_->pushMouseButton(static_cast<MouseButton>(button), down, config_.mouse);
    ++stats_.forwarded;
}

void CySlynBridge::onMouseWheel(float x, float y) noexcept {
    if (!focused_ && config_.ignoreInputWhileUnfocused) {
        ++stats_.ignoredUnfocused;
        return;
    }
    system_->pushMouseWheel(x, y, config_.mouse);
    ++stats_.forwarded;
}

std::uint32_t CySlynBridge::touchSlot(std::uint64_t fingerId, bool create) noexcept {
    for (std::uint32_t i = 0; i < kMaxTouches; ++i) {
        if (fingerUsed_[i] && fingerIds_[i] == fingerId) {
            return i;
        }
    }
    if (!create) {
        return kMaxTouches;
    }
    for (std::uint32_t i = 0; i < kMaxTouches; ++i) {
        if (!fingerUsed_[i]) {
            fingerUsed_[i] = true;
            fingerIds_[i] = fingerId;
            return i;
        }
    }
    return kMaxTouches;
}

void CySlynBridge::releaseFinger(std::uint64_t fingerId) noexcept {
    const std::uint32_t slot = touchSlot(fingerId, false);
    if (slot < kMaxTouches) {
        fingerUsed_[slot] = false;
    }
}

void CySlynBridge::onTouch(TouchPhase phase, std::uint64_t fingerId, float x, float y, float pressure) noexcept {
    if (!config_.forwardTouch) {
        return;
    }
    if (!focused_ && config_.ignoreInputWhileUnfocused) {
        ++stats_.ignoredUnfocused;
        return;
    }
    // 64-bit OS finger ids are compacted to small, stable 32-bit ids (recorded in replays).
    const std::uint32_t slot = touchSlot(fingerId, phase == TouchPhase::Down);
    if (slot >= kMaxTouches) {
        return;
    }
    system_->pushTouch(phase, slot + 1u, x, y, pressure, config_.touch);
    if (phase == TouchPhase::Up || phase == TouchPhase::Cancel) {
        releaseFinger(fingerId);
    }
    ++stats_.forwarded;
}

void CySlynBridge::onFocusChanged(bool focused) noexcept {
    if (focused_ == focused) {
        return;
    }
    focused_ = focused;
    if (!focused && config_.stopRumbleOnFocusLoss) {
        system_->stopRumble(); // a host that stops updating in background never ends it otherwise
    }
    if (!focused && config_.releaseOnFocusLoss) {
        system_->releaseAll(); // no stuck keys after Alt+Tab
        fingerUsed_ = {};
        ++stats_.focusReleases;
    }
}

void CySlynBridge::dispatch(const WindowInputEvent& e) noexcept {
    switch (e.type) {
    case WindowInputType::Key:
        onKey(e.scancode, e.down, e.repeat);
        break;
    case WindowInputType::MouseMotion:
        onMouseMotion(e.x, e.y, e.dx, e.dy);
        break;
    case WindowInputType::MouseButton:
        onMouseButton(e.mouseButton, e.down);
        break;
    case WindowInputType::MouseWheel:
        onMouseWheel(e.dx, e.dy);
        break;
    case WindowInputType::Touch:
        onTouch(e.touchPhase, e.fingerId, e.x, e.y, e.pressure);
        break;
    case WindowInputType::FocusGained:
        onFocusChanged(true);
        break;
    case WindowInputType::FocusLost:
        onFocusChanged(false);
        break;
    }
}

std::size_t CySlynBridge::dispatch(std::span<const WindowInputEvent> events) noexcept {
    for (const WindowInputEvent& e : events) {
        dispatch(e);
    }
    return events.size();
}

} // namespace cypylor::bridge
