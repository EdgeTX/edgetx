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

// The role comes from CMake SPLIT_ROLE: RTIF_ROLE_RT, RTIF_ROLE_UI or, for NONE,
// neither of them

#if defined(RTIF_ROLE_RT) && defined(RTIF_ROLE_UI)
#error "only one RTIF role"
#endif
#if defined(RTIF_ROLE_RT) && (defined(LUA) || defined(DANGEROUS_MODULE_FUNCTIONS))
#error "RT role requires LUA and DANGEROUS_MODULE_FUNCTIONS off"
#endif

// The simulator stands in for the hardware. The program that runs the RT on a
// PC is a SIMU build too, but does the same as a radio.
#if defined(SIMU) && !defined(RTIF_ROLE_RT)
#define SIMU_HARDWARE
#endif
