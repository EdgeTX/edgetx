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

// Data layout of the split builds. The RT and the UI are different boards but
// exchange the model and the radio settings as structs, so the layout must not
// depend on the board. Included by data_layout.h only; includes nothing.

// The largest counts of all radios
#define DATA_COLORLCD
#define DATA_COLORLCD_SENSORS 99
#define DATA_GVARS 15
#define DATA_TRIMS 8
#define DATA_FUNCTION_SWITCHES 8
#define DATA_FUNCTION_SWITCH_GROUPS 4
#define DATA_FLEX_SWITCHES 4

// Hardware features. Those that are not listed have no sources and settings in
// a split radio. FUNC_TEST is off in debug builds too, so that they fit a
// release build of the other role.
#define DATA_HAPTIC
#define DATA_UART_SAMPLE_MODE
#define DATA_STICK_DEAD_ZONE

// Marks what exists only in this layout. The settings of the status LED are always
// in it, the sources of a module battery sensor never.
#define DATA_SPLIT
