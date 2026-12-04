# Consumer smoke test: proves the installed package works through find_package(CyPylor CONFIG).
#   cmake -S tests/consumer -B build/consumer "-DCMAKE_PREFIX_PATH=<CyPylor install prefix>;<CySkalyr prefix>;<CySokl prefix>"
cmake_minimum_required(VERSION 3.24)
project(CyPylorConsumer LANGUAGES C CXX)

find_package(CyPylor 0.2 CONFIG REQUIRED)

add_executable(cypylor_consumer main.cpp)
target_compile_features(cypylor_consumer PRIVATE cxx_std_20)
target_link_libraries(cypylor_consumer PRIVATE CyPylor::CyPylor)
if(CyPylor_HAS_TRACING)
    target_compile_definitions(cypylor_consumer PRIVATE CONSUMER_EXPECTS_TRACING=1)
    target_link_libraries(cypylor_consumer PRIVATE CyInsightLib::CyInsightLib)
    get_target_property(_insight_type CyInsightLib::CyInsightLib TYPE)
    if(WIN32 AND _insight_type STREQUAL "SHARED_LIBRARY")
        add_custom_command(TARGET cypylor_consumer POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_RUNTIME_DLLS:cypylor_consumer> $<TARGET_FILE_DIR:cypylor_consumer>
            COMMAND_EXPAND_LISTS)
    endif()
endif()
if(CyPylor_HAS_SDL3_DEVICES)
    target_compile_definitions(cypylor_consumer PRIVATE CONSUMER_EXPECTS_SDL3=1)
endif()
message(STATUS "CyPylor ${CyPylor_VERSION} found: Sdl3Devices=${CyPylor_HAS_SDL3_DEVICES} CySlynBridge=${CyPylor_HAS_CYSLYN_BRIDGE}")
