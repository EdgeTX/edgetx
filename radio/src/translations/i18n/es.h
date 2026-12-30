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
 *
 */


/* Formatting octal codes available in TR_ strings:
 *  \037\x           -sets LCD x-coord (x value in octal)
 *  \036             -newline
 *  \035             -horizontal tab (ARM only)
 *  \001 to \034     -extended spacing (value * FW/2)
 *  \0               -ends current string
 */

// Main menu
#define TR_QM_MANAGE_MODELS             "Administrar\nModelos"
#define TR_QM_MODEL_SETUP               "Modelo\nConfiguración"
#define TR_QM_RADIO_SETUP               "Radio\nConfiguración"
#define TR_QM_UI_SETUP                  "UI\nConfiguración"
#define TR_QM_TOOLS                     "Herramientas"
#define TR_QM_MODEL_SETTINGS            "Modelo\nAjustes"
#define TR_QM_RADIO_SETTINGS            "Radio\nAjustes"
#define TR_QM_FLIGHT_MODES              TR_SFC_AIR("Drive\nModes", "Modos\nVuelo")
#define TR_QM_INPUTS                    "Entradas"
#define TR_QM_MIXES                     "Mezclas"
#define TR_QM_OUTPUTS                   "Salidas"
#define TR_QM_CURVES                    "Curvas"
#define TR_QM_GLOBAL_VARS               "Variables\nGlobales"
#define TR_QM_LOGICAL_SW                "Interruptores\nLógicos"
#define TR_QM_SPEC_FUNC                 "Funciones\nEspeciales"
#define TR_QM_CUSTOM_LUA                "Scripts\nA medida"
#define TR_QM_TELEM                     "Telemetría"
#define TR_QM_GLOB_FUNC                 "Funciones\nGlobales"
#define TR_QM_TRAINER                   "Entrenador"
#define TR_QM_HARDWARE                  "Hardware"
#define TR_QM_ABOUT                     "Acerca de\nEdgeTX"
#define TR_QM_THEMES                    "Temas"
#define TR_QM_TOP_BAR                   "Barra superior"
#define TR_QM_SCREEN_1                  "Pantalla 1"
#define TR_QM_SCREEN_2                  "Pantalla 2"
#define TR_QM_SCREEN_3                  "Pantalla 3"
#define TR_QM_SCREEN_4                  "Pantalla 4"
#define TR_QM_SCREEN_5                  "Pantalla 5"
#define TR_QM_SCREEN_6                  "Pantalla 6"
#define TR_QM_SCREEN_7                  "Pantalla 7"
#define TR_QM_SCREEN_8                  "Pantalla 8"
#define TR_QM_SCREEN_9                  "Pantalla 9"
#define TR_QM_SCREEN_10                 "Pantalla 10"
#define TR_QM_ADD_SCREEN                "Añadir\nPantalla"
#define TR_QM_APPS                      "Apps"
#define TR_QM_STORAGE                   "Almacenamiento"
#define TR_QM_RESET                     TR_SFC_AIR("Drive\nReset", "Flight\nReset")
#define TR_QM_CHAN_MON                  "Monitor\nCanales"
#define TR_QM_LS_MON                    "LS\nMonitor"
#define TR_QM_STATS                     "Estadísticas"
#define TR_QM_DEBUG                     "Debug"
#define TR_MAIN_MODEL_SETTINGS          "Ajustes modelo"
#define TR_MAIN_RADIO_SETTINGS          "Ajustes radio"
#define TR_MAIN_MENU_MANAGE_MODELS      "Admin. modelos"
#define TR_MAIN_MENU_MODEL_NOTES        "Notas del modelo"
#define TR_MAIN_MENU_CHANNEL_MONITOR    "Monitor canales"
#define TR_MONITOR_SWITCHES             "Monitor interrup. lógicos"
#define TR_MAIN_MENU_MODEL_SETTINGS     "Configuración modelo"
#define TR_MAIN_MENU_RADIO_SETTINGS     "Configuración radio"
#define TR_MAIN_MENU_SCREEN_SETTINGS    "Configuración UI"
#define TR_MAIN_MENU_STATISTICS         "Estadísticas"
#define TR_MAIN_MENU_ABOUT_EDGETX       "Acerca de EdgeTX"
#define TR_MAIN_VIEW_X                  "Pantalla "
#define TR_MAIN_MENU_THEMES             "Temas"
#define TR_MAIN_MENU_APPS               "Apps"
#define TR_MENUHELISETUP                TR_BW_COL("CONFIGURACIÓN HELI", "Ajustes Heli")
#define TR_MENUFLIGHTMODES              TR_SFC_AIR(TR_BW_COL("MODOS CONDUCIR", "Modos Conducir"), TR_BW_COL("MODOS DE VUELO", "Modos de vuelo"))
#define TR_MENUFLIGHTMODE               TR_SFC_AIR("MODO CONDUCIR", "MODO DE VUELO")
#define TR_MENUINPUTS                   TR_BW_COL("ENTRADAS", "Entradas")
#define TR_MENULIMITS                   TR_BW_COL("SALIDAS", "Salidas")
#define TR_MENUCURVES                   TR_BW_COL("CURVAS", "Curvas")
#define TR_MIXES                        TR_BW_COL("MEZCLAS", "Mezclas")
#define TR_MENU_GLOBAL_VARS             "Variables Globales"
#define TR_MENULOGICALSWITCHES          TR_BW_COL("INTERRUPTORES LÓGICOS", "Interruptores Lógicos")
#define TR_MENUCUSTOMFUNC               TR_BW_COL("FUNCIONES ESPECIALES", "Funciones especiales")
#define TR_MENUCUSTOMSCRIPTS            TR_BW_COL("SCRIPTS DE MEZCLAS", "Scripts de mezclas")
#define TR_MENUTELEMETRY                TR_BW_COL("TELEMETRÍA", "Telemetría")
#define TR_MENUSPECIALFUNCS             TR_BW_COL("FUNCIONES GLOBAL", "Funciones globales")
#define TR_MENUTRAINER                  TR_BW_COL("ENTRENADOR", "Entrenador")
#define TR_HARDWARE                     TR_BW_COL("HARDWARE", "Hardware")
#define TR_USER_INTERFACE               "Barra superior"
#define TR_SD_CARD                      TR_BW_COL("TARJETA SD", "Almacenamiento")
#define TR_DEBUG                        "Debug"
#define TR_MENU_RADIO_SWITCHES          TR_BW_COL("INTERRUPTORES", "Prueba interruptores")
#define TR_MENUCALIBRATION              TR_BW_COL("CALIBRACIÓN", "Calibración")
#define TR_FUNCTION_SWITCHES            "Interruptores personalizables"
// End Main menu

#define TR_MINUTE_SINGULAR     "minuto"
#define TR_MINUTE_PLURAL1      "minutos"
#define TR_MINUTE_PLURAL2      "minutos"

#define TR_OFFON_1             "OFF"
#define TR_OFFON_2             "ON"
#define TR_MMMINV_1            "---"
#define TR_MMMINV_2            "INV"
#define TR_VBEEPMODE_1         "Silencio"
#define TR_VBEEPMODE_2         "Alarma"
#define TR_VBEEPMODE_3         "No tecla"
#define TR_VBEEPMODE_4         "Todo"
#define TR_VBLMODE_1           "OFF"
#define TR_VBLMODE_2           "Teclas"
#define TR_VBLMODE_3           TR("Ctrl","Controles")
#define TR_VBLMODE_4           "Ambos"
#define TR_VBLMODE_5           "ON"
#define TR_TRNMODE_1           "OFF"
#define TR_TRNMODE_2           TR("+=","Añadir")
#define TR_TRNMODE_3           TR(":=","Reemplazar")
#define TR_TRNCHN_1            "CH1"
#define TR_TRNCHN_2            "CH2"
#define TR_TRNCHN_3            "CH3"
#define TR_TRNCHN_4            "CH4"

#define TR_AUX_SERIAL_MODES_1  "OFF"
#define TR_AUX_SERIAL_MODES_2  "Reflejo de Telem"
#define TR_AUX_SERIAL_MODES_3  "Telemetría"
#define TR_AUX_SERIAL_MODES_4  TR("SBUS Entre Inv.","SBUS Entrenador Inv.")
#define TR_AUX_SERIAL_MODES_5  "Entrenador SBUS"
#define TR_AUX_SERIAL_MODES_6  "LUA"
#define TR_AUX_SERIAL_MODES_7  "CLI"
#define TR_AUX_SERIAL_MODES_8  "GPS"
#define TR_AUX_SERIAL_MODES_9  "Debug"
#define TR_AUX_SERIAL_MODES_10 "Ratón espacial"
#define TR_AUX_SERIAL_MODES_11 "Módulo externo"
#define TR_GLOBAL              "Global"
#define TR_SWTYPES_1           "Nada"
#define TR_SWTYPES_2           "Resorte"
#define TR_SWTYPES_3           "2POS"
#define TR_SWTYPES_4           "3POS"
#define TR_SWTYPES_5           TR_GLOBAL
#define TR_POTTYPES_1          "Nada"
#define TR_POTTYPES_2          "Pot"
#define TR_POTTYPES_3          TR("Pot con med","Pot con medio")
#define TR_POTTYPES_4          "Slider"
#define TR_POTTYPES_5          TR("Multipos","Interruptor multipos")
#define TR_POTTYPES_6          "Eje X"
#define TR_POTTYPES_7          "Eje Y"
#define TR_POTTYPES_8          "Interruptor"
#define TR_VPERSISTENT_1       "OFF"
#define TR_VPERSISTENT_2       "Vuelo"
#define TR_VPERSISTENT_3       "Reset manual"
#define TR_COUNTRY_CODES_1     TR("US","América")
#define TR_COUNTRY_CODES_2     TR("JP","Japón")
#define TR_COUNTRY_CODES_3     TR("EU", "Europa")
#define TR_USBMODES_1          "Pregunta"
#define TR_USBMODES_2          "Joystick"
#define TR_USBMODES_3          "Tarjeta SD"
#define TR_USBMODES_4          "Serie"
#define TR_MODEL_USBMODES_1    TR_GLOBAL
#define TR_MODEL_USBMODES_2    TR_USBMODES_1
#define TR_MODEL_USBMODES_3    TR_USBMODES_2
#define TR_MODEL_USBMODES_4    TR_USBMODES_3
#define TR_MODEL_USBMODES_5    TR_USBMODES_4
#define TR_JACK_MODES_1        "Preguntar"
#define TR_JACK_MODES_2        "Audio"
#define TR_JACK_MODES_3        "Entrena."

#define TR_SBUS_INVERSION_VALUES_1     "normal"
#define TR_SBUS_INVERSION_VALUES_2     "no invertido"
#define TR_MULTI_CUSTOM        "Personalizado"
#define TR_VTRIMINC_1          TR("Expo","Exponencial")
#define TR_VTRIMINC_2          TR("ExFino","Extra fino")
#define TR_VTRIMINC_3          "Fino"
#define TR_VTRIMINC_4          "Medio"
#define TR_VTRIMINC_5          "Grueso"
#define TR_VDISPLAYTRIMS_1     "No"
#define TR_VDISPLAYTRIMS_2     "Cambiar"
#define TR_VDISPLAYTRIMS_3     "Si"
#define TR_VBEEPCOUNTDOWN_1    "Silencio"
#define TR_VBEEPCOUNTDOWN_2    "Beeps"
#define TR_VBEEPCOUNTDOWN_3    "Voz"
#define TR_VBEEPCOUNTDOWN_4    "Vibrar"
#define TR_VBEEPCOUNTDOWN_5    TR("B & H","Beeps & Vibrar")
#define TR_VBEEPCOUNTDOWN_6    TR("V & H", "Voz & Vibrar")
#define TR_COUNTDOWNVALUES_1   "5s"
#define TR_COUNTDOWNVALUES_2   "10s"
#define TR_COUNTDOWNVALUES_3   "20s"
#define TR_COUNTDOWNVALUES_4   "30s"
#define TR_VVARIOCENTER_1      "Tono"
#define TR_VVARIOCENTER_2      "Silencio"
#define TR_CURVE_TYPES_1       "Normal"
#define TR_CURVE_TYPES_2       "Personalizado"

