// CyPylor - without CYPYLOR_TRACE_ENABLED, the trace follows CYINSIGHTLIB_ENABLED: a host that
// compiles the sources itself (Cyngine) turns the trace of every library on or off with that one
// definition. Built once with CYINSIGHTLIB_ENABLED=0, and once with =1 when CyInsightLib is there.
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#if defined(CYPYLOR_TRACE_ENABLED)
#error "this test must be compiled without CYPYLOR_TRACE_ENABLED"
#endif
#if !defined(CYINSIGHTLIB_ENABLED) || !defined(CYPYLOR_TEST_EXPECTED_TRACE)
#error "this test needs CYINSIGHTLIB_ENABLED and CYPYLOR_TEST_EXPECTED_TRACE"
#endif

#include "core/Insight.h"
#include "support/TestHarness.h"

#if !defined(CYPYLOR_TRACE_ENABLED) || CYPYLOR_TRACE_ENABLED != CYPYLOR_TEST_EXPECTED_TRACE
#error "CYPYLOR_TRACE_ENABLED does not follow CYINSIGHTLIB_ENABLED"
#endif

int main() {
    CHECK_EQ(CYPYLOR_TRACE_ENABLED, CYINSIGHTLIB_ENABLED);
#if CYPYLOR_TEST_EXPECTED_TRACE
    CYPYLOR_SCOPE("CyPylor::InsightFollowsCyInsightLib"); // the real CyInsightLib macro compiles
#else
    int evaluations = 0;
    CYPYLOR_SCOPE(++evaluations);
    CYPYLOR_LOG(Info, ++evaluations, ++evaluations);
    CHECK_EQ(evaluations, 0); // the disabled macros, not CyInsightLib's
#endif
    return cypylor_test::finish("InsightFollowsCyInsightLibRegression");
}
