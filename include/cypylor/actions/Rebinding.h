// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/actions/InputSource.h"
#include "cypylor/actions/MappingContext.h"
#include "cypylor/core/Hash.h"
#include "cypylor/core/Status.h"
#include "cypylor/core/Types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace cypylor {

// ---------------------------------------------------------------------------
// Live capture ("press a key...") - driven by InputSystem::beginCapture()
// ---------------------------------------------------------------------------
enum class CaptureStatus : std::uint8_t { Idle = 0, Listening, Captured, Canceled, TimedOut };

struct CaptureOptions {
    std::uint32_t allowedKinds = kAllDeviceKinds; ///< bitmask of deviceKindBit(DeviceKind)
    PlayerIndex player = kInvalidPlayer;          ///< kInvalidPlayer = any player
    float axisThreshold = 0.5f;                   ///< half-axis captured beyond this
    float timeoutSeconds = 10.0f;                 ///< 0 = no timeout
    bool captureHalfAxes = true;                  ///< axis -> AxisHalf::Positive / Negative
    bool allowMouseMotion = false;
    bool allowGestures = false;
    bool blockActionsWhileListening = true;       ///< actions read zero while listening
    std::array<InputSource, 2> cancelSources{InputSource::key(KeyCode::Escape),
                                             InputSource::gamepadButton(GamepadButton::Start)};
};

// ---------------------------------------------------------------------------
// Conflicts and profiles
// ---------------------------------------------------------------------------
enum class ConflictPolicy : std::uint8_t {
    Reject = 0,     ///< fail with StatusCode::Conflict
    Swap,           ///< conflicting binding receives the old source of the rebound binding
    UnbindOther,    ///< conflicting binding receives an empty source
    Allow,          ///< keep both
};

struct BindingConflict {
    ContextId context{};
    ActionId action{};
    std::uint32_t bindingIndex = 0;
    std::uint8_t slot = 0;
};

struct BindingOverride {
    ContextId context{};
    ActionId action{};
    std::uint8_t slot = 0;
    InputSource source{};
    friend bool operator==(const BindingOverride&, const BindingOverride&) noexcept = default;
};

/// User key-binding profile: a list of overrides applied on top of the default contexts.
class BindingProfile {
public:
    explicit BindingProfile(std::string_view name = "Default");

    void setName(std::string_view name) noexcept;
    [[nodiscard]] const char* name() const noexcept { return name_.data(); }

    /// Inserts or replaces the override of (context, action, slot).
    void set(const BindingOverride& entry);
    [[nodiscard]] const BindingOverride* find(ContextId context, ActionId action, std::uint8_t slot) const noexcept;
    bool remove(ContextId context, ActionId action, std::uint8_t slot) noexcept;
    void clear() noexcept { overrides_.clear(); }

    [[nodiscard]] std::span<const BindingOverride> overrides() const noexcept { return overrides_; }
    [[nodiscard]] std::size_t size() const noexcept { return overrides_.size(); }

    /// Applies matching overrides to `context`. Returns how many bindings changed. Bindings marked
    /// `.rebindable(false)` keep their source.
    std::size_t applyTo(MappingContext& context) const noexcept;

    friend bool operator==(const BindingProfile& a, const BindingProfile& b) noexcept;

private:
    std::array<char, 32> name_{};
    std::vector<BindingOverride> overrides_;
};

class Rebinder {
public:
    /// Lists bindings of `contexts` reading `source` (ignoring (ignoreAction, ignoreSlot)).
    /// Returns the total number found; at most out.size() are written.
    static std::size_t findConflicts(std::span<const MappingContext* const> contexts,
                                     InputSource source, ActionId ignoreAction,
                                     std::uint8_t ignoreSlot,
                                     std::span<BindingConflict> out) noexcept;

    /// Rebinds (action, slot) of `target` to `source`, resolving conflicts against `scope`
    /// (which may include `target`). Records the change(s) in `profile` when provided. All or
    /// nothing: on error neither the contexts nor the profile change. `firstConflict` receives
    /// the first conflict, or the locked binding when one refuses to be displaced.
    static Status rebind(MappingContext& target, ActionId action, std::uint8_t slot,
                         InputSource source, ConflictPolicy policy,
                         std::span<MappingContext* const> scope, BindingProfile* profile = nullptr,
                         BindingConflict* firstConflict = nullptr);
};

// ---------------------------------------------------------------------------
// Codecs (autonomous: no CyKive dependency; IBindingCodec is the bridge point)
// ---------------------------------------------------------------------------
class IBindingCodec {
public:
    virtual ~IBindingCodec() = default;
    [[nodiscard]] virtual const char* name() const noexcept = 0;
    virtual Status encode(const BindingProfile& profile, std::vector<std::uint8_t>& out) const = 0;
    virtual Status decode(std::span<const std::uint8_t> data, BindingProfile& out) const = 0;
};

/// Human-readable, diff-friendly format:
///   cypylor-bindings 1
///   profile <name>
///   bind <context-hex> <action-hex> <slot> <source>
/// `decode` ignores a line it cannot read and keeps the others: the status is then Ok with a
/// message. A file without a header or without any readable binding is a ParseError, and `out`
/// is left alone.
class TextBindingCodec final : public IBindingCodec {
public:
    [[nodiscard]] const char* name() const noexcept override { return "text"; }
    Status encode(const BindingProfile& profile, std::vector<std::uint8_t>& out) const override;
    Status decode(std::span<const std::uint8_t> data, BindingProfile& out) const override;
};

/// Compact little-endian binary: "CYPB" u16 version u16 nameLen name u32 count
/// { u64 context u64 action u8 slot u8 kind u8 component u16 code } u32 crc32.
class BinaryBindingCodec final : public IBindingCodec {
public:
    [[nodiscard]] const char* name() const noexcept override { return "binary"; }
    Status encode(const BindingProfile& profile, std::vector<std::uint8_t>& out) const override;
    Status decode(std::span<const std::uint8_t> data, BindingProfile& out) const override;
};

} // namespace cypylor
