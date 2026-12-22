// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "cypylor/devices/DeviceManager.h"

namespace cypylor {

DeviceManager::DeviceManager(std::uint16_t capacity) : slots_(capacity == 0 ? 1 : capacity) {}

DeviceSlot* DeviceManager::acquire(const DeviceInfo& info) noexcept {
    if (!info.id.valid()) {
        return nullptr;
    }
    if (DeviceSlot* existing = find(info.id)) {
        existing->info = info;
        return existing;
    }
    for (auto& slot : slots_) {
        if (!slot.used) {
            slot = DeviceSlot{};
            slot.used = true;
            slot.info = info;
            return &slot;
        }
    }
    return nullptr;
}

void DeviceManager::markConnected(DeviceSlot& slot) noexcept {
    if (!slot.connected) {
        slot.connected = true;
        if (slot.player == kInvalidPlayer) {
            slot.player = chooseAutoPlayer(slot.info);
        }
    }
}

void DeviceManager::release(DeviceId id) noexcept {
    if (DeviceSlot* slot = find(id)) {
        *slot = DeviceSlot{};
    }
}

DeviceSlot* DeviceManager::find(DeviceId id) noexcept {
    if (!id.valid()) {
        return nullptr;
    }
    for (auto& slot : slots_) {
        if (slot.used && slot.info.id == id) {
            return &slot;
        }
    }
    return nullptr;
}

const DeviceSlot* DeviceManager::find(DeviceId id) const noexcept {
    return const_cast<DeviceManager*>(this)->find(id);
}

void DeviceManager::assign(DeviceId id, PlayerIndex player) noexcept {
    if (DeviceSlot* slot = find(id)) {
        slot->player = isValidPlayer(player) ? player : kInvalidPlayer;
    }
}

PlayerIndex DeviceManager::playerOf(DeviceId id) const noexcept {
    const DeviceSlot* slot = find(id);
    return slot ? slot->player : kInvalidPlayer;
}

PlayerIndex DeviceManager::chooseAutoPlayer(const DeviceInfo& info) const noexcept {
    if (deviceBackendSlot(info.id) == 0) {
        return 0; // built-in injection devices always belong to player 0
    }
    switch (policy_) {
    case AutoAssignPolicy::SharedPlayer0:
        return 0;
    case AutoAssignPolicy::Manual:
        return kInvalidPlayer;
    case AutoAssignPolicy::GamepadPerPlayer:
        break;
    }
    if (info.kind != DeviceKind::Gamepad) {
        return 0;
    }
    for (PlayerIndex p = 0; p < kMaxPlayers; ++p) {
        bool hasGamepad = false;
        for (const auto& slot : slots_) {
            if (slot.used && slot.connected && slot.player == p &&
                slot.info.kind == DeviceKind::Gamepad && !(slot.info.id == info.id)) {
                hasGamepad = true;
                break;
            }
        }
        if (!hasGamepad) {
            return p;
        }
    }
    return kInvalidPlayer;
}

void DeviceManager::markActive(DeviceSlot& slot, std::uint64_t tick) noexcept {
    slot.lastActiveTick = tick;
    slot.activitySequence = ++activityCounter_;
}

DeviceId DeviceManager::lastActiveDevice(PlayerIndex player) const noexcept {
    const DeviceSlot* best = nullptr;
    for (const auto& slot : slots_) {
        if (slot.used && slot.connected && slot.player == player && slot.activitySequence > 0 &&
            (!best || slot.activitySequence > best->activitySequence)) {
            best = &slot;
        }
    }
    return best ? best->info.id : kInvalidDevice;
}

DeviceId DeviceManager::lastActiveDevice(PlayerIndex player, DeviceKind kind) const noexcept {
    const DeviceSlot* best = nullptr;
    for (const auto& slot : slots_) {
        if (slot.used && slot.connected && slot.player == player && slot.info.kind == kind &&
            (!best || slot.activitySequence > best->activitySequence)) {
            best = &slot;
        }
    }
    return best ? best->info.id : kInvalidDevice;
}

void DeviceManager::beginFrame() noexcept {
    for (auto& slot : slots_) {
        if (!slot.used) {
            continue;
        }
        slot.keyboard.pressedEdges = {};
        slot.keyboard.repressedEdges = {};
        slot.mouse.pressedEdges = 0;
        slot.mouse.repressedEdges = 0;
        slot.mouse.deltaX = 0.0f;
        slot.mouse.deltaY = 0.0f;
        slot.mouse.wheelX = 0.0f;
        slot.mouse.wheelY = 0.0f;
        slot.gamepad.pressedEdges = 0;
        slot.gamepad.repressedEdges = 0;
        slot.joystick.pressedEdges = {};
        slot.joystick.repressedEdges = {};
        slot.joystick.hatEdges = {};
        slot.joystick.hatRepressedEdges = {};
    }
}

std::uint32_t DeviceManager::connectedCount() const noexcept {
    std::uint32_t n = 0;
    for (const auto& slot : slots_) {
        n += (slot.used && slot.connected) ? 1u : 0u;
    }
    return n;
}

std::uint32_t DeviceManager::connectedCount(DeviceKind kind) const noexcept {
    std::uint32_t n = 0;
    for (const auto& slot : slots_) {
        n += (slot.used && slot.connected && slot.info.kind == kind) ? 1u : 0u;
    }
    return n;
}

} // namespace cypylor
