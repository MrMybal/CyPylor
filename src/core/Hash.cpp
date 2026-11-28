// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "cypylor/core/Hash.h"
#include "cypylor/core/Status.h"

#include <array>

namespace cypylor {

std::uint64_t fnv1a64Bytes(const void* data, std::size_t size, std::uint64_t seed) noexcept {
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    std::uint64_t hash = seed;
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= kFnv1a64Prime;
    }
    return hash;
}

namespace {
constexpr std::array<std::uint32_t, 256> makeCrcTable() noexcept {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int k = 0; k < 8; ++k) {
            c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        }
        table[i] = c;
    }
    return table;
}
constexpr std::array<std::uint32_t, 256> kCrcTable = makeCrcTable();
} // namespace

std::uint32_t crc32(const void* data, std::size_t size, std::uint32_t previous) noexcept {
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    std::uint32_t c = previous ^ 0xFFFFFFFFu;
    for (std::size_t i = 0; i < size; ++i) {
        c = kCrcTable[(c ^ bytes[i]) & 0xFFu] ^ (c >> 8);
    }
    return c ^ 0xFFFFFFFFu;
}

const char* toString(StatusCode code) noexcept {
    switch (code) {
    case StatusCode::Ok: return "Ok";
    case StatusCode::InvalidArgument: return "InvalidArgument";
    case StatusCode::NotFound: return "NotFound";
    case StatusCode::AlreadyExists: return "AlreadyExists";
    case StatusCode::CapacityExceeded: return "CapacityExceeded";
    case StatusCode::ParseError: return "ParseError";
    case StatusCode::ChecksumMismatch: return "ChecksumMismatch";
    case StatusCode::VersionMismatch: return "VersionMismatch";
    case StatusCode::Unsupported: return "Unsupported";
    case StatusCode::BackendError: return "BackendError";
    case StatusCode::Conflict: return "Conflict";
    case StatusCode::NotInitialized: return "NotInitialized";
    }
    return "Unknown";
}

} // namespace cypylor
