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

void onBindMenuAfhds3(const char * result)
{
  uint8_t moduleIdx = CURRENT_MODULE_EDITED(menuVerticalPosition - HEADER_LINE);

  if (result == STR_AFHDS3_ONE_TO_ONE_TELEMETRY) {
    g_model.moduleData[EXTERNAL_MODULE].afhds3.telemetry = 1;
  }
  else if (result == STR_AFHDS3_ONE_TO_MANY) {
    g_model.moduleData[EXTERNAL_MODULE].afhds3.telemetry = 0;
  }
  else {
    return;
  }

  storageDirty(EE_MODEL);

  moduleState[moduleIdx].mode = MODULE_MODE_BIND;
}

void startBindMenuAfhds3(uint8_t moduleIdx)
{
  uint8_t selection = 0;
#if defined(AFHDS3)
  POPUP_MENU_ADD_ITEM(STR_AFHDS3_ONE_TO_ONE_TELEMETRY);
  POPUP_MENU_ADD_ITEM(STR_AFHDS3_ONE_TO_MANY);
#endif
  POPUP_MENU_SELECT_ITEM(selection);
  POPUP_MENU_START(onBindMenuAfhds3);
}

// Phy mode and region are sent to the module at bind time, and can't be
// changed while a receiver is connected (same as the colour UI)
static bool isAfhds3TypeEditable(uint8_t moduleIdx)
{
  return !afhds3::getConfig(moduleIdx)->others.isConnected;
}

void editAfhds3PhyMode(coord_t x, coord_t y, uint8_t moduleIdx,
                       LcdFlags attr, event_t event)
{
  auto& md = g_model.moduleData[moduleIdx];
  lcdDrawTextIndented(y, STR_TYPE);
  lcdDrawTextAtIndex(x, y, STR_AFHDS3_PHY_MODES, md.afhds3.phyMode, attr);
  if (attr && s_editMode > 0 && isAfhds3TypeEditable(moduleIdx)) {
    CHECK_INCDEC_MODELVAR_ZERO(event, md.afhds3.phyMode, afhds3::PHYMODE_MAX);
  }
}

void editAfhds3Region(coord_t x, coord_t y, uint8_t moduleIdx, LcdFlags attr,
                      event_t event)
{
  auto& md = g_model.moduleData[moduleIdx];
  // the module may report "free" (0), which isn't selectable: show as CE
  uint8_t idx = md.afhds3.emi > afhds3::LNK_ES_CE
                    ? md.afhds3.emi - afhds3::LNK_ES_CE
                    : 0;
  lcdDrawTextIndented(y, STR_REGION);
  lcdDrawTextAtIndex(x, y, STR_AFHDS3_REGIONS, idx, attr);
  if (attr && s_editMode > 0 && isAfhds3TypeEditable(moduleIdx)) {
    CHECK_INCDEC_MODELVAR(event, md.afhds3.emi, afhds3::LNK_ES_CE,
                          afhds3::LNK_ES_FCC);
  }
}

void editAfhds3Options(coord_t x, coord_t y, uint8_t moduleIdx, LcdFlags attr,
                       event_t event)
{
  lcdDrawTextIndented(y, STR_OPTIONS);
  lcdDrawText(x, y, STR_SET, attr);
  if (attr && event == EVT_KEY_BREAK(KEY_ENTER)) {
    // as on colour: make the receiver config match the selected phy mode
    afhds3::applyModelConfig(moduleIdx);
    g_moduleIdx = moduleIdx;
    pushMenu(menuModelAfhds3Options);
  }
}

void editAfhds3Sensors(coord_t x, coord_t y, uint8_t moduleIdx, LcdFlags attr,
                       event_t event)
{
  lcdDrawTextIndented(y, STR_TELEMETRY_SENSORS);
  lcdDrawText(x, y, STR_SET, attr);
  if (attr && event == EVT_KEY_BREAK(KEY_ENTER)) {
    g_moduleIdx = moduleIdx;
    pushMenu(menuModelAfhds3Sensors);
  }
}
