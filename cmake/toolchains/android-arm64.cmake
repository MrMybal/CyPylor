# Android arm64-v8a toolchain wrapper (the NDK toolchain does the real work).
#   set ANDROID_NDK_HOME=<NDK>
#   cmake -S . -B build/android -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/android-arm64.cmake
# scripts/build_android.py finds the NDK automatically and is the recommended entry point.
if(NOT DEFINED ENV{ANDROID_NDK_HOME} AND NOT DEFINED ANDROID_NDK)
    message(FATAL_ERROR "Set ANDROID_NDK_HOME (or -DANDROID_NDK=...) to an Android NDK")
endif()
if(NOT DEFINED ANDROID_NDK)
    set(ANDROID_NDK "$ENV{ANDROID_NDK_HOME}")
endif()
set(ANDROID_ABI "arm64-v8a" CACHE STRING "")
set(ANDROID_PLATFORM "android-28" CACHE STRING "")  # API level of the CySkalyr / CySokl packages
set(ANDROID_STL "c++_static" CACHE STRING "")
include("${ANDROID_NDK}/build/cmake/android.toolchain.cmake")
