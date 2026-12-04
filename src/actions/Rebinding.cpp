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
        if (index >= 0 && context.setSource(static_cast<std::size_t>(index), o.source)) {
            ++changed;
        }
    }
    return changed;
}

bool operator==(const BindingProfile& a, const BindingProfile& b) noexcept {
    return a.name_ == b.name_ && a.overrides_ == b.overrides_;
}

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
            if (!(b.source == source)) {
                continue;
            }
            if (b.action == ignoreAction && b.slot == ignoreSlot) {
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

    constexpr std::size_t kMaxConflicts = 32;
    BindingConflict conflicts[kMaxConflicts];
    std::vector<const MappingContext*> constScope(scope.begin(), scope.end());
    const std::size_t total = findConflicts(constScope, source, action, slot, conflicts);
    const std::size_t listed = total < kMaxConflicts ? total : kMaxConflicts;
    if (total > 0 && firstConflict) {
        *firstConflict = conflicts[0];
    }

    if (total > 0 && policy == ConflictPolicy::Reject) {
        CYPYLOR_LOG(Warning, "CyPylor::Rebinding", "Binding conflict rejected");
        return Status{StatusCode::Conflict, "source already bound to another action"};
    }
    if (total > 0 && (policy == ConflictPolicy::Swap || policy == ConflictPolicy::UnbindOther)) {
        for (std::size_t c = 0; c < listed; ++c) {
            for (MappingContext* ctx : scope) {
                if (!ctx || !(ctx->id() == conflicts[c].context)) {
                    continue;
                }
                const InputBinding* other = ctx->binding(conflicts[c].bindingIndex);
                if (!other || !other->rebindable) {
                    return Status{StatusCode::Conflict, "conflicting binding is locked"};
                }
                const InputSource replacement = policy == ConflictPolicy::Swap ? oldSource : InputSource{};
                ctx->setSource(conflicts[c].bindingIndex, replacement);
                if (profile) {
                    profile->set(BindingOverride{ctx->id(), conflicts[c].action, conflicts[c].slot, replacement});
                }
                break;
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
