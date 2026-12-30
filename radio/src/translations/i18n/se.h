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

// Original (OpenTX) SE translations author: Kjell Kernen <kjell.kernen@gmail.com>
// Adapted to EdgeTX by: Ulf Hedlund <ulfh05@hotmail.com>

/*
 * Formatting octal codes available in TR_ strings:
 *  \037\x           -sets LCD x-coord (x value in octal)
 *  \036             -newline
 *  \035             -horizontal tab (ARM only)
 *  \001 to \034     -extended spacing (value * FW/2)
 *  \0               -ends current string
 */

// Main menu
#define TR_QM_MANAGE_MODELS             "Hantera\nmodell"
#define TR_QM_MODEL_SETUP               "Modell-\ninställn."
#define TR_QM_RADIO_SETUP               "Radio-\ninställn."
#define TR_QM_UI_SETUP                  "Skärm-\ninställn."
#define TR_QM_TOOLS                     "Verktyg"
#define TR_QM_MODEL_SETTINGS            "Modell-\ninställn."
#define TR_QM_RADIO_SETTINGS            "Radio-\ninställn."
#define TR_QM_FLIGHT_MODES              TR_SFC_AIR("Kör-\nlägen", "Flyg-\nlägen")
#define TR_QM_INPUTS                    "Input"
#define TR_QM_MIXES                     "Mixar"
#define TR_QM_OUTPUTS                   "Output"
#define TR_QM_CURVES                    "Kurvor"
#define TR_QM_GLOBAL_VARS               "Globala\nvariabler"
#define TR_QM_LOGICAL_SW                "Logiska\nbrytare"
#define TR_QM_SPEC_FUNC                 "Special-\nfunctioner"
#define TR_QM_CUSTOM_LUA                "Anpassade\nskript"
#define TR_QM_TELEM                     "Telemetri"
#define TR_QM_GLOB_FUNC                 "Globala\nfunktioner"
#define TR_QM_TRAINER                   "Lärare"
#define TR_QM_HARDWARE                  "Hårdvara"
#define TR_QM_ABOUT                     "Om\nEdgeTX"
#define TR_QM_THEMES                    "Teman"
#define TR_QM_TOP_BAR                   "Toppmeny"
#define TR_QM_SCREEN_1                  "Skärm 1"
#define TR_QM_SCREEN_2                  "Skärm 2"
#define TR_QM_SCREEN_3                  "Skärm 3"
#define TR_QM_SCREEN_4                  "Skärm 4"
#define TR_QM_SCREEN_5                  "Skärm 5"
#define TR_QM_SCREEN_6                  "Skärm 6"
#define TR_QM_SCREEN_7                  "Skärm 7"
#define TR_QM_SCREEN_8                  "Skärm 8"
#define TR_QM_SCREEN_9                  "Skärm 9"
#define TR_QM_SCREEN_10                 "Skärm 10"
#define TR_QM_ADD_SCREEN                "Lägg till\nskärm"
#define TR_QM_APPS                      "Appar"
#define TR_QM_STORAGE                   "Lagring"
#define TR_QM_RESET                     TR_SFC_AIR("Återställ\nkörning", "Återställ\nflygning")
#define TR_QM_CHAN_MON                  "Kanal-\növersikt"
#define TR_QM_LS_MON                    "LS-\nmonitor"
#define TR_QM_STATS                     "Statistik"
#define TR_QM_DEBUG                     "Debugga"
#define TR_MAIN_MODEL_SETTINGS          "Modellinställningar"
#define TR_MAIN_RADIO_SETTINGS          "Radioinställningar"
#define TR_MAIN_MENU_MANAGE_MODELS      "Hantera modell"
#define TR_MAIN_MENU_MODEL_NOTES        "Modell- anteckn."
#define TR_MAIN_MENU_CHANNEL_MONITOR    "Kanal- monitor"
#define TR_MONITOR_SWITCHES             "ÖVERSIKT - LOGISKA BRYTARE"
#define TR_MAIN_MENU_MODEL_SETTINGS     "Modell- inställn."
#define TR_MAIN_MENU_RADIO_SETTINGS     "Radio- inställn."
#define TR_MAIN_MENU_SCREEN_SETTINGS    "UI Setup"
#define TR_MAIN_MENU_STATISTICS         "Statistik"
#define TR_MAIN_MENU_ABOUT_EDGETX       "Om EdgeTX"
#define TR_MAIN_VIEW_X                  "Skärm "
#define TR_MAIN_MENU_THEMES             "TEMAN"
#define TR_MAIN_MENU_APPS               "Appar"
#define TR_MENUHELISETUP                "HELIKOPTER"
#define TR_MENUFLIGHTMODES              TR_SFC_AIR("KÖRLÄGEN", "FLYGLÄGEN")
#define TR_MENUFLIGHTMODE               TR_SFC_AIR("KÖRLÄGE", "FLYGLÄGE")
#define TR_MENUINPUTS                   "INPUT"
#define TR_MENULIMITS                   "OUTPUT"
#define TR_MENUCURVES                   "KURVOR"
#define TR_MIXES                        "MIXAR"
#define TR_MENU_GLOBAL_VARS             "GLOBALA VARIABLER"
#define TR_MENULOGICALSWITCHES          "LOGISKA BRYTARE"
#define TR_MENUCUSTOMFUNC               "SPECIALFUNKTIONER"
#define TR_MENUCUSTOMSCRIPTS            "SKRIPT"
#define TR_MENUTELEMETRY                "TELEMETRI"
#define TR_MENUSPECIALFUNCS             "GLOBALA FUNKTIONER"
#define TR_MENUTRAINER                  "LÄRARE"
#define TR_HARDWARE                     "HÅRDVARA"
#define TR_USER_INTERFACE               "Toppmeny"
#define TR_SD_CARD                      "SD-KORT"
#define TR_DEBUG                        "Debug"
#define TR_MENU_RADIO_SWITCHES          TR("BRYTARE","TEST AV BRYTARE")
#define TR_MENUCALIBRATION              "KALIBRERA"
#define TR_FUNCTION_SWITCHES            "Anpassningsbara brytare"
// End Main menu

#define TR_MINUTE_SINGULAR              "minut"
#define TR_MINUTE_PLURAL1               "minuter"
#define TR_MINUTE_PLURAL2               "minuter"

// NON ZERO TERMINATED STRINGS
#define TR_OFFON_1                      "Av"
#define TR_OFFON_2                      "På"
#define TR_MMMINV_1                     "---"
#define TR_MMMINV_2                     "INV"
#define TR_VBEEPMODE_1                  "Tyst"
#define TR_VBEEPMODE_2                  "Alarm"
#define TR_VBEEPMODE_3                  "Ej knapp"
#define TR_VBEEPMODE_4                  "Alla"
#define TR_COUNTDOWNVALUES_1            "5s"
#define TR_COUNTDOWNVALUES_2            "10s"
#define TR_COUNTDOWNVALUES_3            "20s"
#define TR_COUNTDOWNVALUES_4            "30s"
#define TR_VBLMODE_1                    "Av"
#define TR_VBLMODE_2                    TR("Knapp","Knappar")
#define TR_VBLMODE_3                    TR("Spak","Spakar")
#define TR_VBLMODE_4                    "Allt"
#define TR_VBLMODE_5                    "PÅ"
#define TR_TRNMODE_1                    "Av"
#define TR_TRNMODE_2                    TR("+=","Addera")
#define TR_TRNMODE_3                    TR(":=","Ersätt")
#define TR_TRNCHN_1                     "KA1"
#define TR_TRNCHN_2                     "KA2"
#define TR_TRNCHN_3                     "KA3"
#define TR_TRNCHN_4                     "KA4"
#define TR_AUX_SERIAL_MODES_1           "AV"
#define TR_AUX_SERIAL_MODES_2           "Speglad telemetri"
#define TR_AUX_SERIAL_MODES_3           "Telemetri in"
#define TR_AUX_SERIAL_MODES_4           TR("SBUS Trn Inv.","SBUS Trainer Inv.")
#define TR_AUX_SERIAL_MODES_5           "SBUS Lärare"
#define TR_AUX_SERIAL_MODES_6           "LUA"
#define TR_AUX_SERIAL_MODES_7           "CLI"
#define TR_AUX_SERIAL_MODES_8           "GPS"
#define TR_AUX_SERIAL_MODES_9           "Debug"
#define TR_AUX_SERIAL_MODES_10          "SpaceMouse"
#define TR_AUX_SERIAL_MODES_11          "Extern modul"

#define TR_GLOBAL                       "Global"
#define TR_SWTYPES_1                    "Ingen"
#define TR_SWTYPES_2                    "2 pos flipp"
#define TR_SWTYPES_3                    "2 pos"
#define TR_SWTYPES_4                    "3 pos"
#define TR_SWTYPES_5                    TR_GLOBAL

#define TR_POTTYPES_1                   "Ingen"
#define TR_POTTYPES_2                   "Vred"
#define TR_POTTYPES_3                   TR("Vred m. mitt","Vred med mittläge")
#define TR_POTTYPES_4                   "Reglage"
#define TR_POTTYPES_5                   TR("Multipos","Flerlägesväljare")
#define TR_POTTYPES_6                   "X-axel"
#define TR_POTTYPES_7                   "Y-axel"
#define TR_POTTYPES_8                   "Brytare"
#define TR_VPERSISTENT_1                "Av"
#define TR_VPERSISTENT_2                "Session"
#define TR_VPERSISTENT_3                "Nolla själv"
#define TR_COUNTRY_CODES_1              TR("US","Amerika")
#define TR_COUNTRY_CODES_2              TR("JP","Japan")
#define TR_COUNTRY_CODES_3              TR("EU","Europa")
#define TR_USBMODES_1                   "Fråga"
#define TR_USBMODES_2                   "Joystick"
#define TR_USBMODES_3                   TR3("SD-kort","SD-kort","SD-kortlagring")
#define TR_USBMODES_4                   "Seriell"
#define TR_MODEL_USBMODES_1             TR_GLOBAL
#define TR_MODEL_USBMODES_2             TR_USBMODES_1
#define TR_MODEL_USBMODES_3             TR_USBMODES_2
#define TR_MODEL_USBMODES_4             TR_USBMODES_3
#define TR_MODEL_USBMODES_5             TR_USBMODES_4
#define TR_JACK_MODES_1                 "Fråga"
#define TR_JACK_MODES_2                 "Audio"
#define TR_JACK_MODES_3                 "Lärare"
#define TR_SBUS_INVERSION_VALUES_1      "normal"
#define TR_SBUS_INVERSION_VALUES_2      "ej inverterad"
#define TR_MULTI_CUSTOM                 "Anpassad"
#define TR_VTRIMINC_1                   TR("Expo","Exponentiell")
#define TR_VTRIMINC_2                   TR("xFin","Extra fin")
#define TR_VTRIMINC_3                   "Fin"
#define TR_VTRIMINC_4                   "Medium"
#define TR_VTRIMINC_5                   "Grov"
#define TR_VDISPLAYTRIMS_1              "Nej"
#define TR_VDISPLAYTRIMS_2              "Ändring"
#define TR_VDISPLAYTRIMS_3              "Ja"
#define TR_VBEEPCOUNTDOWN_1             "Tyst"
#define TR_VBEEPCOUNTDOWN_2             "Pip"
#define TR_VBEEPCOUNTDOWN_3             "Röst"
#define TR_VBEEPCOUNTDOWN_4             "Vibrera"
#define TR_VBEEPCOUNTDOWN_5             TR("Pip&Vib","Pip & Vibrera")
#define TR_VBEEPCOUNTDOWN_6             TR("Rst&Vib","Röst & Vibrera")
#define TR_VVARIOCENTER_1               "Pip"
#define TR_VVARIOCENTER_2               "Tyst"
#define TR_CURVE_TYPES_1                "Normal"
#define TR_CURVE_TYPES_2                "Anpassad"

