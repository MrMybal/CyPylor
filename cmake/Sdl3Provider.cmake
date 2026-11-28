# CyPylor - SDL3 resolution (no network access, ever).
#
# Resolution order:
#   1. An existing SDL3::SDL3-static / SDL3::SDL3 target (e.g. already added by CySlyn inside
#      Cyngine) -> reused as-is, zero duplicate.
#   2. CYPYLOR_SDL3_SOURCE_DIR (e.g. ../third_party/SDL3) -> add_subdirectory.
#   3. ${PROJECT_SOURCE_DIR}/third_party/sdl3/ -> add_subdirectory.
#   4. find_package(SDL3 CONFIG).
# Outputs:
#   CYPYLOR_SDL3_TARGET  - target to link privately (empty if SDL3 is unavailable)
#   CYPYLOR_SDL3_ORIGIN  - "target" | "source" | "vendored" | "package" | "none"

function(_cypylor_add_sdl3_subdirectory source_dir)
    # Defaults chosen for a static, private embedding. Never override a value the parent project
    # (or the user cache) already set, so CySlyn and CyPylor can share the same SDL3 build.
    foreach(_opt_pair
            "SDL_SHARED;OFF" "SDL_STATIC;ON" "SDL_TEST_LIBRARY;OFF" "SDL_TESTS;OFF"
            "SDL_EXAMPLES;OFF" "SDL_INSTALL_DOCS;OFF" "SDL_INSTALL_CPACK;OFF")
        list(GET _opt_pair 0 _opt)
        list(GET _opt_pair 1 _val)
        if(NOT DEFINED ${_opt})
            set(${_opt} ${_val} CACHE BOOL "Set by CyPylor Sdl3Provider" FORCE)
        endif()
    endforeach()
    if(CYPYLOR_SDL3_INPUT_ONLY)
        # CyPylor only needs the input side of SDL3. When CyPylor owns the SDL3 build (top-level
        # project), window / audio / render / GPU subsystems are left out: smaller, faster build,
        # and no window-system code (keyboard hooks...) linked into CyPylor binaries. Inside
        # Cyngine, CySlyn adds SDL3 first with video enabled and CyPylor reuses that target.
        foreach(_sub VIDEO AUDIO GPU RENDER CAMERA DIALOG TRAY)
            if(NOT DEFINED SDL_${_sub})
                set(SDL_${_sub} OFF CACHE BOOL "Set by CyPylor Sdl3Provider (CYPYLOR_SDL3_INPUT_ONLY)" FORCE)
            endif()
        endforeach()
        if(NOT DEFINED SDL_UNIX_CONSOLE_BUILD)
            # Linux / BSD: without video SDL3 would still require X11 or Wayland dev packages.
            set(SDL_UNIX_CONSOLE_BUILD ON CACHE BOOL "Set by CyPylor Sdl3Provider (CYPYLOR_SDL3_INPUT_ONLY)" FORCE)
        endif()
    endif()
    if(NOT DEFINED SDL_INSTALL)
        # Installing SDL3-static next to CyPylor keeps the exported package self-contained.
        set(SDL_INSTALL ${CYPYLOR_INSTALL} CACHE BOOL "Set by CyPylor Sdl3Provider" FORCE)
    endif()
    if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.25)
        add_subdirectory("${source_dir}" "${CMAKE_BINARY_DIR}/_deps/SDL3" SYSTEM)
    else()
        add_subdirectory("${source_dir}" "${CMAKE_BINARY_DIR}/_deps/SDL3")
    endif()
endfunction()

function(cypylor_resolve_sdl3)
    set(_target "")
    set(_origin "none")

    if(NOT CYPYLOR_WITH_SDL3)
        set(CYPYLOR_SDL3_TARGET "" PARENT_SCOPE)
        set(CYPYLOR_SDL3_ORIGIN "disabled" PARENT_SCOPE)
        return()
    endif()

    if(TARGET SDL3::SDL3-static)
        set(_target SDL3::SDL3-static)
        set(_origin "target")
    elseif(TARGET SDL3::SDL3)
        set(_target SDL3::SDL3)
        set(_origin "target")
    elseif(CYPYLOR_SDL3_SOURCE_DIR AND EXISTS "${CYPYLOR_SDL3_SOURCE_DIR}/CMakeLists.txt")
        _cypylor_add_sdl3_subdirectory("${CYPYLOR_SDL3_SOURCE_DIR}")
        set(_origin "source")
    elseif(EXISTS "${PROJECT_SOURCE_DIR}/third_party/sdl3/CMakeLists.txt")
        _cypylor_add_sdl3_subdirectory("${PROJECT_SOURCE_DIR}/third_party/sdl3")
        set(_origin "vendored")
    else()
        find_package(SDL3 CONFIG QUIET)
        if(TARGET SDL3::SDL3-static)
            set(_target SDL3::SDL3-static)
            set(_origin "package")
        elseif(TARGET SDL3::SDL3)
            set(_target SDL3::SDL3)
            set(_origin "package")
        endif()
    endif()

    if(_origin STREQUAL "source" OR _origin STREQUAL "vendored")
        if(TARGET SDL3::SDL3-static)
            set(_target SDL3::SDL3-static)
        elseif(TARGET SDL3::SDL3)
            set(_target SDL3::SDL3)
        endif()
    endif()

    if(CYPYLOR_SDL3_SOURCE_DIR AND NOT EXISTS "${CYPYLOR_SDL3_SOURCE_DIR}/CMakeLists.txt"
       AND _origin STREQUAL "none")
        message(WARNING "CyPylor: CYPYLOR_SDL3_SOURCE_DIR='${CYPYLOR_SDL3_SOURCE_DIR}' has no CMakeLists.txt")
    endif()

    if(_target STREQUAL "")
        set(_origin "none")
        message(STATUS "CyPylor: SDL3 not found -> CyPylor::Sdl3Devices disabled (Core stays fully functional)")
    else()
        message(STATUS "CyPylor: SDL3 resolved from '${_origin}' -> ${_target}")
    endif()

    set(CYPYLOR_SDL3_TARGET "${_target}" PARENT_SCOPE)
    set(CYPYLOR_SDL3_ORIGIN "${_origin}" PARENT_SCOPE)
endfunction()
