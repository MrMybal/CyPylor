// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/actions/InputSource.h"
#include "cypylor/core/Hash.h"
#include "cypylor/core/Types.h"
#include "cypylor/devices/DeviceBackend.h"

#include <array>
#include <cstdint>

namespace cypylor {

class InputSystem;

/// Glyph family shown in UI prompts.
enum class PromptFamily : std::uint8_t {
    KeyboardMouse = 0,
    Xbox,
    PlayStation,
    Nintendo,
    Steam,
    GenericGamepad,
    Hotas,
    Touch,
    Xr,
};

/// Keyboard layout used to label positional (HID) keys.
enum class KeyboardLayout : std::uint8_t { Qwerty = 0, Azerty, Qwertz };

struct InputPrompt {
    bool valid = false;
    PromptFamily family = PromptFamily::KeyboardMouse;
    InputSource source{};
    std::array<char, 32> label{};  ///< "Space", "A", "Cross", "ZR", "Button 12"
    std::array<char, 48> iconId{}; ///< "kbm_key_space", "xbox_a", "ps_cross", "switch_zr"
};

/// Resolves "which glyph do I show for action X?" from the player's last active device.
class PromptResolver {
public:
    explicit PromptResolver(const InputSystem& system) noexcept : system_(&system) {}

    void setKeyboardLayout(KeyboardLayout layout) noexcept { layout_ = layout; }
    [[nodiscard]] KeyboardLayout keyboardLayout() const noexcept { return layout_; }

    /// Family of the player's most recently used device (KeyboardMouse if none).
    [[nodiscard]] PromptFamily activeFamily(PlayerIndex player) const noexcept;
    /// Prompt for the first binding of `action` usable with the player's active family.
    [[nodiscard]] InputPrompt resolve(PlayerIndex player, ActionId action) const noexcept;
    /// Prompt for a binding usable with an explicit family.
    [[nodiscard]] InputPrompt resolve(PlayerIndex player, ActionId action, PromptFamily family) const noexcept;
    /// Label and icon of a source for a given family.
    [[nodiscard]] InputPrompt describe(InputSource source, PromptFamily family) const noexcept;

    static PromptFamily familyFor(const DeviceInfo& info) noexcept;
    static bool familyAccepts(PromptFamily family, InputSource source) noexcept;

private:
    const InputSystem* system_;
    KeyboardLayout layout_ = KeyboardLayout::Qwerty;
};

const char* promptFamilyName(PromptFamily family) noexcept;

} // namespace cypylor