#define TR_ADCFILTERVALUES_1            TR_GLOBAL
#define TR_ADCFILTERVALUES_2            "Av"
#define TR_ADCFILTERVALUES_3            "På"

#define TR_VCURVETYPE_1                 "Diff"
#define TR_VCURVETYPE_2                 "Expo"
#define TR_VCURVETYPE_3                 "Funk"
#define TR_VCURVETYPE_4                 "Egen"
#define TR_VMLTPX_1                     "Addera"
#define TR_VMLTPX_2                     "Multiplicera"
#define TR_VMLTPX_3                     "Ersätt"

#define TR_CSWTIMER                     TR("Tim", "Timer")
#define TR_CSWSTICKY                    "Sticky"
#define TR_CSWSTAY                      "Edge"

#define TR_SF_TRAINER                   "Lärare"
#define TR_SF_INST_TRIM                 "Spara trimmar"
#define TR_SF_RESET                     "Återställ"
#define TR_SF_SET_TIMER                 "Sätt"
#define TR_SF_VOLUME                    "Volym"
#define TR_SF_FAILSAFE                  "Sätt failsafe"
#define TR_SF_RANGE_CHECK               "Range check"
#define TR_SF_MOD_BIND                  "Parkoppla modul"
#define TR_SF_RGBLEDS                   "RGB ledljus"

#define TR_SOUND                        "Spela ljud"
#define TR_PLAY_TRACK                   "Spela upp"
#define TR_PLAY_VALUE                   "Säg värde"
#define TR_SF_HAPTIC                    "Haptisk"
#define TR_SF_PLAY_SCRIPT               "Lua-skript"
#define TR_SF_BG_MUSIC                  "Musik"
#define TR_SF_BG_MUSIC_PAUSE            "Pausa musik"
#define TR_SF_LOGS                      "Logga data"
#define TR_ADJUST_GVAR                  "Justera"
#define TR_SF_BACKLIGHT                 "Belysning"
#define TR_SF_VARIO                     "Vario"
#define TR_SF_TEST                      "Test"
#define TR_SF_SAFETY                    "Lås"

#define TR_SF_SCREENSHOT                "Skärmbild"
#define TR_SF_RACING_MODE               "Tävlingsläge"
#define TR_SF_DISABLE_TOUCH             "Ej pekskärm"
#define TR_SF_DISABLE_KEYS              "No Keys"
#define TR_SF_DISABLE_AUDIO_AMP         TR("Audioförst. av","Audioförstärkare av")
#define TR_SF_SET_SCREEN                TR_BW_COL("Visa skärm", "Sätt huvudskärm")
#define TR_SF_PUSH_CUST_SWITCH          "Tryck CS"
#define TR_SF_LCD_TO_VIDEO              "LCD till Video"

#define TR_FSW_RESET_TELEM              TR("Telm","Telemetri")
#define TR_FSW_RESET_TRIMS              "Trims"
#define TR_FSW_RESET_TIMERS_1           "Tmr1"
#define TR_FSW_RESET_TIMERS_2           "Tmr2"
#define TR_FSW_RESET_TIMERS_3           "Tmr3"

#define TR_VFSWRESET_1                  TR_FSW_RESET_TIMERS_1
#define TR_VFSWRESET_2                  TR_FSW_RESET_TIMERS_2
#define TR_VFSWRESET_3                  TR_FSW_RESET_TIMERS_3
#define TR_VFSWRESET_4                  "Alla"
#define TR_VFSWRESET_5                  TR_FSW_RESET_TELEM
#define TR_VFSWRESET_6                  TR_FSW_RESET_TRIMS
#define TR_FUNCSOUNDS_1                 TR("Bp1","Beep1")
#define TR_FUNCSOUNDS_2                 TR("Bp2","Beep2")
#define TR_FUNCSOUNDS_3                 TR("Bp3","Beep3")
#define TR_FUNCSOUNDS_4                 TR("Wrn1","Warn1")
#define TR_FUNCSOUNDS_5                 TR("Wrn2","Warn2")
#define TR_FUNCSOUNDS_6                 TR("Chee","Cheep")
#define TR_FUNCSOUNDS_7                 TR("Rata","Ratata")
#define TR_FUNCSOUNDS_8                 "Tick"
#define TR_FUNCSOUNDS_9                 TR("Sirn","Siren")
#define TR_FUNCSOUNDS_10                "Ring"
#define TR_FUNCSOUNDS_11                TR("SciF","SciFi")
#define TR_FUNCSOUNDS_12                TR("Robt","Robot")
#define TR_FUNCSOUNDS_13                TR("Chrp","Chirp")
#define TR_FUNCSOUNDS_14                "Tada"
#define TR_FUNCSOUNDS_15                TR("Crck","Crickt")
#define TR_FUNCSOUNDS_16                TR("Alrm","AlmClk")

#define TR_VUNITSSYSTEM_1               "Metriska"
#define TR_VUNITSSYSTEM_2               TR("Britt.","Brittiska")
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

#define TR_VTELEMSCREENTYPE_1           "Inget"
#define TR_VTELEMSCREENTYPE_2           "Siffror"
#define TR_VTELEMSCREENTYPE_3           "Staplar"
#define TR_VTELEMSCREENTYPE_4           "Skript"
#define TR_GPSFORMAT_1                  "DMS"
#define TR_GPSFORMAT_2                  "NMEA"


#define TR_VSWASHTYPE_1                 "---"
#define TR_VSWASHTYPE_2                 "120"
#define TR_VSWASHTYPE_3                 "120X"
#define TR_VSWASHTYPE_4                 "140"
#define TR_VSWASHTYPE_5                 "90"

#define TR_STICK_NAMES0                 "Rod"
#define TR_STICK_NAMES1                 "Hjd"
#define TR_STICK_NAMES2                 "Gas"
#define TR_STICK_NAMES3                 "Ske"
#define TR_SURFACE_NAMES0               "Rod"
#define TR_SURFACE_NAMES1               "Gas"

#define TR_ROTARY_ENC_OPT_1             "Normal"
#define TR_ROTARY_ENC_OPT_2             "Inverterad"
#define TR_ROTARY_ENC_OPT_3             "V-I H-N"
#define TR_ROTARY_ENC_OPT_4             "V-I H-A"
#define TR_ROTARY_ENC_OPT_5             "V-N E-I"

#define TR_ON_ONE_SWITCHES_1            "PÅ"
#define TR_ON_ONE_SWITCHES_2            "Ett"

#define TR_HATSMODE                     "Hattläge"
#define TR_HATSOPT_1                    "Endast trimm"
#define TR_HATSOPT_2                    "Endast knapp"
#define TR_HATSOPT_3                    "Ändringsbar"
#define TR_HATSOPT_4                    TR_GLOBAL
#define TR_HATSMODE_TRIMS               "Hattläge: Trimmar"
#define TR_HATSMODE_KEYS                "Hattläge: Knappar"
#define TR_HATSMODE_KEYS_HELP           "Vänster sida:\n"\
                                        "   Höger = MDL\n"\
                                        "   Upp = SYS\n"\
                                        "   Ner = TELE\n"\
                                        "\n"\
                                        "Höger sida:\n"\
                                        "   Vänster = PAGE<\n"\
                                        "   Höger = PAGE>\n"\
                                        "   Upp = PREV/INC\n"\
                                        "   Ner = NEXT/DEC"

#define TR_IMU_VSRCRAW_1                "TltX"
#define TR_IMU_VSRCRAW_2                "TltY"
#define TR_IMU_VSRCRAW_3                "Accl"

#define TR_CYC_VSRCRAW_1                "CYK1"
#define TR_CYC_VSRCRAW_2                "CYK2"
#define TR_CYC_VSRCRAW_3                "CYK3"

#define TR_SRC_BATT                     "Batt"
#define TR_SRC_BAT_CURRENT              "BatI"
#define TR_SRC_BAT_POWER                "BatP"
#define TR_SRC_TIME                     "Tid"
#define TR_SRC_GPS                      "GPS"
#define	TR_SRC_LIGHT                    "Omgivande ljus"
#define TR_SRC_TIMER                    "Tmr"

#define TR_VTMRMODES_1                  "Av"
#define TR_VTMRMODES_2                  "På"
#define TR_VTMRMODES_3                  "Strt"
#define TR_VTMRMODES_4                  "GAs"
#define TR_VTMRMODES_5                  "GA%"
#define TR_VTMRMODES_6                  "GAt"
#define TR_VTRAINER_MASTER_OFF          "AV"
#define TR_VTRAINER_MASTER_JACK         "Lärare/Uttag"
#define TR_VTRAINER_SLAVE_JACK          "Elev/Uttag"
#define TR_VTRAINER_MASTER_SBUS_MODULE  "Lärare/SBUS-modul"
#define TR_VTRAINER_MASTER_CPPM_MODULE  "Lärare/CPPM-modul"
#define TR_VTRAINER_MASTER_BATTERY      "Lärare/Seriell"
#define TR_VTRAINER_BLUETOOTH_1         TR("Lärare/BT","Lärare/Bluetooth")
#define TR_VTRAINER_BLUETOOTH_2         TR("Elev/BT","Elev/Bluetooth")
#define TR_VTRAINER_MULTI               "Lärare/Multi"
#define TR_VTRAINER_CRSF                "Lärare/CRSF"

