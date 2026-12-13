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
 
#include "stm32_adc.h"
#include "stm32_gpio.h"
#include "stm32_gpio_driver.h"
#include "stm32_i2c_driver.h"
#include "stm32_hal.h"
#include "stm32_ws2812.h"
#include "stm32_spi.h"
#include "vs1053b.h"

#include "flash_driver.h"
#include "extflash_driver.h"

#include "board.h"
#include "boards/generic_stm32/module_ports.h"
#include "boards/generic_stm32/rgb_leds.h"
#include "bsp_io.h"

#include "hal/adc_driver.h"
#include "hal/trainer_driver.h"
#include "hal/rotary_encoder.h"
#include "hal/switch_driver.h"
#include "hal/abnormal_reboot.h"
#include "hal/watchdog_driver.h"
#include "hal/usb_driver.h"
#include "hal/gpio.h"

#include "globals.h"
#include "sdcard.h"
#include "debug.h"

#if !defined(RADIO_G11P)
#include "flysky_gimbal_driver.h"
#endif
#include "timers_driver.h"

#include "battery_driver.h"

#include "bitmapbuffer.h"
#include "colors.h"


#if defined(HARDWARE_TOUCH)
#include "touch_driver.h"
#endif

#include <string.h>

// common ADC driver
extern const etx_hal_adc_driver_t _adc_driver;

// RGB LED timer
extern const stm32_pulse_timer_t _led_timer;

#if defined(SEMIHOSTING)
extern "C" void initialise_monitor_handles();
#endif

#if defined(SPI_FLASH)
extern "C" void flushFTL();
#endif

#if defined(RADIO_G11P)
// G11P: internal RF module (M0) power is on RF_PWR_ON (PE.05); there is no
// external module bay and no expander.
void INTERNAL_MODULE_ON()
{
#if defined(BOOT)
  gpio_set(RF_PWR_ON_GPIO);
#else
  gpio_clear(RF_PWR_ON_GPIO); // JP stock: mode 1 enters operation with PE5 low
#endif
}

void INTERNAL_MODULE_OFF()
{
#if defined(BOOT)
  gpio_clear(RF_PWR_ON_GPIO);
#else
  gpio_set(RF_PWR_ON_GPIO);
#endif
}

void EXTERNAL_MODULE_ON()
{
}

void EXTERNAL_MODULE_OFF()
{
}
#else
void INTERNAL_MODULE_ON()
{
  bsp_output_clear(BSP_INT_PWR);
}

void INTERNAL_MODULE_OFF()
{
  bsp_output_set(BSP_INT_PWR);
}

void EXTERNAL_MODULE_ON()
{
  bsp_output_clear(BSP_EXT_PWR);
}

void EXTERNAL_MODULE_OFF()
{
  bsp_output_set(BSP_EXT_PWR);
}
#endif

static stm32_spi_t audioSpi =
{
    .SPIx = AUDIO_SPI,
    .SCK = AUDIO_SPI_SCK_GPIO,
    .MISO = AUDIO_SPI_MISO_GPIO,
    .MOSI = AUDIO_SPI_MOSI_GPIO,
    .CS = AUDIO_CS_GPIO,
    .DMA = AUDIO_SPI_DMA,
    .txDMA_PeriphRequest = AUDIO_SPI_DMA_REQ,
    .txDMA_Stream = AUDIO_SPI_DMA_STREAM,
};

static void audio_set_rst_pin(bool set)
{
#if defined(RADIO_G11P)
  gpio_write(AUDIO_RST_GPIO, set);
#else
  if (set) {
    bsp_output_set(BSP_AUDIO_RST);
  } else {
    bsp_output_clear(BSP_AUDIO_RST);
  }
#endif
}

static void audio_set_mute_pin(bool set)
{
#if defined(INVERTED_MUTE_PIN)
  set = !set;  
#endif
#if defined(RADIO_G11P)
  gpio_write(AUDIO_MUTE_GPIO, set);
#else
  if (set) {
    bsp_output_set(BSP_PA_NMUTE);
  } else {
    bsp_output_clear(BSP_PA_NMUTE);
  }
#endif
}

static vs1053b_t audioConfig =
{
  .spi = &audioSpi,
  .XDCS = AUDIO_XDCS_GPIO,
  .DREQ = AUDIO_DREQ_GPIO,
  .set_rst_pin = audio_set_rst_pin,
  .set_mute_pin = audio_set_mute_pin,
  .mute_delay_ms = AUDIO_MUTE_DELAY,
  .unmute_delay_ms = AUDIO_UNMUTE_DELAY,
};

