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

#include "gtests.h"
#include "mixes.h"
#include "expos.h"
#include "curves.h"
#include "customfn.h"
#include "logicalsw.h"

class SpecialFunctionsTest : public EdgeTxTest {};

TEST_F(SpecialFunctionsTest, SwitchFiledSize)
{
  // test that SwitchRef can round-trip through the swtch field
  auto trainerRef = SwitchRef_(SWITCH_TYPE_TRAINER, 0);
  (*customFnAllocAt(0)).swtch = trainerRef;
  EXPECT_EQ((*customFnAddress(0)).swtch, trainerRef)
      << "CustomFunctionData.swtch member cannot hold SWITCH_TYPE_TRAINER";

  auto trainerInv = SwitchRef_(SWITCH_TYPE_TRAINER, 0, SWITCH_FLAG_INVERTED);
  (*customFnAddress(0)).swtch = trainerInv;
  EXPECT_EQ((*customFnAddress(0)).swtch, trainerInv)
      << "CustomFunctionData.swtch member cannot hold inverted SWITCH_TYPE_TRAINER";
}

TEST_F(SpecialFunctionsTest, FlightReset)
{
  // Moved from mixer to UI task

  // int sw;
  // for (sw = 0; sw < switchGetMaxAllSwitches(); sw += 1)
  //   if (g_model.getSwitchType(sw) == SWITCH_3POS)
  //     break;
  // int swPos = (sw * 3) + SWSRC_FIRST_SWITCH;

  // g_model.customFn[0].swtch = swPos;
  // g_model.customFn[0].func = FUNC_RESET;
  // g_model.customFn[0].all.val.value = FUNC_RESET_FLIGHT;
  // g_model.customFn[0].active = true;

  // mainRequestFlags = 0;
  // simuSetSwitch(sw, 0);
  // EXPECT_FALSE(getSwitch(swPos));

  // evalFunctions(g_model.customFn, modelFunctionsContext);
  // EXPECT_FALSE((bool)(mainRequestFlags & (1 << REQUEST_FLIGHT_RESET)));

  // // now trigger SA0
  // simuSetSwitch(sw, -1);
  // EXPECT_TRUE(getSwitch(swPos));

  // // flightReset() should be called
  // evalFunctions(g_model.customFn, modelFunctionsContext);
  // EXPECT_TRUE((bool)(mainRequestFlags & (1 << REQUEST_FLIGHT_RESET)));

  // // now reset mainRequestFlags, and it should stay reset (flightReset() should not be called again)
  // mainRequestFlags = 0;
  // evalFunctions(g_model.customFn, modelFunctionsContext);
  // EXPECT_FALSE((bool)(mainRequestFlags & (1 << REQUEST_FLIGHT_RESET)));
}

#if defined(GVARS)
// Only L40 and SF61 set up: state is reached by number, not by position
TEST_F(SpecialFunctionsTest, GapsEvaluateByNumber)
{
  int sw = findHwSwitch(SWITCH_3POS);
  if (sw < 0) return;
  simuSetSwitch(sw, 0);

  LogicalSwitchData* ls = lswAllocAt(39);
  ASSERT_NE(ls, nullptr);
  ls->func = LS_FUNC_AND;  // second operand empty = on
  ls->v1.swtch = SwitchRef_(SWITCH_TYPE_SWITCH, (uint16_t)(sw * 3));

  CustomFunctionData* cfn = customFnAllocAt(60);
  ASSERT_NE(cfn, nullptr);
  cfn->swtch = SwitchRef_(SWITCH_TYPE_LOGICAL, 39);
  cfn->func = FUNC_ADJUST_GVAR;
  cfn->all.mode = FUNC_ADJUST_GVAR_INCDEC;
  cfn->all.param = 0;  // GV1
  cfn->all.val.value = -1;
  cfn->active = true;
  ASSERT_EQ(lswEntryCount(), 1);
  ASSERT_EQ(customFnEntryCount(), 1);

  logicalSwitchesReset();
  GVAR_VALUE(0, 0) = 10;
  evalLogicalSwitches(true);
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_FALSE(getSwitch(SwitchRef_(SWITCH_TYPE_LOGICAL, 39)));
  EXPECT_EQ(GVAR_VALUE(0, 0), 10);

  simuSetSwitch(sw, -1);  // L40 on
  evalLogicalSwitches(true);
  EXPECT_TRUE(getSwitch(SwitchRef_(SWITCH_TYPE_LOGICAL, 39)));
  EXPECT_FALSE(getSwitch(SwitchRef_(SWITCH_TYPE_LOGICAL, 0)));
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_EQ(GVAR_VALUE(0, 0), 9);
  EXPECT_TRUE(modelFunctionsContext.isFunctionSwitchActive(60));
  EXPECT_FALSE(modelFunctionsContext.isFunctionSwitchActive(0));

  // edge only: no repeat while L40 stays on
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_EQ(GVAR_VALUE(0, 0), 9);
}

TEST_F(SpecialFunctionsTest, GvarsInc)
{
  int sw = findHwSwitch(SWITCH_3POS);
  if (sw < 0) return;
  auto swRef = SwitchRef_(SWITCH_TYPE_SWITCH, (uint16_t)(sw * 3));

  simuSetSwitch(sw, 0);    // SA-

  (*customFnAllocAt(0)).swtch = swRef;
  (*customFnAddress(0)).func = FUNC_ADJUST_GVAR;
  (*customFnAddress(0)).all.mode = FUNC_ADJUST_GVAR_INCDEC;
  (*customFnAddress(0)).all.param = 0; // GV1
  (*customFnAddress(0)).all.val.value = -1;   // inc/dec value
  (*customFnAddress(0)).active = true;

  GVAR_VALUE(0, 0) = 10;  // GV1 = 10;
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_EQ(GVAR_VALUE(0, 0), 10);

  // now trigger SA0
  simuSetSwitch(sw, -1);  // SAdown
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_EQ(GVAR_VALUE(0, 0), 9);
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_EQ(GVAR_VALUE(0, 0), 9);

  simuSetSwitch(sw, 0);    // SA-
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_EQ(GVAR_VALUE(0, 0), 9);

  simuSetSwitch(sw, -1);  // SAdown
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_EQ(GVAR_VALUE(0, 0), 8);
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_EQ(GVAR_VALUE(0, 0), 8);

  simuSetSwitch(sw, 0);    // SA-
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_EQ(GVAR_VALUE(0, 0), 8);

  (*customFnAddress(0)).all.val.value = 10;   // inc/dec value

  simuSetSwitch(sw, -1);  // SAdown
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_EQ(GVAR_VALUE(0, 0), 18);
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_EQ(GVAR_VALUE(0, 0), 18);

  simuSetSwitch(sw, 0);    // SA-
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_EQ(GVAR_VALUE(0, 0), 18);

  simuSetSwitch(sw, -1);  // SAdown
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_EQ(GVAR_VALUE(0, 0), 28);
  evalFunctions(customFnEntries(), customFnEntryCount(), modelFunctionsContext);
  EXPECT_EQ(GVAR_VALUE(0, 0), 28);
}
#endif // #if defined(GVARS)