#define TR_VFAILSAFE_1                  "Ej inställt"
#define TR_VFAILSAFE_2                  "Lås senaste"
#define TR_VFAILSAFE_3                  TR("Eget","Egna värden")
#define TR_VFAILSAFE_4                  "Inga pulser"
#define TR_VFAILSAFE_5                  "Mottagare"
#define TR_VSENSORTYPES_1               "Anpassad"
#define TR_VSENSORTYPES_2               "Beräknad"
#define TR_VFORMULAS_1                  "Addera"
#define TR_VFORMULAS_2                  TR("Medel","Medelvärde")
#define TR_VFORMULAS_3                  TR("Min","Minimum")
#define TR_VFORMULAS_4                  TR("Max","Maximum")
#define TR_VFORMULAS_5                  TR("Multipl.","Multiplicera")
#define TR_VFORMULAS_6                  "Summera"
#define TR_VFORMULAS_7                  "Cell"
#define TR_VFORMULAS_8                  TR("Förbrukn.","Förbrukning")
#define TR_VFORMULAS_9                  "Avstånd"
#define TR_VPREC_1                      "0.--"
#define TR_VPREC_2                      "0.0"
#define TR_VPREC_3                      "0.00"
#define TR_VCELLINDEX_1                 "Lägsta"
#define TR_VCELLINDEX_2                 "1"
#define TR_VCELLINDEX_3                 "2"
#define TR_VCELLINDEX_4                 "3"
#define TR_VCELLINDEX_5                 "4"
#define TR_VCELLINDEX_6                 "5"
#define TR_VCELLINDEX_7                 "6"
#define TR_VCELLINDEX_8                 "7"
#define TR_VCELLINDEX_9                 "8"
#define TR_VCELLINDEX_10                "Högsta"
#define TR_VCELLINDEX_11                "Skillnad"
#define TR_SUBTRIMMODES_1               CHAR_DELTA " (endast center)"
#define TR_SUBTRIMMODES_2               "= (symmetrisk)"
#define TR_TIMER_DIR_1                  TR("Återst.", "Visa återstående")
#define TR_TIMER_DIR_2                  TR("Förbrukad", "Visa förbrukad")

#define TR_FONT_SIZES_1                 "STD"
#define TR_FONT_SIZES_2                 "FET"
#define TR_FONT_SIZES_3                 "XXS"
#define TR_FONT_SIZES_4                 "XS"
#define TR_FONT_SIZES_5                 "L"
#define TR_FONT_SIZES_6                 "XL"
#define TR_FONT_SIZES_7                 "XXL"
#define TR_FONT_SIZES_8                 "LXL"

#define TR_ENTER                        "[ENTER]"
#define TR_OK                           TR_BW_COL(TR("\010\010\010[OK]", "\010\010\010\010\010[OK]"), "Ok")
#define TR_EXIT                         TR_BW_COL("EXIT", "RTN")

#define TR_YES                          "Ja"
#define TR_NO                           "Nej"
#define TR_DELETEMODEL                  "RADERA MODELL"
#define TR_COPYINGMODEL                 "Kopierar..."
#define TR_MOVINGMODEL                  "Flyttar..."
#define TR_LOADINGMODEL                 "Laddar..."
#define TR_UNLABELEDMODEL               "Utan etikett"
#define TR_NAME                         "Namn"
#define TR_MODELNAME                    "Modellnamn"
#define TR_PHASENAME                    "Lägesnamn"
#define TR_MIXNAME                      "Mixernamn"
#define TR_INPUTNAME                    TR("Namn","Inputnamn")
#define TR_EXPONAME                     TR("Namn","Radnamn")
#define TR_NO_PICTURE                   "Ingen bild"
#define TR_BITMAP                       "Modellikon"
#define TR_TIMER                        TR("Timer","Timer ")
#define TR_NO_TIMERS                    "Inga timers"
#define TR_START                        "Start"
#define TR_NEXT                         "Nästa"
#define TR_ELIMITS                      TR("Gränser++","Utökade gränser")
#define TR_ETRIMS                       TR("Trimmar++","Utökade trimmar")
#define TR_TRIMINC                      TR("Trimning","Trimmökning")
#define TR_DISPLAY_TRIMS                TR("Visa trimm", "Visa trimmar")
#define TR_TTRACE                       TR("Källa", "Källa")
#define TR_TTRIM                        TR("Gastrimm", "Trimma endast tomgång")
#define TR_TTRIM_SW                     TR("Trimmknp", "Trimmknapp")
#define TR_BEEPCTR                      TR("Cntr. pip", "Pip när centrerad")
#define TR_PROTOCOL                     TR("Proto.", "Protokoll")
#define TR_PPMFRAME                     "PPM-paket"
#define TR_REFRESHRATE                  TR("Refresh", "Refresh rate")
#define TR_WARN_BATTVOLTAGE             TR("Utspänning = VBAT: ", "VARNING: Utspänning är VBAT: ")
#define TR_WARN_5VOLTS                  "VARNING: Spänning ut är 5 volt"
#define TR_MS                           "ms"
#define TR_SWITCH                       "Brytare"
#define TR_FS_COLOR_LIST_1              "Anpassad"
#define TR_FS_COLOR_LIST_2              "Av"
#define TR_FS_COLOR_LIST_3              "Vit"
#define TR_FS_COLOR_LIST_4              "Röd"
#define TR_FS_COLOR_LIST_5              "Grön"
#define TR_FS_COLOR_LIST_6              "Gul"
#define TR_FS_COLOR_LIST_7              "Orange"
#define TR_FS_COLOR_LIST_8              "Blå"
#define TR_FS_COLOR_LIST_9              "Rosa"
#define TR_GROUP                        "Grupp"
#define TR_GROUP_ALWAYS_ON              "Alltid på"
#define TR_LUA_OVERRIDE                 "Tillåt Lua override"
#define TR_LAST                         "Sist"
#define TR_MORE_INFO                    "Mer info"
#define TR_SWITCH_TYPE                  "Typ"
#define TR_SWITCH_STARTUP               "Uppstart"
#define TR_SWITCH_GROUP                 "Grupp"
#define TR_SF_SWITCH                    "Trigger"
#define TR_TRIMS                        "Trimmar"
#define TR_FADEIN                       "Tona in"
#define TR_FADEOUT                      "Tona ut"
#define   TR_CHECKTRIMS                  TR_BW_COL("\006Kolla\012trimmar", "Kolla FL-trimmar")
#define TR_SWASHTYPE                    "Swashtyp"
#define TR_COLLECTIVE                   "Kollektiv"
#define TR_AILERON                      "Skevroderkälla"
#define TR_ELEVATOR                     "Höjdroderkälla"
#define TR_SWASHRING                    "Swashring"
#define TR_MODE                         "Typ"
#define TR_LEFT_STICK                   "Vänster"
#define TR_SUBTYPE                      "Subtyp"
#define TR_NOFREEEXPO                   "Ingen ledig expo!"
#define TR_NOFREEMIXER                  "Ingen ledig mixer!"
#define TR_SOURCE                       "Källa"
#define TR_WEIGHT                       "Vikt"
#define TR_SIDE                         "Sida"
#define TR_OFFSET                       "Offset"
#define TR_TRIM                         "Trimm"
#define TR_CURVE                        "Kurva"
#define TR_FLMODE                       TR("Flygläge","Flyglägen")
#define TR_MIXWARNING                   "Varning"
#define TR_OFF                          "AV"
#define TR_ANTENNA                      "Antenn"
#define TR_NO_INFORMATION               TR("Ingen info", "Ingen information")
#define TR_MULTPX                       "Multiplex"
#define TR_DELAYDOWN                    TR("Dröj ner","Fördröj ner")
#define TR_DELAYUP                      TR("Dröj upp","Fördröj upp")
#define TR_SLOWDOWN                     TR("Trög ner","Långsam ner")
#define TR_SLOWUP                       TR("Trög upp","Långsam upp")
#define TR_CV                           "KU"
#define TR_GV                           TR("G","GV")
#define TR_RANGE                        "MinMax"
#define TR_CENTER                       "Center"
#define TR_ALARM                        "Alarm"
#define TR_BLADES                       "Blad"
#define TR_SCREEN                       "Skärm\001"
#define TR_SOUND_LABEL                  "Ljud"
#define TR_LENGTH                       "Tid"
#define TR_BEEP_LENGTH                  "Piplängd"
#define TR_BEEP_PITCH                   "Pipton"
#define TR_HAPTIC_LABEL                 "Vibration"
#define TR_STRENGTH                     "Styrka"
#define TR_IMU_LABEL                    "IMU"
#define TR_IMU_OFFSET                   "Offset"
#define TR_IMU_MAX                      "Max"
#define TR_CONTRAST                     "Kontrast"
#define TR_ALARMS_LABEL                 "Alarm"
#define TR_BATTERY_RANGE                TR("Batt. min-max", "Batteriindikator min-max")
#define TR_BATTERYCHARGING              "Laddar..."
#define TR_BATTERYFULL                  "Batteri fullt"
#define TR_CHARGE_DETECTING             "Detekterar..."
#define TR_CHARGE_TOPPING_OFF           "Toppladdar..."
#define TR_CHARGE_NOT_CHARGING          "Laddar inte"
#define TR_PRESS_RTN_TO_CLOSE           "Tryck RTN för att stänga"
#define TR_PRESS_RTN_TO_POWER_OFF       "Tryck RTN för att stänga av"
#define TR_BATTERYNONE                  "None!"
#define TR_BATTERYWARNING               "Batteri"
#define TR_INACTIVITYALARM              "Inaktivitet"
#define TR_MEMORYWARNING                "Lite minne"
#define TR_ALARMWARNING                 "Ljud av"
#define TR_RSSI_SHUTDOWN_ALARM          TR("RSSI avstängn.", "Kolla RSSI vid avstängning")
#define TR_TRAINER_SHUTDOWN_ALARM       TR("Lärare alarm", "Kolla läraranslutningen")
#define TR_MODEL_STILL_POWERED          TR("Modell på","Modellen är på")
#define TR_TRAINER_STILL_CONNECTED      "Lärare fortfarande ansluten"
#define TR_TRAINER_JACK_MODE            "Lärarsladd"
#define TR_TRAINER_JACK_MODES_1         "Crossover"
#define TR_TRAINER_JACK_MODES_2         "Standard"
#define TR_USB_STILL_CONNECTED          "USB är ansluten"
#define TR_MODEL_SHUTDOWN               "Stänga av?"
#define TR_PRESS_ENTER_TO_CONFIRM       "Tryck [ENTER] för att bekräfta"
#define TR_THROTTLE_LABEL               "Gas"
#define TR_THROTTLE_START               "Gas Start"
#define TR_THROTTLEREVERSE              TR("Omv. gas", "Omvänd gas")
#define TR_MINUTEBEEP                   "Minutpip"
#define TR_BEEPCOUNTDOWN                "Nedräkning"
#define TR_PERSISTENT                   "Beständig"
#define TR_BACKLIGHT_LABEL              "Belysning"
#define TR_STATUS_LED                   "Status-LED"
#define TR_STATUS_LED_ERROR             "Fel"
#define TR_STATUS_LED_READY             "Klar"
#define TR_STATUS_LED_EMIT              "Sänder"
#define TR_STATUS_LED_COLORS_1          "Röd"
#define TR_STATUS_LED_COLORS_2          "Grön"
#define TR_STATUS_LED_COLORS_3          "Blå"
#define TR_STATUS                       "Status"
#define TR_BLONBRIGHTNESS               "Ljusstyrka på"
#define TR_BLOFFBRIGHTNESS              "Ljusstyrka av"
#define TR_KEYS_BACKLIGHT               "Tangentbelysning"
#define TR_ONE_LOG_PER_DAY              "En logg per dag"
#define TR_KEY_LOCK_FMT                 "Knapplås (%s+%s håll)"
#define TR_KEYS_LOCKED                  "Knappar låsta"
#define TR_KEYS_LOCKED_FMT              TR_BW_COL("%s+%s för att låsa upp", "Knappar låsta (%s+%s för att låsa upp)")
#define TR_KEYS_UNLOCKED                "Knappar upplåsta"
#define TR_TOUCH_ENABLED                "Pekskärm aktiverad"
#define TR_TOUCH_DISABLED               "Pekskärm inaktiverad"
#define TR_SPLASHSCREEN                 "Startbild"
#define TR_PLAY_HELLO                   "Startljud"
#define TR_PWR_ON_DELAY                 "Fördröj start"
#define TR_PWR_OFF_DELAY                "Fördröj avslut"
#define TR_PWR_AUTO_OFF                 TR("Auto avstängn.","Automatisk avstängning")
#define TR_PWR_ON_OFF_HAPTIC            TR("Tx AV/PÅ vibr.","Radio AV/PÅ vibration")
#define TR_BLCOLOR                      "Färg"
#define TR_THROTTLE_WARNING             TR("Gasvarn.", "Gasvarning")
#define TR_CUSTOM_THROTTLE_WARNING      TR("Egen pos", "Egen position?")
#define TR_CUSTOM_THROTTLE_WARNING_VAL  TR("Pos. %", "Position %")
#define TR_SWITCHWARNING                TR("Bryt.varn.", "Brytarvarning")
#define TR_POTWARNINGSTATE              TR("Vred&Regl.", "Vred & reglage")
#define TR_POTWARNING                   TR("Vredläge", "Vredlägen")
#define TR_TIMEZONE                     "Tidszon"
#define TR_ADJUST_RTC                   "Justera RTC"
#define TR_GPS                          "GPS"
#define TR_DEF_CHAN_ORD                 TR("Kanalordning","Förvald kanalordning")
#define TR_STICKS                       "Axlar"
#define TR_POTS                         "Vred"
#define TR_SWITCHES                     "Brytare"
#define TR_SWITCHES_DELAY               TR("Fördröj ljud", "Fördröj ljuduppspelning")
#define TR_SLAVE                        "Elev"
#define TR_MULTIPLIER                   "Styrka"
#define TR_CAL                          "Kal."
#define TR_CALIBRATION                  BUTTON("Kalibrering")
#define TR_VTRIM                        "Trimm - +"
#define TR_CALIB_DONE                   "Kalibrering klar"

