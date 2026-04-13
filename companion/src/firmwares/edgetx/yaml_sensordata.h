/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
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

#include "yaml_ops.h"
#include "sensordata.h"

#include <string>

// Sensor context: set before encoding/decoding a model so that
// sensor reference helpers can resolve identity-based refs.
void setSensorContext(const SensorData* sensors, int count);
void clearSensorContext();
const SensorData* sensorContext();
int sensorContextCount();

// Parse "Proto-0xHHHH-S" → (protocol, id, subid).  Returns true if valid.
bool parseSensorIdentityKey(const std::string& key,
                            unsigned int& protocol,
                            unsigned int& id,
                            unsigned int& subid);

// Format a SensorData identity as "Proto-0xHHHH-S".
// Returns empty string if protocol is unknown (0).
std::string formatSensorIdentityKey(unsigned int protocol,
                                    unsigned int id,
                                    unsigned int subid);

// Find sensor index by identity in the current sensor context.
// Returns -1 if not found.
int findSensorByIdentity(const SensorData* sensors, int count,
                          unsigned int protocol, unsigned int id,
                          unsigned int subid);

// Resolve a sensor reference that may be identity ("Proto-0xHHHH-S")
// or a legacy numeric string ("N").  Returns 0-based index, or -1.
int resolveSensorRef(const std::string& val,
                     const SensorData* sensors, int count);

namespace YAML
{
template <>
struct convert<SensorData> {
  static Node encode(const SensorData& rhs);
  static bool decode(const Node& node, SensorData& rhs);
};
}  // namespace YAML