#define TR_ADCFILTERVALUES_1   TR_GLOBAL
#define TR_ADCFILTERVALUES_2   "Off"
#define TR_ADCFILTERVALUES_3   "On"

#define TR_VCURVETYPE_1        "Difer."
#define TR_VCURVETYPE_2        "Expo"
#define TR_VCURVETYPE_3        "Func"
#define TR_VCURVETYPE_4        "Person."
#define TR_VMLTPX_1            "Añadir"
#define TR_VMLTPX_2            "Multipl."
#define TR_VMLTPX_3            "Reemplazar"

#define TR_CSWTIMER            TR("Cro", "Crono")
#define TR_CSWSTICKY           TR("Stky", "Sticky")
#define TR_CSWSTAY             "Borde"

#define TR_SF_TRAINER                  "Entrenador"
#define TR_SF_INST_TRIM                "Comp. Instantáneo"
#define TR_SF_RESET                    "Reset"
#define TR_SF_SET_TIMER                "Ajuste"
#define TR_SF_VOLUME                   "Volumen"
#define TR_SF_FAILSAFE                 "Ajustar Failsafe"
#define TR_SF_RANGE_CHECK              "CheckRango"
#define TR_SF_MOD_BIND                 "Enl.módulo"
#define TR_SF_RGBLEDS                  "RGB leds"

#define TR_SOUND                       "Oir sonido"
#define TR_PLAY_TRACK                  TR("Ply Trk", "Oir pista")
#define TR_PLAY_VALUE                  "Oir valor"
#define TR_SF_HAPTIC                   "Vibrar"
#define TR_SF_PLAY_SCRIPT              TR("Lua", "Lua Script")
#define TR_SF_BG_MUSIC                 "BgMúsica"
#define TR_SF_BG_MUSIC_PAUSE           "BgMúsica ||"
#define TR_SF_LOGS                     "Registros SD"
#define TR_ADJUST_GVAR                 "Ajustar"
#define TR_SF_BACKLIGHT                "Luz Fondo"
#define TR_SF_VARIO                    "Vario"
#define TR_SF_TEST                     "Test"

#define TR_SF_SAFETY                   TR("Anul.", "Anular")

#define TR_SF_SCREENSHOT               "Captura"
#define TR_SF_RACING_MODE              "Modo Carrera"
#define TR_SF_DISABLE_TOUCH            "No Táctil"
#define TR_SF_DISABLE_KEYS             "No Teclas"
#define TR_SF_DISABLE_AUDIO_AMP        "Audio Amp Off"
#define TR_SF_SET_SCREEN                TR_BW_COL("Ajus. pantalla", "Ajustar pantalla principal")
#define TR_SF_PUSH_CUST_SWITCH         "Mover CS"
#define TR_SF_LCD_TO_VIDEO             "LCD a Video"

#define TR_FSW_RESET_TELEM              TR("Telem.", "Telemetría")
#define TR_FSW_RESET_TRIMS              "Trims"
#define TR_FSW_RESET_TIMERS_1           "Cro1"
#define TR_FSW_RESET_TIMERS_2           "Cro2"
#define TR_FSW_RESET_TIMERS_3           "Cro3"

#define TR_VFSWRESET_1                  TR_FSW_RESET_TIMERS_1
#define TR_VFSWRESET_2                  TR_FSW_RESET_TIMERS_2
#define TR_VFSWRESET_3                  TR_FSW_RESET_TIMERS_3
#define TR_VFSWRESET_4                  TR("Todo","Vuelo")
#define TR_VFSWRESET_5                  TR_FSW_RESET_TELEM
#define TR_VFSWRESET_6                  TR_FSW_RESET_TRIMS

#define TR_FUNCSOUNDS_1                 TR("Bp1","Beep1")
#define TR_FUNCSOUNDS_2                 TR("Bp2","Beep2")
#define TR_FUNCSOUNDS_3                 TR("Bp3","Beep3")
#define TR_FUNCSOUNDS_4                 TR("Avs1","Aviso1")
#define TR_FUNCSOUNDS_5                 TR("Avs2","Aviso2")
#define TR_FUNCSOUNDS_6                 TR("Chee","Cheep")
#define TR_FUNCSOUNDS_7                 TR("Rata","Ratata")
#define TR_FUNCSOUNDS_8                 "Tick"
#define TR_FUNCSOUNDS_9                 TR("Sirn","Sirena")
#define TR_FUNCSOUNDS_10                "Ring"
#define TR_FUNCSOUNDS_11                TR("SciF","SciFi")
#define TR_FUNCSOUNDS_12                TR("Robt","Robot")
#define TR_FUNCSOUNDS_13                TR("Chrp","Chirp")
#define TR_FUNCSOUNDS_14                "Tada"
#define TR_FUNCSOUNDS_15                TR("Crck","Crickt")
#define TR_FUNCSOUNDS_16                TR("Alrm","AlmClk")

#define TR_VUNITSSYSTEM_1               "Métrico"
#define TR_VUNITSSYSTEM_2               "Imperial"
#define TR_VTELEMUNIT_1                 "-"
#define TR_VTELEMUNIT_2                 "V"
#define TR_VTELEMUNIT_3                 "A"
#define TR_VTELEMUNIT_4                 "mA"
#define TR_VTELEMUNIT_5                 "kts"
#define TR_VTELEMUNIT_6                 "m/s"
#define TR_VTELEMUNIT_7                 "f/s"
#define TR_VTELEMUNIT_8                 "kmh"
#define TR_VTELEMUNIT_9                 "mph"
#define TR_VTELEMUNIT_10                "m"
#define TR_VTELEMUNIT_11                "ft"
#define TR_VTELEMUNIT_12                "°C"
#define TR_VTELEMUNIT_13                "°F"
#define TR_VTELEMUNIT_14                "%"
#define TR_VTELEMUNIT_15                "mAh"
#define TR_VTELEMUNIT_16                "W"
#define TR_VTELEMUNIT_17                "mW"
#define TR_VTELEMUNIT_18                "dB"
#define TR_VTELEMUNIT_19                "rpm"
#define TR_VTELEMUNIT_20                "g"
#define TR_VTELEMUNIT_21                "°"
#define TR_VTELEMUNIT_22                "rad"
#define TR_VTELEMUNIT_23                "ml"
#define TR_VTELEMUNIT_24                "fOz"
#define TR_VTELEMUNIT_25                "mlm"
#define TR_VTELEMUNIT_26                "Hz"
#define TR_VTELEMUNIT_27                "ms"
#define TR_VTELEMUNIT_28                "us"
#define TR_VTELEMUNIT_29                "km"
#define TR_VTELEMUNIT_30                "dBm"
#define TR_VTELEMUNIT_31                ""
#define TR_VTELEMUNIT_32                ""
#define TR_VTELEMUNIT_33                ""
#define TR_VTELEMUNIT_34                ""
#define TR_VTELEMUNIT_35                ""
#define TR_VTELEMUNIT_36                "h"
#define TR_VTELEMUNIT_37                "min"
#define TR_VTELEMUNIT_38                "s"

#define TR_VTELEMSCREENTYPE_1           "Nada"
#define TR_VTELEMSCREENTYPE_2           "Números"
#define TR_VTELEMSCREENTYPE_3           "Barras"
#define TR_VTELEMSCREENTYPE_4           "Script"
#define TR_GPSFORMAT_1                  "GMS"
#define TR_GPSFORMAT_2                  "NMEA"


#define TR_VSWASHTYPE_1                 "---"
#define TR_VSWASHTYPE_2                 "120"
#define TR_VSWASHTYPE_3                 "120X"
#define TR_VSWASHTYPE_4                 "140"
#define TR_VSWASHTYPE_5                 "90"

#define TR_STICK_NAMES0                "Tmn"
#define TR_STICK_NAMES1                "Pro"
#define TR_STICK_NAMES2                "Mot"
#define TR_STICK_NAMES3                "Ale"
#define TR_SURFACE_NAMES0              "ST"
#define TR_SURFACE_NAMES1              "TH"

#define TR_ON_ONE_SWITCHES_1            "ON"
#define TR_ON_ONE_SWITCHES_2            "Uno"

#define TR_HATSMODE                    "Modo Cruceta"
#define TR_HATSOPT_1                   "Solo Trims"
#define TR_HATSOPT_2                   "Solo teclas"
#define TR_HATSOPT_3                   "Conmutable"
#define TR_HATSOPT_4                   TR_GLOBAL
#define TR_HATSMODE_TRIMS              "Modo Cruceta: Trims"
#define TR_HATSMODE_KEYS               "Modo Cruceta: Teclas"
#define TR_HATSMODE_KEYS_HELP          "Lado Izquierdo:\n"\
                                       "   Derecho = MDL\n"\
                                       "   Arriba = SYS\n"\
                                       "   Abajo = TELE\n"\
                                       "\n"\
                                       "Lado Derecho:\n"\
                                       "   Izquierdo = PAGE<\n"\
                                       "   Derecho = PAGE>\n"\
                                       "   Arriba = PREV/INC\n"\
                                       "   Abajo = NEXT/DEC"

#define TR_ROTARY_ENC_OPT_1       "Normal"
#define TR_ROTARY_ENC_OPT_2       "Invertido"
#define TR_ROTARY_ENC_OPT_3       "V-I H-N"
#define TR_ROTARY_ENC_OPT_4       "V-I H-A"
#define TR_ROTARY_ENC_OPT_5       "V-N E-I"

#define TR_IMU_VSRCRAW_1             "TltX"
#define TR_IMU_VSRCRAW_2             "TltY"
#define TR_IMU_VSRCRAW_3             "Acel"

#define TR_CYC_VSRCRAW_1             "CIC1"
#define TR_CYC_VSRCRAW_2             "CIC2"
#define TR_CYC_VSRCRAW_3             "CIC3"

#define TR_SRC_BATT                    "Bat"
#define TR_SRC_BAT_CURRENT             "BatI"
#define TR_SRC_BAT_POWER               "BatP"
#define TR_SRC_TIME                    "Tiempo"
#define TR_SRC_GPS                     "GPS"
#define	TR_SRC_LIGHT                   "Luz Ambiental"
#define TR_SRC_TIMER                   "Tmr"

#define TR_VTMRMODES_1                 "OFF"
#define TR_VTMRMODES_2                 "ABS"
#define TR_VTMRMODES_3                 "Strt"
#define TR_VTMRMODES_4                 "THs"
#define TR_VTMRMODES_5                 "TH%"
#define TR_VTMRMODES_6                 "THt"
#define TR_VTRAINER_MASTER_OFF         "OFF"
#define TR_VTRAINER_MASTER_JACK        "Master/Jack"
#define TR_VTRAINER_SLAVE_JACK         "Esclav/Jack"
#define TR_VTRAINER_MASTER_SBUS_MODULE "Master/Módulo SBUS"
#define TR_VTRAINER_MASTER_CPPM_MODULE "Master/Módulo CPPM"
#define TR_VTRAINER_MASTER_BATTERY     "Master/Serie"
#define TR_VTRAINER_BLUETOOTH_1        "Master/" TR("BT","Bluetooth")
#define TR_VTRAINER_BLUETOOTH_2        "Esclavo/" TR("BT","Bluetooth")
#define TR_VTRAINER_MULTI              "Master/Multi"
#define TR_VTRAINER_CRSF               "Master/CRSF"
#define TR_VFAILSAFE_1                 "No establecido"
#define TR_VFAILSAFE_2                 "Mantener"
#define TR_VFAILSAFE_3                 "Personalizado"
#define TR_VFAILSAFE_4                 "No pulsos"
#define TR_VFAILSAFE_5                 "Receptor"
#define TR_VSENSORTYPES_1              "Personalizado"
#define TR_VSENSORTYPES_2              "Calculado"
#define TR_VFORMULAS_1                 "Suma"
#define TR_VFORMULAS_2                 "Media"
#define TR_VFORMULAS_3                 "Min"
#define TR_VFORMULAS_4                 "Máx"
#define TR_VFORMULAS_5                 "Multipl."
#define TR_VFORMULAS_6                 "Total"
#define TR_VFORMULAS_7                 "Celda"
#define TR_VFORMULAS_8                 "Consumo"
#define TR_VFORMULAS_9                 "Distancia"
#define TR_VPREC_1                     "0.--"
#define TR_VPREC_2                     "0.0 "
#define TR_VPREC_3                     "0.00"
#define TR_VCELLINDEX_1                "Menor"
#define TR_VCELLINDEX_2                "1"
#define TR_VCELLINDEX_3                "2"
#define TR_VCELLINDEX_4                "3"
#define TR_VCELLINDEX_5                "4"
#define TR_VCELLINDEX_6                "5"
#define TR_VCELLINDEX_7                "6"
#define TR_VCELLINDEX_8                "7"
#define TR_VCELLINDEX_9                "8"
#define TR_VCELLINDEX_10               "Mayor"
#define TR_VCELLINDEX_11               "Delta"
#define TR_SUBTRIMMODES_1              CHAR_DELTA " (solo centrado)"
#define TR_SUBTRIMMODES_2              "= (simétrico)"
#define TR_TIMER_DIR_1                 TR("Remanente", "Mostrar remanente")
#define TR_TIMER_DIR_2                 TR("Transcurrido", "Mostrar transcurrido")