#define TR_MENUTOSTART                  TR_ENTER " FÖR ATT STARTA"
#define TR_MENUWHENDONE                 TR_ENTER " NÄR KLAR"
#define TR_AXISDIR                      "AXELRIKTN."
#define TR_MENUAXISDIR                  "[ENTER HÅLL] "  TR_AXISDIR
#define TR_SETMIDPOINT                  TR_BW_COL(TR_SFC_AIR("CENTRERA VRED", TR("CENTRERA AXLAR", "CENTRERA AXLAR/REGLAGE")), "CENTRERA AXLAR/REGLAGE")
#define TR_MOVESTICKSPOTS               TR_BW_COL(TR_SFC_AIR("RÖR ST/GA/VRED/AXLAR", "RÖR AXLAR/VRED"), "RÖR AXLAR/VRED")
#define TR_NODATA                       "DATA SAKNAS"
#define TR_US                           "us"
#define TR_HZ                           "Hz"

#define TR_TMIXMAXMS                    "Tmix max"
#define TR_FREE_STACK                   "Fri stack"
#define TR_INT_GPS_LABEL                "Intern GPS"
#define TR_HEARTBEAT_LABEL              "Heartbeat"
#define TR_LUA_SCRIPTS_LABEL            "Lua-skript"
#define TR_FREE_MEM_LABEL               "Ledigt minne"
#define TR_DURATION_MS                  TR("[D]","Varaktighet(ms): ")
#define TR_INTERVAL_MS                  TR("[I]","Intervall(ms): ")
#define TR_MEM_USED_SCRIPT              "Skript(B): "
#define TR_MEM_USED_WIDGET              "Widget(B): "
#define TR_MEM_USED_EXTRA               "Extra(B): "
#define TR_STACK_MIX                    "Mix: "
#define TR_STACK_AUDIO                  "Audio: "
#define TR_GPS_FIX_YES                  "Fix: Nej"
#define TR_GPS_FIX_NO                   "Fix: Ja"
#define TR_GPS_SATS                     "Sats: "
#define TR_GPS_HDOP                     "Hdop: "
#define TR_STACK_MENU                   "Meny: "
#define TR_TIMER_LABEL                  "Timer"
#define TR_THROTTLE_PERCENT_LABEL       "Gas %"
#define TR_BATT_LABEL                   "Batteri"
#define TR_SESSION                      "Session"
#define TR_MENUTORESET                  TR_ENTER " nollar"
#define TR_PPM_TRAINER                  "TR"
#define TR_CH                           "KA"
#define TR_MODEL                        "MODELL"
#define TR_FM                           TR_SFC_AIR("KL", "FL")
#define TR_PRESS_ANY_KEY_TO_SKIP        "Avbryt med valfri knapp"
#define TR_THROTTLE_NOT_IDLE            "Gasen är på!"
#define TR_ALARMSDISABLED               "Alarmen avstängda!"
#define TR_PRESSANYKEY                  TR("\010Tryck på en knapp", "Tryck på valfri knapp")
#define TR_BAD_RADIO_DATA               "Radiodata felaktig eller saknas"
#define TR_RADIO_DATA_RECOVERED         TR3("Anv. backupradiodata","Anv. backupradioinställningar","Radioinställningar återställda från backup")
#define TR_RADIO_DATA_UNRECOVERABLE     TR3("Ogiltiga radioinställn.","Ogiltiga radioinställningar", "Kan inte läsa giltiga radioinställningar")
#define TR_STORAGE_FORMAT               "SD-lagring förbereds"
#define TR_RADIO_SETUP                  "INSTÄLLNINGAR"
#define TR_MENUVERSION                  "VERSION"
#define TR_MENU_RADIO_ANALOGS_CALIB     "KALIBRERADE ANALOGA"
#define TR_MENU_RADIO_ANALOGS_RAWLOWFPS "RÅA ANALOGA (5Hz)"
#define TR_MENU_FSWITCH                 "ANPASSNINGSBARA BRYTARE"
#define   TR_TRIMS2OFFSETS               TR_BW_COL("\006[Spara trimvärden]", "[Spara trimvärden]")
#define TR_CHANNELS2FAILSAFE            "Kanaler->Failsafe"
#define TR_CHANNEL2FAILSAFE             "Kanal->Failsafe"
#define TR_MENUMODELSEL                 TR("MODELL","VÄLJ MODELL")
#define TR_MENU_MODEL_SETUP             TR("MODELLINSTÄLLNING","MODELLINSTÄLLNINGAR")
#define TR_MENULOGICALSWITCH            "LOGISK BRYTARE"
#define TR_MENUSTAT                     "STATISTIK"
#define TR_MENUDEBUG                    "DEBUG"
#define TR_MONITOR_CHANNELS             "KANALÖVERSIKT - KA %d-%d"
#define TR_MONITOR_OUTPUT_DESC          "Utdata"
#define TR_MONITOR_MIXER_DESC           "Mixar"
#define TR_RECEIVER_NUM                 TR("RxNum","Mottagare nr.")
#define TR_RECEIVER                     "Mottagare"
#define TR_MULTI_RFTUNE                 TR("Frekv.just", "Finjustera radiofrekvens")
#define TR_MULTI_RFPOWER                "RF styrka"
#define TR_MULTI_WBUS                   "Output"
#define TR_MULTI_TELEMETRY              "Telemetri"
#define TR_MULTI_VIDFREQ                TR("Vid.frekv", "Videofrekvens")
#define TR_RF_POWER                     "RF styrka"
#define TR_MULTI_FIXEDID                TR("FastID", "Fast ID")
#define TR_MULTI_OPTION                 TR("Alternativ", "Alternativets värde")
#define TR_MULTI_AUTOBIND               TR("Bind ka.","Parkoppla via kanal")
#define TR_DISABLE_CH_MAP               TR("Mappa ej KA", "Inaktivera kanalmappning")
#define TR_DSMP_ENABLE_AETR             TR("Enb. AETR", "Enable AETR")
#define TR_DISABLE_TELEM                TR("Ej telem.", "Inaktivera telemetri")
#define TR_MULTI_LOWPOWER               TR("Låg effekt", "Lågeffektläge")
#define TR_MULTI_LNA_DISABLE            "LNA disable"
#define TR_MODULE_TELEMETRY             TR("S.Port", "S.Port link")
#define TR_MODULE_TELEM_ON              TR("På", "Aktiverad")
#define TR_DISABLE_INTERNAL             TR("Inaktiv. int. RF", "Inaktivera intern RF")
#define TR_MODULE_NO_SERIAL_MODE        TR("!seriellt läge", "Ej i seriellt läge")
#define TR_MODULE_NO_INPUT              TR("Ingen input", "Ingen seriell input")
#define TR_MODULE_NO_TELEMETRY          TR3("Ingen telem.", "Ingen MULTI_TELEMETRY", "Ingen MULTI_TELEMETRY detekterad")
#define TR_MODULE_WAITFORBIND           "Parkoppla för att ladda protokoll"
#define TR_MODULE_BINDING               "Parkopplar"
#define TR_MODULE_UPGRADE_ALERT         TR3("Uppdat.krävs", "Modulen måste uppdateras", "Modulen\nbehöver uppdateras")
#define TR_MODULE_UPGRADE               TR("Uppdat. rekomm", "Moduluppdatering rekommenderas")
#define TR_REBIND                       "Ny parkoppling krävs"
#define TR_REG_OK                       "Registrering ok"
#define TR_BIND_OK                      "Parkoppling klar"
#define TR_BINDING_CH1_8_TELEM_ON       "Ka 1-8 Telem på"
#define TR_BINDING_CH1_8_TELEM_OFF      "Ka 1-8 Telem av"
#define TR_BINDING_CH9_16_TELEM_ON      "Ka 9-16 Telem på"
#define TR_BINDING_CH9_16_TELEM_OFF     "Ka 9-16 Telem av"
#define TR_PROTOCOL_INVALID             TR("Prot ogiltigt", "Ogiltigt protokoll")
#define TR_MODULE_STATUS                TR("Status", "Modulstatus")
#define TR_MODULE_SYNC                  TR("Synk", "Proto synk.status")
#define TR_MULTI_SERVOFREQ              TR("Servofrekv", "Servouppdateringsfrekvens")
#define TR_MULTI_MAX_THROW              TR("Max. utslag", "Aktivera max. utslag")
#define TR_MULTI_RFCHAN                 TR("RF kanal", "Välj RF kanal")
#define TR_GPS_COORDS_FORMAT            TR("GPS-koord.", "GPS-koordinater")
#define TR_VARIO                        TR("Vario", "Variometer")
#define TR_PITCH_AT_ZERO                "Ton vid noll"
#define TR_PITCH_AT_MAX                 "Ton vid max"
#define TR_REPEAT_AT_ZERO               TR("Rep. vid noll", "Repetera vid noll")
#define TR_BATT_CALIB                   TR("Kalib. batt." ,"Kalibrera batteri")
#define TR_VOLTAGE                      "Volt"
#define TR_MODULE_SENSOR_VOLTAGE        "Spänning"
#define TR_MODULE_SENSOR_CURRENT        "Ström"
#define TR_SELECT_MODEL                 "Välj modell"
#define TR_SELECT_MODE                  "Välj läge"
#define TR_CREATE_MODEL                 "Skapa modell"
#define TR_FAVORITE_LABEL               "Favoriter"
#define TR_MODELS_MOVED                 "Oanvända modeller flyttade till"
#define TR_NEW_MODEL                    "Ny modell"
#define TR_LABEL_MODEL                  "Sätt modelletikett"
#define TR_MOVE_UP                      "Flytta upp"
#define TR_MOVE_DOWN                    "Flytta ner"
#define TR_ENTER_LABEL                  "Ange etikett"
#define TR_LABELS                       "Etiketter"
#define TR_ACTIVE                       "Aktiv"
#define TR_NEW                          "Ny"
#define TR_NEW_LABEL                    "Ny etikett"
#define TR_RENAME_LABEL                 "Byt namn på etikett"
#define TR_DELETE_LABEL                 "Radera etikett"
#define TR_DUPLICATE_MODEL              "Duplicera modell"
#define TR_COPY_MODEL                   "Kopiera modell"
#define TR_MOVE_MODEL                   "Flytta modell"
#define TR_BACKUP_MODEL                 "Modellbackup"
#define TR_DELETE_MODEL                 "Radera modell"
#define TR_RESTORE_MODEL                "Återställ modell"
#define TR_DELETE_INPUT_LINE            "Radera inputrad"
#define TR_DELETE_MIX_LINE              "Radera mixerrad"
#define TR_SDCARD_ERROR                 "SD-kortfel"
#define TR_SDCARD                       "SD-kort"
#define TR_NO_FILES_ON_SD               "Inga filer på SD!"
#define TR_NO_SDCARD                    "SD-kort saknas"
#define TR_WAITING_FOR_RX               "Väntar på Rx..."
#define TR_WAITING_FOR_MODULE           TR("Inväntar modul", "Inväntar radiomodulen...")
#define TR_NO_TOOLS                     "Inga verktyg tillgängliga"
#define TR_NORMAL                       "Normal"
#define TR_NOT_INVERTED                 "Ej inv"
#define TR_NOT_CONNECTED                "!Ansluten"
#define TR_CONNECTED                    "Ansluten"
#define TR_FLEX_915                     "Flex 915MHz"
#define TR_FLEX_868                     "Flex 868MHz"
#define TR_16CH_WITHOUT_TELEMETRY       TR("16KA utan telem.", "16 KA utan telemetri")
#define TR_16CH_WITH_TELEMETRY          TR("16KA med telem.", "16 KA med telemetri")
#define TR_MODULES_RX_VERSION           BUTTON("Moduler / Rx version")
#define TR_SHOW_MIXER_MONITORS          "Visa mixervärden"
#define TR_MENU_MODULES_RX_VERSION      "MODULER / RX VERSION"
#define TR_MENU_FIRM_OPTIONS            "FIRMWAREFUNKTIONER"
#define TR_IMU                          "IMU"
#define TR_STICKS_POTS_SLIDERS          "Axlar/Vred/Reglage"
#define TR_RF_PROTOCOL                  "RF Protokoll"
#define TR_MODULE_OPTIONS               "Modulalternativ"
#define TR_RTC_BATT                     "RTC batteri"
#define TR_SPECTRUM_ANALYSER_EXT        "Spektrum (EXT)"
#define TR_SPECTRUM_ANALYSER_INT        "Spektrum (INT)"
#define TR_GHOST_MODULE_CONFIG          "Konfig Ghostmodul"
#define TR_GPS_MODEL_LOCATOR            "GPS modellokalisering"
#define TR_GPS_URI_STANDARD            "Standard"
#define TR_GPS_URI_APPLE_MAPS          "Apple Maps"
#define TR_REFRESH                      "Uppdatera"
#define TR_SDCARD_FULL                  "SD-kortet fullt"
#define TR_SDCARD_FULL_EXT               TR_BW_COL(TR_SDCARD_FULL "\036Loggar och " LCDW_128_LINEBREAK "skärmklipp inaktiverade", TR_SDCARD_FULL "\nLoggar och skärmklipp inaktiverade")
#define TR_NEEDS_FILE                   "BEHÖVER FIL"
#define TR_EXT_MULTI_SPEC               "opentx-inv"
#define TR_INT_MULTI_SPEC               "stm-opentx-noinv"
#define TR_INCOMPATIBLE                 "Inkompatibel"
#define TR_WARNING                      "VARNING"
#define TR_STORAGE_WARNING              "LAGRINGS-"
#define TR_THROTTLE_UPPERCASE           "GAS-"
#define TR_ALARMSWARN                   "ALARM"
#define TR_SWITCHWARN                   "BRYTAR-"
#define TR_FAILSAFEWARN                 "FAILSAFE-"
#define TR_TEST_WARNING                 TR("TEST", "TESTBYGGE")
#define TR_TEST_NOTSAFE                 "Använd endast för test"
#define TR_WARN_RTC_BATTERY_LOW         "RTC-batteriet lågt"
#define TR_WARN_MULTI_LOWPOWER          "Lågeffektläge"
#define TR_BATTERY                      "BATTERI"
#define TR_WRONG_PCBREV                 "Fel PCB detekterad"
#define TR_EMERGENCY_MODE               "EMERGENCY MODE"
#define TR_NO_FAILSAFE                  "Failsafe ej angiven"
#define TR_KEYSTUCK                     "Knappfel"
#define TR_VOLUME                       "Volym"
#define TR_BRIGHTNESS                   "Ljusstyrka"
#define TR_CONTROL                      "Kontroll"
#define TR_SF_OVERRIDDEN                "Åsidosatt av SF/GF"
#define TR_TTL_WARNING                  "Varning: Överskrid inte 3.3V på TX/RX-pinnarna!"
#define TR_FUNC                         "Funktion"
#define TR_V1                           "Värde 1"
#define TR_V2                           "Värde 2"
#define TR_DURATION                     "Varaktighet"
#define TR_DELAY                        "Fördröjning"
#define TR_NO_SOUNDS_ON_SD              "Inga ljud på SD"
#define TR_NO_MODELS_ON_SD              "Inga modeller på SD"
#define TR_NO_BITMAPS_ON_SD             "Inga ikoner på SD"
#define TR_NO_SCRIPTS_ON_SD             "Inga skript på SD"
#define TR_SCRIPT_SYNTAX_ERROR          TR("Syntaxfel", "Skriptsyntaxfel")
#define TR_SCRIPT_PANIC                 "Script panic"
#define TR_SCRIPT_ERROR                 "Okänt fel"
#define TR_PLAY_FILE                    "Spela"
#define TR_DELETE_FILE                  "Radera"
#define TR_COPY_FILE                    "Kopiera"
#define TR_RENAME_FILE                  "Byt namn"
#define TR_ASSIGN_BITMAP                "Tilldela ikon"
#define TR_EXECUTE_FILE                 "Kör"
#define TR_REMOVED                      " borttagen"
#define TR_SD_INFO                      "Information"
#define TR_NA                           "N/A"
#define TR_TIME                         "Tid"
#define TR_BAUDRATE                     "Baudrate"
#define TR_CRSF_ARMING_MODE             TR("Aktivera m.", "Aktivera med")
#define TR_CRSF_ARMING_MODES            TR_CH"5", TR_SWITCH
#define TR_SAMPLE_MODE                  TR("Sampling","Sample Mode")
#define TR_SAMPLE_MODES_1               "Normal"
#define TR_SAMPLE_MODES_2               "OneBit"
#define TR_LOADING                      "Laddar..."
#define TR_DELETE_THEME                 "Radera tema?"
#define TR_SAVE_THEME                   "Spara tema?"
#define TR_EDIT_COLOR                   "Redigera färg"
#define TR_BACKLIGHT_TIMER              "Timeout vid inaktivitet"
#define TR_NO_THEME_IMAGE               "Ingen temabild"

