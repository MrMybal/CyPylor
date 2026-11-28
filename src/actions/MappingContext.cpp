// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "cypylor/actions/MappingContext.h"

namespace cypylor {

BindingBuilder& BindingBuilder::modifier(const Modifier& m) noexcept {
    InputBinding* b = context_->binding(index_);
    if (b && b->modifierCount < kMaxBindingModifiers) {
        b->modifiers[b->modifierCount++] = m;
        context_->touch();
    }
    return *this;
}

BindingBuilder& BindingBuilder::trigger(const Trigger& t) noexcept {
    InputBinding* b = context_->binding(index_);
    if (b && b->triggerCount < kMaxBindingTriggers) {
        b->triggers[b->triggerCount++] = t;
        context_->touch();
    }
    return *this;
}

BindingBuilder& BindingBuilder::rebindable(bool value) noexcept {
    if (InputBinding* b = context_->binding(index_)) {
        b->rebindable = value;
        context_->touch();
    }
    return *this;
}

MappingContext::MappingContext(std::string_view name, std::size_t reserveBindings)
    : id_(makeContextId(name)) {
    const std::size_t n = name.size() < name_.size() - 1 ? name.size() : name_.size() - 1;
    for (std::size_t i = 0; i < n; ++i) {
        name_[i] = name[i];
    }
    bindings_.reserve(reserveBindings);
}

BindingBuilder MappingContext::map(ActionId action, InputSource source) {
    InputBinding b;
    b.action = action;
    b.source = source;
    std::uint8_t slot = 0;
    for (const auto& existing : bindings_) {
        if (existing.action == action && existing.slot >= slot) {
            slot = static_cast<std::uint8_t>(existing.slot + 1);
        }
    }
    b.slot = slot;
    bindings_.push_back(b);
    touch();
    return BindingBuilder(*this, bindings_.size() - 1);
}

std::size_t MappingContext::unmap(ActionId action) noexcept {
    std::size_t removed = 0;
    for (std::size_t i = bindings_.size(); i-- > 0;) {
        if (bindings_[i].action == action) {
            bindings_.erase(bindings_.begin() + static_cast<std::ptrdiff_t>(i));
            ++removed;
        }
    }
    if (removed) {
        touch();
    }
    return removed;
}

void MappingContext::clear() noexcept {
    bindings_.clear();
    touch();
}

InputBinding* MappingContext::binding(std::size_t index) noexcept {
    return index < bindings_.size() ? &bindings_[index] : nullptr;
}

const InputBinding* MappingContext::binding(std::size_t index) const noexcept {
    return index < bindings_.size() ? &bindings_[index] : nullptr;
}

int MappingContext::findBinding(ActionId action, std::uint8_t slot) const noexcept {
    for (std::size_t i = 0; i < bindings_.size(); ++i) {
        if (bindings_[i].action == action && bindings_[i].slot == slot) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool MappingContext::setSource(std::size_t index, InputSource source) noexcept {
    if (index >= bindings_.size()) {
        return false;
    }
    bindings_[index].source = source;
    touch();
    return true;
}

} // namespace cypylor