void audioInit(){
  // assume BSP IO is already init
  vs1053b_init(&audioConfig);
}

void boardBLEarlyInit()
{
  timersInit();
#if defined(RADIO_G11P)
  // direct GPIO (no expander): LCD reset / chip-select
  gpio_init(LCD_NRST_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  gpio_set(LCD_NRST_GPIO);
  gpio_init(GPIO_PIN(GPIOH, 8), GPIO_OUT, GPIO_PIN_SPEED_LOW);
  gpio_set(GPIO_PIN(GPIOH, 8));
#else
  bsp_io_init();
#endif
}

void boardBLPreJump()
{
  ExtFLASH_Init();
  SDRAM_Init();

#if defined(RADIO_G11P)
  // ADC1 was initialised by g11p_key_driver for the K1+K4 boot check
  LL_ADC_Disable(ADC_MAIN);
#endif

  // Stop 1ms timer
  MS_TIMER->CR1 &= ~TIM_CR1_CEN;
}

void boardBLInit()
{
  ExtFLASH_Init();
  SDRAM_Init();

  // register external FLASH for DFU
  usbRegisterDFUMedia((void*)extflash_dfu_media);

  // register internal & external FLASH for UF2
  flashRegisterDriver(FLASH_BANK1_BASE, BOOTLOADER_SIZE, &stm32_flash_driver);
  flashRegisterDriver(QSPI_BASE, 8 * 1024 * 1024, &extflash_driver);
}

#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
#include "g11p_inputs.h"
#include "g11p_stock_diag.h"
#include "g11p_charge_control.h"
#include "g11p_charge_screen.h"
#include "g11p_charge_pin.h"
#include "g11p_standby_wake.h"
#include "g11p_standby_gauge.h"
#include "g11p_standby_voltage.h"
#include "g11p_standby_meter.h"
static g11p_meter::StandbyMeter standbyMeter;
static g11p_charge::Control<g11p_charge_pin::Pin> charge;
static const g11p_passive::Trace& passive = charge.trace;
static void g11pPassiveLeave(uint32_t now, g11p_passive::Reason why)
{
  charge.leave(now, why);
}

// Board strap inputs (pull-down): B7=bit0, E6=bit1, I9=bit2.
// Touch boards can share E6/I9. Never take over AF/output, pull-up or locked pins.
static int standbyStrapId()
{
#if defined(HARDWARE_TOUCH)
  return -1;
#else
  GPIO_TypeDef* const ports[] = {GPIOB, GPIOE, GPIOI};
  const unsigned pins[] = {7, 6, 9};
  unsigned modes[3], pulls[3];
  constexpr uint32_t clocks = RCC_AHB4ENR_GPIOBEN | RCC_AHB4ENR_GPIOEEN | RCC_AHB4ENR_GPIOIEN;
  if ((RCC->AHB4ENR & clocks) != clocks) return -1;
  for (unsigned i = 0; i < 3; ++i) {
    unsigned s = pins[i] * 2;
    modes[i] = (ports[i]->MODER >> s) & 3;
    pulls[i] = (ports[i]->PUPDR >> s) & 3;
    if ((modes[i] != 3 && modes[i] != 0) || (pulls[i] != 0 && pulls[i] != 2) ||
        (ports[i]->LCKR & (1u << pins[i]))) return -1;
  }
  for (unsigned i = 0; i < 3; ++i) {
    unsigned s = pins[i] * 2, mask = 3u << s;
    MODIFY_REG(ports[i]->PUPDR, mask, 2u << s);
    CLEAR_BIT(ports[i]->MODER, mask); // input; never touch ODR/BSRR
  }
  unsigned first = 0, changed = 0;
  for (unsigned k = 0; k < 8; ++k) {
    delay_ms(1);
    unsigned bits = 0;
    for (unsigned i = 0; i < 3; ++i) bits |= ((ports[i]->IDR >> pins[i]) & 1u) << i;
    if (!k) first = bits;
    changed |= first ^ bits;
  }
  for (unsigned i = 0; i < 3; ++i) {
    unsigned s = pins[i] * 2, mask = 3u << s;
    MODIFY_REG(ports[i]->MODER, mask, modes[i] << s);
    MODIFY_REG(ports[i]->PUPDR, mask, pulls[i] << s);
  }
  return g11pStrapId(first, changed, true);
#endif
}
static int chargeStrapId = -1;
// The sole ADC owner before the mixer starts; reuse its initialized driver if
// the user leaves standby. Ordinary boot keeps the existing init location.
static bool standbyAdcReady;
static bool finishStockDiag();
static bool readStandbyInputs()
{
  const uint32_t previous = g11pInputPublication;
  return standbyAdcReady && finishStockDiag() && adcRead() && g11pInputPublication != previous;
}

static unsigned standbyCV(bool fresh)
{
  if (!fresh || adcGetMaxInputs(ADC_INPUT_VBAT) != 1) return 0;
  const uint16_t raw = adcGetInputValue(ADC_INPUT_VBAT, 0);
  const auto gauge = g11pStandbyGauge(raw, fresh, ANALOG_SCALE, BATTERY_DIVIDER,
                                      BATTERY_MIN * 10, BATTERY_MAX * 10);
  return g11p_standby_voltage::calibrate(raw, gauge.centivolts);
}

int g11pStandbyPercent()
{
  return passive.stop == g11p_passive::Reason::none ? standbyMeter.value() : -1;
}
// Sample PC1/PC0 in one injected group, without borrowing normal DMA ranks.
// This runs synchronously in standby, after the regular DMA read returns.
static struct {
  bool pending;
  uint32_t pcsel, smpr2, cfgr;
} injectedSave;
static bool finishStockDiag()
{
  if (!injectedSave.pending) return true;
  if (ADC3->CR & (ADC_CR_ADSTART | ADC_CR_JADSTART)) return false;
  ADC3->JSQR = 0;
  ADC3->ISR = ADC_ISR_JEOS | ADC_ISR_JEOC | ADC_ISR_JQOVF;
  MODIFY_REG(ADC3->SMPR2, ADC_SMPR2_SMP10 | ADC_SMPR2_SMP11, injectedSave.smpr2);
  MODIFY_REG(ADC3->PCSEL, 3u << 10, injectedSave.pcsel);
  MODIFY_REG(ADC3->CFGR, ADC_CFGR_JQDIS, injectedSave.cfgr);
  injectedSave.pending = false;
  return true;
}
G11pStockDiag g11pReadStockDiag()
{
  G11pStockDiag d;
  d.id = chargeStrapId;
  if (!standbyAdcReady || !finishStockDiag()) return d;
  // Refuse rather than changing PC0/PC1 pinmux or sharing an injected user.
  if ((GPIOC->MODER & 15u) != 15u || (GPIOC->PUPDR & 15u) != 0 ||
      (ADC3->CR & (ADC_CR_ADEN | ADC_CR_ADSTART | ADC_CR_JADSTART)) != ADC_CR_ADEN ||
      ADC3->JSQR || (ADC3->IER & (ADC_IER_JEOCIE | ADC_IER_JEOSIE | ADC_IER_JQOVFIE)) ||
      (ADC3->CFGR & (ADC_CFGR_JAUTO | ADC_CFGR_JDISCEN)) || (ADC3->CFGR2 & ADC_CFGR2_JOVSE) ||
      (ADC3->DIFSEL & (3u << 10))) return d;
  auto& save = injectedSave;
  save.pcsel = ADC3->PCSEL & (3u << 10);
  save.smpr2 = ADC3->SMPR2 & (ADC_SMPR2_SMP10 | ADC_SMPR2_SMP11);
  save.cfgr = ADC3->CFGR & ADC_CFGR_JQDIS;
  save.pending = true;
  SET_BIT(ADC3->CFGR, ADC_CFGR_JQDIS);
  SET_BIT(ADC3->PCSEL, 3u << 10);
  SET_BIT(ADC3->SMPR2, ADC_SMPR2_SMP10 | ADC_SMPR2_SMP11); // long sampling for divider inputs
  constexpr uint32_t seq = 1u | (11u << ADC_JSQR_JSQ1_Pos) | (10u << ADC_JSQR_JSQ2_Pos);
  ADC3->JSQR = seq;
  for (unsigned i = 0; i < 10 && ADC3->JSQR == seq && (ADC3->PCSEL & (3u << 10)) == (3u << 10); ++i) {
    ADC3->ISR = ADC_ISR_JEOS | ADC_ISR_JEOC | ADC_ISR_JQOVF; // discard stale completion
    SET_BIT(ADC3->CR, ADC_CR_JADSTART);
    uint32_t start = timersGetUsTick();
    while (!(ADC3->ISR & ADC_ISR_JEOS) && uint32_t(timersGetUsTick() - start) < 1500) {}
    if (!(ADC3->ISR & ADC_ISR_JEOS) || (ADC3->ISR & ADC_ISR_JQOVF)) break;
    unsigned a = ADC3->JDR1, c = ADC3->JDR2;
    if (a > 4095 || c > 4095) break;
    d.pc1 += a; d.pc0 += c; ++d.n;
  }
  if (ADC3->CR & ADC_CR_JADSTART) {
    SET_BIT(ADC3->CR, ADC_CR_JADSTP);
    uint32_t start = timersGetUsTick();
    while ((ADC3->CR & ADC_CR_JADSTART) && uint32_t(timersGetUsTick() - start) < 1500) {}
  }
  if (!finishStockDiag() || d.n != 10) d.n = 0;
  if (d.n) { d.pc1 /= d.n; d.pc0 /= d.n; }
  return d;
}
static G11pStockDiag observerDiag;
static uint32_t observerSampleTime;

// Snapshot is frozen at the first modeled inhibition. Latest readings must not
// overwrite the evidence that explains why standby stopped.
G11pChargeScreenState g11pGetChargeScreenState()
{
  // UI only: entering standby or awaiting identification is not activity.
  return {passive.active && passive.qualified && passive.sawHigh,
          passive.stop != g11p_passive::Reason::none};
}

static void g11pPollObserver(bool entering)
{
  const uint32_t now = timersGetMsTick();
  if (entering || uint32_t(now - observerSampleTime) >= 250) {
    chargeStrapId = standbyStrapId();
    observerDiag = g11pReadStockDiag(); // errors invalidate the previous estimate
    observerSampleTime = now;
  }
  const int rawPd4 = ((GPIOD->MODER >> 8) & 3u) == 0 ? int(!!gpio_read(UCHARGER_CHARGE_END_GPIO)) : -1;
  // timers_driver.cpp: PSC produces 1 MHz; ARR=999; each update IRQ adds one ms.
  const bool msClock = MS_TIMER->PSC == (PERI1_FREQUENCY * TIMER_MULT_APB1) / 1000000 - 1 &&
      MS_TIMER->ARR == 999 && (MS_TIMER->CR1 & TIM_CR1_CEN) && (MS_TIMER->DIER & TIM_DIER_UIE);
  const uint32_t stamp = timersGetMsTick();
  const int kind = uint32_t(stamp - observerSampleTime) <= 250 ? g11pEstimate(observerDiag) : -1;
  // Caller already tested debounced VBUS. Recheck the raw level after ADC reads:
  // an edge while sampling invalidates eligibility until debounced again.
  const bool stillPowered = !!gpio_read(USB_GPIO_VBUS);
  using namespace g11p_passive;
  const bool pd4Input = rawPd4 >= 0 && ((GPIOD->PUPDR >> 8) & 3u) == 2;
  const Adc adc = !standbyAdcReady ? Adc::notReady :
      uint32_t(stamp-observerSampleTime)>250 ? Adc::stale :
      !observerDiag.n ? Adc::noPairs :
      observerDiag.pc1>=4095 || observerDiag.pc0>=4095 ? Adc::rail : Adc::ok;
  if (entering) { charge.enter(stamp); }
  charge.poll(stamp,{msClock,stillPowered,observerDiag.id,kind,pd4Input ? rawPd4 : -1,adc});
}
// PI3 indicates VBUS. It selects standby vs normal boot, not charge status.
static bool g11pVbusPresent()
{
  unsigned high = !!gpio_read(USB_GPIO_VBUS);
  delay_ms(2);
  high += !!gpio_read(USB_GPIO_VBUS);
  delay_ms(2);
  high += !!gpio_read(USB_GPIO_VBUS);
  return high >= 2;
}
#define STANDBY_POWER_PRESENT() g11pVbusPresent()
#else
#define STANDBY_POWER_PRESENT() isChargerActive()
#endif

void boardInit()
{
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
  stm32_gpio_enable_clock(GPIOE);
  gpio_set(RF_PWR_ON_GPIO); // preload inactive level before switching to output
  gpio_init(RF_PWR_ON_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  // Hold the normal-mode strap low while the RF module is still deselected.
  stm32_gpio_enable_clock(GPIOB);
  gpio_clear(RF_DFU_C_GPIO); // preload ODR before enabling the output driver
  gpio_init(RF_DFU_C_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
#endif
  // enable interrupts
  __enable_irq();

#if defined(DEBUG)
  serialSetMode(SP_AUX1, UART_MODE_DEBUG);                // indicate AUX1 is used
  serialInit(SP_AUX1, UART_MODE_DEBUG);                   // early AUX1 init
#endif

  boardInitModulePorts();

  pwrInit();
  delaysInit();
  timersInit();

#if defined(RADIO_G11P)
  // direct GPIO (no expander)
  gpio_init(LCD_NRST_GPIO, GPIO_OUT, GPIO_PIN_SPEED_LOW);
  gpio_set(LCD_NRST_GPIO);
  gpio_init(GPIO_PIN(GPIOH, 8), GPIO_OUT, GPIO_PIN_SPEED_LOW);
  gpio_set(GPIO_PIN(GPIOH, 8));
#if !defined(BOOT) && !defined(SIMU)
  // Single PH7 owner: command LOW before any UI/standby work.
  g11p_charge_pin::configure();
#endif
  gpio_init(AUDIO_RST_GPIO, GPIO_OUT, GPIO_PIN_SPEED_MEDIUM);
  gpio_init(AUDIO_MUTE_GPIO, GPIO_OUT, GPIO_PIN_SPEED_MEDIUM);
#else
  bsp_io_init();
  bsp_output_set(BSP_PWR_LED);
#endif

  ExtFLASH_InitRuntime();

  // register internal & external FLASH for UF2
  flashRegisterDriver(FLASH_BANK1_BASE, BOOTLOADER_SIZE, &stm32_flash_driver);
  flashRegisterDriver(QSPI_BASE, QSPI_FLASH_SIZE, &extflash_driver);

  board_trainer_init();
  battery_charge_init();

  // init_trainer();
#if !defined(RADIO_G11P)
  flysky_gimbal_init();
#endif

  usbInit();

#if defined(LED_STRIP_GPIO)
  rgbLedInit();
#endif

  rotaryEncoderInit();

#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
  // Preserve reset-cause capture/flag clearing at the original startup point.
  (void)abnormalRebootGetCause();
#endif
#if !defined(DEBUG_SEGGER_RTT)

  uint32_t press_start = 0;
  uint32_t press_end = 0;
#if !defined(RADIO_G11P) || defined(BOOT) || defined(SIMU)
  rotenc_t lastEncoderValue = 0;
#endif

  if (UNEXPECTED_SHUTDOWN()) {
    pwrOn();
  } else if (STANDBY_POWER_PRESENT()) {
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
    chargeStrapId = standbyStrapId();
    standbyAdcReady = adcInit(&_adc_driver);
    bool observerStarted = false;
    G11pStandbyWake centreWake;
#endif
    while (true) {
      pwrOn();
      uint32_t now = timersGetMsTick();
      if (pwrPressed()) {
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
        g11pPassiveLeave(now, g11p_passive::Reason::power);
#endif
        press_end = now;
        if (press_start == 0) press_start = now;
        if ((now - press_start) > POWER_ON_DELAY) {
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
          // Do not hand an unrestored injected-group config to the normal mixer.
          if (!finishStockDiag()) continue;
#endif
          break;
        }
      } else if (!STANDBY_POWER_PRESENT()) {
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
        g11pPassiveLeave(timersGetMsTick(), g11p_passive::Reason::vbus);
#endif
        boardOff();
      } else {
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
        if (!observerStarted) {
          // Finish lazy LCD/UI setup AND first render while PH7 is LOW.
          // LCD/UI setup can take over 500 ms, longer than the 250 ms
          // maximum poll gap during the monitored control interval.
          standbyMeter.preview(standbyCV(readStandbyInputs()));
          handle_battery_charge(0);
          // POWER or USB may have changed during that blocking preparation.
          // Let the normal loop handle them before taking the first sample.
          if (pwrPressed() || !STANDBY_POWER_PRESENT()) continue;
        }
        const bool wasHigh = charge.outputHigh;
        g11pPollObserver(!observerStarted);
        observerStarted = true; // never restart stopped control in this session
#endif
        uint32_t press_end_touch = press_end;
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
        // Pre-mixer standby: poll the published PC5 ladder even with LCD off.
        {
        const bool fresh = readStandbyInputs();
        if (centreWake.sample(fresh, fresh ? getAnalogValue(9) : 0)) press_end_touch = 1;
        // Observe the existing publication only. Do not sample HIGH for the UI.
        standbyMeter.observe(passive, !wasHigh && charge.outputHigh,
                             charge.outputHigh ? 0 : standbyCV(fresh));
        }
#else
        extern void rotaryEncoderCheck();
        rotaryEncoderCheck();
        rotenc_t value = rotaryEncoderGetValue();
        if (value != lastEncoderValue) {
          lastEncoderValue = value;     
          press_end_touch = timersGetMsTick();
        }
#endif
        press_start = 0;
        handle_battery_charge(press_end_touch);
        {
          delay_ms(10);
        }
        press_end = 0;
      }
    }
    battery_charge_end();
  }

#endif

  rgbLedClearAll();
  keysInit();
  switchInit();
#if defined(HARDWARE_TOUCH)
  touchPanelInit();
#endif
  audioInit();
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
  if (!standbyAdcReady) adcInit(&_adc_driver);
#else
  adcInit(&_adc_driver);
#endif
  hapticInit();

#if defined(RTCLOCK)
  rtcInit(); // RTC must be initialized before rambackupRestore() is called
#endif
}

extern void rtcDisableBackupReg();

void boardOff()
{
#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
  g11pPassiveLeave(timersGetMsTick(), g11p_passive::Reason::shutdown);
#endif
  lcdOff();

  while (pwrPressed()) {
    WDG_RESET();
  }

#if defined(RADIO_G11P) && !defined(BOOT) && !defined(SIMU)
  // Fresh, debounced level after POWER release, while delay timers still run.
  const bool restartOnUsb = g11pVbusPresent();
#endif
  SysTick->CTRL = 0; // turn off systick

  // Shutdown the Haptic
  hapticDone();

  rtcDisableBackupReg();

#if !defined(BOOT)
#if defined(LED_STRIP_GPIO)
  rgbLedClearAll();
#endif
#if defined(RADIO_G11P) && !defined(SIMU)
  if (restartOnUsb)
#else
  if (isChargerActive())
#endif
  {
//    RTC->BKP0R = SOFTRESET_REQUEST;
    NVIC_SystemReset();
  }
  else
#endif

//    RTC->BKP0R = SHUTDOWN_REQUEST;
  pwrOff();

  // We reach here only in forced power situations, such as hw-debugging with external power  
  // Enter STM32 stop mode / deep-sleep
  // Code snippet from ST Nucleo PWR_EnterStopMode example
#define PDMode             0x00000000U
#if defined(PWR_CR1_MRUDS) && defined(PWR_CR1_LPUDS) && defined(PWR_CR1_FPDS)
  MODIFY_REG(PWR->CR1, (PWR_CR1_PDDS | PWR_CR1_LPDS | PWR_CR1_FPDS | PWR_CR1_LPUDS | PWR_CR1_MRUDS), PDMode);
#elif defined(PWR_CR_MRLVDS) && defined(PWR_CR_LPLVDS) && defined(PWR_CR_FPDS)
  MODIFY_REG(PWR->CR1, (PWR_CR1_PDDS | PWR_CR1_LPDS | PWR_CR1_FPDS | PWR_CR1_LPLVDS | PWR_CR1_MRLVDS), PDMode);
#else
//  MODIFY_REG(PWR->CR1, (PWR_CR1_P_PDDS| PWR_CR1_LPDS), PDMode);
#endif /* PWR_CR_MRUDS && PWR_CR_LPUDS && PWR_CR_FPDS */

/* Set SLEEPDEEP bit of Cortex System Control Register */
  SET_BIT(SCB->SCR, ((uint32_t)SCB_SCR_SLEEPDEEP_Msk));
  
  // To avoid HardFault at return address, end in an endless loop
  while (1) {

  }
}
/*
int usbPlugged()
{
  static uint8_t debouncedState = 0;
  static uint8_t lastState = 0;

  uint8_t state = gpio_read(UCHARGER_GPIO);

  if (state == lastState)
    debouncedState = state;
  else
    lastState = state;
  
  return debouncedState||1;
}
*/

// extern "C" void * memcpy(void* dst, const void*src, size_t count)
// {
//   uint8_t* d = (uint8_t*)dst;
//   const uint8_t* s = (const uint8_t*)src;
//   while(count--)
//     *d++ = *s++;
//   return dst;
// }