#define TR_MODEL_QUICK_SELECT           "Snabbval av modell"
#define TR_LABELS_SELECT                "Etikettval"
#define TR_LABELS_MATCH                 "Etikettmatchning"
#define TR_FAV_MATCH                    "Matcha favoriter"
#define TR_LABELS_SELECT_MODE_1         "Flerval"
#define TR_LABELS_SELECT_MODE_2         "Enskilt val"
#define TR_LABELS_MATCH_MODE_1          "Matcha alla"
#define TR_LABELS_MATCH_MODE_2          "Matcha någon"
#define TR_FAV_MATCH_MODE_1             "Måste matcha"
#define TR_FAV_MATCH_MODE_2             "Alternativt matcha"

#define TR_NO_TEMPLATES                 "Det finns inga modellmallar i denna katalog"
#define TR_SAVE_TEMPLATE                "Spara som mall"
#define TR_BLANK_MODEL                  "Tom modell"
#define TR_BLANK_MODEL_INFO             "Skapa en tom modell"
#define TR_FILE_EXISTS                  "FILEN FINNS REDAN"
#define TR_ASK_OVERWRITE                "Vill du skriva över?"

#define TR_BLUETOOTH                    "Bluetooth"
#define TR_BLUETOOTH_INIT               "Init"
#define TR_BLUETOOTH_DIST_ADDR          "Dist addr"
#define TR_BLUETOOTH_LOCAL_ADDR         "Lokal addr"
#define TR_BLUETOOTH_PIN_CODE           "PIN-kod"
#define TR_BLUETOOTH_NODEVICES          "Inga enheter funna"
#define TR_BLUETOOTH_SCANNING           "Skannar..."
#define TR_BLUETOOTH_MODES_1            "---"
#define TR_BLUETOOTH_MODES_2            "Telemetri"
#define TR_BLUETOOTH_MODES_3            "Lärare"
#define TR_BLUETOOTH_MODES_4            "Aktiverad"
#define TR_SD_INFO_TITLE                "SD INFO"
#define TR_SD_SECTORS                   "Sektorer:"
#define TR_SD_SIZE                      "Strl:"
#define TR_TYPE                         "Typ"
#define TR_GVARS                        "GLOBAL V."
#define TR_GLOBAL_VAR                   "Global variabel"
#define TR_OWN                          "Egen"
#define TR_DATE                         "Datum"
#define TR_MONTHS_1                     "Jan"
#define TR_MONTHS_2                     "Feb"
#define TR_MONTHS_3                     "Mar"
#define TR_MONTHS_4                     "Apr"
#define TR_MONTHS_5                     "Maj"
#define TR_MONTHS_6                     "Jun"
#define TR_MONTHS_7                     "Jul"
#define TR_MONTHS_8                     "Aug"
#define TR_MONTHS_9                     "Sep"
#define TR_MONTHS_10                    "Okt"
#define TR_MONTHS_11                    "Nov"
#define TR_MONTHS_12                    "Dec"
#define TR_ROTARY_ENCODER               "R.H."
#define TR_ROTARY_ENC_MODE              TR("Rullhjulsinst.","Rullhjulsinställning")
#define TR_CHANNELS_MONITOR             "Kanalöversikt"
#define TR_MIXERS_MONITOR               "MIXERSKÄRM"
#define TR_PATH_TOO_LONG                "För lång sökväg"
#define TR_VIEW_TEXT                    "Visa text"

