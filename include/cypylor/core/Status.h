// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include <cstdint>

namespace cypylor {

enum class StatusCode : std::uint8_t {
    Ok = 0,
    InvalidArgument,
    NotFound,
    AlreadyExists,
    CapacityExceeded,
    ParseError,
    ChecksumMismatch,
    VersionMismatch,
    Unsupported,
    BackendError,
    Conflict,
    NotInitialized,
};

const char* toString(StatusCode code) noexcept;

/// Lightweight, allocation-free status. `message` must point to static storage.
class Status {
public:
    constexpr Status() noexcept = default;
    constexpr Status(StatusCode code, const char* message = "") noexcept
        : code_(code), message_(message) {}

    static constexpr Status ok() noexcept { return Status{}; }

    [[nodiscard]] constexpr bool isOk() const noexcept { return code_ == StatusCode::Ok; }
    [[nodiscard]] constexpr explicit operator bool() const noexcept { return isOk(); }
    [[nodiscard]] constexpr StatusCode code() const noexcept { return code_; }
    [[nodiscard]] constexpr const char* message() const noexcept { return message_; }

private:
    StatusCode code_ = StatusCode::Ok;
    const char* message_ = "";
};

} // namespace cypylor