#define TR_FONT_SIZES_1                "STD"
#define TR_FONT_SIZES_2                "BOLD"
#define TR_FONT_SIZES_3                "XXS"
#define TR_FONT_SIZES_4                "XS"
#define TR_FONT_SIZES_5                "L"
#define TR_FONT_SIZES_6                "XL"
#define TR_FONT_SIZES_7                "XXL"
#define TR_FONT_SIZES_8                "LXL"

#define TR_ENTER                       "[ENTER]"
#define TR_OK                          TR_BW_COL(TR("\010\010\010[OK]", "\010\010\010\010\010[OK]"), "Ok")
#define TR_EXIT                        TR_BW_COL("Salir", "RTN")

#define TR_YES                         "Si"
#define TR_NO                          "No"
#define TR_DELETEMODEL                 "BORRAR MODELO"
#define TR_COPYINGMODEL                "Copiando modelo.."
#define TR_MOVINGMODEL                 "Moviendo modelo..."
#define TR_LOADINGMODEL                "Cargando modelo..."
#define TR_UNLABELEDMODEL              "Sin categoría"
#define TR_NAME                        "Nombre"
#define TR_MODELNAME                   TR("Nom. modelo", "Nombre modelo")
#define TR_PHASENAME                   "Nombre modo"
#define TR_MIXNAME                     TR("Nom. mezcla", "Nombre mezcla")
#define TR_INPUTNAME                   TR("Entrada", "Nom. entrada")
#define TR_EXPONAME                    TR("Nombre", "Nombre expo")
#define TR_BITMAP                      "Imagen modelo"
#define TR_NO_PICTURE                  "Sin imagen"
#define TR_TIMER                       TR("Crono", "Crono  ")
#define TR_NO_TIMERS                   "No Crono"
#define TR_START                       "Inicio"
#define TR_NEXT                        "Siguiente"
#define TR_ELIMITS                     TR("Límites E", "Límites extendidos")
#define TR_ETRIMS                      TR("Trims E.", "Trims Extendidos")
#define TR_TRIMINC                     "Paso trim"
#define TR_DISPLAY_TRIMS               TR("Ver trims", "Mostrar trims")
#define TR_TTRACE                      TR("Fuente-M", "Fuente Motor")
#define TR_TTRIM                       TR("Trim-M Ralentí", "Solo Trim ralentí")
#define TR_TTRIM_SW                    TR("Trim-M-SW", "Trim-M interuptor")
#define TR_BEEPCTR                     TR("Beep ctr", "Beep centro")
#define TR_PROTOCOL                    TR("Proto", "Protocolo")
  #define TR_PPMFRAME                  "Trama PPM"
  #define TR_REFRESHRATE               TR("Refresco", "Velocidad refresco")
  #define TR_WARN_BATTVOLTAGE          TR("Salida es VBAT: ", "Aviso: señal salida es VBAT: ")
#define TR_WARN_5VOLTS                 "Aviso: nivel de salida 5 voltios"
#define TR_MS                          "ms"
#define TR_SWITCH                      TR("Interr.", "Interruptor")
#define TR_FS_COLOR_LIST_1             "Personalizado"
#define TR_FS_COLOR_LIST_2             "Off"
#define TR_FS_COLOR_LIST_3             "Blanco"
#define TR_FS_COLOR_LIST_4             "Rojo"
#define TR_FS_COLOR_LIST_5             "Verde"
#define TR_FS_COLOR_LIST_6             "Amarillo"
#define TR_FS_COLOR_LIST_7             "Naranja"
#define TR_FS_COLOR_LIST_8             "Azul"
#define TR_FS_COLOR_LIST_9             "Rosa"
#define TR_GROUP                       "Grupo"
#define TR_GROUP_ALWAYS_ON             "Siempre on"
#define TR_LUA_OVERRIDE                "Permitir que Lua se imponga"
#define TR_LAST                        "Último"
#define TR_MORE_INFO                   "Más info"
#define TR_SWITCH_TYPE                 "Tipo"
#define TR_SWITCH_STARTUP              "Arranque"
#define TR_SWITCH_GROUP                "Grupo"
#define TR_SF_SWITCH                   "Activador"
#define TR_TRIMS                       "Trims"
#define TR_FADEIN                      "Gradualmente ON"
#define TR_FADEOUT                     "Gradualmente OFF"
#define   TR_CHECKTRIMS                TR_BW_COL("\006Comprobar\012trims", "Comprobar Trims MV")
#define TR_SWASHTYPE                   "Tipo cíclico"
#define TR_COLLECTIVE                  TR("Colectivo", "Fuente Profundidad colectivo")
#define TR_AILERON                     TR("Cicl. lateral", "Fuente cicl. lateral")
#define TR_ELEVATOR                    TR("Cicl. long. ", "Fuente cicl. longitudinal")
#define TR_SWASHRING                   "Ciclico"
#define TR_MODE                        "Modo"
#define TR_LEFT_STICK                  "Izquierdo"
#define TR_SUBTYPE                     "Subtipo"
#define TR_NOFREEEXPO                  "No expo libre!"
#define TR_NOFREEMIXER                 "No mezcla lib!"
#define TR_SOURCE                      "Fuente"
#define TR_WEIGHT                      "Peso"
#define TR_SIDE                        "Lado"
#define TR_OFFSET                      "Desplazamiento"
#define TR_TRIM                        "Trim"
#define TR_CURVE                       "Curva"
#define TR_FLMODE                      TR("Modo", "Modos")
#define TR_MIXWARNING                  "Aviso"
#define TR_OFF                         "OFF"
#define TR_ANTENNA                     "Antena"
#define TR_NO_INFORMATION              TR("Sin info", "Sin información")
#define TR_MULTPX                      "Multiplex"
#define TR_DELAYDOWN                   "Atraso bajar"
#define TR_DELAYUP                     "Atraso subir"
#define TR_SLOWDOWN                    "Bajar lento "
#define TR_SLOWUP                      "Subir lento"
#define TR_CV                          "CV"
#define TR_GV                          TR("G", "GV")
#define TR_RANGE                       "Alcance"
#define TR_CENTER                      "Centro"
#define TR_ALARM                       "Alarma"
#define TR_BLADES                      "Palas/Polos"
#define TR_SCREEN                      "Pantalla\001"
#define TR_SOUND_LABEL                 "Sonido"
#define TR_LENGTH                      "Longitud"
#define TR_BEEP_LENGTH                 "Duración Beep"
#define TR_BEEP_PITCH                  "Tono Beep"
#define TR_HAPTIC_LABEL                "Vibrar"
#define TR_STRENGTH                    "Intensidad"
#define TR_IMU_LABEL                   "IMU"
#define TR_IMU_OFFSET                  "Desplazamiento"
#define TR_IMU_MAX                     "Máx"
#define TR_CONTRAST                    "Contraste"
#define TR_ALARMS_LABEL                "Alarmas"
#define TR_BATTERY_RANGE               TR("Rango batería", "Rango medidor batería")
#define TR_BATTERYCHARGING             "Cargando..."
#define TR_BATTERYFULL                 "Batería cargada"
#define TR_CHARGE_DETECTING            "Detectando..."
#define TR_CHARGE_TOPPING_OFF          "Completando carga..."
#define TR_CHARGE_NOT_CHARGING         "No se está cargando"
#define TR_PRESS_RTN_TO_CLOSE          "Pulse RTN para cerrar"
#define TR_PRESS_RTN_TO_POWER_OFF      "Pulse RTN para apagar"
#define TR_BATTERYNONE                 "Ninguno!"
#define TR_BATTERYWARNING              "Batería baja"
#define TR_INACTIVITYALARM             "Inactividad"
#define TR_MEMORYWARNING               "Memoria baja"
#define TR_ALARMWARNING                "Sin sonido"
#define TR_RSSI_SHUTDOWN_ALARM         TR("Apagado Rssi", "Comprobar Rssi al apagar")
#define TR_TRAINER_SHUTDOWN_ALARM      TR("Alarma Entrenador", "Comprobar conexión entrenador")
#define TR_MODEL_STILL_POWERED         "Modelo aun encendido"
#define TR_TRAINER_STILL_CONNECTED     TR("Entrenador todavía conectado", "Entrenador todavía conectado")
#define TR_TRAINER_JACK_MODE           "Emisora del Instructor"
#define TR_TRAINER_JACK_MODES_1        "Cruzado"
#define TR_TRAINER_JACK_MODES_2        "Estándar"
#define TR_USB_STILL_CONNECTED         "USB todavía conectado"
#define TR_MODEL_SHUTDOWN              "Apagar?"
#define TR_PRESS_ENTER_TO_CONFIRM      "Pulse Enter para confirmar"
#define TR_THROTTLE_LABEL              "Motor"
#define TR_THROTTLE_START              "Activación Motor"
#define TR_THROTTLEREVERSE             TR("Invert. motor", "Invertir motor")
#define TR_MINUTEBEEP                  TR("Minuto", "Cada minuto")
#define TR_BEEPCOUNTDOWN               TR("Cta. atrás", "Cuenta atrás")
#define TR_PERSISTENT                  TR("Persist.", "Persistente")
#define TR_BACKLIGHT_LABEL             "Luz fondo"
#define TR_STATUS_LED                  "LED de estado"
#define TR_STATUS_LED_ERROR            "Error"
#define TR_STATUS_LED_READY            "Listo"
#define TR_STATUS_LED_EMIT             "Transmitiendo"
#define TR_STATUS_LED_COLORS_1         "Rojo"
#define TR_STATUS_LED_COLORS_2         "Verde"
#define TR_STATUS_LED_COLORS_3         "Azul"
#define TR_STATUS                      "Estado"
#define TR_BLONBRIGHTNESS              "MÁS Brillo"
#define TR_BLOFFBRIGHTNESS             "MENOS brillo"
#define TR_KEYS_BACKLIGHT              "Luz de teclas"
#define TR_BLCOLOR                     "Color"
#define TR_ONE_LOG_PER_DAY             "Un registro por día"
#define TR_KEY_LOCK_FMT                "Blocaje teclas (%s+%s mantenido)"
#define TR_KEYS_LOCKED                 "Teclas bloqueadas"
#define TR_KEYS_LOCKED_FMT             TR_BW_COL("%s+%s para desbloquear", "Teclas bloqueadas (%s+%s para desbloquear)")
#define TR_KEYS_UNLOCKED               "Teclas desbloqueadas"
#define TR_TOUCH_ENABLED               "Pantalla táctil activa"
#define TR_TOUCH_DISABLED              "Pantalla táctil desactivada"
#define TR_SPLASHSCREEN                "Pantalla inicio"
#define TR_PLAY_HELLO                  "Sonido inicio"
#define TR_PWR_ON_DELAY                TR("Atraso On", "Atraso encendido")
#define TR_PWR_OFF_DELAY               TR("Atraso Off", "Atraso apagado")
#define TR_PWR_AUTO_OFF                TR("Encend. Auto Off","Encendido Auto Off")
#define TR_PWR_ON_OFF_HAPTIC           TR("Vibrar encendido ON/OFF","Vibrar Power ON/OFF")
#define TR_THROTTLE_WARNING            TR("Aviso-M", "Estado motor")
#define TR_CUSTOM_THROTTLE_WARNING     TR("Pos-Pers", "Posición personalizada?")
#define TR_CUSTOM_THROTTLE_WARNING_VAL TR("Pos. %", "Posición %")
#define TR_SWITCHWARNING               TR("Aviso-I", "Posición interruptor")
#define TR_POTWARNINGSTATE             "Pots & sliders"
#define TR_POTWARNING                  TR("Aviso pot", "Posición pot")
#define TR_TIMEZONE                    "Zona horaria"
#define TR_ADJUST_RTC                  "Ajustar RTC"
#define TR_GPS                         "GPS"
#define TR_DEF_CHAN_ORD                TR("Def Orden canal", "Orden habitual canales")
#define TR_STICKS                      "Palancas"
#define TR_POTS                        "Pots"
#define TR_SWITCHES                    "Interruptores"
#define TR_SWITCHES_DELAY              TR("Atraso interrup.", "Atraso interruptores (Interrup. posición intermedia)")
#define TR_SLAVE                       "Esclavo"
#define TR_MULTIPLIER                  "Multiplidor"
#define TR_CAL                         "Cal"
#define TR_CALIBRATION                 BUTTON("Calibración")
#define TR_VTRIM                       "Trim - +"
#define TR_CALIB_DONE                  "Calibración completada"
#define TR_MENUTOSTART                 TR_ENTER " PARA EMPEZAR"
#define TR_MENUWHENDONE                TR_ENTER " CUANDO ACABE"
#define TR_AXISDIR                     "DIR. Palancas"
#define TR_MENUAXISDIR                 "[MANT. ENTER] "  TR_AXISDIR
#define TR_SETMIDPOINT                 TR_BW_COL(TR_SFC_AIR("CENTRAR POTS", TR("CENTRAR PALANCAS", "CENTRAR EJES")), "CENTRAR PALANCAS/POTS/SLIDERS")
#define TR_MOVESTICKSPOTS              TR_BW_COL(TR_SFC_AIR("MOVER PAL/MOT/POTS/EJES", "MOVER PALANCAS/POTS"), "MOVER PALANCAS, POTS Y SLIDERS")
#define TR_NODATA                      "SIN DATOS"
#define TR_US                          "us"
#define TR_HZ                          "Hz"
#define TR_TMIXMAXMS                   "Tiempo max. mez."
#define TR_FREE_STACK                  "Stack disponible"
#define TR_INT_GPS_LABEL               "GPS Interno"
#define TR_HEARTBEAT_LABEL             "Pulso de actividad"
#define TR_LUA_SCRIPTS_LABEL           "Lua scripts"
#define TR_FREE_MEM_LABEL              "Mem. Libre"
#define TR_DURATION_MS                 TR("[D]","Duración(ms): ")
#define TR_INTERVAL_MS                 TR("[I]","Intervalo(ms): ")
#define TR_MEM_USED_SCRIPT             "Script(B): "
#define TR_MEM_USED_WIDGET             "Widget(B): "
#define TR_MEM_USED_EXTRA              "Extra(B): "
#define TR_STACK_MIX                   "Mezcla: "
#define TR_STACK_AUDIO                 "Audio: "
#define TR_GPS_FIX_YES                 "Fijo: SI"
#define TR_GPS_FIX_NO                  "Fijo: No"
#define TR_GPS_SATS                    "Sats: "
#define TR_GPS_HDOP                    "Hdop: "
#define TR_STACK_MENU                  "Menu: "
#define TR_TIMER_LABEL                 "Crono"
#define TR_THROTTLE_PERCENT_LABEL      "Motor %"
#define TR_BATT_LABEL                  "Batería"
#define TR_SESSION                     "Sesión"
#define TR_MENUTORESET                 TR_ENTER "Resetear"
#define TR_PPM_TRAINER                 "TR"
#define TR_CH                          "CH"
#define TR_MODEL                       "MODELO"
#define TR_FM                          TR_SFC_AIR("DM", "FM")
#define TR_PRESS_ANY_KEY_TO_SKIP       "Pulsar tecla para omitir"
#define TR_THROTTLE_NOT_IDLE           "Motor fuera ralenty"
#define TR_ALARMSDISABLED              "Alarmas Desact."
#define TR_PRESSANYKEY                 TR("\010Pulse una tecla", "Pulse una tecla")
#define TR_BAD_RADIO_DATA              "Faltan/error datos radio"
#define TR_RADIO_DATA_RECOVERED        TR3("Usando datos backup de radio","Usando ajustes backup de radio","Ajustes radio recuperados de un backup")
#define TR_RADIO_DATA_UNRECOVERABLE    TR3("Ajustes de Radio inválidos","Ajustes de Radio no válidos", "No se pueden leer ajustes de radio válidos")
#define TR_STORAGE_FORMAT              "Preparación almacenamiento"
#define TR_RADIO_SETUP                 "CONFIGURACIÓN RADIO"
#define TR_MENUVERSION                 "VERSIÓN"
#define TR_MENU_RADIO_ANALOGS_CALIB    "ANALÓGICOS CALIBRADOS"
#define TR_MENU_RADIO_ANALOGS_RAWLOWFPS "LECTURAS ANALOGICOS (5 Hz)"
#define TR_MENU_FSWITCH                "INTERRUPTORES PERSONALIZABLES"
#define   TR_TRIMS2OFFSETS             TR_BW_COL("\006Trims => Desplazam.", "Trims => Desplazamientos")
#define TR_CHANNELS2FAILSAFE           "Canales=>Failsafe"
#define TR_CHANNEL2FAILSAFE            "Canal=>Failsafe"
#define TR_MENUMODELSEL                 TR("MODELOS", "SELECCIÓN MODELO")
#define TR_MENU_MODEL_SETUP            TR("CONFIGURACION", "CONFIGURACIÓN MODELO")