#define TR_FLASH_BOOTLOADER             "Skriv bootloader"
#define TR_FLASH_DEVICE                 "Flasha enhet"
#define TR_FLASH_EXTERNAL_DEVICE        "Flasha extern enhet"
#define TR_FLASH_RECEIVER_BY_EXTERNAL_MODULE_OTA          "Flash Rx gnm ext. OTA"
#define TR_FLASH_RECEIVER_BY_INTERNAL_MODULE_OTA          "Flash Rx gnm int. OTA"
#define TR_FLASH_FLIGHT_CONTROLLER_BY_EXTERNAL_MODULE_OTA "Flash FC gnm ext. OTA"
#define TR_FLASH_FLIGHT_CONTROLLER_BY_INTERNAL_MODULE_OTA "Flash FC gnm int. OTA"
#define TR_FLASH_BLUETOOTH_MODULE       TR("Flasha BT-modul", "Flasha Bluetoothmodul")
#define TR_DEVICE_NO_RESPONSE           TR("Enheten svarar ej", "Enheten svarar inte")
#define TR_DEVICE_FILE_ERROR            TR("Device file prob.", "Device file prob.")
#define TR_DEVICE_DATA_REFUSED          TR("Device data refused", "Device data refused")
#define TR_DEVICE_WRONG_REQUEST         TR("Device access problem", "Device access problem")
#define TR_DEVICE_FILE_REJECTED         TR("Device file refused", "Device file refused")
#define TR_DEVICE_FILE_WRONG_SIG        TR("Device file sig.", "Device file sig.")
#define TR_CURRENT_VERSION              TR("Nuvarande ver. ", "Nuvarande version: ")
#define TR_FLASH_INTERNAL_MODULE        "Flasha intern modul"
#define TR_FLASH_INTERNAL_MULTI         TR("Flasha int. Multi", "Flasha intern Multi")
#define TR_FLASH_EXTERNAL_MODULE        "Flasha extern modul"
#define TR_FLASH_EXTERNAL_MULTI         TR("Flasha ext. Multi", "Flasha extern Multi")
#define TR_FLASH_EXTERNAL_ELRS          TR("Flasha ext. ELRS", "Flasha extern ELRS")

#define TR_FIRMWARE_UPDATE_ERROR        TR("FW uppdat.fel","Firmware uppdateringsfel")
#define TR_FIRMWARE_UPDATE_SUCCESS      "Flashning OK"
#define TR_WRITING                      "Skriver..."
#define TR_INTERNALRF                   "Intern radiomodul"
#define TR_INTERNAL_MODULE              TR("Int. modul","Intern modul")
#define TR_EXTERNAL_MODULE              TR("Ext. modul","Extern modul")
#define TR_EXTERNALRF                   "Extern radiomodul"
#define TR_FAILSAFE                     TR("Failsafe", "Failsafeläge")
#define TR_FAILSAFESET                  "Failsafeinställning"
#define TR_REG_ID                       "Reg. ID"
#define TR_OWNER_ID                     "Ägar-ID"
#define TR_HOLD                         "Håll"
#define TR_HOLD_UPPERCASE               "HÅLL"
#define TR_NONE                         "Ingen"
#define TR_NONE_UPPERCASE               "INGEN"
#define TR_MENUSENSOR                   "SENSOR"
#define TR_POWERMETER_FREQ              "Frekv."
#define TR_MENUTOOLS                    "VERKTYG"
#define TR_MIC_RECORDER                 "Mikrofoninspelning"
#define TR_PUSH_TO_RECORD               "Tryck för att spela in"
#define TR_RECORD                       "Spela in"
#define TR_STOP                         "Stoppa"
#define TR_REC                          "REC"
#define TR_STARTING_IN                  "Startar om"
#define TR_GET_READY                    "Gör dig redo..."
#define TR_SAVED                        "Sparad:"
#define TR_SAVE_AS                      "Spara som"
#define TR_AUTO_TRIM                    "Autotrim"
#define TR_TRIM_START                   "Trimm start"
#define TR_TRIM_END                     "Trimm slut"
#define TR_OPEN_ERROR                   "Öppningsfel"
#define TR_TURN_OFF_RECEIVER            "Stäng av mottagare"
#define TR_STOPPING                     "Stoppar..."
#define TR_MENU_SPECTRUM_ANALYSER       "SPEKTRUMANALYSATOR"
#define TR_SENSOR                       "SENSOR"
#define TR_COUNTRY_CODE                 "Landskod"
#define TR_USBMODE                      "USB-läge"
#define TR_USB_CHARGE                   "Ladda när radion är på"
#define TR_JACK_MODE                    "Uttagsläge"
#define TR_VOICE_LANGUAGE               "Röstspråk"
#define TR_TEXT_LANGUAGE                "Textspråk"
#define TR_UNITS_SYSTEM                 "Enheter"
#define TR_UNITS_PPM                    "PPM-enheter"
#define TR_EDIT                         "Redigera"
#define TR_INSERT_BEFORE                "Addera före"
#define TR_INSERT_AFTER                 "Addera efter"
#define TR_COPY                         "Kopiera"
#define TR_MOVE                         "Flytta"
#define TR_PASTE                        "Infoga"
#define TR_PASTE_AFTER                  "Klistra in efter"
#define TR_PASTE_BEFORE                 "Klistra in före"
#define TR_DELETE                       "Radera"
#define TR_INSERT                       "Addera"
#define TR_RESET_SESSION                "Återställ session"
#define TR_RESET_TIMER1                 "Återställ timer1"
#define TR_RESET_TIMER2                 "Återställ timer2"
#define TR_RESET_TIMER3                 "Återställ timer3"
#define TR_RESET_TELEMETRY              "Återställ telemetri"
#define TR_STATISTICS                   "Statistik"
#define TR_ABOUT_US                     "Om EdgeTX"
#define TR_USB_JOYSTICK                 "USB-joystick (HID)"
#define TR_USB_MASS_STORAGE             "USB-lagring (SD)"
#define TR_USB_SERIAL                   "USB Seriell (Debug)"
#define TR_AND_SWITCH                   "AND-brytare"
#define TR_SF                           "SF"
#define TR_GF                           "GF"
#define TR_ANADIAGS_CALIB               "Kalibrerade analoga"
#define TR_ANADIAGS_FILTRAWDEV          "Filterade råa analoga med avvikelse"
#define TR_ANADIAGS_UNFILTRAW           "Ofiltrerade råa analoga"
#define TR_ANADIAGS_MINMAX              "Min., max. och omfång"
#define TR_ANADIAGS_MOVE                "Rör analoga till sina ytterlägen!"
#define TR_BYTES                        "byte"
#define TR_MODULE_BIND                  BUTTON(TR("Bnd", "Parkoppla"))
#define TR_MODULE_UNBIND                BUTTON("Glöm")
#define TR_PXX2_SELECT_RX               "Välj Rx"
#define TR_PXX2_DEFAULT                 "<default>"
#define TR_BT_SELECT_DEVICE             "Välj enhet"
#define TR_DISCOVER                     BUTTON("Upptäck")
#define TR_BUTTON_INIT                  BUTTON("Init")
#define TR_WAITING                      "Väntar..."
#define TR_RECEIVER_DELETE              "Radera mottagare?"
#define TR_RECEIVER_RESET               "Återställ mottagare?"
#define TR_SHARE                        "Dela"
#define TR_BIND                         "Parkopplar"
#define TR_PAIRING                      "Parar"
#define TR_BTAUDIO                      "BT Audio"
#define TR_REGISTER                     BUTTON(TR("Reg", "Registrera"))
#define TR_MODULE_RANGE                 BUTTON(TR("Tst", "Testa"))
#define TR_RANGE_TEST                   "Test av radiolänkkvalitet (begränsad signalstyrka)"
#define TR_RESET_BTN                    TR(BUTTON("Nolla"), BUTTON("Återställ"))
#define TR_KEYS_BTN                     BUTTON(TR("Bryt.","Brytare"))
#define TR_ANALOGS_BTN                  BUTTON(TR("Ana.","Analoga"))
#define TR_FS_BTN                       BUTTON(TR("Anp. bryt.", TR_FUNCTION_SWITCHES))
#define TR_SET                          BUTTON(TR("Def", "Ställ in"))
#define TR_TRAINER                      "Lärare"
#define TR_CHANS                        "Kan"
#define TR_ANTENNAPROBLEM               "Fel på TX-antennen"
#define   TR_MODELIDUSED                 TR_BW_COL(TR("ID använt i:","Mottagar-ID använt i:"), "ID använt i:")
#define TR_MODELIDUNIQUE                "ID är unikt"
#define TR_MODULE                       "Modul"
#define TR_RX_NAME                      "Rx namn"
#define TR_TELEMETRY_TYPE               TR("Tel.typ", "Telemetrityp")
#define TR_TELEMETRY_SENSORS            "Sensorer"
#define TR_VALUE                        "Värde"
#define TR_PERIOD                       "Period"
#define TR_INTERVAL                     "Intervall"
#define TR_REPEAT                       "Upprepa"
#define TR_ENABLE                       "Aktivera"
#define TR_DISABLE                      "Inaktivera"
#define TR_TOPLCDTIMER                  "Översta LCD timer"
#define TR_UNIT                         "Enhet"
#define TR_TELEMETRY_NEWSENSOR          "Lägg till..."
#define TR_CHANNELRANGE                 TR("Kanalomr.", "Kanalområde")
#define TR_AFHDS3_ONE_TO_ONE_TELEMETRY  TR("Unicast/Tel.", "Unicast/Telemetri")
#define TR_AFHDS3_ONE_TO_MANY           "Multicast"
#define TR_AFHDS3_ACTUAL_POWER          TR("Act. pow", "Actual power")
#define TR_IBUS2_SENSORS_MODE_ONLY      "Sensorerna kan endast ställas in i iBUS2-läge."
#define TR_REGION                       "Region"
#define TR_ANTENNACONFIRM1              "EXT. ANTENN"

#define TR_ANTENNA_MODES_1              "Intern"
#define TR_ANTENNA_MODES_2              "Fråga"
#define TR_ANTENNA_MODES_3              "Per modell"
#define TR_ANTENNA_MODES_4              "Intern + Extern"
#define TR_ANTENNA_MODES_5              "Extern"

