// CyPylor - application-owned capture using the same runtime as the library
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include <cypylor/CyPylor.h>
#include <CyInsightLib/CyInsight.hpp>

#include <cstdio>
#include <string>

using namespace cypylor;
using namespace cypylor::literals;

int main(int argc, char** argv) {
    cyi::Session session;
    cyi::Config config;
    config.file = argc > 1 ? argv[1] : "cypylor.cytrace";
    config.background_thread = false;
    std::string error;
    const bool tracing = session.Start(config, error);
    if (!tracing) {
        std::fprintf(stderr, "CyInsightLib: %s\n", error.c_str());
    }
    CYI_THREAD_NAME("CyPylor example host");
    MappingContext context("Example");
    InputSystem input;
    if (!input.registerAction(InputActionDesc::make("Jump", ValueType::Bool))) return 1;
    context.map("Jump"_action, InputSource::key(KeyCode::Space));
    if (!input.addMappingContext(context, 0)) return 1;
    unsigned jumps = 0;
    for (std::uint64_t frame = 0; frame < 120; ++frame) {
        CYI_FRAME_BEGIN(frame);
        input.pushKey(KeyCode::Space, (frame % 2) != 0);
        input.update(1.0f / 60.0f);
        if (input.isTriggered("Jump"_action)) ++jumps;
        CYI_FRAME_END();
        // Control operations stay outside the measured input update.
        if (tracing) session.Pump();
    }
    if (tracing) {
        const cyi::Snapshot snapshot = session.Read();
        std::printf("CyPylor: %u jumps, %zu trace sites, %llu dropped events\n", jumps,
                    snapshot.latest_scopes.size(), static_cast<unsigned long long>(snapshot.dropped));
        session.Stop();
    }
    return jumps == 60 ? 0 : 1;
}
