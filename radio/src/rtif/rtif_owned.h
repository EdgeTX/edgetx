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

// The owned fields: values in the model that the RT changes while it runs.
// Both sides number all of them from 0 to OWNED_COUNT - 1.

#include "myeeprom.h"
#include "rtif/rtif_proto.h"

namespace rtif
{

constexpr int OWNED_COUNT = MAX_FLIGHT_MODES * (MAX_TRIMS + MAX_GVARS) +
                            MAX_LOGICAL_SWITCHES + MAX_OUTPUT_CHANNELS;

// The stored 16 bits, for a logical switch 0 or 1
uint16_t readOwned(const ModelCoreData& model, int index);
void writeOwned(ModelCoreData& model, int index, uint16_t raw);

// The same as in the messages. The entry must have passed ownedValueOk().
OwnedValue toOwnedValue(int index, uint16_t raw);
int ownedIndex(const OwnedValue& entry);

}  // namespace rtif