#define TR_USE_INTERNAL_ANTENNA         TR("Anv int. antenn", "Använd intern antenn")
#define TR_USE_EXTERNAL_ANTENNA         TR("Anv ext. antenn", "Använd extern antenn")
#define TR_ANTENNACONFIRM2              TR("Kontr. antenn", "Kontrollera att antennen är installerad!")
#define TR_MODULE_PROTOCOL_FLEX_WARN_LINE1        "Kräver inte"
#define TR_MODULE_PROTOCOL_FCC_WARN_LINE1         "Kräver FCC-"
#define TR_MODULE_PROTOCOL_EU_WARN_LINE1          "Kräver EU-"
#define TR_MODULE_PROTOCOL_WARN_LINE2             "certifierad firmware"
#define TR_LOWALARM                     "Lågalarm"
#define TR_CRITICALALARM                "Kritiskt alarm"
#define TR_DISABLE_ALARM                TR("Inaktivera alarm", "Inaktivera telemetrialarm")
#define TR_POPUP                        "Popup"
#define TR_MIN                          "Min"
#define TR_MAX                          "Max"
#define TR_CURVE_PRESET                 "Förinställd..."
#define TR_PRESET                       "Lutning"
#define TR_MIRROR                       "Spegla"
#define TR_CLEAR                        "Rensa"
#define TR_CLEAR_BTN                    BUTTON("Rensa")
#define TR_RESET                        "Återställ"
#define TR_RESET_SUBMENU                "Återställ..."
#define TR_COUNT                        "Antal"
#define TR_PT                           "pt"
#define TR_PTS                          "pkt"
#define TR_SMOOTH                       "Mjuk"
#define TR_COPY_STICKS_TO_OFS           TR("Kop. axel->subtrim","Spara axelläge som subtrim")
#define TR_COPY_MIN_MAX_TO_OUTPUTS      TR("Kop. min/max för allt","Kopiera min/max/center till all output")
#define TR_COPY_TRIMS_TO_OFS            TR("Kop. trim->subtrim","Spara trimmar som subtrim")
#define TR_INCDEC                       "Öka/Minska"
#define TR_GLOBALVAR                    "Globala var"
#define TR_MIXSOURCE                    "Källa (%)"
#define TR_MIXSOURCERAW                 "Källa (värde)"
#define TR_CONSTANT                     "Konstant"
#define TR_PREFLIGHT_POTSLIDER_CHECK_1  "Av"
#define TR_PREFLIGHT_POTSLIDER_CHECK_2  "På"
#define TR_PREFLIGHT_POTSLIDER_CHECK_3  "Auto"
#define TR_PREFLIGHT                    "Startkontroller"
#define TR_CHECKLIST                    TR("Checklista", "Visa checklista")
#define TR_CHECKLIST_INTERACTIVE        TR3("C-Interakt", "Interakt. checklista", "Interaktiv checklista")
#define TR_AUX_SERIAL_MODE              "Serieport"
#define TR_AUX_SERIAL_PORT_POWER        "Strömkälla"
#define TR_SCRIPT                       "Programkod"
#define TR_INPUTS                       "Inputs"
#define TR_OUTPUTS                      "Outputs"
#define TR_TOO_MANY_LUA_SCRIPTS         "För många Lua-skript!"
#define TR_SPORT_UPDATE_POWER_MODE      "S.Port Pwr"
#define TR_SPORT_UPDATE_POWER_MODES_1   "Auto"
#define TR_SPORT_UPDATE_POWER_MODES_2   "På"
#define TR_NO_TELEMETRY_SCREENS         "Ingen telemetriskärm"
#define TR_TOUCH_PANEL                  "Pekskärm:"
#define TR_FILE_SIZE                    "Filstorlek"
#define TR_FILE_OPEN                    "Öppna ändå?"

// Horus and Taranis column headers
#define TR_PHASES_HEADERS_NAME          "Namn"
#define TR_PHASES_HEADERS_SW            "Brytare"
#define TR_PHASES_HEADERS_RUD_TRIM      "Rodertrimm"
#define TR_PHASES_HEADERS_ELE_TRIM      "Höjdrodertrimm"
#define TR_PHASES_HEADERS_THT_TRIM      "Gastrimm"
#define TR_PHASES_HEADERS_AIL_TRIM      "Skevrodertrimm"
#define TR_PHASES_HEADERS_CH5_TRIM      "Trimm 5"
#define TR_PHASES_HEADERS_CH6_TRIM      "Trimm 6"
#define TR_PHASES_HEADERS_FAD_IN        "Tona in"
#define TR_PHASES_HEADERS_FAD_OUT       "Tona ut"

#define TR_LIMITS_HEADERS_NAME          "Namn"
#define TR_LIMITS_HEADERS_SUBTRIM       "Subtrimm"
#define TR_LIMITS_HEADERS_MIN           "Min"
#define TR_LIMITS_HEADERS_MAX           "Max"
#define TR_LIMITS_HEADERS_DIRECTION     "Riktning"
#define TR_LIMITS_HEADERS_CURVE         "Kurva"
#define TR_LIMITS_HEADERS_PPMCENTER     "PPM-center"
#define TR_LIMITS_HEADERS_SUBTRIMMODE   "Subtrim-läge"
#define TR_INVERTED                     "Inverterad"

// Horus layouts and widgets
#define TR_FIRST_CHANNEL                "Första kanal"
#define TR_LAST_CHANNEL                 "Sista kanal"
#define TR_FILL_BACKGROUND              "Fyll bakgrund?"
#define TR_BG_COLOR                     "Bakgrundsfärg"
#define TR_SLIDERS                      "Reglage"
#define TR_FLIGHT_MODE                  "Flygläge"
#define TR_TIMER_SOURCE                 "Timerkälla"
#define TR_SIZE                         "Storlek"
#define TR_SHADOW                       "Skugga"
#define TR_ALIGNMENT                    "Justering"
#define TR_ALIGN_LABEL                  "Justera etikett"
#define TR_ALIGN_VALUE                  "Justera värde"
#define TR_ALIGN_OPTS_1                 "Vänster"
#define TR_ALIGN_OPTS_2                 "Mitten"
#define TR_ALIGN_OPTS_3                 "Höger"
#define TR_TEXT                         "Text"
#define TR_COLOR                        "Färg"
#define TR_PANEL1_BACKGROUND            "Panel 1 bakgrund"
#define TR_PANEL2_BACKGROUND            "Panel 2 bakgrund"
#define TR_PANEL_BACKGROUND             "Bakgrund"
#define TR_PANEL_COLOR                  "  Färg"
#define TR_WIDGET_GAUGE                 "Mätare"
#define TR_WIDGET_MODELBMP              "Modellinfo"
#define TR_WIDGET_OUTPUTS               "Output"
#define TR_WIDGET_TEXT                  "Text"
#define TR_WIDGET_TIMER                 "Timer"
#define TR_WIDGET_VALUE                 "Värde"

// About screen
#define TR_ABOUTUS                      "Om oss"

#define TR_CHR_INPUT                    "I"   // Values between A-I will work

#define TR_BEEP_VOLUME                  "Volym Pip"
#define TR_WAV_VOLUME                   "Volym Wav"
#define TR_BG_VOLUME                    "Volym Bg"

#define TR_TOP_BAR                      "Titelrad"
#define TR_FLASH_ERASE                  "Flash raderas..."
#define TR_FLASH_WRITE                  "Flash skrivs..."
#define TR_OTA_UPDATE                   "OTA uppdatering..."
#define TR_MODULE_RESET                 "Module reset..."
#define TR_UNSUPPORTED_RX               "Rx stöds ej"
#define TR_DEVICE_RESET                 "Device reset..."
#define TR_ALTITUDE                     "Höjd"
#define TR_SCALE                        "Skala"
#define TR_VIEW_CHANNELS                "Visa kanaler"
#define TR_VIEW_NOTES                   "Visa anteckningar"
#define TR_ID                           "ID"
#define TR_PRECISION                    "Precision"
#define TR_RATIO                        "Ratio"
#define TR_FORMULA                      "Formel"
#define TR_CELLINDEX                    "Cellindex"
#define TR_LOGS                         "Logga"
#define TR_OPTIONS                      "Alternativ"
#define TR_FIRMWARE_OPTIONS             BUTTON("Firmwarefunktioner")

#define TR_ALTSENSOR                    "Höjdsensor"
#define TR_CELLSENSOR                   "Cellsensor"
#define TR_GPSSENSOR                    "GPS-sensor"
#define TR_GYRO                         "Gyro"
#define TR_CURRENTSENSOR                "Sensor"
#define TR_AUTOOFFSET                   "Auto offset"
#define TR_ONLYPOSITIVE                 "Positiv"
#define TR_FILTER                       "Filter"
#define TR_TELEMETRYFULL                "Alla telemetriplatser upptagna!"

#define TR_IGNORE_INSTANCE              TR("Ej inst.", "Ignorera instansfel")
#define TR_SHOW_INSTANCE_ID             "Visa instans-ID"
#define TR_DISCOVER_SENSORS             "Sök nya"
#define TR_STOP_DISCOVER_SENSORS        "Avbryt sökning"
#define TR_DELETE_ALL_SENSORS           "Radera alla sensorer"
#define TR_CONFIRMDELETE                "Radera alla?"
#define TR_SELECT_WIDGET                "Välj widget"
#define TR_REMOVE_WIDGET                "Ta bort widget"
#define TR_WIDGET_SETTINGS              "Widgetinställningar"
#define TR_WIDGET_FULLSCREEN            "Hel skärm"
#define TR_REMOVE_SCREEN                "Ta bort huvudvy"

#define TR_SETUP_WIDGETS                "Konfigurera widgets"

#define TR_THEME                        "Tema"
#define TR_LAYOUT                       "Layout"
#define TR_TEXT_COLOR                   "Textfärg"

#define TR_MENU_INPUTS                  CHAR_INPUT "Input"
#define TR_MENU_LUA                     CHAR_LUA "Lua-skript"
#define TR_MENU_STICKS                  CHAR_STICK "Axlar"
#define TR_MENU_POTS                    CHAR_POT "Vred"
#define TR_MENU_MIN                     CHAR_FUNCTION "MIN"
#define TR_MENU_MAX                     CHAR_FUNCTION "MAX"
#define TR_MENU_HELI                    CHAR_CYC "Cyklisk"
#define TR_MENU_TRIMS                   CHAR_TRIM "Trimm"
#define TR_MENU_SWITCHES                CHAR_SWITCH "Brytare"
#define TR_MENU_LOGICAL_SWITCHES        CHAR_SWITCH "Logiska brytare"
#define TR_MENU_TRAINER                 CHAR_TRAINER "Lärare"
#define TR_MENU_CHANNELS                CHAR_CHANNEL "Kanaler"
#define TR_MENU_GVARS                   CHAR_SLIDER "GVars"
#define TR_MENU_TELEMETRY               CHAR_TELEMETRY "Telemetri"
#define TR_MENU_DISPLAY                 "DISPLAY"
#define TR_MENU_OTHER                   "Övrigt"
#define TR_MENU_INVERT                  "Invertera"
#define TR_AUDIO_MUTE                   TR("Audio av","Audio av om inget ljud")
#define TR_PWM_OUTPUT                   "PWM output"
#define TR_JITTER_FILTER                "ADC-filter"
#define TR_DEAD_ZONE                    "Dödläge"
#define TR_RTC_CHECK                    TR("Kolla RTC", "Kolla RTC-batteriet")
#define TR_AUTH_FAILURE                 "Auth-failure"
#define TR_RACING_MODE                  "Tävlingsläge"

