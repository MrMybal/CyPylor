// Consumer smoke test linked against the *installed* CyPylor package.
#include <cypylor/CyPylor.h>
#if defined(CYPYLOR_HAS_SDL3_DEVICES)
#include <cypylor/backends/Sdl3Devices.h>
#endif

#include <cstdio>

using namespace cypylor;
using namespace cypylor::literals;

int main() {
    InputSystem input;
    input.registerAction(InputActionDesc::make("Jump", ValueType::Bool));
    MappingContext ctx("Consumer");
    ctx.map("Jump"_action, InputSource::key(KeyCode::Space));
    input.addMappingContext(ctx, 0);
    input.pushKey(KeyCode::Space, true);
    input.update(1.0f / 60.0f);
    if (!input.isTriggered("Jump"_action)) {
        std::printf("consumer: Jump not triggered\n");
        return 1;
    }
#if defined(CONSUMER_EXPECTS_SDL3) && !defined(CYPYLOR_HAS_SDL3_DEVICES)
    std::printf("consumer: package advertises Sdl3Devices but CYPYLOR_HAS_SDL3_DEVICES is missing\n");
    return 1;
#endif
#if defined(CYPYLOR_HAS_SDL3_DEVICES)
    Sdl3BackendConfig cfg;
    cfg.pollOnly = true;
    Sdl3DeviceBackend sdl(cfg);
    const Status s = input.addBackend(sdl);
    std::printf("consumer: Sdl3Devices (SDL %s) -> %s\n", Sdl3DeviceBackend::linkedSdlVersion(), toString(s.code()));
    if (!s.isOk()) {
        return 1;
    }
    input.update(1.0f / 60.0f);
    input.removeBackend(sdl);
#endif
    std::printf("consumer: CyPylor %s OK\n", versionString());
    return 0;
}
