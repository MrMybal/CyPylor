// CyPylor - the CySkalyr / CySokl the process was linked with match the headers CyPylor was built
// against, and the floating-point environment keeps results bit-exact.
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "support/TestHarness.h"

#include <cyskalyr/core/Approx.h>
#include <cyskalyr/core/Version.h>
#include <cysokl/types/Version.h>

#include <cstdio>

namespace {

void printVersion(const char* what, const cysokl::Version& v) {
    std::printf("    %-34s %u.%u.%u\n", what, static_cast<unsigned>(v.major), static_cast<unsigned>(v.minor),
                static_cast<unsigned>(v.patch));
}

} // namespace

TEST_CASE(linkedVersionsMatchHeaders) {
    printVersion("CySkalyr headers", cyskalyr::kCySkalyrVersion);
    printVersion("CySkalyr linked", cyskalyr::linkedVersion());
    printVersion("CySkalyr built against CySokl", cyskalyr::builtAgainstCySoklVersion());
    printVersion("CySokl headers", cysokl::kCySoklVersion);
    printVersion("CySokl linked", cysokl::linkedVersion());
#if defined(CYSKALYR_SHARED)
    std::printf("    linkage                            shared\n");
#else
    std::printf("    linkage                            static\n");
#endif
    CHECK(cyskalyr::linkedVersion() == cyskalyr::kCySkalyrVersion);
    CHECK(cysokl::linkedVersion() == cysokl::kCySoklVersion);
    // One CySokl per process: the one CySkalyr was built against is the one linked here.
    CHECK(cyskalyr::builtAgainstCySoklVersion() == cysokl::linkedVersion());
    CHECK(cyskalyr::kCySkalyrVersion.major == 0 && cyskalyr::kCySkalyrVersion.minor >= 6);
}

TEST_CASE(floatEnvironmentIsStrict) {
    // This translation unit is compiled with CyPylor's flags (/fp:precise, -ffp-contract=off).
    CHECK(cyskalyr::floatEnvironmentIsStrict());
    CHECK(cyskalyr::libraryFloatEnvironmentIsStrict());
}

int main() {
    RUN_TEST(linkedVersionsMatchHeaders);
    RUN_TEST(floatEnvironmentIsStrict);
    return cypylor_test::finish("CySkalyrLinkRegression");
}