#define TR_MENULOGICALSWITCH           "INTERRUP.LÓGICO"
#define TR_MENUSTAT                    TR("ESTAD.", "ESTADÍSTICAS")
#define TR_MENUDEBUG                   TR("DEBUG", "DEPURACIÓN")
#define TR_MONITOR_CHANNELS            "MONITOR CANALES %d/%d"
#define TR_MONITOR_OUTPUT_DESC         "Salidas"
#define TR_MONITOR_MIXER_DESC          "Mezclas"
  #define TR_RECEIVER_NUM              TR("Num RX", "No. Receptor")
  #define TR_RECEIVER                  "Receptor"
#define TR_MULTI_RFTUNE                TR("Sint.freq.", "RF Freq. sint.fina")
#define TR_MULTI_RFPOWER               "POtencia RF Múltiple"
#define TR_MULTI_WBUS                  "Salida"
#define TR_MULTI_TELEMETRY             "Telemetría"
#define TR_MULTI_VIDFREQ               TR("Freq.vídeo", "Frecuencia vídeo")
#define TR_RF_POWER                    "Potencia RF"
#define TR_MULTI_FIXEDID               TR("ID Fijo", "ID Fijo")
#define TR_MULTI_OPTION                TR("Opción", "Valor opción")
#define TR_MULTI_AUTOBIND              TR("Emp. Cnl","Emparejar en canal")
#define TR_DISABLE_CH_MAP              TR("No mapa CH", "Desactivar mapa cnl")
#define TR_DSMP_ENABLE_AETR            TR("Hab. AETR", "Habilitar AETR")
#define TR_DISABLE_TELEM               TR("No telem.", "Desactivar telem.")
#define TR_MULTI_LOWPOWER              TR("Baja poten.", "Modo baja poten.")
#define TR_MULTI_LNA_DISABLE           "LNA desact."
#define TR_MODULE_TELEMETRY            TR("S.Port", "Enlace S.Port")
#define TR_MODULE_TELEM_ON             TR("ON", "Activado")
#define TR_DISABLE_INTERNAL            TR("Desac. RF int", "Desact. mód. int. RF")
#define TR_MODULE_NO_SERIAL_MODE       TR("No modo serie", "No en modo serie")
#define TR_MODULE_NO_INPUT             "Sin señal"
#define TR_MODULE_NO_TELEMETRY         TR3( "No telemetría", "No MULTI_TELEMETRY", "No telemetría (activa MULTI_TELEMETRY)")
#define TR_MODULE_WAITFORBIND          "Emparejar para cargar protocolo"
#define TR_MODULE_BINDING              TR("Emparejando...", "Emparejando")
#define TR_MODULE_UPGRADE_ALERT        TR3("Necesita actualizar", "Requiere actualizar módulo", "Actualizació\nmódulo requerida")
#define TR_MODULE_UPGRADE              TR("Act. recomendada", "Se recomienda actualizar módulo")
#define TR_REBIND                      "Re-emparejar "
#define TR_REG_OK                      "Registro ok"
#define TR_BIND_OK                     "Emparejado ok"
#define TR_BINDING_CH1_8_TELEM_ON      "Ch1-8 Telem ON"
#define TR_BINDING_CH1_8_TELEM_OFF     "Ch1-8 Telem OFF"
#define TR_BINDING_CH9_16_TELEM_ON     "Ch9-16 Telem ON"
#define TR_BINDING_CH9_16_TELEM_OFF    "Ch9-16 Telem OFF"
#define TR_PROTOCOL_INVALID            TR("Prot. inválido", "Protocolo inválido")
#define TR_MODULE_STATUS               TR("Estado", "Estado módulo")
#define TR_MODULE_SYNC                 TR("Sincron.", "Estado sincron. protocolo")
#define TR_MULTI_SERVOFREQ             TR("V ref serv", "Vel. refr. servo")
#define TR_MULTI_MAX_THROW             TR("Máx. Recorrido", "Activar máx. recorrido")
#define TR_MULTI_RFCHAN                TR("Canal RF", "Selecciona canal RF")
#define TR_AFHDS3_ONE_TO_ONE_TELEMETRY TR("Unicast/Tel.", "Unicast/Telemetría")
#define TR_AFHDS3_ONE_TO_MANY          "Multicast"
#define TR_AFHDS3_ACTUAL_POWER         TR("Pot. Act.", "Potencia actual")
#define TR_IBUS2_SENSORS_MODE_ONLY     "Los sensores somo se pueden ajustar en modo iBUS2."
#define TR_REGION                      "Región"
#define TR_GPS_COORDS_FORMAT           TR("Coords GPS", "Formato coordenadas")
#define TR_VARIO                       TR("Vario", "Variómetro")
#define TR_PITCH_AT_ZERO               "Pitch en cero"
#define TR_PITCH_AT_MAX                "Pitch en máx"
#define TR_REPEAT_AT_ZERO              TR("Repet. en cero", "Repetir en cero")
#define TR_BATT_CALIB                  TR("Calib.bat.", "Calibración batería")
#define TR_VOLTAGE                     TR("Voltaje", "Fuente de voltaje")
#define TR_MODULE_SENSOR_VOLTAGE       "Voltaje"
#define TR_MODULE_SENSOR_CURRENT       "Amperaje"
#define TR_SELECT_MODEL                TR("Selec. modelo", "Seleccionar modelo")
#define TR_SELECT_MODE                 TR("Selec. modo", "Seleccionar modo")
#define TR_CREATE_MODEL                "Crear modelo"
#define TR_FAVORITE_LABEL              "Favoritos"
#define TR_MODELS_MOVED                "Los modelos no usados se han movido a"
#define TR_NEW_MODEL                   "Nuevo Modelo"
#define TR_LABEL_MODEL                 "Etiqueta del modelo"
#define TR_MOVE_UP                     "Mover arriba"
#define TR_MOVE_DOWN                   "Mover abajo"
#define TR_ENTER_LABEL                 "Entrar Etiqueta"
#define TR_LABELS                      "Etiquetas"
#define TR_ACTIVE                      "Activa"
#define TR_NEW                         "Nueva"
#define TR_NEW_LABEL                   "Nueva Etiqueta"
#define TR_RENAME_LABEL                "Renombrar Etiqueta"
#define TR_DELETE_LABEL                "Borrar Etiqueta"
#define TR_DUPLICATE_MODEL             "Duplicar modelo"
#define TR_COPY_MODEL                  "Copiar modelo"
#define TR_MOVE_MODEL                  "Mover modelo"
#define TR_BACKUP_MODEL                TR("Copia sgdad. mod.", "Copia seguridad modelo")
#define TR_DELETE_MODEL                "Borrar modelo"
#define TR_RESTORE_MODEL               "Restaurar modelo"
#define TR_DELETE_INPUT_LINE           "Borrar línea de entrada"
#define TR_DELETE_MIX_LINE             "Borrar línea de mezcla"
#define TR_SDCARD_ERROR                TR("Error SDCARD", "Error tarjeta SD")
#define TR_SDCARD                      "Tarjeta SD"
#define TR_NO_FILES_ON_SD              "No hay archivos en la SD!"
#define TR_NO_SDCARD                   "No hay tarjeta SD"
#define TR_WAITING_FOR_RX              "Esperando al RX..."
#define TR_WAITING_FOR_MODULE          TR("Esperando módulo", "Esperando al módulo...")
#define TR_NO_TOOLS                    "No hay herramientas"
#define TR_NORMAL                      "Normal"
#define TR_NOT_INVERTED                "No inv"
#define TR_NOT_CONNECTED               TR("!Conectado", "No conectado")
#define TR_CONNECTED                   "Conectado"
#define TR_FLEX_915                    "Flex 915MHz"
#define TR_FLEX_868                    "Flex 868MHz"
#define TR_16CH_WITHOUT_TELEMETRY      TR("16CH sin telem.", "16CH sin telemetría")
#define TR_16CH_WITH_TELEMETRY         TR("16CH con telem.", "16CH con telemetría")
#define TR_MODULES_RX_VERSION          BUTTON("Módulos / versión RX")
#define TR_SHOW_MIXER_MONITORS         "Mostrar monitor de mezclas"
#define TR_MENU_MODULES_RX_VERSION     "MÓDULOS / VERSIÓN RX"
#define TR_MENU_FIRM_OPTIONS           "OPCIONES FIRMWARE"
#define TR_IMU                         "IMU"
#define TR_STICKS_POTS_SLIDERS         "Palancas/Pots/Sliders"
#define TR_RF_PROTOCOL                 "Protocolo RF"
#define TR_MODULE_OPTIONS              "Opciones módulo"
#define TR_RTC_BATT                    TR("Bat. RTC", "Batería RTC")
#define TR_SPECTRUM_ANALYSER_EXT       "Espectro (EXT)"
#define TR_SPECTRUM_ANALYSER_INT       "Espectro (INT)"
#define TR_GHOST_MODULE_CONFIG         "Config. módulo Ghost"
#define TR_GPS_MODEL_LOCATOR           "Localización GPS modelo"
#define TR_GPS_URI_STANDARD            "Estandar"
#define TR_GPS_URI_APPLE_MAPS          "Mapas Apple"
#define TR_REFRESH                     "Actualizar"
#define TR_SDCARD_FULL                 "Tarjeta SD llena"
#define TR_SDCARD_FULL_EXT              TR_BW_COL(TR_SDCARD_FULL "\036Registros e imágenes" LCDW_128_LINEBREAK "Deshab.", TR_SDCARD_FULL "\nregistros e imágenes deshabilitadas")
#define TR_NEEDS_FILE                  "NECESITA ARCHIVO"
#define TR_EXT_MULTI_SPEC              "opentx-inv"
#define TR_INT_MULTI_SPEC              "stm-opentx-no invert."
#define TR_INCOMPATIBLE                "Incompatible"
#define TR_WARNING                     "AVISO"
#define TR_STORAGE_WARNING             "ALMAC."
#define TR_THROTTLE_UPPERCASE          "MOTOR"
#define TR_ALARMSWARN                  "ALARMAS"
#define TR_SWITCHWARN                  TR("INTERRUP.", "CONTROL")
#define TR_FAILSAFEWARN                "FAILSAFE"
#define TR_TEST_WARNING                TR("PRUEBA", "VERSIÓN DE PRUEBA")
#define TR_TEST_NOTSAFE                "Usar solo para Pruebas"
#define TR_WARN_RTC_BATTERY_LOW        "Batería RTC baja"
#define TR_WARN_MULTI_LOWPOWER         "Modo baja potencia"
#define TR_BATTERY                     "BATERÍA"
#define TR_WRONG_PCBREV                "Placa PCB errónea"
#define TR_EMERGENCY_MODE              "MODO EMERGENCIA"
#define TR_NO_FAILSAFE                 "Failsafe no establecido"
#define TR_KEYSTUCK                    "Tecla atascada"
#define TR_VOLUME                      "Volumen"
#define TR_BRIGHTNESS                  "Brillo"
#define TR_CONTROL                     "Control"
#define TR_SF_OVERRIDDEN               "Anulado por SF/GF"
#define TR_TTL_WARNING                 "PRECAUCIÓN: no exceder 3.3V en los pines del TX/RX!"
#define TR_FUNC                        "Función"
#define TR_V1                          "V1"
#define TR_V2                          "V2"
#define TR_DURATION                    "Duración"
#define TR_DELAY                       "Atraso"
#define TR_NO_SOUNDS_ON_SD             "Sin sonidos en SD"
#define TR_NO_MODELS_ON_SD             "Sin modelos en SD"
#define TR_NO_BITMAPS_ON_SD            "Sin imágenes en SD"
#define TR_NO_SCRIPTS_ON_SD            "Sin scripts en SD"
#define TR_SCRIPT_SYNTAX_ERROR         TR("Error sintaxis", "Error de sintaxis en el script")
#define TR_SCRIPT_PANIC                "Error grave en Script"
#define TR_SCRIPT_ERROR                "Error desconocido"
#define TR_PLAY_FILE                   "Play"
#define TR_DELETE_FILE                 "Borrar"
#define TR_COPY_FILE                   "Copiar"
#define TR_RENAME_FILE                 "Renombrar"
#define TR_ASSIGN_BITMAP               "Asignar imagen"
#define TR_EXECUTE_FILE                "Ejecutar"
#define TR_REMOVED                     " Borrado"
#define TR_SD_INFO                     "Información"
#define TR_NA                          "N/A"
#define TR_TIME                        "Hora"
#define TR_BAUDRATE                    "Baudrate"
#define TR_CRSF_ARMING_MODE            TR("Arm. usando", "Modo Armado")
#define TR_CRSF_ARMING_MODES           TR_CH"5", TR_SWITCH
#define TR_SAMPLE_MODE                 TR("Modo de muestra", "Tomando muestras")
#define TR_SAMPLE_MODES_1              "Normal"
#define TR_SAMPLE_MODES_2              "UnBit"
#define TR_LOADING                     "Cargando..."
#define TR_DELETE_THEME                "Borrar Tema?"
#define TR_SAVE_THEME                  "Guardar Tema?"
#define TR_EDIT_COLOR                  "Editar Color"
#define TR_NO_THEME_IMAGE              "No hay imagen de tema"
#define TR_BACKLIGHT_TIMER             "Tiempo de inactividad"

