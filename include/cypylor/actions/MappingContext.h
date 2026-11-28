// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/actions/InputSource.h"
#include "cypylor/actions/Modifiers.h"
#include "cypylor/actions/Triggers.h"
#include "cypylor/core/Hash.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace cypylor {

inline constexpr std::uint8_t kMaxBindingModifiers = 4;
inline constexpr std::uint8_t kMaxBindingTriggers = 4;

/// One "source -> action" mapping with its own modifiers and triggers.
struct InputBinding {
    InputSource source{};
    ActionId action{};
    std::uint8_t slot = 0; ///< index among bindings of `action` in this context (rebinding key)
    bool rebindable = true;
    std::uint8_t modifierCount = 0;
    std::uint8_t triggerCount = 0;
    std::array<Modifier, kMaxBindingModifiers> modifiers{};
    std::array<Trigger, kMaxBindingTriggers> triggers{};
};

class MappingContext;

/// Fluent builder returned by MappingContext::map(); stays valid while the context lives.
class BindingBuilder {
public:
    BindingBuilder(MappingContext& context, std::size_t index) noexcept
        : context_(&context), index_(index) {}

    BindingBuilder& modifier(const Modifier& m) noexcept;
    BindingBuilder& trigger(const Trigger& t) noexcept;
    BindingBuilder& rebindable(bool value) noexcept;
    [[nodiscard]] std::size_t index() const noexcept { return index_; }

private:
    MappingContext* context_;
    std::size_t index_;
};

/// A named set of bindings. Contexts are stacked per player with a priority
/// (InputSystem::addMappingContext). Edit freely at setup time; every edit bumps `revision()`
/// and the InputSystem rebuilds its flattened, allocation-free view on the next update.
class MappingContext {
public:
    explicit MappingContext(std::string_view name, std::size_t reserveBindings = 32);

    [[nodiscard]] ContextId id() const noexcept { return id_; }
    [[nodiscard]] const char* name() const noexcept { return name_.data(); }
    [[nodiscard]] std::uint32_t revision() const noexcept { return revision_; }

    BindingBuilder map(ActionId action, InputSource source);
    /// Removes every binding of `action`. Returns the number removed.
    std::size_t unmap(ActionId action) noexcept;
    void clear() noexcept;

    [[nodiscard]] std::span<const InputBinding> bindings() const noexcept { return bindings_; }
    [[nodiscard]] std::size_t size() const noexcept { return bindings_.size(); }
    [[nodiscard]] InputBinding* binding(std::size_t index) noexcept;
    [[nodiscard]] const InputBinding* binding(std::size_t index) const noexcept;
    /// Index of binding (action, slot) or -1.
    [[nodiscard]] int findBinding(ActionId action, std::uint8_t slot) const noexcept;
    /// Changes the source of a binding (rebinding).
    bool setSource(std::size_t index, InputSource source) noexcept;

private:
    friend class BindingBuilder;
    void touch() noexcept { ++revision_; }

    ContextId id_{};
    std::array<char, 32> name_{};
    std::vector<InputBinding> bindings_;
    std::uint32_t revision_ = 1;
};

} // namespace cypylor
