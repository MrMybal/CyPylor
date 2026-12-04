// CyPylor - disabled tracing must not evaluate arguments or need CyInsightLib headers
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "core/Insight.h"
#include "support/TestHarness.h"

CYPYLOR_COUNTER_DEFINE(kUnusedCounter, "Disabled counter", "items");
CYPYLOR_VALUE_DEFINE(kUnusedValue, "Disabled value", "items", UInt64);

int main() {
    int evaluations = 0;
    CYPYLOR_SCOPE(++evaluations);
    CYPYLOR_COUNTER_SET(kUnusedCounter, ++evaluations);
    CYPYLOR_VALUE_SET(kUnusedValue, ++evaluations);
    CYPYLOR_LOG(Info, ++evaluations, ++evaluations);
    CHECK_EQ(evaluations, 0);
    return cypylor_test::finish("InsightDisabledRegression");
}