#define TR_MODEL_QUICK_SELECT          "Selección rápida de modelo"
#define TR_LABELS_SELECT               "Seleccionar Etiqueta"
#define TR_LABELS_MATCH                "Coincidencia de etiquetas"
#define TR_FAV_MATCH                   "Coincidencia de favoritos"
#define TR_LABELS_SELECT_MODE_1        "Selección múltiple"
#define TR_LABELS_SELECT_MODE_2        "Selección única"
#define TR_LABELS_MATCH_MODE_1         "Coincidir con todos"
#define TR_LABELS_MATCH_MODE_2         "Coincidir con alguno"
#define TR_FAV_MATCH_MODE_1            "Debe coincidir"
#define TR_FAV_MATCH_MODE_2            "Coincidencia opcional"

#define TR_NO_TEMPLATES                "No se han encontrado plantillas de modelo en esta carpeta"
#define TR_SAVE_TEMPLATE               "Guardar como plantilla"
#define TR_BLANK_MODEL                 "Modelo en blanco"
#define TR_BLANK_MODEL_INFO            "Crear un modelo en blanco"
#define TR_FILE_EXISTS                 "EL ARCHIVO YA EXISTE"
#define TR_ASK_OVERWRITE               "Quiere sobrescribirlo?"

#define TR_BLUETOOTH                   "Bluetooth"
#define TR_BLUETOOTH_INIT              "Inic."
#define TR_BLUETOOTH_DIST_ADDR         "Dir. remota"
#define TR_BLUETOOTH_LOCAL_ADDR        "Dir. local"
#define TR_BLUETOOTH_PIN_CODE          "Código PIN"
#define TR_BLUETOOTH_NODEVICES         "No se encontraron dispositivos"
#define TR_BLUETOOTH_SCANNING          "Escaneando..."
#define TR_BLUETOOTH_MODES_1           "---"
#define TR_BLUETOOTH_MODES_2           "Telemetría"
#define TR_BLUETOOTH_MODES_3           "Entrenador"
#define TR_BLUETOOTH_MODES_4           "Activo"

