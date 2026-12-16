// CyPylor - optional implementation-only CyInsightLib instrumentation
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

// Without CYPYLOR_TRACE_ENABLED, the trace follows CYINSIGHTLIB_ENABLED: a host that compiles the
// sources itself (Cyngine) turns the trace of every library on or off with that one definition.
#if !defined(CYPYLOR_TRACE_ENABLED) && defined(CYINSIGHTLIB_ENABLED)
#define CYPYLOR_TRACE_ENABLED CYINSIGHTLIB_ENABLED
#endif

#if defined(CYPYLOR_TRACE_ENABLED) && CYPYLOR_TRACE_ENABLED
#include <CyInsightLib/Macros.hpp>
#define CYPYLOR_SCOPE(name) CYI_SCOPE(name)
#define CYPYLOR_COUNTER_DEFINE(id, name, unit) CYI_COUNTER_DEFINE(id, name, unit)
#define CYPYLOR_COUNTER_SET(id, value) CYI_COUNTER_SET(id, value)
#define CYPYLOR_VALUE_DEFINE(id, name, unit, type) CYI_VALUE_DEFINE(id, name, unit, type)
#define CYPYLOR_VALUE_SET(id, value) CYI_VALUE_SET(id, value)
#define CYPYLOR_LOG(level, category, message) CYI_LOG(level, category, message)
#else
#define CYPYLOR_SCOPE(...) ((void)0)
#define CYPYLOR_COUNTER_DEFINE(...) static_assert(true, "")
#define CYPYLOR_COUNTER_SET(...) ((void)0)
#define CYPYLOR_VALUE_DEFINE(...) static_assert(true, "")
#define CYPYLOR_VALUE_SET(...) ((void)0)
#define CYPYLOR_LOG(...) ((void)0)
#endif
