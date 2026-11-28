// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
//
// Umbrella header of CyPylor::Core (pure C++20, no SDL3, no windowing dependency).
// Hardware backends live in their own headers:
//   #include <cypylor/backends/Sdl3Devices.h>   // CyPylor::Sdl3Devices
//   #include <cypylor/bridge/CySlynBridge.h>    // CyPylor::CySlynBridge
#pragma once

#include "cypylor/core/Hash.h"
#include "cypylor/core/Status.h"
#include "cypylor/core/Types.h"
#include "cypylor/core/Version.h"

#include "cypylor/devices/DeviceBackend.h"
#include "cypylor/devices/DeviceManager.h"
#include "cypylor/devices/Gamepad.h"
#include "cypylor/devices/Haptics.h"
#include "cypylor/devices/Hotas.h"
#include "cypylor/devices/KeyCode.h"
#include "cypylor/devices/MouseState.h"
#include "cypylor/devices/Touch.h"
#include "cypylor/devices/VirtualDeviceBackend.h"
#include "cypylor/devices/XrInputSource.h"

#include "cypylor/actions/InputAction.h"
#include "cypylor/actions/InputSource.h"
#include "cypylor/actions/MappingContext.h"
#include "cypylor/actions/Modifiers.h"
#include "cypylor/actions/PromptResolver.h"
#include "cypylor/actions/Rebinding.h"
#include "cypylor/actions/Triggers.h"

#include "cypylor/replay/InputPlayer.h"
#include "cypylor/replay/InputRecorder.h"

#include "cypylor/engine/InputSystem.h"