#define TR_SD_INFO_TITLE               "INFO SD"
#define TR_SD_SECTORS                  "Sectores:"
#define TR_SD_SIZE                     "Tamaño:"
#define TR_TYPE                        "Tipo"
#define TR_GVARS                       "GVARS"
#define TR_GLOBAL_VAR                  "Variable global"
#define TR_OWN                         "Propio"
#define TR_DATE                        "Fecha"
#define TR_MONTHS_1                    "Ene"
#define TR_MONTHS_2                    "Feb"
#define TR_MONTHS_3                    "Mar"
#define TR_MONTHS_4                    "Abr"
#define TR_MONTHS_5                    "May"
#define TR_MONTHS_6                    "Jun"
#define TR_MONTHS_7                    "Jul"
#define TR_MONTHS_8                    "Ago"
#define TR_MONTHS_9                    "Sep"
#define TR_MONTHS_10                   "Oct"
#define TR_MONTHS_11                   "Nov"
#define TR_MONTHS_12                   "Dic"
#define TR_ROTARY_ENCODER              "R.E."
#define TR_ROTARY_ENC_MODE             TR("Modo RotEnc","Modo Rotary Encoder")
#define TR_CHANNELS_MONITOR            "MONITOR CANALES"
#define TR_MIXERS_MONITOR              "MONITOR MEZCLAS"
#define TR_PATH_TOO_LONG               "Path muy largo"
#define TR_VIEW_TEXT                   "Ver texto"
#define TR_FLASH_BOOTLOADER            "Flash bootloader"
#define TR_FLASH_DEVICE                TR("Flash dispositivo","Flash dispositivo")
#define TR_FLASH_EXTERNAL_DEVICE       TR("Flash S.Port", "Flash dispos. S.Port")
#define TR_FLASH_RECEIVER_BY_EXTERNAL_MODULE_OTA "Flash RX por ext. OTA"
#define TR_FLASH_RECEIVER_BY_INTERNAL_MODULE_OTA "Flash RX por int. OTA"
#define TR_FLASH_FLIGHT_CONTROLLER_BY_EXTERNAL_MODULE_OTA "Flash FC by ext. OTA"
#define TR_FLASH_FLIGHT_CONTROLLER_BY_INTERNAL_MODULE_OTA "Flash FC by int. OTA"
#define TR_FLASH_BLUETOOTH_MODULE      TR("Flash módulo BT", "Flash módulo bluetooth")
#define TR_DEVICE_NO_RESPONSE          TR("Dispositivo no responde", "Dispositivo no responde")
#define TR_DEVICE_FILE_ERROR           TR("Error archivo dispositivo", "Problema archivo dispositivo")
#define TR_DEVICE_DATA_REFUSED         TR("Dispositivo rechazó datos", "Rechazados datos del dispositivo")
#define TR_DEVICE_WRONG_REQUEST        TR("Problema acceso al dispositivo", "Problema en acceso al dispositivo")
#define TR_DEVICE_FILE_REJECTED        TR("El dispositivo rechazó el archivo", "El dispositivo rechazó el archivo")
#define TR_DEVICE_FILE_WRONG_SIG       TR("Firma del archivo del dispositivo", "Firma archivo del dispositivo")
#define TR_CURRENT_VERSION             TR("Vers. actual", "Versión actual: ")
#define TR_FLASH_INTERNAL_MODULE       TR("Flash módulo int", "Flash módulo interno")
#define TR_FLASH_INTERNAL_MULTI        TR("Flash Multi int", "Flash Multi interno")
#define TR_FLASH_EXTERNAL_MODULE       TR("Flash módulo ext", "Flash módulo externo")
#define TR_FLASH_EXTERNAL_MULTI        TR("Flash Multi ext", "Flash Multi externo")
#define TR_FLASH_EXTERNAL_ELRS         TR("Flash ELRS Ext.", "Flash ELRS externo")
#define TR_FIRMWARE_UPDATE_ERROR       TR("Error act. FW", "Error actualiz. firmware")
#define TR_FIRMWARE_UPDATE_SUCCESS     "Flash ok"
#define TR_WRITING                     "Escribiendo..."
#define TR_INTERNALRF                  "RF interna"
#define TR_INTERNAL_MODULE             TR("Módulo int", "Módulo interno")
#define TR_EXTERNAL_MODULE             TR("Módulo ext", "Módulo externo")
#define TR_EXTERNALRF                  "RF externa"
#define TR_FAILSAFE                    TR("Failsafe", "Modo Failsafe)")
#define TR_FAILSAFESET                 "AJUSTES FAILSAFE"
#define TR_REG_ID                      "ID registro"
#define TR_OWNER_ID                    "ID del propietario"
#define TR_HOLD                        "Mantener"
#define TR_HOLD_UPPERCASE              "MANTENER"
#define TR_NONE                        "Ninguno"
#define TR_NONE_UPPERCASE              "NINGUNO"
#define TR_MENUSENSOR                  "SENSOR"
#define TR_POWERMETER_FREQ             "Frec."
#define TR_MENUTOOLS                   "HERRAMIENTAS"
#define TR_MIC_RECORDER                "Grabador de mic."
#define TR_PUSH_TO_RECORD              "Pulsar para grabar"
#define TR_RECORD                      "Grabar"
#define TR_STOP                        "Parar"
#define TR_REC                         "REC"
#define TR_STARTING_IN                 "Empieza en"
#define TR_GET_READY                   "Prepárese..."
#define TR_SAVED                       "Guardado:"
#define TR_SAVE_AS                     "Guardar como"
#define TR_AUTO_TRIM                   "Auto-recorte"
#define TR_TRIM_START                  "Recortar inicio"
#define TR_TRIM_END                    "Recortar fin"
#define TR_OPEN_ERROR                  "Error al abrir"
#define TR_TURN_OFF_RECEIVER           "Apague el receptor"
#define TR_STOPPING                    "Parando..."
#define TR_MENU_SPECTRUM_ANALYSER      "ANALIZADOR DE ESPECTRO"
#define TR_SENSOR                      "SENSOR"
#define TR_COUNTRY_CODE                "Código país"
#define TR_USBMODE                     "Modo USB"
#define TR_USB_CHARGE                  TR("Cargar con radio ON", "Cargar mientras radio en ON")
#define TR_JACK_MODE                   "Modo Jack"
#define TR_VOICE_LANGUAGE              "Idioma voces"
#define TR_TEXT_LANGUAGE               "Idioma Texto"
#define TR_UNITS_SYSTEM                "Unidades"
#define TR_UNITS_PPM                   "Unidades PPM"
#define TR_EDIT                        "Editar"
#define TR_INSERT_BEFORE               "Insertar antes"
#define TR_INSERT_AFTER                "Insertar después"
#define TR_COPY                        "Copiar"
#define TR_MOVE                        "Mover"
#define TR_PASTE                       "Pegar"
#define TR_PASTE_AFTER                 "Pegar después"
#define TR_PASTE_BEFORE                "Pegar antes"
#define TR_DELETE                      "Borrar"
#define TR_INSERT                      "Insertar"
#define TR_RESET_SESSION               "Resetar sesión"
#define TR_RESET_TIMER1                "Resetar Crono1"
#define TR_RESET_TIMER2                "Resetar Crono2"
#define TR_RESET_TIMER3                "Resetar Crono3"
#define TR_RESET_TELEMETRY             "Resetar Telemetría"
#define TR_STATISTICS                  "Estadísticas"
#define TR_ABOUT_US                    "Acerca de"
#define TR_USB_JOYSTICK                "Joystick USB (HID)"
#define TR_USB_MASS_STORAGE            "Almaz. USB (SD)"
#define TR_USB_SERIAL                  "Serie USB (VCP)"
#define TR_AND_SWITCH                  TR("Inter. AND", "Interruptor AND")
#define TR_SF                          "SF"
#define TR_GF                          "FG"
#define TR_ANADIAGS_CALIB              "Analógicos calibrados"
#define TR_ANADIAGS_FILTRAWDEV         "Analógicos brutos filtrados con desviación"
#define TR_ANADIAGS_UNFILTRAW          "Analógicos brutos sin filtrar"
#define TR_ANADIAGS_MINMAX             "Min., máx. y rango"
#define TR_ANADIAGS_MOVE               "Mover analógicos a sus extremos!"
#define TR_BYTES                       "bytes"
#define TR_MODULE_BIND                 BUTTON(TR("Vinc.", "Vinculado"))
#define TR_MODULE_UNBIND               BUTTON("Desvincular")
#define TR_PXX2_SELECT_RX              "Seleccione RX..."
#define TR_PXX2_DEFAULT                "<por defecto>"
#define TR_BT_SELECT_DEVICE            "Seleccione dispositivo"
#define TR_DISCOVER                    BUTTON("Descubrir")
#define TR_BUTTON_INIT                 BUTTON("Inic.")
#define TR_WAITING                     "Esperando..."
#define TR_RECEIVER_DELETE             "Borrar receptor?"
#define TR_RECEIVER_RESET              "Resetar receptor?"
#define TR_SHARE                       "Compartir"
#define TR_BIND                        "Vincular"
#define TR_PAIRING                     "Emparejando"
#define TR_BTAUDIO                     "BT Audio"
#define TR_REGISTER                    BUTTON(TR("Reg", "Registrar"))
#define TR_MODULE_RANGE                BUTTON(TR("Alcan.", "Alcance"))
#define TR_RANGE_TEST                  "Prueba alcance"
#define TR_RESET_BTN                   BUTTON("Resetar")
#define TR_KEYS_BTN                    BUTTON("Teclas")
#define TR_ANALOGS_BTN                 BUTTON(TR("Analog.","Analogicos"))
#define TR_FS_BTN                      BUTTON(TR("Int. Personal.", TR_FUNCTION_SWITCHES))
#define TR_SET                         BUTTON("Ajustar")
#define TR_TRAINER                     "Entrenador"
#define TR_CHANS                       "Canales"
#define TR_ANTENNAPROBLEM              "Problema antena TX!"
#define TR_MODELIDUSED                 TR("ID en uso", "ID modelo en uso")
#define TR_MODELIDUNIQUE               "ID es única"
#define TR_MODULE                      "Módulo"
#define TR_RX_NAME                     "Nombre Rx"
#define TR_TELEMETRY_TYPE              TR("Tipo tel.", "Tipo telemetría")
#define TR_TELEMETRY_SENSORS           "Sensores"
#define TR_VALUE                       "Valor"
#define TR_PERIOD                      "Periodo"
#define TR_INTERVAL                    "Intervalo"
#define TR_REPEAT                      "Repetir"
#define TR_ENABLE                      "Activar"
#define TR_DISABLE                     "Desactivar"
#define TR_TOPLCDTIMER                 "Crono LCD superior"
#define TR_UNIT                        "Unidad"
#define TR_TELEMETRY_NEWSENSOR         "Añadir sensor..."
#define TR_CHANNELRANGE                TR("Rango can.", "Rango canales")
#define TR_ANTENNACONFIRM1             "ANTENA EXT."
#define TR_ANTENNA_MODES_1             "Interna"
#define TR_ANTENNA_MODES_2             "Preguntar"
#define TR_ANTENNA_MODES_3             "Por modelo"
#define TR_ANTENNA_MODES_4             "Interna + Externa"
#define TR_ANTENNA_MODES_5             "Externa"
#define TR_USE_INTERNAL_ANTENNA        TR("Use antena int.", "Use antena interna")
#define TR_USE_EXTERNAL_ANTENNA        TR("Use antena ext.", "Use antena externa")
#define TR_ANTENNACONFIRM2             TR("Revise antena", "Revise que la antena esté instalada!")
#define TR_MODULE_PROTOCOL_FLEX_WARN_LINE1        "Requiere FLEX non"
#define TR_MODULE_PROTOCOL_FCC_WARN_LINE1         "Requiere FCC"
#define TR_MODULE_PROTOCOL_EU_WARN_LINE1          "Requiere EU"
#define TR_MODULE_PROTOCOL_WARN_LINE2             "firmware certificado"
#define TR_LOWALARM                    "Alarma baja"
#define TR_CRITICALALARM               "Alarma crítica"
#define TR_DISABLE_ALARM               TR("Desact. alarmas", "Desact. alarmas telem.")
#define TR_POPUP                       "Ventana emergente"
#define TR_MIN                         "Min"
#define TR_MAX                         "Máx"
#define TR_CURVE_PRESET                "Preajuste..."
#define TR_PRESET                      "Preajuste"
#define TR_MIRROR                      "Reflejar"
#define TR_CLEAR                       "Borrar"
#define TR_CLEAR_BTN                   BUTTON("Borrar")
#define TR_RESET                       "Resetar"
#define TR_RESET_SUBMENU               "Resetar..."
#define TR_COUNT                       "Contador"
#define TR_PT                          "pt"
#define TR_PTS                         "pts"
#define TR_SMOOTH                      TR3("Suaviz.", "Suaviz.", "Suavizado")
#define TR_COPY_STICKS_TO_OFS          TR("Copia palanca->subtr", "Copia palancas al subtrim")
#define TR_COPY_MIN_MAX_TO_OUTPUTS     TR("Copia min/máx a todas",  "Copia min/máx/ctr a todas las salidas")
#define TR_COPY_TRIMS_TO_OFS           TR("Copia trim->subtr", "Copia trims a subtrim")
#define TR_INCDEC                      "Inc./Decremento"
#define TR_GLOBALVAR                   "Var global"
#define TR_MIXSOURCE                   "Fuente (%)"
#define TR_MIXSOURCERAW                "Fuente (valor)"
#define TR_CONSTANT                    "Constante"
#define TR_PREFLIGHT_POTSLIDER_CHECK_1 "Off"
#define TR_PREFLIGHT_POTSLIDER_CHECK_2 "On"
#define TR_PREFLIGHT_POTSLIDER_CHECK_3 "Auto"
#define TR_PREFLIGHT                   TR("Chequeos prevuelo", "Mostrar chequeos prevuelo")
#define TR_CHECKLIST                   TR("Lista verif", "Lista verificación")
#define TR_CHECKLIST_INTERACTIVE       TR3("C-Interact", "Checklist Interact.", "Checklist interactiva ")
#define TR_AUX_SERIAL_MODE             "Puerto serie"
#define TR_AUX_SERIAL_PORT_POWER       "Alimentación del puerto"
#define TR_SCRIPT                      "Script"
#define TR_INPUTS                      "Entradas"
#define TR_OUTPUTS                     "Salidas"
#define TR_TOO_MANY_LUA_SCRIPTS        "Demasiados scripts LUA!"
#define TR_SPORT_UPDATE_POWER_MODE     "Alim. altavoz"
#define TR_SPORT_UPDATE_POWER_MODES_1  "AUTO"
#define TR_SPORT_UPDATE_POWER_MODES_2  "ON"
#define TR_NO_TELEMETRY_SCREENS        TR("No hay pant. telemetría", "No hay pantallas de telemetría")
#define TR_TOUCH_PANEL                 "Pantalla táctil:"
#define TR_FILE_SIZE                   "Tamaño archivo"
#define TR_FILE_OPEN                   "Abrirlo igualmente?"

