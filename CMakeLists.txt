cmake_minimum_required(VERSION 3.24)

project(CyPylor
    VERSION 0.1.0
    DESCRIPTION "Standalone C++20 Enhanced Input engine for Cyngine (window-independent)"
    LANGUAGES C CXX
)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(CYPYLOR_BUILD_TESTS "Build CyPylor unit and regression tests" OFF)
option(CYPYLOR_BUILD_EXAMPLES "Build CyPylor example programs" OFF)
option(CYPYLOR_BUILD_MEASUREMENTS "Build the CyPylor per-frame cost benchmark" OFF)
option(CYPYLOR_SANITIZE_ADDRESS "Enable AddressSanitizer (and UBSan where supported)" OFF)
option(CYPYLOR_WARNINGS_AS_ERRORS "Treat compiler warnings as errors for CyPylor targets" OFF)
option(CYPYLOR_WITH_SDL3 "Build CyPylor::Sdl3Devices when SDL3 can be resolved locally" ON)
option(CYPYLOR_ENABLE_CYSLYN "Build the optional CyPylor::CySlynBridge (requires CySlyn)" OFF)
option(CYPYLOR_INSTALL "Generate CyPylor install and package export rules" ${PROJECT_IS_TOP_LEVEL})
# Android: SDL3's event loop lives in its video backend (JNI / SDLActivity), keep it enabled.
set(_cypylor_input_only_default ${PROJECT_IS_TOP_LEVEL})
if(ANDROID)
    set(_cypylor_input_only_default OFF)
endif()
option(CYPYLOR_SDL3_INPUT_ONLY "When CyPylor builds SDL3 itself, disable SDL3 video/audio/render/GPU" ${_cypylor_input_only_default})
set(CYPYLOR_SDL3_SOURCE_DIR "" CACHE PATH
    "Local SDL3 source tree (e.g. ../third_party/SDL3). Never downloaded.")

