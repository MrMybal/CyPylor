// CyPylor - minimal, dependency-free test harness
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include <cyskalyr/core/Scalar.h>
#include <cstdio>
#include <cstdlib>

namespace cypylor_test {

struct Counters {
    int checks = 0;
    int failures = 0;
};

inline Counters& counters() {
    static Counters c;
    return c;
}

inline void report(bool ok, const char* expr, const char* file, int line) {
    ++counters().checks;
    if (!ok) {
        ++counters().failures;
        std::printf("  FAILED: %s (%s:%d)\n", expr, file, line);
    }
}

inline int finish(const char* suite) {
    const Counters& c = counters();
    if (c.failures == 0) {
        std::printf("[%s] PASSED (%d checks)\n", suite, c.checks);
        return EXIT_SUCCESS;
    }
    std::printf("[%s] FAILED (%d of %d checks failed)\n", suite, c.failures, c.checks);
    return EXIT_FAILURE;
}

} // namespace cypylor_test

#define CHECK(expr) ::cypylor_test::report(static_cast<bool>(expr), #expr, __FILE__, __LINE__)
#define CHECK_EQ(a, b) ::cypylor_test::report((a) == (b), #a " == " #b, __FILE__, __LINE__)
#define CHECK_NEAR(a, b, eps)                                                                    \
    ::cypylor_test::report(cyskalyr::abs(static_cast<double>(a) - static_cast<double>(b)) <= (eps), \
                           #a " ~= " #b, __FILE__, __LINE__)
#define TEST_CASE(name) static void name()
#define RUN_TEST(name)                                                                           \
    do {                                                                                         \
        std::printf("- " #name "\n");                                                            \
        name();                                                                                  \
    } while (0)
