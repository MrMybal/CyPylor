// CyPylor - global operator new/delete counting used to prove "zero allocation per frame"
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include <cstdint>

namespace cypylor_test {

/// Number of global operator new calls performed by this process so far.
std::uint64_t allocationCount() noexcept;

/// Counts allocations in a scope: `AllocationScope s; ...; s.allocations()`.
class AllocationScope {
public:
    AllocationScope() noexcept : start_(allocationCount()) {}
    [[nodiscard]] std::uint64_t allocations() const noexcept { return allocationCount() - start_; }

private:
    std::uint64_t start_;
};

} // namespace cypylor_test
