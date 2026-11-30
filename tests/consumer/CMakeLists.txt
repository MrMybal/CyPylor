# Consumer smoke test: proves the installed package works through find_package(CyPylor CONFIG).
#   cmake -S tests/consumer -B build/consumer "-DCMAKE_PREFIX_PATH=<CyPylor install prefix>;<CySkalyr prefix>;<CySokl prefix>"
cmake_minimum_required(VERSION 3.24)
project(CyPylorConsumer LANGUAGES C CXX)

find_package(CyPylor 0.2 CONFIG REQUIRED)

add_executable(cypylor_consumer main.cpp)
target_compile_features(cypylor_consumer PRIVATE cxx_std_20)
target_link_libraries(cypylor_consumer PRIVATE CyPylor::CyPylor)
if(CyPylor_HAS_SDL3_DEVICES)
    target_compile_definitions(cypylor_consumer PRIVATE CONSUMER_EXPECTS_SDL3=1)
endif()
message(STATUS "CyPylor ${CyPylor_VERSION} found: Sdl3Devices=${CyPylor_HAS_SDL3_DEVICES} CySlynBridge=${CyPylor_HAS_CYSLYN_BRIDGE}")
