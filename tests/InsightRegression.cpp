// CyPylor - the host's session receives CyPylor scopes and metrics without frame allocations
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "support/AllocationTracker.h"
#include "support/TestHarness.h"
#include <cypylor/CyPylor.h>
#include <CyInsightLib/CyInsight.hpp>

#include <algorithm>
#include <string>
#include <string_view>

using namespace cypylor;
using namespace cypylor::literals;

TEST_CASE(hostSessionCollectsInput) {
    MappingContext context("InsightTest");
    InputSystem input;
    CHECK(input.registerAction(InputActionDesc::make("Jump", ValueType::Bool)));
    context.map("Jump"_action, InputSource::key(KeyCode::Space));
    CHECK(input.addMappingContext(context, 0));

    cyi::Session session;
    cyi::Config config;
    config.background_thread = false;
    config.max_threads = 2;
    config.events_per_thread = 8192;
    config.history_frames = 128;
    std::string error;
    if (!session.Start(config, error)) {
        CHECK(false);
        return;
    }
    CYI_THREAD_NAME("CyPylorTestHost");

    // Warm up setup and producer registration before checking steady-state allocations.
    input.update(1.0f / 60.0f);
    session.Pump();
    std::uint64_t allocations = 0;
    bool statesMatch = true;
    {
        cypylor_test::AllocationScope measured;
        for (std::uint64_t frame = 0; frame < 64; ++frame) {
            CYI_FRAME_BEGIN(frame);
            const bool down = (frame & 1u) != 0;
            input.pushKey(KeyCode::Space, down);
            input.update(1.0f / 60.0f);
            statesMatch = statesMatch && input.isTriggered("Jump"_action) == down;
            CYI_FRAME_END();
        }
        allocations = measured.allocations();
    }
    session.Pump();
    const cyi::Snapshot snapshot = session.Read();
    CHECK(statesMatch);
    CHECK_EQ(allocations, 0u);
    CHECK(snapshot.error.empty());
    CHECK_EQ(snapshot.dropped, 0u);
    CHECK_EQ(snapshot.live_dropped, 0u);
    // Only the application marks frames; the library must not begin/end its own frames.
    CHECK_EQ(snapshot.frames.size(), 64u);
    CHECK(std::all_of(snapshot.frames.begin(), snapshot.frames.end(),
                      [](const cyi::FrameStats& frame) { return frame.complete; }));
    CHECK(std::any_of(snapshot.latest_scopes.begin(), snapshot.latest_scopes.end(),
                      [](const cyi::ScopeStats& scope) { return scope.name == "CyPylor::InputSystem::update"; }));
    CHECK(std::any_of(snapshot.latest_scopes.begin(), snapshot.latest_scopes.end(),
                      [](const cyi::ScopeStats& scope) { return scope.name == "CyPylor::InputSystem::ProcessEvents"; }));
    const auto events = std::find_if(snapshot.values.begin(), snapshot.values.end(),
        [](const cyi::ValueStats& value) { return value.name == "CyPylor.EventsProcessed"; });
    CHECK(events != snapshot.values.end());
    if (events != snapshot.values.end()) {
        CHECK_EQ(events->value.AsSigned(), static_cast<std::int64_t>(input.stats().lastFrameEvents));
    }
    CHECK(std::all_of(snapshot.latest_scopes.begin(), snapshot.latest_scopes.end(),
        [](const cyi::ScopeStats& scope) { return std::string_view(scope.name).starts_with("CyPylor::"); }));
    session.Stop();
    // CyPylor remains usable after the application stops its session.
    input.pushKey(KeyCode::Space, false);
    input.update(1.0f / 60.0f);
    CHECK(!input.isTriggered("Jump"_action));
}

int main() {
    RUN_TEST(hostSessionCollectsInput);
    return cypylor_test::finish("InsightRegression");
}
