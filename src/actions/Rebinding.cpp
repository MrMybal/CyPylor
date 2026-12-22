// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "cypylor/actions/Rebinding.h"
#include "core/Insight.h"

#include <algorithm>

namespace cypylor {

BindingProfile::BindingProfile(std::string_view name) { setName(name); }

void BindingProfile::setName(std::string_view name) noexcept {
    name_ = {};
    const std::size_t n = name.size() < name_.size() - 1 ? name.size() : name_.size() - 1;
    for (std::size_t i = 0; i < n; ++i) {
        name_[i] = name[i];
    }
}

void BindingProfile::set(const BindingOverride& entry) {
    for (auto& o : overrides_) {
        if (o.context == entry.context && o.action == entry.action && o.slot == entry.slot) {
            o.source = entry.source;
            return;
        }
    }
    overrides_.push_back(entry);
}

const BindingOverride* BindingProfile::find(ContextId context, ActionId action,
                                            std::uint8_t slot) const noexcept {
    for (const auto& o : overrides_) {
        if (o.context == context && o.action == action && o.slot == slot) {
            return &o;
        }
    }
    return nullptr;
}

bool BindingProfile::remove(ContextId context, ActionId action, std::uint8_t slot) noexcept {
    for (auto it = overrides_.begin(); it != overrides_.end(); ++it) {
        if (it->context == context && it->action == action && it->slot == slot) {
            overrides_.erase(it);
            return true;
        }
    }
    return false;
}

std::size_t BindingProfile::applyTo(MappingContext& context) const noexcept {
    std::size_t changed = 0;
    for (const auto& o : overrides_) {
        if (!(o.context == context.id())) {
            continue;
        }
        const int index = context.findBinding(o.action, o.slot);
        if (index < 0 || !context.binding(static_cast<std::size_t>(index))->rebindable) {
            continue; // a locked binding keeps its default, whatever the file says
        }
        if (context.setSource(static_cast<std::size_t>(index), o.source)) {
            ++changed;
        }
    }
    return changed;
}

bool operator==(const BindingProfile& a, const BindingProfile& b) noexcept {
    return a.name_ == b.name_ && a.overrides_ == b.overrides_;
}

namespace {

bool inConflict(const InputBinding& b, InputSource source, ActionId ignoreAction, std::uint8_t ignoreSlot) noexcept {
    return b.source == source && !(b.action == ignoreAction && b.slot == ignoreSlot);
}

} // namespace

std::size_t Rebinder::findConflicts(std::span<const MappingContext* const> contexts,
                                    InputSource source, ActionId ignoreAction,
                                    std::uint8_t ignoreSlot,
                                    std::span<BindingConflict> out) noexcept {
    if (!source.valid()) {
        return 0;
    }
    std::size_t found = 0;
    for (const MappingContext* ctx : contexts) {
        if (!ctx) {
            continue;
        }
        const auto bindings = ctx->bindings();
        for (std::size_t i = 0; i < bindings.size(); ++i) {
            const InputBinding& b = bindings[i];
            if (!inConflict(b, source, ignoreAction, ignoreSlot)) {
                continue;
            }
            if (found < out.size()) {
                out[found] = BindingConflict{ctx->id(), b.action, static_cast<std::uint32_t>(i), b.slot};
            }
            ++found;
        }
    }
    return found;
}

Status Rebinder::rebind(MappingContext& target, ActionId action, std::uint8_t slot,
                        InputSource source, ConflictPolicy policy,
                        std::span<MappingContext* const> scope, BindingProfile* profile,
                        BindingConflict* firstConflict) {
    CYPYLOR_SCOPE("CyPylor::Rebinder::rebind");
    const int index = target.findBinding(action, slot);
    if (index < 0) {
        return Status{StatusCode::NotFound, "no binding for (action, slot) in this context"};
    }
    const InputBinding* binding = target.binding(static_cast<std::size_t>(index));
    if (!binding->rebindable) {
        return Status{StatusCode::InvalidArgument, "binding is not rebindable"};
    }
    const InputSource oldSource = binding->source;
    if (oldSource == source) {
        return Status::ok();
    }

    // Every conflict is looked at before anything changes: a refused rebind leaves the contexts
    // and the profile as they were.
    const bool displaces = policy == ConflictPolicy::Swap || policy == ConflictPolicy::UnbindOther;
    bool conflict = false;
    for (const MappingContext* ctx : scope) {
        if (!ctx || !source.valid()) {
            continue;
        }
        const auto bindings = ctx->bindings();
        for (std::size_t i = 0; i < bindings.size(); ++i) {
            const InputBinding& other = bindings[i];
            if (!inConflict(other, source, action, slot)) {
                continue;
            }
            const bool locked = displaces && !other.rebindable;
            if (firstConflict && (!conflict || locked)) {
                *firstConflict = BindingConflict{ctx->id(), other.action, static_cast<std::uint32_t>(i), other.slot};
            }
            conflict = true;
            if (locked) {
                return Status{StatusCode::Conflict, "conflicting binding is locked"};
            }
        }
    }

    if (conflict && policy == ConflictPolicy::Reject) {
        CYPYLOR_LOG(Warning, "CyPylor::Rebinding", "Binding conflict rejected");
        return Status{StatusCode::Conflict, "source already bound to another action"};
    }
    if (conflict && displaces) {
        const InputSource replacement = policy == ConflictPolicy::Swap ? oldSource : InputSource{};
        for (MappingContext* ctx : scope) {
            for (std::size_t i = 0; ctx && i < ctx->size(); ++i) {
                const InputBinding other = *ctx->binding(i);
                if (!inConflict(other, source, action, slot)) {
                    continue;
                }
                ctx->setSource(i, replacement);
                if (profile) {
                    profile->set(BindingOverride{ctx->id(), other.action, other.slot, replacement});
                }
            }
        }
    }

    target.setSource(static_cast<std::size_t>(index), source);
    if (profile) {
        profile->set(BindingOverride{target.id(), action, slot, source});
    }
    return Status::ok();
}

} // namespace cypylor