// Horus and Taranis column headers
#define TR_PHASES_HEADERS_NAME         "Nombre"
#define TR_PHASES_HEADERS_SW           "Interrup"
#define TR_PHASES_HEADERS_RUD_TRIM     "Trim timon"
#define TR_PHASES_HEADERS_ELE_TRIM     "Trim elevador"
#define TR_PHASES_HEADERS_THT_TRIM     "Trim motor"
#define TR_PHASES_HEADERS_AIL_TRIM     "Trim alerón"
#define TR_PHASES_HEADERS_CH5_TRIM     "Trim 5"
#define TR_PHASES_HEADERS_CH6_TRIM     "Trim 6"
#define TR_PHASES_HEADERS_FAD_IN       "Aparecer"
#define TR_PHASES_HEADERS_FAD_OUT      "Desparecer"

#define TR_LIMITS_HEADERS_NAME         "Nombre"
#define TR_LIMITS_HEADERS_SUBTRIM      "Subtrim"
#define TR_LIMITS_HEADERS_MIN          "Min"
#define TR_LIMITS_HEADERS_MAX          "Máx"
#define TR_LIMITS_HEADERS_DIRECTION    "Dirección"
#define TR_LIMITS_HEADERS_CURVE        "Curva"
#define TR_LIMITS_HEADERS_PPMCENTER    "Centrado PPM"
#define TR_LIMITS_HEADERS_SUBTRIMMODE  "Modo Simétrico"
#define TR_INVERTED                    "Invertido"

// Horus layouts and widgets
#define TR_FIRST_CHANNEL             "Primer canal"
#define TR_LAST_CHANNEL              "Último canal"
#define TR_FILL_BACKGROUND           "Rellenar fondo"
#define TR_BG_COLOR                  "Color BG"
#define TR_SLIDERS                   "Sliders"
#define TR_FLIGHT_MODE               "Modo de vuelo"
#define TR_TIMER_SOURCE              "Entrada crono"
#define TR_SIZE                      "Tamaño"
#define TR_SHADOW                    "Sombra"
#define TR_ALIGNMENT                 "Alinear"
#define TR_ALIGN_LABEL               "Alinear etiqueta"
#define TR_ALIGN_VALUE               "Alinear valor"
#define TR_ALIGN_OPTS_1              "Izquierdo"
#define TR_ALIGN_OPTS_2              "Centro"
#define TR_ALIGN_OPTS_3              "Derecho"
#define TR_TEXT                      "Texto"
#define TR_COLOR                     "Color"
#define TR_PANEL1_BACKGROUND         "Fondo panel1"
#define TR_PANEL2_BACKGROUND         "Fondo panel2"
#define TR_PANEL_BACKGROUND          "Fondo"
#define TR_PANEL_COLOR               "  Color"
#define TR_WIDGET_GAUGE              "Medidor"
#define TR_WIDGET_MODELBMP           "Info Modelo"
#define TR_WIDGET_OUTPUTS            "Salidas"
#define TR_WIDGET_TEXT               "Texto"
#define TR_WIDGET_TIMER              "Crono"
#define TR_WIDGET_VALUE              "Valor"

// About screen
#define TR_ABOUTUS                   "Acerca de"

#define TR_CHR_INPUT                 "I"   // Values between A-I will work

#define TR_BEEP_VOLUME               "Volumen Beep"
#define TR_WAV_VOLUME                "Volumen Wav"
#define TR_BG_VOLUME                 TR("Volumen Bg", "Volumen background")

#define TR_TOP_BAR                   "Barra superior"
#define TR_FLASH_ERASE               "Borrar flash..."
#define TR_FLASH_WRITE               "Escribir flash..."
#define TR_OTA_UPDATE                "Actualización OTA..."
#define TR_MODULE_RESET              "Resetar módulo..."
#define TR_UNSUPPORTED_RX            "RX no soportado"
#define TR_DEVICE_RESET              "Resetar dispositivo..."
#define TR_ALTITUDE                  "Altitud"
#define TR_SCALE                     "Escala"
#define TR_VIEW_CHANNELS             "Ver Canales"
#define TR_VIEW_NOTES                "Ver Notas"
#define TR_ID                        "ID"
#define TR_PRECISION                 "Precisión"
#define TR_RATIO                     "Ratio"
#define TR_FORMULA                   "Fórmula"
#define TR_CELLINDEX                 "Numero de Celda"
#define TR_LOGS                      "Registros"
#define TR_OPTIONS                   "Opciones"
#define TR_FIRMWARE_OPTIONS          BUTTON("Opciones firmware")

#define TR_ALTSENSOR                 "Sensor Alt"
#define TR_CELLSENSOR                "Sensor de Celda"
#define TR_GPSSENSOR                 "Sensor GPS"
#define TR_GYRO                      "Giróscopo"
#define TR_CURRENTSENSOR             "Sensor"
#define TR_AUTOOFFSET                "Auto desplazamiento"
#define TR_ONLYPOSITIVE              "Positivo"
#define TR_FILTER                    "Filtro"
#define TR_TELEMETRYFULL             TR("Telem. llena!", "Todas las entradas de telemetría llenas!")
#define TR_IGNORE_INSTANCE           TR("No inst.", "Ignorar instancias")
#define TR_SHOW_INSTANCE_ID          "Mostrar ID de instancias"
#define TR_DISCOVER_SENSORS          "Descubrir sensores"
#define TR_STOP_DISCOVER_SENSORS     "Parar busqueda"
#define TR_DELETE_ALL_SENSORS        "Borrar todos"
#define TR_CONFIRMDELETE             "Está seguro " LCDW_128_LINEBREAK "de borrar todo ?"
#define TR_SELECT_WIDGET             "Seleccionar widget"
#define TR_WIDGET_FULLSCREEN         "Pantalla completa"
#define TR_REMOVE_WIDGET             "Borrar widget"
#define TR_WIDGET_SETTINGS           "Config. widget"
#define TR_REMOVE_SCREEN             "Borrar pantalla"
#define TR_SETUP_WIDGETS             "Config. widgets"
#define TR_THEME                     "Tema"
#define TR_LAYOUT                    "Diseño"
#define TR_TEXT_COLOR                "Color texto"
#define TR_MENU_INPUTS               CHAR_INPUT "Entradas"
#define TR_MENU_LUA                  CHAR_LUA "Lua scripts"
#define TR_MENU_STICKS               CHAR_STICK "Palancas"
#define TR_MENU_POTS                 CHAR_POT "Pots"
#define TR_MENU_MIN                  CHAR_FUNCTION "MIN"
#define TR_MENU_MAX                  CHAR_FUNCTION "MÁX"
#define TR_MENU_HELI                 CHAR_CYC "Cíclico"
#define TR_MENU_TRIMS                CHAR_TRIM "Trims"
#define TR_MENU_SWITCHES             CHAR_SWITCH "Interruptores"
#define TR_MENU_LOGICAL_SWITCHES     TR( CHAR_SWITCH "Interr. lógicos", CHAR_SWITCH "Interruptores lógicos")
#define TR_MENU_TRAINER              CHAR_TRAINER "Entrenador"
#define TR_MENU_CHANNELS             CHAR_CHANNEL "Canales"
#define TR_MENU_GVARS                CHAR_SLIDER "GVars"
#define TR_MENU_TELEMETRY            CHAR_TELEMETRY "Telemetría"
#define TR_MENU_DISPLAY              "MONITOR"
#define TR_MENU_OTHER                "Otros"
#define TR_MENU_INVERT               "Invertir"
#define TR_AUDIO_MUTE                TR("Audio mute","Mute si no hay sonido")
#define TR_PWM_OUTPUT                "Salida PWM"
#define TR_JITTER_FILTER             "Filtro ADC"
#define TR_DEAD_ZONE                 "Zona muerta"
#define TR_RTC_CHECK                 TR("Comprobar RTC", "Comprobar voltaje RTC")
#define TR_AUTH_FAILURE              "Fallo " LCDW_128_LINEBREAK  "autentificación"
#define TR_RACING_MODE               "Modo carrera"

#define TR_USE_THEME_COLOR           "Usar color de tema"

#define TR_ADD_ALL_TRIMS_TO_SUBTRIMS "Mover todos los Trims a Subtrims"
#define TR_DUPLICATE                 "Duplicar"
#define TR_ACTIVATE                  "Ajustar como activo"
#define TR_COLOR_PICKER              "Selector de color"
#define TR_FIXED                     "Fijo"
#define TR_EDIT_THEME_DETAILS        "Editar detalles del Tema"
#define TR_THEME_COLOR_PRIMARY1      "PRIMARY1"
#define TR_THEME_COLOR_PRIMARY2      "PRIMARY2"
#define TR_THEME_COLOR_PRIMARY3      "PRIMARY3"
#define TR_THEME_COLOR_SECONDARY1    "SECONDARY1"
#define TR_THEME_COLOR_SECONDARY2    "SECONDARY2"
#define TR_THEME_COLOR_SECONDARY3    "SECONDARY3"
#define TR_THEME_COLOR_FOCUS         "ENFOCAR"
#define TR_THEME_COLOR_EDIT          "EDITAR"
#define TR_THEME_COLOR_ACTIVE        "ACTIVAR"
#define TR_THEME_COLOR_WARNING       "AVISO"
#define TR_THEME_COLOR_DISABLED      "DESHABILITADO"
#define TR_THEME_COLOR_QM_BG         "Fondo del menú rápido"
#define TR_THEME_COLOR_QM_FG         "Primer plano del menú rápido"
#define TR_THEME_COLOR_CUSTOM        "PERSONALIZADO"
#define TR_THEME_CHECKBOX            "Casilla verificación"
#define TR_THEME_ACTIVE              "Activo"
#define TR_THEME_REGULAR             "Regular"
#define TR_THEME_WARNING             "Aviso"
#define TR_THEME_DISABLED            "Desconectado"
#define TR_THEME_EDIT                "Editar"
#define TR_THEME_FOCUS               "Enfocar"
#define TR_AUTHOR                    "Autor"
#define TR_DESCRIPTION               "Descripción"
#define TR_SAVE                      "Guardar"
#define TR_CANCEL                    "Cancelar"
#define TR_EDIT_THEME                "EDITAR TEMA"
#define TR_DETAILS                   "Detalles"

// Voice in native language
#define TR_VOICE_ENGLISH                "Inglés"
#define TR_VOICE_CHINESE                "Chino"
#define TR_VOICE_CZECH                  "Checo"
#define TR_VOICE_DANISH                 "Danés"
#define TR_VOICE_DEUTSCH                "Alemán"
#define TR_VOICE_DUTCH                  "Holandés"
#define TR_VOICE_ESPANOL                "Español"
#define TR_VOICE_FINNISH                "Finlandés"
#define TR_VOICE_FRANCAIS               "Francés"
#define TR_VOICE_HUNGARIAN              "Húngaro"
#define TR_VOICE_ITALIANO               "Italiano"
#define TR_VOICE_POLISH                 "Polaco"
#define TR_VOICE_PORTUGUES              "Portugués"
#define TR_VOICE_RUSSIAN                "Ruso"
#define TR_VOICE_SLOVAK                 "Eslovaco"
#define TR_VOICE_SWEDISH                "Sueco"
#define TR_VOICE_TAIWANESE              "Taiwanés"
#define TR_VOICE_JAPANESE               "Japonés"
#define TR_VOICE_ARABIC                 "Árabe"
#define TR_VOICE_HEBREW                 "Hebreo"
#define TR_VOICE_UKRAINIAN              "Ucraniano"
#define TR_VOICE_KOREAN                 "Coreano"