#define TR_USE_THEME_COLOR              "Använd temafärg"

#define TR_ADD_ALL_TRIMS_TO_SUBTRIMS    "Addera all trimm till subtrimm"


#define TR_DUPLICATE                    "Duplicera"
#define TR_ACTIVATE                     "Aktivera"
#define TR_COLOR_PICKER                 "Färgväljare"
#define TR_FIXED                        "Fasta"
#define TR_EDIT_THEME_DETAILS           "Ändra temainformation"
#define TR_THEME_COLOR_PRIMARY1         "PRIMÄR1"
#define TR_THEME_COLOR_PRIMARY2         "PRIMÄR2"
#define TR_THEME_COLOR_PRIMARY3         "PRIMÄR3"
#define TR_THEME_COLOR_SECONDARY1       "SEKUNDÄR1"
#define TR_THEME_COLOR_SECONDARY2       "SEKUNDÄR2"
#define TR_THEME_COLOR_SECONDARY3       "SEKUNDÄR3"
#define TR_THEME_COLOR_FOCUS            "FOKUS"
#define TR_THEME_COLOR_EDIT             "REDIGERA"
#define TR_THEME_COLOR_ACTIVE           "AKTIV"
#define TR_THEME_COLOR_WARNING          "VARNING"
#define TR_THEME_COLOR_DISABLED         "INAKTIV"
#define TR_THEME_COLOR_QM_BG            "Snabbmeny BG"
#define TR_THEME_COLOR_QM_FG            "Snabbmeny FG"
#define TR_THEME_COLOR_CUSTOM           "ANPASSAD"
#define TR_THEME_CHECKBOX               "Kryssruta"
#define TR_THEME_ACTIVE                 "Aktiv"
#define TR_THEME_REGULAR                "Normal"
#define TR_THEME_WARNING                "Varning"
#define TR_THEME_DISABLED               "Inaktiv"
#define TR_THEME_EDIT                   "Redigera"
#define TR_THEME_FOCUS                  "Fokus"
#define TR_AUTHOR                       "Författare"
#define TR_DESCRIPTION                  "Beskrivning"
#define TR_SAVE                         "Spara"
#define TR_CANCEL                       "Avbryt"
#define TR_EDIT_THEME                   "REDIGERA TEMA"
#define TR_DETAILS                      "Temainformation"

// Voice in native language
#define TR_VOICE_ENGLISH                "Engelska"
#define TR_VOICE_CHINESE                "Kinesiska"
#define TR_VOICE_CZECH                  "Tjeckiska"
#define TR_VOICE_DANISH                 "Danska"
#define TR_VOICE_DEUTSCH                "Tyska"
#define TR_VOICE_DUTCH                  "Holländska"
#define TR_VOICE_ESPANOL                "Spanska"
#define TR_VOICE_FINNISH                "Finska"
#define TR_VOICE_FRANCAIS               "Franska"
#define TR_VOICE_HUNGARIAN              "Ungerska"
#define TR_VOICE_ITALIANO               "Italienska"
#define TR_VOICE_POLISH                 "Polska"
#define TR_VOICE_PORTUGUES              "Portugisiska"
#define TR_VOICE_RUSSIAN                "Ryska"
#define TR_VOICE_SLOVAK                 "Slovakiska"
#define TR_VOICE_SWEDISH                "Svenska"
#define TR_VOICE_TAIWANESE              "Taiwanesiska"
#define TR_VOICE_JAPANESE               "Japanska"
#define TR_VOICE_ARABIC                 "Arabiska"
#define TR_VOICE_HEBREW                 "Hebreiska"
#define TR_VOICE_UKRAINIAN              "Ukrainska"
#define TR_VOICE_KOREAN                 "Koreanska"

#define TR_USBJOYSTICK_LABEL            "USB Joystick"
#define TR_USBJOYSTICK_EXTMODE          "Läge"
#define TR_VUSBJOYSTICK_EXTMODE_1       "Klassisk"
#define TR_VUSBJOYSTICK_EXTMODE_2       "Avancerad"
#define TR_USBJOYSTICK_SETTINGS         BUTTON("Kanalinställningar")
#define TR_USBJOYSTICK_IF_MODE          TR("Interface","Typ av interface")
#define TR_VUSBJOYSTICK_IF_MODE_1       "Joystick"
#define TR_VUSBJOYSTICK_IF_MODE_2       "Gamepad"
#define TR_VUSBJOYSTICK_IF_MODE_3       "MultiAxis"
#define TR_USBJOYSTICK_CH_MODE          "Läge"
#define TR_VUSBJOYSTICK_CH_MODE_1       "Inget"
#define TR_VUSBJOYSTICK_CH_MODE_2       "Knapp"
#define TR_VUSBJOYSTICK_CH_MODE_3       "Axel"
#define TR_VUSBJOYSTICK_CH_MODE_4       "Sim"
#define TR_VUSBJOYSTICK_CH_MODE_S_1     "-"
#define TR_VUSBJOYSTICK_CH_MODE_S_2     "B"
#define TR_VUSBJOYSTICK_CH_MODE_S_3     "A"
#define TR_VUSBJOYSTICK_CH_MODE_S_4     "S"
#define TR_USBJOYSTICK_CH_BTNMODE       "Knappläge"
#define TR_VUSBJOYSTICK_CH_BTNMODE_1    "Normal"
#define TR_VUSBJOYSTICK_CH_BTNMODE_2    "Puls"
#define TR_VUSBJOYSTICK_CH_BTNMODE_3    "SWEmu"
#define TR_VUSBJOYSTICK_CH_BTNMODE_4    "Delta"
#define TR_VUSBJOYSTICK_CH_BTNMODE_5    "Companion"
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_1  TR("Norm","Normal")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_2  TR("Puls","Puls")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_3  TR("SWEm","SWEmul")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_4  TR("Delt","Delta")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_5  TR("CPN","Companion")
#define TR_USBJOYSTICK_CH_SWPOS         "Knapptyp"
#define TR_VUSBJOYSTICK_CH_SWPOS_1      "Tryck"
#define TR_VUSBJOYSTICK_CH_SWPOS_2      "2POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_3      "3POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_4      "4POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_5      "5POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_6      "6POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_7      "7POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_8      "8POS"
#define TR_USBJOYSTICK_CH_AXIS          "Axis"
#define TR_VUSBJOYSTICK_CH_AXIS_1       "X"
#define TR_VUSBJOYSTICK_CH_AXIS_2       "Y"
#define TR_VUSBJOYSTICK_CH_AXIS_3       "Z"
#define TR_VUSBJOYSTICK_CH_AXIS_4       "rotX"
#define TR_VUSBJOYSTICK_CH_AXIS_5       "rotY"
#define TR_VUSBJOYSTICK_CH_AXIS_6       "rotZ"
#define TR_VUSBJOYSTICK_CH_AXIS_7       "Reglage"
#define TR_VUSBJOYSTICK_CH_AXIS_8       "Vred"
#define TR_VUSBJOYSTICK_CH_AXIS_9       "Hjul"
#define TR_USBJOYSTICK_CH_SIM           "Sim.axlar"
#define TR_VUSBJOYSTICK_CH_SIM_1        "Ske"
#define TR_VUSBJOYSTICK_CH_SIM_2        "Hjd"
#define TR_VUSBJOYSTICK_CH_SIM_3        "Rod"
#define TR_VUSBJOYSTICK_CH_SIM_4        "Gas"
#define TR_VUSBJOYSTICK_CH_SIM_5        "Acc"
#define TR_VUSBJOYSTICK_CH_SIM_6        "Brms"
#define TR_VUSBJOYSTICK_CH_SIM_7        "Styr"
#define TR_VUSBJOYSTICK_CH_SIM_8        "dpad"
#define TR_USBJOYSTICK_CH_INVERSION     "Invertering"
#define TR_USBJOYSTICK_CH_BTNNUM        "Knapp nr."
#define TR_USBJOYSTICK_BTN_COLLISION    "!Knappnr. krockar!"
#define TR_USBJOYSTICK_AXIS_COLLISION   "!Axlar krockar!"
#define TR_USBJOYSTICK_CIRC_COUTOUT     TR("Cirk. klipp", "Cirkulärt klipp")
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_1  "Ingen"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_2  "X-Y, Z-rX"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_3  "X-Y, rX-rY"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_4  "X-Y, Z-rZ"
#define TR_USBJOYSTICK_APPLY_CHANGES    BUTTON("Tillämpa ändringar")

#define TR_DIGITAL_SERVO                "Servo333Hz"
#define TR_ANALOG_SERVO                 "Servo 50Hz"
#define TR_SIGNAL_OUTPUT                "Utsignal"
#define TR_SERIAL_BUS                   "Seriell buss"
#define TR_SYNC                         "Synk"

#define TR_ENABLED_FEATURES             "Aktiverade funktioner"
#define TR_RADIO_MENU_TABS              "Radiomenyflikar"
#define TR_MODEL_MENU_TABS              "Modellmenyflikar"

#define TR_SELECT_MENU_ALL              "Allt"
#define TR_SELECT_MENU_CLR              "Rensa"
#define TR_SELECT_MENU_INV              "Invertera"

#define TR_SORT_ORDERS_1                "Namn A-Z"
#define TR_SORT_ORDERS_2                "Namn Z-A"
#define TR_SORT_ORDERS_3                "Minst använd"
#define TR_SORT_ORDERS_4                "Mest använd"
#define TR_SORT_MODELS_BY               "Sortera modeller"
#define TR_CREATE_NEW                   "Skapa"

#define TR_MIX_SLOW_PREC                TR("Trög preci.", "Långsam upp/ner precision")
#define TR_MIX_DELAY_PREC               TR("Dröj preci.", "Fördröj upp/ner precision")

#define TR_THEME_EXISTS                 "Det finns redan ett tema med samma namn"

#define TR_DATE_TIME_WIDGET             "Datum & Tid"
#define TR_RADIO_INFO_WIDGET            "Radioinformation"
#define TR_LOW_BATT_COLOR               "Lågt batteri"
#define TR_MID_BATT_COLOR               "Medium batteri"
#define TR_HIGH_BATT_COLOR              "Högt batteri"

#define TR_WIDGET_SIZE                  "Widgetstorlek"

#define TR_DEL_DIR_NOT_EMPTY            "Katalog måste var tom innan radering"

#define TR_KEY_SHORTCUTS                "Snabbkommandon"
#define TR_CURRENT_SCREEN               "Nuvarande skärm"
#define TR_SHORT_PRESS                  "Kort tryck"
#define TR_LONG_PRESS                   "Långt tryck"
#define TR_OPEN_QUICK_MENU              "Öppna snabbmeny"
#define TR_QUICK_MENU_FAVORITES         "Snabbmenyfavoriter"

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
