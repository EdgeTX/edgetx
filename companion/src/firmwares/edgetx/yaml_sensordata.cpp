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

#include "yaml_sensordata.h"

#include <cstdlib>
#include <sstream>
#include <iomanip>

// --- Sensor context (global, set during model encode/decode) ---

static const SensorData* g_sensorContext = nullptr;
static int g_sensorContextCount = 0;

void setSensorContext(const SensorData* sensors, int count)
{
  g_sensorContext = sensors;
  g_sensorContextCount = count;
}

void clearSensorContext()
{
  g_sensorContext = nullptr;
  g_sensorContextCount = 0;
}

const SensorData* sensorContext()
{
  return g_sensorContext;
}

int sensorContextCount()
{
  return g_sensorContextCount;
}

// --- Protocol short-name table (must match firmware telemetryProtocolShortName) ---

static const YamlLookupTable sensorType = {
    {SensorData::TELEM_TYPE_CUSTOM, "TYPE_CUSTOM"},
    {SensorData::TELEM_TYPE_CALCULATED, "TYPE_CALCULATED"},
};

// Must match firmware telemetryProtocolShortName() values
static const YamlLookupTable sensorProtocol = {
    {0,  "Sport"},
    {1,  "FrD"},
    {2,  "FrD2"},
    {3,  "CRSF"},
    {4,  "Spek"},
    {5,  "IBus"},
    {6,  "Hitec"},
    {7,  "HoTT"},
    {8,  "MLnk"},
    {9,  "Multi"},
    {10, "AFHD3"},
    {11, "Ghost"},
    {12, "NV14"},
    {13, "DSMP"},
    {14, "Lua"},
};

static const YamlLookupTable sensorFormula = {
    {SensorData::TELEM_FORMULA_ADD, "FORMULA_ADD"},
    {SensorData::TELEM_FORMULA_AVERAGE, "FORMULA_AVERAGE"},
    {SensorData::TELEM_FORMULA_MIN, "FORMULA_MIN"},
    {SensorData::TELEM_FORMULA_MAX, "FORMULA_MAX"},
    {SensorData::TELEM_FORMULA_MULTIPLY, "FORMULA_MULTIPLY"},
    {SensorData::TELEM_FORMULA_TOTALIZE, "FORMULA_TOTALIZE"},
    {SensorData::TELEM_FORMULA_CELL, "FORMULA_CELL"},
    {SensorData::TELEM_FORMULA_CONSUMPTION, "FORMULA_CONSUMPTION"},
    {SensorData::TELEM_FORMULA_DIST, "FORMULA_DIST"},
};

// --- Identity key helpers ---

bool parseSensorIdentityKey(const std::string& key,
                            unsigned int& protocol,
                            unsigned int& id,
                            unsigned int& subid)
{
  // Format: "Proto-0xHHHH-S"
  auto sep1 = key.find('-');
  if (sep1 == std::string::npos || sep1 == 0) return false;

  auto sep2 = key.find('-', sep1 + 1);
  if (sep2 == std::string::npos || sep2 == sep1 + 1) return false;

  // Lookup protocol name
  std::string protoStr = key.substr(0, sep1);
  int protoVal = -1;
  for (const auto& entry : sensorProtocol) {
    if (entry.second == protoStr) {
      protoVal = entry.first;
      break;
    }
  }
  if (protoVal < 0) return false;

  // Parse id (supports 0x hex prefix)
  std::string idStr = key.substr(sep1 + 1, sep2 - sep1 - 1);
  char* endp = nullptr;
  unsigned long idVal = strtoul(idStr.c_str(), &endp, 0);
  if (endp == idStr.c_str()) return false;

  // Parse subId
  std::string subStr = key.substr(sep2 + 1);
  if (subStr.empty()) return false;
  unsigned long subVal = strtoul(subStr.c_str(), &endp, 10);
  if (endp == subStr.c_str()) return false;

  protocol = (unsigned int)protoVal;
  id = (unsigned int)idVal;
  subid = (unsigned int)subVal;
  return true;
}

std::string formatSensorIdentityKey(unsigned int protocol,
                                    unsigned int id,
                                    unsigned int subid)
{
  // Lookup protocol name
  std::string protoStr;
  for (const auto& entry : sensorProtocol) {
    if (entry.first == (int)protocol) {
      protoStr = entry.second;
      break;
    }
  }
  if (protoStr.empty()) return {};

  std::ostringstream oss;
  oss << protoStr << "-0x"
      << std::uppercase << std::hex << std::setw(4) << std::setfill('0') << id
      << "-" << std::dec << subid;
  return oss.str();
}

int findSensorByIdentity(const SensorData* sensors, int count,
                          unsigned int protocol, unsigned int id,
                          unsigned int subid)
{
  if (!sensors) return -1;
  for (int i = 0; i < count; i++) {
    if (sensors[i].protocol == protocol &&
        sensors[i].id == id &&
        sensors[i].subid == subid)
      return i;
  }
  return -1;
}