function(cypylor_apply_compiler_flags TARGET_NAME)
    target_compile_features(${TARGET_NAME} PUBLIC cxx_std_20)
    set_target_properties(${TARGET_NAME} PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
        POSITION_INDEPENDENT_CODE ON
    )
    if(MSVC)
        target_compile_options(${TARGET_NAME} PRIVATE /W4 /permissive- /Zc:__cplusplus /utf-8 /fp:precise)
        if(CYPYLOR_WARNINGS_AS_ERRORS)
            target_compile_options(${TARGET_NAME} PRIVATE /WX)
        endif()
        if(CYPYLOR_SANITIZE_ADDRESS)
            target_compile_options(${TARGET_NAME} PUBLIC /fsanitize=address)
        endif()
    else()
        # -ffp-contract=off: no implicit FMA, so replays stay bit-exact across x86-64 / ARM64.
        target_compile_options(${TARGET_NAME} PRIVATE -Wall -Wextra -Wpedantic -fno-fast-math -ffp-contract=off)
        if(CYPYLOR_WARNINGS_AS_ERRORS)
            target_compile_options(${TARGET_NAME} PRIVATE -Werror)
        endif()
        if(CYPYLOR_SANITIZE_ADDRESS)
            target_compile_options(${TARGET_NAME} PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(${TARGET_NAME} PUBLIC -fsanitize=address,undefined)
        endif()
    endif()
endfunction()

# ---------------------------------------------------------------------------
# CyPylor::Core - pure C++20, zero third-party dependency, zero windowing dependency
# ---------------------------------------------------------------------------
add_library(cypylor_core STATIC
    src/core/Hash.cpp
    src/core/DeviceNames.cpp
    src/core/Haptics.cpp
    src/core/DeviceManager.cpp
    src/core/Touch.cpp
    src/actions/Modifiers.cpp
    src/actions/Triggers.cpp
    src/actions/InputSource.cpp
    src/actions/MappingContext.cpp
    src/actions/Rebinding.cpp
    src/actions/BindingCodecs.cpp
    src/actions/PromptResolver.cpp
    src/replay/InputRecorder.cpp
    src/replay/InputPlayer.cpp
    src/engine/InputSystem.cpp
    src/backends/null/VirtualDeviceBackend.cpp
)
add_library(CyPylor::Core ALIAS cypylor_core)
set_target_properties(cypylor_core PROPERTIES EXPORT_NAME Core OUTPUT_NAME cypylor_core)
cypylor_apply_compiler_flags(cypylor_core)
target_include_directories(cypylor_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

set(CYPYLOR_EXPORT_TARGETS cypylor_core)
set(CYPYLOR_HAS_SDL3_DEVICES FALSE)
set(CYPYLOR_HAS_CYSLYN_BRIDGE FALSE)

# ---------------------------------------------------------------------------
# CyPylor::Sdl3Devices - private SDL3 hardware backend (SDL3 never leaks into include/cypylor/)
# ---------------------------------------------------------------------------
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/Sdl3Provider.cmake")
cypylor_resolve_sdl3()

if(CYPYLOR_SDL3_TARGET)
    add_library(cypylor_sdl3_devices STATIC
        src/backends/sdl3/Sdl3DeviceBackend.cpp
    )
    add_library(CyPylor::Sdl3Devices ALIAS cypylor_sdl3_devices)
    set_target_properties(cypylor_sdl3_devices PROPERTIES EXPORT_NAME Sdl3Devices OUTPUT_NAME cypylor_sdl3_devices)
    cypylor_apply_compiler_flags(cypylor_sdl3_devices)
    target_link_libraries(cypylor_sdl3_devices
        PUBLIC cypylor_core
        PRIVATE ${CYPYLOR_SDL3_TARGET}
    )
    target_compile_definitions(cypylor_sdl3_devices INTERFACE CYPYLOR_HAS_SDL3_DEVICES=1)
    list(APPEND CYPYLOR_EXPORT_TARGETS cypylor_sdl3_devices)
    set(CYPYLOR_HAS_SDL3_DEVICES TRUE)
endif()

# ---------------------------------------------------------------------------
# CyPylor::CySlynBridge - opt-in adapter CySlyn window events -> InputSystem
# ---------------------------------------------------------------------------
set(CYPYLOR_CYSLYN_BRIDGE_SOURCES src/bridge/CySlynBridge.cpp)
if(CYPYLOR_ENABLE_CYSLYN)
    set(_cypylor_cyslyn_hints)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../CySlyn/build/install")
        list(APPEND _cypylor_cyslyn_hints "${CMAKE_CURRENT_SOURCE_DIR}/../CySlyn/build/install")
    endif()
    if(NOT TARGET CySlyn::Core)
        find_package(CySlyn CONFIG REQUIRED HINTS ${_cypylor_cyslyn_hints})
    endif()
    add_library(cypylor_cyslyn_bridge STATIC ${CYPYLOR_CYSLYN_BRIDGE_SOURCES})
    add_library(CyPylor::CySlynBridge ALIAS cypylor_cyslyn_bridge)
    set_target_properties(cypylor_cyslyn_bridge PROPERTIES EXPORT_NAME CySlynBridge OUTPUT_NAME cypylor_cyslyn_bridge)
    cypylor_apply_compiler_flags(cypylor_cyslyn_bridge)
    target_link_libraries(cypylor_cyslyn_bridge PUBLIC cypylor_core CySlyn::Core)
    target_compile_definitions(cypylor_cyslyn_bridge PUBLIC CYPYLOR_HAS_CYSLYN=1)
    list(APPEND CYPYLOR_EXPORT_TARGETS cypylor_cyslyn_bridge)
    set(CYPYLOR_HAS_CYSLYN_BRIDGE TRUE)
endif()

# ---------------------------------------------------------------------------
# CyPylor::CyPylor - umbrella (Core + Sdl3Devices when available)
# ---------------------------------------------------------------------------
add_library(cypylor INTERFACE)
add_library(CyPylor::CyPylor ALIAS cypylor)
set_target_properties(cypylor PROPERTIES EXPORT_NAME CyPylor)
target_link_libraries(cypylor INTERFACE cypylor_core)
if(CYPYLOR_HAS_SDL3_DEVICES)
    target_link_libraries(cypylor INTERFACE cypylor_sdl3_devices)
endif()
list(APPEND CYPYLOR_EXPORT_TARGETS cypylor)

message(STATUS "CyPylor ${PROJECT_VERSION}: Core=ON Sdl3Devices=${CYPYLOR_HAS_SDL3_DEVICES} CySlynBridge=${CYPYLOR_HAS_CYSLYN_BRIDGE}")

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if(CYPYLOR_BUILD_TESTS OR CYPYLOR_BUILD_MEASUREMENTS)
    enable_testing()

    function(cypylor_add_test NAME SOURCE)
        add_executable(${NAME} ${SOURCE} tests/support/AllocationTracker.cpp ${ARGN})
        cypylor_apply_compiler_flags(${NAME})
        target_include_directories(${NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
        target_link_libraries(${NAME} PRIVATE cypylor_core)
        target_compile_definitions(${NAME} PRIVATE
            CYPYLOR_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME ${NAME} COMMAND ${NAME})
    endfunction()
endif()

if(CYPYLOR_BUILD_TESTS)
    cypylor_add_test(cypylor_contracts tests/Contracts.cpp)
    cypylor_add_test(cypylor_enhanced_input tests/EnhancedInputRegression.cpp)
    cypylor_add_test(cypylor_multiplayer_touch tests/MultiPlayerAndTouchRegression.cpp)
    cypylor_add_test(cypylor_rebinding tests/RebindingRegression.cpp)
    cypylor_add_test(cypylor_replay_determinism tests/ReplayDeterminismRegression.cpp)
    # The bridge sources are CySlyn-free: they are always validated, even with the option OFF.
    cypylor_add_test(cypylor_cyslyn_bridge tests/CySlynBridgeRegression.cpp ${CYPYLOR_CYSLYN_BRIDGE_SOURCES})

    # On Android SDL3 only runs inside an APK (SDLActivity + JNI): the virtual-joystick test is a
    # desktop test; the Android build still compiles and links CyPylor::Sdl3Devices.
    if(CYPYLOR_HAS_SDL3_DEVICES AND NOT ANDROID)
        cypylor_add_test(cypylor_sdl3_virtual_gamepad tests/Sdl3VirtualGamepadRegression.cpp)
        # The test itself drives SDL's virtual joystick API, so it links SDL3 directly.
        target_link_libraries(cypylor_sdl3_virtual_gamepad PRIVATE cypylor_sdl3_devices ${CYPYLOR_SDL3_TARGET})
        set_tests_properties(cypylor_sdl3_virtual_gamepad PROPERTIES
            ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
    endif()
endif()

if(CYPYLOR_BUILD_MEASUREMENTS)
    cypylor_add_test(cypylor_measurements tests/Measurements.cpp)
    set_tests_properties(cypylor_measurements PROPERTIES LABELS "measurements")
endif()

# ---------------------------------------------------------------------------
# Examples
# ---------------------------------------------------------------------------
if(CYPYLOR_BUILD_EXAMPLES)
    foreach(_example EnhancedInputOnFootAndShip CombosChordsAndRebinding DeterministicReplayDemo GamepadHapticsAndHotas)
        add_executable(cypylor_example_${_example} examples/${_example}.cpp)
        cypylor_apply_compiler_flags(cypylor_example_${_example})
        target_link_libraries(cypylor_example_${_example} PRIVATE cypylor)
    endforeach()
endif()

# ---------------------------------------------------------------------------
# Install / package export
# ---------------------------------------------------------------------------
if(CYPYLOR_INSTALL)
    install(TARGETS ${CYPYLOR_EXPORT_TARGETS}
        EXPORT CyPylorTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )
    install(DIRECTORY include/cypylor DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    install(FILES LICENSE docs/Licensing.md DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/CyPylor)
    install(FILES third_party/licenses/SDL3-zlib.txt DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/CyPylor/licenses)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Documentation/Documentation.html")
        install(DIRECTORY Documentation/ DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/CyPylor/Documentation)
    endif()
    install(EXPORT CyPylorTargets
        FILE CyPylorTargets.cmake
        NAMESPACE CyPylor::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/CyPylor
    )
    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CyPylorConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/CyPylorConfig.cmake"
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/CyPylor
    )
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/CyPylorConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
    )
    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/CyPylorConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/CyPylorConfigVersion.cmake"
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/CyPylor
    )
endif()
