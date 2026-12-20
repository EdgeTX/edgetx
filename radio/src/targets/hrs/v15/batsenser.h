#pragma once

#include "definitions.h"

#include <stdint.h>

enum Bat6sInterfaceFunction {
  BAT6S_INTERFACE_FUNCTION_BATTERY_6S,
  BAT6S_INTERFACE_FUNCTION_DIGITAL_INPUT,
  BAT6S_INTERFACE_FUNCTION_DIGITAL_AUX,
  BAT6S_INTERFACE_FUNCTION_LAST =
  BAT6S_INTERFACE_FUNCTION_DIGITAL_AUX
};

#if defined(__cplusplus)
extern "C" {
#endif

void v15BatterySensorInit(void);
/** Re-enable EXT pack/CSD203 sense after EXT +5V tools.
 *  Skips while any EXT tool/Auto session is still active.
 *  Independent of TX main battery (ADC / getBatteryVoltage).
 */
void v15BatterySensorResumeAfterExtPort(void);
void v15BatterySensorTask(void);

// CSD203 on the EXT battery port. It answers only while the port is powered:
// probed again at most every second after an error (or now after Reprobe).
void v15Csd203Reprobe(void);
bool v15Csd203Ready(void);
bool v15Csd203ReadVoltage(uint16_t* mv);  // false on error
bool v15Csd203ReadCurrent(int16_t* ma);   // false on error

uint16_t Getbatsenservol(void);
int16_t Getbatsensercurrent(void);

uint16_t v15BatteryCellVoltage(uint8_t cell_num);
uint16_t v15BatterySystemVoltage(void);
int16_t v15BatterySystemCurrent(void);
uint8_t v15BatteryDetectedCells(void);
bool v15BatteryCell1Present(void);

bool v15BatteryUiTriggerPending(void);
void v15BatteryUiAcknowledgeTrigger(void);

void v15BatteryUiTask(void);

#if defined(__cplusplus)
}
#endif