int resolveSensorRef(const std::string& val,
                     const SensorData* sensors, int count)
{
  if (val.empty()) return -1;

  // Try numeric first
  if (val[0] >= '0' && val[0] <= '9') {
    char* endp = nullptr;
    long idx = strtol(val.c_str(), &endp, 10);
    if (endp != val.c_str() && idx >= 0)
      return (int)idx;
    return -1;
  }

  // Identity format
  unsigned int protocol, id, subid;
  if (parseSensorIdentityKey(val, protocol, id, subid))
    return findSensorByIdentity(sensors, count, protocol, id, subid);

  return -1;
}

// --- Encode a 1-based sensor reference as identity or numeric ---
static std::string encodeSensorRef1Based(unsigned int val1,
                                         const SensorData* sensors, int count)
{
  if (!val1) return "0";
  unsigned int idx = val1 - 1;
  if (sensors && (int)idx < count && sensors[idx].protocol != 0) {
    return formatSensorIdentityKey(sensors[idx].protocol,
                                   sensors[idx].id,
                                   sensors[idx].subid);
  }
  return std::to_string(val1);
}

// --- Decode a 1-based sensor reference (identity or numeric) ---
static unsigned int decodeSensorRef1Based(const YAML::Node& node,
                                          const SensorData* sensors, int count)
{
  if (!node || !node.IsScalar()) return 0;
  std::string val = node.Scalar();
  if (val.empty() || val == "0") return 0;

  // Try identity first if not purely numeric
  if (!(val[0] >= '0' && val[0] <= '9')) {
    int idx = resolveSensorRef(val, sensors, count);
    if (idx >= 0) return (unsigned int)(idx + 1);
    return 0;
  }

  // Numeric
  return (unsigned int)std::stoi(val);
}

// --- Decode a signed 1-based formula source (identity or numeric) ---
static int decodeSignedSensorRef1Based(const YAML::Node& node,
                                       const SensorData* sensors, int count)
{
  if (!node || !node.IsScalar()) return 0;
  std::string val = node.Scalar();
  if (val.empty() || val == "0") return 0;

  int sign = 1;
  std::string ref = val;
  if (ref[0] == '-') { sign = -1; ref = ref.substr(1); }

  if (!(ref[0] >= '0' && ref[0] <= '9')) {
    int idx = resolveSensorRef(ref, sensors, count);
    if (idx >= 0) return sign * (idx + 1);
    return 0;
  }

  return std::stoi(val);
}

// --- Encode a signed 1-based formula source ---
static std::string encodeSignedSensorRef1Based(int val,
                                               const SensorData* sensors,
                                               int count)
{
  if (val == 0) return "0";
  std::string result;
  if (val < 0) result = "-";
  unsigned int idx = (unsigned int)(abs(val) - 1);
  if (sensors && (int)idx < count && sensors[idx].protocol != 0) {
    result += formatSensorIdentityKey(sensors[idx].protocol,
                                      sensors[idx].id,
                                      sensors[idx].subid);
  } else {
    // Strip the sign we added and use raw numeric
    return std::to_string(val);
  }
  return result;
}