#define TR_USBJOYSTICK_LABEL           "USB Joystick"
#define TR_USBJOYSTICK_EXTMODE         "Modo"
#define TR_VUSBJOYSTICK_EXTMODE_1      "Clásico"
#define TR_VUSBJOYSTICK_EXTMODE_2      "Avanzado"
#define TR_USBJOYSTICK_SETTINGS        BUTTON("Ajuste de Canales")
#define TR_USBJOYSTICK_IF_MODE         TR("Modo Int.","Modo interface")
#define TR_VUSBJOYSTICK_IF_MODE_1      "Joystick"
#define TR_VUSBJOYSTICK_IF_MODE_2      "Gamepad"
#define TR_VUSBJOYSTICK_IF_MODE_3      "MultiAxis"
#define TR_USBJOYSTICK_CH_MODE         "Modo"
#define TR_VUSBJOYSTICK_CH_MODE_1      "Nada"
#define TR_VUSBJOYSTICK_CH_MODE_2      "Btn"
#define TR_VUSBJOYSTICK_CH_MODE_3      "Eje"
#define TR_VUSBJOYSTICK_CH_MODE_4      "Sim"
#define TR_VUSBJOYSTICK_CH_MODE_S_1    "-"
#define TR_VUSBJOYSTICK_CH_MODE_S_2    "B"
#define TR_VUSBJOYSTICK_CH_MODE_S_3    "A"
#define TR_VUSBJOYSTICK_CH_MODE_S_4    "S"
#define TR_USBJOYSTICK_CH_BTNMODE      "Modo Botón"
#define TR_VUSBJOYSTICK_CH_BTNMODE_1   "Normal"
#define TR_VUSBJOYSTICK_CH_BTNMODE_2   "Pulso"
#define TR_VUSBJOYSTICK_CH_BTNMODE_3   "SWEmu"
#define TR_VUSBJOYSTICK_CH_BTNMODE_4   "Delta"
#define TR_VUSBJOYSTICK_CH_BTNMODE_5   "Companion"
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_1 TR("Norm","Normal")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_2 TR("Puls","Pulso")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_3 TR("SWEm","SWEmul")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_4 TR("Delt","Delta")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_5 TR("CPN","Companion")
#define TR_USBJOYSTICK_CH_SWPOS        "Posiciones"
#define TR_VUSBJOYSTICK_CH_SWPOS_1     "Push"
#define TR_VUSBJOYSTICK_CH_SWPOS_2     "2POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_3     "3POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_4     "4POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_5     "5POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_6     "6POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_7     "7POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_8     "8POS"
#define TR_USBJOYSTICK_CH_AXIS         "Ejes"
#define TR_VUSBJOYSTICK_CH_AXIS_1      "X"
#define TR_VUSBJOYSTICK_CH_AXIS_2      "Y"
#define TR_VUSBJOYSTICK_CH_AXIS_3      "Z"
#define TR_VUSBJOYSTICK_CH_AXIS_4      "rotX"
#define TR_VUSBJOYSTICK_CH_AXIS_5      "rotY"
#define TR_VUSBJOYSTICK_CH_AXIS_6      "rotZ"
#define TR_VUSBJOYSTICK_CH_AXIS_7      "Slider"
#define TR_VUSBJOYSTICK_CH_AXIS_8      "Dial"
#define TR_VUSBJOYSTICK_CH_AXIS_9      "Rueda"
#define TR_USBJOYSTICK_CH_SIM          "Sim axis"
#define TR_VUSBJOYSTICK_CH_SIM_1       "Ale"
#define TR_VUSBJOYSTICK_CH_SIM_2       "Ele"
#define TR_VUSBJOYSTICK_CH_SIM_3       "Tim"
#define TR_VUSBJOYSTICK_CH_SIM_4       "Mot"
#define TR_VUSBJOYSTICK_CH_SIM_5       "Acel"
#define TR_VUSBJOYSTICK_CH_SIM_6       "Freno"
#define TR_VUSBJOYSTICK_CH_SIM_7       "Volante"
#define TR_VUSBJOYSTICK_CH_SIM_8       "Dpad"
#define TR_USBJOYSTICK_CH_INVERSION    "Inversión"
#define TR_USBJOYSTICK_CH_BTNNUM       "N. botón"
#define TR_USBJOYSTICK_BTN_COLLISION   "Colisión n. botón!"
#define TR_USBJOYSTICK_AXIS_COLLISION  "Colisión ejes!"
#define TR_USBJOYSTICK_CIRC_COUTOUT    TR("Circ. cut", "Circular cutout")
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_1 "Ninguno"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_2 "X-Y, Z-rX"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_3 "X-Y, rX-rY"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_4 "X-Y, Z-rZ"
#define TR_USBJOYSTICK_APPLY_CHANGES   BUTTON("Aplicar cambios")

#define TR_DIGITAL_SERVO          "Servo333HZ"
#define TR_ANALOG_SERVO           "Servo 50HZ"
#define TR_SIGNAL_OUTPUT          "Señal salida"
#define TR_SERIAL_BUS             "Serial bus"
#define TR_SYNC                   "Sinc"

#define TR_ENABLED_FEATURES       "Características habilitadas"
#define TR_RADIO_MENU_TABS        "Menú Radio"
#define TR_MODEL_MENU_TABS        "Menú Modelos"

#define TR_SELECT_MENU_ALL        "Todo"
#define TR_SELECT_MENU_CLR        "Borrar"
#define TR_SELECT_MENU_INV        "Invertir"

#define TR_SORT_ORDERS_1          "Nombre A-Z"
#define TR_SORT_ORDERS_2          "Nombre Z-A"
#define TR_SORT_ORDERS_3          "Menos usado"
#define TR_SORT_ORDERS_4          "Más usado"
#define TR_SORT_MODELS_BY         "Ordenar modelos por"
#define TR_CREATE_NEW             "Crear"

#define TR_MIX_SLOW_PREC          TR("Prec. lenta", "Prec. lenta arriba/abajo")
#define TR_MIX_DELAY_PREC         TR("Prec. retraso", "Prec. retraso arriba/abajo")

#define TR_THEME_EXISTS           "Ya existe un directorio de tema con el mismo nombre."

#define TR_DATE_TIME_WIDGET       "Fecha & Hora"
#define TR_RADIO_INFO_WIDGET      "Info Radio"
#define TR_LOW_BATT_COLOR         "Batería Baja"
#define TR_MID_BATT_COLOR         "Batería a mitad"
#define TR_HIGH_BATT_COLOR        "Batería llena"

#define TR_WIDGET_SIZE            "Tamaño Widget"

#define TR_DEL_DIR_NOT_EMPTY      "El directory debe estar vacío antes de borrarse"

#define TR_KEY_SHORTCUTS          "Atajos con teclas"
#define TR_CURRENT_SCREEN         "Pantalla en uso"
#define TR_SHORT_PRESS            "Presionar corto"
#define TR_LONG_PRESS             "Presionar mantenido"
#define TR_OPEN_QUICK_MENU        "Abrir Menú rápido"
#define TR_QUICK_MENU_FAVORITES   "Favoritos del Menú rápido"

// A radio with a separate RT (RTIF_ROLE_UI)
#define TR_RT_LINK_LOST                "Link to the radio part lost"
#define TR_RT_FW_DIFFERS               "Radio part firmware differs"
#define TR_RT_NO_MODEL                 "Radio part has no model"
#define TR_RT_PREVIOUS_MODEL           "Radio part has the previous model"
#define TR_RT_REJECTED                 "Radio part rejected"
#define TR_RT_REFUSED_REQUEST          "Radio part refused the request"
#define TR_RT_NO_ANSWER                "No answer from the radio part"
#define TR_RT_UPDATE                   "Firmware of the radio"
#define TR_RT_UPDATE_AGAIN             "Try again?"
#define TR_RT_UPDATE_CONFIRM           "Install now?"
#define TR_RT_UPDATE_COPYING           "Copying the original firmware. Do not switch the radio off"
#define TR_RT_UPDATE_COPY_AT           "The copy of the original firmware is here:"
#define TR_RT_UPDATE_COPY_FAILED       "No copy of the original firmware could be made, so nothing was written."
#define TR_RT_UPDATE_COPY_LENGTH       "It is longer than the app can replace."
#define TR_RT_UPDATE_COPY_READ         "Two reads of it were different."
#define TR_RT_UPDATE_COPY_SAVE         "Copy it to a PC. There is no way back without it."
#define TR_RT_UPDATE_COPY_STORE        "The file could not be stored. Is there enough free space?"
#define TR_RT_UPDATE_DONE              "Installed. A receiver may get power now."
#define TR_RT_UPDATE_FAILED            "The installation is not complete, and the radio may not start. Leave the left stick up.\nInstall again?"
#define TR_RT_UPDATE_INSTALL           "Install EdgeTX firmware"
#define TR_RT_UPDATE_KEEP_COPY         "The original firmware is stored only on this radio. Copy the file to a computer after the installation, without it there is no way back. Its folder:"
#define TR_RT_UPDATE_MODULE            "First change to a model that has \"Internal RF\" and \"External RF\" switched off."
#define TR_RT_UPDATE_NOT_SET           "Installed, but the radio part does not have all settings yet. Look at the main view before a receiver gets power."
#define TR_RT_UPDATE_NO_COPY           "The program in the radio is damaged, no copy of it can be made. Without an earlier copy there is no way back without a PC. If you stop here, the radio may not start.\nInstall all the same?"
#define TR_RT_UPDATE_NO_START          "The program does not answer. Move the left stick up.\nInstall again?"
#define TR_RT_UPDATE_NO_STATE          "The state of the radio part is not known yet. Wait a moment."
#define TR_RT_UPDATE_OFFER             "The EdgeTX firmware in the radio is of another version than this app. Until it is updated, the radio cannot be changed from here.\nUpdate it now?"
#define TR_RT_UPDATE_ONLY_PC           "If the left stick was up each time, the radio can only be repaired with a computer or a debug probe. See the instructions."
#define TR_RT_UPDATE_ORIGINAL          "The radio has its original firmware. The app can make a copy of it and install EdgeTX.\nInstall EdgeTX?"
#define TR_RT_UPDATE_PORT              "The connection to the radio part cannot be opened:"
#define TR_RT_UPDATE_POWER             "Connect the charger. The battery needs at least 30 %."
#define TR_RT_UPDATE_RECEIVER          "A receiver has power. Switch it off."
#define TR_RT_UPDATE_RESTORE           "This copy of the original firmware will be installed:"
#define TR_RT_UPDATE_RESTORED          "Installed. The radio has its original firmware again. It can switch RF on by itself.\nOpen the original app now, and do not open EdgeTX while you use it."
#define TR_RT_UPDATE_RUNNING           "Installing. Do not switch the radio off"
#define TR_RT_UPDATE_SILENT            "The radio part does not answer.\nInstall its firmware again?"
#define TR_RT_UPDATE_STICK_DOWN        "The program is written. Move the left stick down now.\nIs it down?"
#define TR_RT_UPDATE_STICK_UP          "No answer, nothing was written this time. The left stick has to be up."
#define TR_RT_UPDATE_STOP_APP          "The original app of the radio is not stopped, and it uses the same connection. Force stop, then come back.\nOpen its page in the settings?"
#define TR_RT_UPDATE_TO_ORIGINAL       "Install original firmware"
#define TR_RT_UPDATE_UNVERIFIED        "This program was not recognised as the original firmware. The copy may not be good for the way back."
#define TR_RT_UPDATE_WAIT              "Waiting for the program"
#define TR_RT_UPDATE_WARNING           "This function was tested on one radio and with one version of the bootloader only. You use it at your own risk.\n\nDo not switch the radio off, do not restart it, and do not let the battery run empty until the app says \"Installed\". In two short moments of each installation a loss of power leaves a radio that neither the app nor a restart can repair. Then a computer at the \"DSC\" port may help (not tested), otherwise only a debug probe on the opened radio. Connect the charger.\n\nNo receiver may have power. RF stops, and it can start again by itself at the end.\n\nMove the left stick up now and leave it there until the app asks you to move it down. No receiver gets power before the app says \"Installed\"."
#define TR_CALIB_NOT_STORED            "Calibration not stored"
#define TR_RF_OFF                      "RF off"
#define TR_RF_OFF_NOT_CALIBRATED       "RF off: not calibrated"
#define TR_RF_OFF_SCRIPT               "RF off: waiting for a script"
#define TR_LUA_FALLBACK                "Fallback"
#define TR_LUA_THROTTLE_SET            "Used for throttle: set the value for idle"
#define TR_LUA_THROTTLE_VALUE          "Used for throttle: this value must be idle"
#define TR_LUA_THROTTLE_NOTICE         "LUA%d: set idle as fallback for the throttle"
