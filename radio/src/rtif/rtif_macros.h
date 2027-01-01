/*
 * Copyright (C) EdgeTX
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#pragma once

#include "rtif/rtif_config.h"

// Hooks in shared code. Without a split they expand to the original
// expression, or to nothing.

#if defined(RTIF_ROLE_RT)

#include "os/time.h"
#include "rtif/rt/rtif_rt.h"

#define RTIF_SET_TELEM_STREAMING(v) \
  do { telemetryStreaming = v; lastTelemRxMs = time_get_ms(); } while (0)
#define RTIF_POPUP(id, expr)            rtifPopup(id)
#define RTIF_HAPTIC(ev)                 rtifHaptic(ev)
#define RTIF_TRIM_MOVED(idx)            rtifTrimMoved(idx)
#define RTIF_PATCH(target, ptr, size)   rtifPatch(target, ptr, size)
#define RTIF_TUNNEL_RX(module, data, len) rtifTunnelRx(module, data, len)
#define RTIF_UI_LINK()                  uiLink

#else

#define RTIF_SET_TELEM_STREAMING(v)     telemetryStreaming = v
#define RTIF_POPUP(id, expr)            expr
#define RTIF_HAPTIC(ev)                 haptic.event(ev)
#define RTIF_TRIM_MOVED(idx)
#define RTIF_PATCH(target, ptr, size)
#define RTIF_TUNNEL_RX(module, data, len) pushTelemetryDataToQueues(data, len)
#define RTIF_UI_LINK()                  true

#endif

#if defined(RTIF_ROLE_UI)
#include "rtif/ui/rtif_ui.h"
#define RTIF_SET_ALLOW_NEW_SENSORS(v)   rtifUiDiscoverSensors(v)
#define RTIF_SET_MODULE_MODE(i, v)      rtifUiSetModuleMode(i, v)
#define RTIF_CALIB_START()              rtifUiCalibrate(rtif::CALIB_STEP_START)
#define RTIF_LUA_CLEARED()              rtifUiLuaCleared()
#define RTIF_LUA_HAS_RUN(script)        rtifUiLuaHasRun(script)
#define RTIF_LUA_CYCLE_END()            rtifUiLuaOutputs()
#else
#define RTIF_SET_ALLOW_NEW_SENSORS(v)   allowNewSensors = v
#define RTIF_SET_MODULE_MODE(i, v)      moduleState[i].mode = v
#define RTIF_CALIB_START()
#define RTIF_LUA_CLEARED()
#define RTIF_LUA_HAS_RUN(script)
#define RTIF_LUA_CYCLE_END()
#endif

// Marks functions that must not run in the UI role; active in builds with
// assertions
#if defined(RTIF_ROLE_UI)
  #if defined(SIMU)
    #include <assert.h>
  #endif
  #define RTIF_RT_ONLY()                assert(false)
#else
  #define RTIF_RT_ONLY()
#endif