namespace YAML
{
Node convert<SensorData>::encode(const SensorData& rhs)
{
  Node node;
  const SensorData* ctx = g_sensorContext;
  int ctxCount = g_sensorContextCount;

  node["type"] = LookupValue(sensorType, rhs.type);

  Node cfg;
  if (rhs.type == SensorData::TELEM_TYPE_CUSTOM) {
    // When protocol is known the identity fields (id, subId, protocol)
    // are encoded in the map key — suppress them from the body to match
    // firmware output.  When protocol is 0 (legacy) include them.
    if (rhs.protocol == 0) {
      node["id1"]["id"] = rhs.id;
      node["subId"] = rhs.subid;
    }

    node["id2"]["instance"] = rhs.instance;
    cfg["custom"]["ratio"] = rhs.ratio;
    cfg["custom"]["offset"] = rhs.offset;
  } else {
    if (rhs.persistent) {
      node["persistent"] = 1;
      node["id1"]["persistentValue"] = rhs.persistentValue;
    }

    node["id2"]["formula"] = LookupValue(sensorFormula, rhs.formula);

    switch (rhs.formula) {
      case SensorData::TELEM_FORMULA_CELL:
        cfg["cell"]["source"] = encodeSensorRef1Based(rhs.source, ctx, ctxCount);
        cfg["cell"]["index"] = rhs.index;
        break;
      case SensorData::TELEM_FORMULA_ADD:
      case SensorData::TELEM_FORMULA_AVERAGE:
      case SensorData::TELEM_FORMULA_MULTIPLY:
      case SensorData::TELEM_FORMULA_MIN:
      case SensorData::TELEM_FORMULA_MAX: {
        Node sources;
        for (int i = 0; i < 4; i++) {
          if (rhs.sources[i]) {
            sources[std::to_string(i)]["val"] =
                encodeSignedSensorRef1Based(rhs.sources[i], ctx, ctxCount);
          }
        }
        cfg["calc"]["sources"] = sources;
      } break;
      case SensorData::TELEM_FORMULA_DIST:
        if (rhs.gps) {
          cfg["dist"]["gps"] = encodeSensorRef1Based(rhs.gps, ctx, ctxCount);
        }
        if (rhs.alt) {
          cfg["dist"]["alt"] = encodeSensorRef1Based(rhs.alt, ctx, ctxCount);
        }
        break;
      case SensorData::TELEM_FORMULA_CONSUMPTION:
      case SensorData::TELEM_FORMULA_TOTALIZE:
        cfg["consumption"]["source"] = encodeSensorRef1Based(rhs.amps, ctx, ctxCount);
      default:
        break;
    }
  }

  node["label"] = rhs.label;
  node["unit"] = rhs.unit;
  node["prec"] = rhs.prec;
  node["autoOffset"] = (int)rhs.autoOffset;
  node["filter"] = (int)rhs.filter;
  node["logs"] = (int)rhs.logs;
  node["persistent"] = (int)rhs.persistent;
  node["onlyPositive"] = (int)rhs.onlyPositive;

  if (cfg && cfg.IsMap()) {
    node["cfg"] = cfg;
  }
  return node;
}

bool convert<SensorData>::decode(const Node& node, SensorData& rhs)
{
  const SensorData* ctx = g_sensorContext;
  int ctxCount = g_sensorContextCount;

  node["type"] >> sensorType >> rhs.type;
  if (node["id1"]) {
    Node id1 = node["id1"];
    id1["id"] >> rhs.id;
    id1["persistentValue"] >> rhs.persistentValue;
  }
  node["subId"] >> rhs.subid;
  node["protocol"] >> sensorProtocol >> rhs.protocol;
  if (node["id2"]) {
    Node id2 = node["id2"];
    id2["instance"] >> rhs.instance;
    id2["formula"] >> sensorFormula >> rhs.formula;
  }

  if (rhs.type == SensorData::TELEM_TYPE_CUSTOM) {
    rhs.rxIdx = (rhs.instance >> 5) & 0x03;     // 2 bits Rx idx
    rhs.moduleIdx = (rhs.instance >> 7) & 0x1;  // 1 bit module idx
  }

  node["label"] >> rhs.label;
  node["unit"] >> rhs.unit;
  node["prec"] >> rhs.prec;
  node["autoOffset"] >> rhs.autoOffset;
  node["filter"] >> rhs.filter;
  node["logs"] >> rhs.logs;
  node["persistent"] >> rhs.persistent;
  node["onlyPositive"] >> rhs.onlyPositive;

  if (node["cfg"]) {
    Node cfg = node["cfg"];
    if (cfg.IsMap()) {
      if (cfg["custom"]) {
        Node custom = cfg["custom"];
        if (custom.IsMap()) {
          custom["ratio"] >> rhs.ratio;
          custom["offset"] >> rhs.offset;
        }
      } else if (cfg["cell"]) {
        Node cell = cfg["cell"];
        if (cell.IsMap()) {
          rhs.source = decodeSensorRef1Based(cell["source"], ctx, ctxCount);
          cell["index"] >> rhs.index;
        }
      } else if (cfg["calc"]) {
        Node calc = cfg["calc"];
        if (calc.IsMap() && calc["sources"]) {
          Node sources = calc["sources"];
          if (sources.IsMap()) {
            for (const auto& elmt : sources) {
              int idx = -1;
              try { idx = std::stoi(elmt.first.Scalar()); } catch (...) {}
              if (idx >= 0 && idx < 4) {
                if (elmt.second.IsMap() && elmt.second["val"]) {
                  rhs.sources[idx] = decodeSignedSensorRef1Based(
                      elmt.second["val"], ctx, ctxCount);
                }
              }
            }
          }
        }
      } else if (cfg["consumption"]) {
        Node consumption = cfg["consumption"];
        if (consumption.IsMap()) {
          rhs.amps = decodeSensorRef1Based(consumption["source"], ctx, ctxCount);
        }
      } else if (cfg["dist"]) {
        Node dist = cfg["dist"];
        if (dist.IsMap()) {
          rhs.gps = decodeSensorRef1Based(dist["gps"], ctx, ctxCount);
          rhs.alt = decodeSensorRef1Based(dist["alt"], ctx, ctxCount);
        }
      }
    }
  }

  return true;
}
}  // namespace YAML
