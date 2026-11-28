// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace cypylor {

inline constexpr std::uint64_t kFnv1a64Offset = 14695981039346656037ull;
inline constexpr std::uint64_t kFnv1a64Prime = 1099511628211ull;

/// Deterministic 64-bit FNV-1a hash. Identical on every platform and compiler, usable at
/// compile time: ActionId / ContextId values are stable across builds, saves and replays.
constexpr std::uint64_t fnv1a64(std::string_view text,
                                std::uint64_t seed = kFnv1a64Offset) noexcept {
    std::uint64_t hash = seed;
    for (const char c : text) {
        hash ^= static_cast<std::uint8_t>(c);
        hash *= kFnv1a64Prime;
    }
    return hash;
}

/// FNV-1a over raw bytes (runtime only).
std::uint64_t fnv1a64Bytes(const void* data, std::size_t size,
                           std::uint64_t seed = kFnv1a64Offset) noexcept;

/// CRC-32 (IEEE 802.3, reflected, polynomial 0xEDB88320) used by the binary codecs.
std::uint32_t crc32(const void* data, std::size_t size, std::uint32_t previous = 0) noexcept;

/// Strongly typed 64-bit identifier of an input action.
struct ActionId {
    std::uint64_t value = 0;

    [[nodiscard]] constexpr bool valid() const noexcept { return value != 0; }
    friend constexpr bool operator==(ActionId, ActionId) noexcept = default;
    friend constexpr auto operator<=>(ActionId, ActionId) noexcept = default;
};

/// Strongly typed 64-bit identifier of a mapping context.
struct ContextId {
    std::uint64_t value = 0;

    [[nodiscard]] constexpr bool valid() const noexcept { return value != 0; }
    friend constexpr bool operator==(ContextId, ContextId) noexcept = default;
    friend constexpr auto operator<=>(ContextId, ContextId) noexcept = default;
};

constexpr ActionId makeActionId(std::string_view name) noexcept { return ActionId{fnv1a64(name)}; }
constexpr ContextId makeContextId(std::string_view name) noexcept {
    return ContextId{fnv1a64(name)};
}

namespace literals {
constexpr ActionId operator""_action(const char* text, std::size_t size) noexcept {
    return makeActionId(std::string_view(text, size));
}
constexpr ContextId operator""_context(const char* text, std::size_t size) noexcept {
    return makeContextId(std::string_view(text, size));
}
} // namespace literals

} // namespace cypylor
