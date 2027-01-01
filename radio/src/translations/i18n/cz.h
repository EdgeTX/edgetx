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

// CZ translations author: Martin Hotar <mhotar@gmail.com>
// CZ translations author: Jan Urbanek @ rcstudio.cz

/*
 * Formatting octal codes available in TR_ strings:
 *  \037\x           -sets LCD x-coord (x value in octal)
 *  \036             -newline
 *  \035             -horizontal tab (ARM only)
 *  \001 to \034     -extended spacing (value * FW/2)
 */

// Main menu
#define TR_QM_MANAGE_MODELS             "Manage\nModels"
#define TR_QM_MODEL_SETUP               "Model\nSetup"
#define TR_QM_RADIO_SETUP               "Radio\nSetup"
#define TR_QM_UI_SETUP                  "UI\nSetup"
#define TR_QM_TOOLS                     "Tools"
#define TR_QM_MODEL_SETTINGS            "Model\nSettings"
#define TR_QM_RADIO_SETTINGS            "Radio\nSettings"
#define TR_QM_FLIGHT_MODES              TR_SFC_AIR("Drive\nModes", "Flight\nModes")
#define TR_QM_INPUTS                    "Inputs"
#define TR_QM_MIXES                     "Mixes"
#define TR_QM_OUTPUTS                   "Outputs"
#define TR_QM_CURVES                    "Curves"
#define TR_QM_GLOBAL_VARS               "Global\nVariables"
#define TR_QM_LOGICAL_SW                "Logical\nSwitches"
#define TR_QM_SPEC_FUNC                 "Special\nFunctions"
#define TR_QM_CUSTOM_LUA                "Custom\nScripts"
#define TR_QM_TELEM                     "Telemetry"
#define TR_QM_GLOB_FUNC                 "Global\nFunctions"
#define TR_QM_TRAINER                   "Trainer"
#define TR_QM_HARDWARE                  "Hardware"
#define TR_QM_ABOUT                     "About\nEdgeTX"
#define TR_QM_THEMES                    "Themes"
#define TR_QM_TOP_BAR                   "Top Bar"
#define TR_QM_SCREEN_1                  "Screen 1"
#define TR_QM_SCREEN_2                  "Screen 2"
#define TR_QM_SCREEN_3                  "Screen 3"
#define TR_QM_SCREEN_4                  "Screen 4"
#define TR_QM_SCREEN_5                  "Screen 5"
#define TR_QM_SCREEN_6                  "Screen 6"
#define TR_QM_SCREEN_7                  "Screen 7"
#define TR_QM_SCREEN_8                  "Screen 8"
#define TR_QM_SCREEN_9                  "Screen 9"
#define TR_QM_SCREEN_10                 "Screen 10"
#define TR_QM_ADD_SCREEN                "Add\nScreen"
#define TR_QM_APPS                      "Apps"
#define TR_QM_STORAGE                   "Storage"
#define TR_QM_RESET                     TR_SFC_AIR("Drive\nReset", "Flight\nReset")
#define TR_QM_CHAN_MON                  "Channel\nMonitor"
#define TR_QM_LS_MON                    "LS\nMonitor"
#define TR_QM_STATS                     "Statistics"
#define TR_QM_DEBUG                     "Debug"
#define TR_MAIN_MODEL_SETTINGS          "Model Settings"
#define TR_MAIN_RADIO_SETTINGS          "Radio Settings"
#define TR_MAIN_MENU_MANAGE_MODELS      "Správa modelů"
#define TR_MAIN_MENU_MODEL_NOTES        "Poznámky modelu"
#define TR_MAIN_MENU_CHANNEL_MONITOR    "Monitor kanálů"
#define TR_MONITOR_SWITCHES            "MONITOR LOGICKÝCH SPÍNAČŮ"
#define TR_MAIN_MENU_MODEL_SETTINGS     "Nastavení modelu"
#define TR_MAIN_MENU_RADIO_SETTINGS     "Nastavení rádia"
#define TR_MAIN_MENU_SCREEN_SETTINGS    "UI Setup"
#define TR_MAIN_MENU_STATISTICS         "Statistiky"
#define TR_MAIN_MENU_ABOUT_EDGETX       "O EdgeTX"
#define TR_MAIN_VIEW_X                  "Screen "
#define TR_MAIN_MENU_THEMES                 "Motivy"
#define TR_MAIN_MENU_APPS               "Apps"
#define TR_MENUHELISETUP               "HELI"
#define TR_MENUFLIGHTMODES             TR_SFC_AIR("REŽIM JÍZDA", "LETOVÉ REŽIMY")
#define TR_MENUFLIGHTMODE              TR_SFC_AIR("REŽIM JÍZDA", "LETOVÝ REŽIM")
#define TR_MENUINPUTS                  "VSTUPY"
#define TR_MENULIMITS                  "SERVA"
#define TR_MENUCURVES                  "KŘIVKY"
#define TR_MIXES                       "MIXER"
#define TR_MENU_GLOBAL_VARS            "Globální Proměnné"
#define TR_MENULOGICALSWITCHES         "LOGICKÉ SPÍNAČE"
#define TR_MENUCUSTOMFUNC              "SPECIÁLNÍ FUNKCE"
#define TR_MENUCUSTOMSCRIPTS           "SKRIPTY LUA"
#define TR_MENUTELEMETRY               "TELEMETRIE"
#define TR_MENUSPECIALFUNCS            "GLOBÁLNÍ FUNKCE"
#define TR_MENUTRAINER                 "TRENÉR"
#define TR_HARDWARE                    "HARDWARE"
#define TR_USER_INTERFACE               "Top Bar"
#define TR_SD_CARD                     "SD"
#define TR_DEBUG                       "Debug"
#define TR_MENU_RADIO_SWITCHES         "DIAG"
#define TR_MENUCALIBRATION              "KALIBRACE"
#define TR_FUNCTION_SWITCHES           "Nastavitelné přepínače"
// End Main menu

#define TR_MINUTE_SINGULAR             "minuta"
#define TR_MINUTE_PLURAL1              "minuty"
#define TR_MINUTE_PLURAL2              "minut"

// NON ZERO TERMINATED STRINGS
#define TR_OFFON_1                     "VYP"
#define TR_OFFON_2                     "ZAP"
#define TR_MMMINV_1                    "---"
#define TR_MMMINV_2                    "INV"
#define TR_VBEEPMODE_1                 "Tichý"
#define TR_VBEEPMODE_2                 TR("Alarm","Jen Alarm")
#define TR_VBEEPMODE_3                 TR("BezKl","Bez kláves")
#define TR_VBEEPMODE_4                 "Vše"
#define TR_COUNTDOWNVALUES_1           "5s"
#define TR_COUNTDOWNVALUES_2           "10s"
#define TR_COUNTDOWNVALUES_3           "20s"
#define TR_COUNTDOWNVALUES_4           "30s"
#define TR_VBLMODE_1                   TR("Vyp","Vypnuto")
#define TR_VBLMODE_2                   TR("Kláv.","Klávesy")
#define TR_VBLMODE_3                   "Páky"
#define TR_VBLMODE_4                   "Vše"
#define TR_VBLMODE_5                   TR("Zap","Zapnuto")
#define TR_TRNMODE_1                   "X"
#define TR_TRNMODE_2                   "Sečíst"
#define TR_TRNMODE_3                   "Zaměnit"
#define TR_TRNCHN_1                    "CH1"
#define TR_TRNCHN_2                    "CH2"
#define TR_TRNCHN_3                    "CH3"
#define TR_TRNCHN_4                    "CH4"
#define TR_AUX_SERIAL_MODES_1          "VYP"
#define TR_AUX_SERIAL_MODES_2          "Telemetrie zrcadlení"
#define TR_AUX_SERIAL_MODES_3          "Telemetrie vstup"
#define TR_AUX_SERIAL_MODES_4          TR("SBUS Trn Inv.","SBUS Trainer Inv.")
#define TR_AUX_SERIAL_MODES_5          "SBUS Trenér"
#define TR_AUX_SERIAL_MODES_6          "LUA"
#define TR_AUX_SERIAL_MODES_7          "CLI"
#define TR_AUX_SERIAL_MODES_8          "GPS"
#define TR_AUX_SERIAL_MODES_9          "Debug"
#define TR_AUX_SERIAL_MODES_10         "SpaceMouse"
#define TR_AUX_SERIAL_MODES_11         "Externí modul"
#define TR_GLOBAL                      "Globální"
#define TR_SWTYPES_1                   "Žádný"
#define TR_SWTYPES_2                   "Bez aretace"
#define TR_SWTYPES_3                   "2-polohový"
#define TR_SWTYPES_4                   "3-polohový"
#define TR_SWTYPES_5                   TR_GLOBAL
#define TR_POTTYPES_1                  "Žádný"
#define TR_POTTYPES_2                  TR("Pot","Potenciometr")
#define TR_POTTYPES_3                  TR("Pot s aret.","Pot s aretací")
#define TR_POTTYPES_4                  "Slider"
#define TR_POTTYPES_5                  TR("Vícepol př.","Vícepol. přep.")
#define TR_POTTYPES_6                  "Osa X"
#define TR_POTTYPES_7                  "Osa Y"
#define TR_POTTYPES_8                  "Přepínač"
#define TR_VPERSISTENT_1               "Ne"
#define TR_VPERSISTENT_2               "V rámci letu"
#define TR_VPERSISTENT_3               "Reset ručně"
#define TR_COUNTRY_CODES_1             TR("US","Amerika")
#define TR_COUNTRY_CODES_2             TR("JP","Japonsko")
#define TR_COUNTRY_CODES_3             TR("EU","Evropa")
#define TR_USBMODES_1                  TR("Zeptat","Zeptat se")
#define TR_USBMODES_2                  TR("Joyst","Joystick")
#define TR_USBMODES_3                  TR("SDkarta","Úložiště")
#define TR_USBMODES_4                  "Serial"
#define TR_MODEL_USBMODES_1            TR_GLOBAL
#define TR_MODEL_USBMODES_2            TR_USBMODES_1
#define TR_MODEL_USBMODES_3            TR_USBMODES_2
#define TR_MODEL_USBMODES_4            TR_USBMODES_3
#define TR_MODEL_USBMODES_5            TR_USBMODES_4
#define TR_JACK_MODES_1                "Zeptat"
#define TR_JACK_MODES_2                "Audio"
#define TR_JACK_MODES_3                "Trenér"

#define TR_SBUS_INVERSION_VALUES_1     "normal"
#define TR_SBUS_INVERSION_VALUES_2     "neinvertováno"
#define TR_MULTI_CUSTOM                "Vlastní"
#define TR_VTRIMINC_1                  "Expo"
#define TR_VTRIMINC_2                  "ExJemný"
#define TR_VTRIMINC_3                  "Jemný"
#define TR_VTRIMINC_4                  "Střední"
#define TR_VTRIMINC_5                  "Hrubý"
#define TR_VDISPLAYTRIMS_1             "Ne"
#define TR_VDISPLAYTRIMS_2             "Změna"
#define TR_VDISPLAYTRIMS_3             "Ano"
#define TR_VBEEPCOUNTDOWN_1            "Ne"
#define TR_VBEEPCOUNTDOWN_2            "Zvuk"
#define TR_VBEEPCOUNTDOWN_3            "Hlas"
#define TR_VBEEPCOUNTDOWN_4            "Vibrace"
#define TR_VBEEPCOUNTDOWN_5            TR("Zv & Vib","Zvuk & Vibrace")
#define TR_VBEEPCOUNTDOWN_6            TR("Hl & Vib", "Hlas & Vibrace")
#define TR_VVARIOCENTER_1              "Tón"
#define TR_VVARIOCENTER_2              "Ticho"
#define TR_CURVE_TYPES_1               "Rastr-X"
#define TR_CURVE_TYPES_2               "Volná-XY"

#define TR_ADCFILTERVALUES_1           TR_GLOBAL
#define TR_ADCFILTERVALUES_2           "Vyp"
#define TR_ADCFILTERVALUES_3           "Zap"

#define TR_VCURVETYPE_1                "Diff"
#define TR_VCURVETYPE_2                "Expo"
#define TR_VCURVETYPE_3                "Funk"
#define TR_VCURVETYPE_4                "Vlas"
#define TR_VMLTPX_1                    "Sečíst"
#define TR_VMLTPX_2                    "Násobit"
#define TR_VMLTPX_3                    "Zaměnit"

#define TR_CSWTIMER                    TR("Tim", "Stopky")
#define TR_CSWSTICKY                   TR("Stky", "Sticky")
#define TR_CSWSTAY                     "Edge"

#define TR_SF_TRAINER                  "Trenér"
#define TR_SF_INST_TRIM                "Instantní trim"
#define TR_SF_RESET                    "Reset"
#define TR_SF_SET_TIMER                "Změna"
#define TR_SF_VOLUME                   "Hlasitost"
#define TR_SF_FAILSAFE                 "Nastavit failsafe"
#define TR_SF_RANGE_CHECK              "Kontrola dosahu"
#define TR_SF_MOD_BIND                 "Modul bind"
#define TR_SF_RGBLEDS                  "RGB světlo"

#define TR_SOUND                       TR_BW_COL("\204\205Zvuk", "Hrát zvuk")
#define TR_PLAY_TRACK                  TR_BW_COL("\204\205Stopa", "Přehrát wav")
#define TR_PLAY_VALUE                  TR_BW_COL("\204\205Hlásit ", "Hlásit stav")
#define TR_SF_HAPTIC                   "Vibrovat"
#define TR_SF_PLAY_SCRIPT              TR("Lua", "Lua Skript")
#define TR_SF_BG_MUSIC                 TR_BW_COL("\204\205Hudba","Hudba")
#define TR_SF_BG_MUSIC_PAUSE           TR_BW_COL("\204\205Hudba ||","Hudba pauza")
#define TR_SF_LOGS                     "Loguj na SD"
#define TR_ADJUST_GVAR                 "Nastav"
#define TR_SF_BACKLIGHT                "Podsvětlení"
#define TR_SF_VARIO                    "Vario"
#define TR_SF_SAFETY                   "Zámek"
#define TR_SF_TEST                     "Test"

#define TR_SF_SCREENSHOT               "Snímek LCD"
#define TR_SF_RACING_MODE              "Závodní režim"
#define TR_SF_DISABLE_TOUCH            "Deaktivace dotyku"
#define TR_SF_DISABLE_KEYS             "No Keys"
#define TR_SF_DISABLE_AUDIO_AMP        "Vypnutí zesilovače zvuku"
#define TR_SF_SET_SCREEN               TR_BW_COL("Nast obrazovku", "Vybrat hlavní obrazovku")
#define TR_SF_PUSH_CUST_SWITCH         "Push CS"
#define TR_SF_LCD_TO_VIDEO             "LCD to Video"

#define TR_FSW_RESET_TELEM             TR("Telm","Telemetrie")

#define TR_FSW_RESET_TRIMS             "Trims"
#define TR_FSW_RESET_TIMERS_1          TR("Čas1", "Stopky1")
#define TR_FSW_RESET_TIMERS_2          TR("Čas2", "Stopky2")
#define TR_FSW_RESET_TIMERS_3          TR("Čas3", "Stopky3")

#define TR_VFSWRESET_1                 TR_FSW_RESET_TIMERS_1
#define TR_VFSWRESET_2                 TR_FSW_RESET_TIMERS_2
#define TR_VFSWRESET_3                 TR_FSW_RESET_TIMERS_3
#define TR_VFSWRESET_4                 "Vše"
#define TR_VFSWRESET_5                 TR_FSW_RESET_TELEM
#define TR_VFSWRESET_6                 TR_FSW_RESET_TRIMS
#define TR_FUNCSOUNDS_1                TR("Píp1","Pípnutí1")
#define TR_FUNCSOUNDS_2                TR("Píp2","Pípnutí2")
#define TR_FUNCSOUNDS_3                TR("Píp3","Pípnutí3")
#define TR_FUNCSOUNDS_4                TR("Var1","Varování1")
#define TR_FUNCSOUNDS_5                TR("Var2","Varování2")
#define TR_FUNCSOUNDS_6                TR("Chee","Cheep")
#define TR_FUNCSOUNDS_7                TR("Rata", "Ratata")
#define TR_FUNCSOUNDS_8                "Tick"
#define TR_FUNCSOUNDS_9                TR("Sirn","Siréna")
#define TR_FUNCSOUNDS_10               "Ring"
#define TR_FUNCSOUNDS_11               TR("SciF","SciFi")
#define TR_FUNCSOUNDS_12               TR("Robt","Robot")
#define TR_FUNCSOUNDS_13               TR("Chrp","Chirp")
#define TR_FUNCSOUNDS_14               "Tada"
#define TR_FUNCSOUNDS_15               TR("Crck","Crickt")
#define TR_FUNCSOUNDS_16               TR("Alrm","AlmClk")

#define TR_VUNITSSYSTEM_1              TR("Metr.","Metrické")
#define TR_VUNITSSYSTEM_2              TR("Imper.","Imperiální")
#define TR_VTELEMUNIT_1                "-"
#define TR_VTELEMUNIT_2                "V"
#define TR_VTELEMUNIT_3                "A"
#define TR_VTELEMUNIT_4                "mA"
#define TR_VTELEMUNIT_5                "kts"
#define TR_VTELEMUNIT_6                "m/s"
#define TR_VTELEMUNIT_7                "f/s"
#define TR_VTELEMUNIT_8                "kmh"
#define TR_VTELEMUNIT_9                "mph"
#define TR_VTELEMUNIT_10               "m"
#define TR_VTELEMUNIT_11               "ft"
#define TR_VTELEMUNIT_12               "°C"
#define TR_VTELEMUNIT_13               "°F"
#define TR_VTELEMUNIT_14               "%"
#define TR_VTELEMUNIT_15               "mAh"
#define TR_VTELEMUNIT_16               "W"
#define TR_VTELEMUNIT_17               "mW"
#define TR_VTELEMUNIT_18               "dB"
#define TR_VTELEMUNIT_19               "rpm"
#define TR_VTELEMUNIT_20               "g"
#define TR_VTELEMUNIT_21               "°"
#define TR_VTELEMUNIT_22               "rad"
#define TR_VTELEMUNIT_23               "ml"
#define TR_VTELEMUNIT_24               "fOz"
#define TR_VTELEMUNIT_25               "mlm"
#define TR_VTELEMUNIT_26               "Hz"
#define TR_VTELEMUNIT_27               "ms"
#define TR_VTELEMUNIT_28               "us"
#define TR_VTELEMUNIT_29               "km"
#define TR_VTELEMUNIT_30               "dBm"
#define TR_VTELEMUNIT_31               ""
#define TR_VTELEMUNIT_32               ""
#define TR_VTELEMUNIT_33               ""
#define TR_VTELEMUNIT_34               ""
#define TR_VTELEMUNIT_35               ""
#define TR_VTELEMUNIT_36               "h"
#define TR_VTELEMUNIT_37               "min"
#define TR_VTELEMUNIT_38               "s"

#define TR_VTELEMSCREENTYPE_1          "Nic"
#define TR_VTELEMSCREENTYPE_2          "Hodnota"
#define TR_VTELEMSCREENTYPE_3          "Ukazatel"
#define TR_VTELEMSCREENTYPE_4          "Skript"
#define TR_GPSFORMAT_1                 "DMS"
#define TR_GPSFORMAT_2                 "NMEA"


#define TR_VSWASHTYPE_1                "---"
#define TR_VSWASHTYPE_2                "120"
#define TR_VSWASHTYPE_3                "120X"
#define TR_VSWASHTYPE_4                "140"
#define TR_VSWASHTYPE_5                "90"

#define TR_STICK_NAMES0                "Smě"
#define TR_STICK_NAMES1                "Výš"
#define TR_STICK_NAMES2                "Pln"
#define TR_STICK_NAMES3                "Kři"
#define TR_SURFACE_NAMES0              "Smě"
#define TR_SURFACE_NAMES1              "Pln"

#define TR_ON_ONE_SWITCHES_1           "ZAP"
#define TR_ON_ONE_SWITCHES_2           "One"

#define TR_HATSMODE                    "Režim kloboučků"
#define TR_HATSOPT_1                   "Pouze trimy"
#define TR_HATSOPT_2                   "Pouze tlačítka"
#define TR_HATSOPT_3                   "Přepinatelné"
#define TR_HATSOPT_4                   TR_GLOBAL
#define TR_HATSMODE_TRIMS              "Režim kloboučků: Trimy"
#define TR_HATSMODE_KEYS               "Režim kloboučků: Tlačítka"
#define TR_HATSMODE_KEYS_HELP          "Levá strana:\n"\
                                       " Vpravo = MDL\n"\
                                       " Nahoru = SYS\n"\
                                       " Dolů = TELE\n"\
                                       "\n"\
                                       "Pravá strana:\n"\
                                       " Vlevo = LIST<\n"\
                                       " Vpravo = LIST>\n"\
                                       " Nahoru = PŘED/ZVÝŠ\n"\
                                       " Dolů = DALŠÍ/SNÍŽ"

#define TR_ROTARY_ENC_OPT_1       "Normal"
#define TR_ROTARY_ENC_OPT_2       "Invertován"
#define TR_ROTARY_ENC_OPT_3       "V-I H-N"
#define TR_ROTARY_ENC_OPT_4       "V-I H-A"
#define TR_ROTARY_ENC_OPT_5       "V-N E-I"

#define TR_IMU_VSRCRAW_1             "TltX"
#define TR_IMU_VSRCRAW_2             "TltY"
#define TR_IMU_VSRCRAW_3             "Accl"

#define TR_CYC_VSRCRAW_1             "CYC1"
#define TR_CYC_VSRCRAW_2             "CYC2"
#define TR_CYC_VSRCRAW_3             "CYC3"

#define TR_SRC_BATT                    "Bat."
#define TR_SRC_BAT_CURRENT             "BatI"
#define TR_SRC_BAT_POWER               "BatP"
#define TR_SRC_TIME                    "Čas"
#define TR_SRC_GPS                     "GPS"
#define	TR_SRC_LIGHT                   "Ambient light"
#define TR_SRC_TIMER                   "Čas"

#define TR_VTMRMODES_1                 "VYP"
#define TR_VTMRMODES_2                 "ZAP"
#define TR_VTMRMODES_3                 "Strt"
#define TR_VTMRMODES_4                 "Pln>"
#define TR_VTMRMODES_5                 "Pln%"
#define TR_VTMRMODES_6                 "Pln*"
#define TR_VTRAINER_MASTER_OFF         "OFF"
#define TR_VTRAINER_MASTER_JACK        "Učitel/Jack"
#define TR_VTRAINER_SLAVE_JACK         "Žák/Jack"
#define TR_VTRAINER_MASTER_SBUS_MODULE "Učitel/SBUS Modul"
#define TR_VTRAINER_MASTER_CPPM_MODULE "Učitel/CPPM Modul"
#define TR_VTRAINER_MASTER_BATTERY     "Učitel/Serial"
#define TR_VTRAINER_BLUETOOTH_1        TR("Učitel/BT","Učitel/Bluetooth")
#define TR_VTRAINER_BLUETOOTH_2        TR("Žák/BT","Žák/Bluetooth")
#define TR_VTRAINER_MULTI              "Master/Multi"
#define TR_VTRAINER_CRSF               "Master/CRSF"
#define TR_VFAILSAFE_1                 "Nenastaven"
#define TR_VFAILSAFE_2                 "Držet"
#define TR_VFAILSAFE_3                 "Vlastní"
#define TR_VFAILSAFE_4                 "Bez pulzů"
#define TR_VFAILSAFE_5                 "Přijímač"
#define TR_VSENSORTYPES_1              "Vlastní"
#define TR_VSENSORTYPES_2              "Vypočtený"
#define TR_VFORMULAS_1                 "Součet"
#define TR_VFORMULAS_2                 "Průměr"
#define TR_VFORMULAS_3                 "Min"
#define TR_VFORMULAS_4                 "Max"
#define TR_VFORMULAS_5                 "Násobení"
#define TR_VFORMULAS_6                 "Celkem"
#define TR_VFORMULAS_7                 "Článek"
#define TR_VFORMULAS_8                 "Spotřeba"
#define TR_VFORMULAS_9                 "Vzdálenost"
#define TR_VPREC_1                     "X"
#define TR_VPREC_2                     "X.X"
#define TR_VPREC_3                     "X.XX"
#define TR_VCELLINDEX_1                "Nízký"
#define TR_VCELLINDEX_2                "1"
#define TR_VCELLINDEX_3                "2"
#define TR_VCELLINDEX_4                "3"
#define TR_VCELLINDEX_5                "4"
#define TR_VCELLINDEX_6                "5"
#define TR_VCELLINDEX_7                "6"
#define TR_VCELLINDEX_8                "7"
#define TR_VCELLINDEX_9                "8"
#define TR_VCELLINDEX_10               "Nejvíce"
#define TR_VCELLINDEX_11               "Delta"
#define TR_SUBTRIMMODES_1              CHAR_DELTA"(pouze středy)"
#define TR_SUBTRIMMODES_2              "= (symetrický)"
#define TR_TIMER_DIR_1                 TR("Zbývající", "Zobrazit zbývající")
#define TR_TIMER_DIR_2                 TR("Uplynulý", "Zobrazit uplynulý")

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
#define TR_EXIT                        TR_BW_COL("EXIT", "RTN")

#define TR_YES                         "Ano"
#define TR_NO                          "Ne"
#define TR_DELETEMODEL                 "SMAZAT MODEL"
#define TR_COPYINGMODEL                "Kopíruji model..."
#define TR_MOVINGMODEL                 "Přesouvám model..."
#define TR_LOADINGMODEL                "Aktivuji model..."
#define TR_UNLABELEDMODEL              "Bez štítku"
#define TR_NAME                        "Název"
#define TR_MODELNAME                   TR("Model", "Název modelu")
#define TR_PHASENAME                   "Název"
#define TR_MIXNAME                     "Název"
#define TR_INPUTNAME                   "Název"
#define TR_EXPONAME                    "Popis"
#define TR_BITMAP                      "Obrázek"
#define TR_NO_PICTURE                  "Bez obrázku"
#define TR_TIMER                       "Stopky"
#define TR_NO_TIMERS                   "No timers"
#define TR_START                       "Start"
#define TR_NEXT                        "Next"
#define TR_ELIMITS                     TR("Limit +25%", "Kanál +/- 125%")
#define TR_ETRIMS                      TR("širší Trim", "Široký trim")
#define TR_TRIMINC                     TR("Krok Trimu", "Krok trimu")
#define TR_DISPLAY_TRIMS               TR("Číslo v Trm", "Číslo v liště trimu")
#define TR_TTRACE                      TR("StopaPlynu", "Stopa plynu")
#define TR_TTRIM                       TR("TrimVolnob.", "Trim jen pro volnoběh")
#define TR_TTRIM_SW                    TR("T-Trim-Sw", "Trim spínač")
#define TR_BEEPCTR                     TR("Pípat střed", "Pípnutí při středové poloze")
#define TR_PROTOCOL                    "Protokol"
#define TR_PPMFRAME                    "PPM modulace"
#define TR_REFRESHRATE                 TR("Obnovit", "Obn. frekv.")
#define TR_WARN_BATTVOLTAGE            TR("Výstup VBAT: ", "Varování: výstupní hodnota VBAT: ")
#define TR_WARN_5VOLTS                 "Varování: výstupní úroveň je 5 voltů"
#define TR_MS                          "ms"
#define TR_SWITCH                      "Spínač"
#define TR_FS_COLOR_LIST_1             "Custom"
#define TR_FS_COLOR_LIST_2             "Off"
#define TR_FS_COLOR_LIST_3             "White"
#define TR_FS_COLOR_LIST_4             "Red"
#define TR_FS_COLOR_LIST_5             "Green"
#define TR_FS_COLOR_LIST_6             "Yellow"
#define TR_FS_COLOR_LIST_7             "Orange"
#define TR_FS_COLOR_LIST_8             "Blue"
#define TR_FS_COLOR_LIST_9             "Pink"
#define TR_GROUP                       "Group"
#define TR_GROUP_ALWAYS_ON             "Always on"
#define TR_LUA_OVERRIDE                "Allow Lua override"
#define TR_LAST                        "Last"
#define TR_MORE_INFO                   "More info"
#define TR_SWITCH_TYPE                 "Type"
#define TR_SWITCH_STARTUP              "Startup"
#define TR_SWITCH_GROUP                "Group"
#define TR_SF_SWITCH                   "Trigger"
#define TR_TRIMS                       "Trimy"
#define TR_FADEIN                      "Přechod Zap"
#define TR_FADEOUT                     "Přechod Vyp"
#define   TR_CHECKTRIMS                 TR_BW_COL("\006Kont.\012Trimy", "Kontrolovat trimy")
#define TR_SWASHTYPE                   "Typ cykliky"
#define TR_COLLECTIVE                  "Kolektiv"
#define TR_AILERON                     "Boční cyklika"
#define TR_ELEVATOR                    "Podélná cyklika"
#define TR_SWASHRING                   "Cyklika"
#define TR_MODE                        "Mód"
#define TR_LEFT_STICK                  "Vlevo"
#define TR_SUBTYPE                     "Subtyp"
#define TR_NOFREEEXPO                  "Není volné expo!"
#define TR_NOFREEMIXER                 "Není volný mix!"
#define TR_SOURCE                      "Zdroj"
#define TR_WEIGHT                      "Váha"
#define TR_SIDE                        "Strana"
#define TR_OFFSET                      "Ofset"
#define TR_TRIM                        "Trim"
#define TR_CURVE                       "Křivka"
#define TR_FLMODE                      "Režim"
#define TR_MIXWARNING                  "Varování"
#define TR_OFF                         "VYP"
#define TR_ANTENNA                     "Anténa"
#define TR_NO_INFORMATION              TR("Není info.", "Žádná informace")
#define TR_MULTPX                      TR("Mat.operace", "Operace")
#define TR_DELAYDOWN                   TR("Zdržet(x)", "Zpoždění Vyp")
#define TR_DELAYUP                     TR("Zdržet(\43)", "Zpoždění Zap")
#define TR_SLOWDOWN                    TR("Zpomal(\177)", "Zpomalení(-)")
#define TR_SLOWUP                      TR("Zpomal(\176)", "Zpomalení(+)")
#define TR_CV                          "K"
#define TR_GV                          TR("G", "GP")
#define TR_RANGE                       "Rozsah"
#define TR_CENTER                      "Střed"
#define TR_ALARM                       "Alarm"
#define TR_BLADES                      TR("ListyVrt", "Listy vrtule")
#define TR_SCREEN                      "Panel "
#define TR_SOUND_LABEL                 "Zvuk"
#define TR_LENGTH                      "Délka"
#define TR_BEEP_LENGTH                 TR("Délka", "Délka zvuku")
#define TR_BEEP_PITCH                  "Tón"
#define TR_HAPTIC_LABEL                "Vibrace"
#define TR_STRENGTH                    "Intenzita"
#define TR_IMU_LABEL                   "IMU"
#define TR_IMU_OFFSET                  "Offset"
#define TR_IMU_MAX                     "Max"
#define TR_CONTRAST                    "Kontrast LCD"
#define TR_ALARMS_LABEL                "Alarmy"
#define TR_BATTERY_RANGE               TR("Ukazatel bat.", "Ukazatel baterie")
#define TR_BATTERYCHARGING             "Nabíjení..."
#define TR_BATTERYFULL                 "Baterie nabitá"
#define TR_CHARGE_DETECTING            "Zjišťování..."
#define TR_CHARGE_TOPPING_OFF          "Dobíjení..."
#define TR_CHARGE_NOT_CHARGING         "Nenabíjí se"
#define TR_PRESS_RTN_TO_CLOSE          "Stiskni RTN pro zavření"
#define TR_PRESS_RTN_TO_POWER_OFF      "Stiskni RTN pro vypnutí"
#define TR_BATTERYNONE                 "Žádná baterie!"
#define TR_BATTERYWARNING              "Vybitá baterie"
#define TR_INACTIVITYALARM             TR("Nečinnost", "Nečinnost rádia")
#define TR_MEMORYWARNING               "Plná pamět'"
#define TR_ALARMWARNING                TR("Vypnutý zvuk", "Upozornit na vypnutý zvuk")
#define TR_RSSI_SHUTDOWN_ALARM         TR("Rssi při vyp.", "Hlídat RSSI při vypnutí")
#define TR_TRAINER_SHUTDOWN_ALARM      TR("Trenér vypnutí", "Kontrola trenéra při vypnutí")
#define TR_MODEL_STILL_POWERED         "Model stále spuštěn"
#define TR_TRAINER_STILL_CONNECTED     "Trenér stále připojen"
#define TR_TRAINER_JACK_MODE           "Trainer lead"
#define TR_TRAINER_JACK_MODES_1        "Crossover"
#define TR_TRAINER_JACK_MODES_2        "Standard"
#define TR_USB_STILL_CONNECTED         "USB stále připojeno"
#define TR_MODEL_SHUTDOWN              "Vypnout?"
#define TR_PRESS_ENTER_TO_CONFIRM      "Zmáčkni ENTER pro potvrzení"
#define TR_THROTTLE_LABEL              "Plyn"
#define TR_THROTTLE_START              "Plyn Start"
#define TR_THROTTLEREVERSE             TR("ReverzPlyn", "Reverz plynu")
#define TR_MINUTEBEEP                  TR("Minuta", "Oznamovat minuty")
#define TR_BEEPCOUNTDOWN               "Odpočet"
#define TR_PERSISTENT                  "Trvalé"
#define TR_BACKLIGHT_LABEL             "Podsvětlení"
#define TR_STATUS_LED                  "Stavová LED"
#define TR_STATUS_LED_ERROR            "Chyba"
#define TR_STATUS_LED_READY            "Připraven"
#define TR_STATUS_LED_EMIT             "Vysílání"
#define TR_STATUS_LED_COLORS_1         "Červená"
#define TR_STATUS_LED_COLORS_2         "Zelená"
#define TR_STATUS_LED_COLORS_3         "Modrá"
#define TR_STATUS                      "Stav"
#define TR_BLONBRIGHTNESS              "Jas zapnutého LCD"
#define TR_BLOFFBRIGHTNESS             "Jas vypnutého LCD"
#define TR_KEYS_BACKLIGHT              "Podsvětlení kláves"
#define TR_BLCOLOR                     "Barva"
#define TR_ONE_LOG_PER_DAY             "One log per day"
#define TR_KEY_LOCK_FMT                "Key lock (%s+%s hold)"
#define TR_KEYS_LOCKED                 "Keys locked"
#define TR_KEYS_LOCKED_FMT             TR_BW_COL("%s+%s to unlock", "Keys locked (%s+%s to unlock)")
#define TR_KEYS_UNLOCKED               "Keys unlocked"
#define TR_TOUCH_ENABLED               "Touch screen enabled"
#define TR_TOUCH_DISABLED              "Touch screen disabled"
#define TR_SPLASHSCREEN                TR("úvodní logo", "Zobrazit úvodní logo")
#define TR_PLAY_HELLO                  "Zvuk při spuštění"
#define TR_PWR_ON_DELAY                "Zpoždění zapnutí"
#define TR_PWR_OFF_DELAY               "Zpoždění vypnutí"
#define TR_PWR_AUTO_OFF                TR("Pwr Auto Off","Power Auto Off")
#define TR_PWR_ON_OFF_HAPTIC           TR("Zap ON/OFF vibrace","Zapnutí ON/OFF vibrace")
#define TR_THROTTLE_WARNING            TR("* Plyn", "Kontrola plynu")
#define TR_CUSTOM_THROTTLE_WARNING     TR("Vlas-Poz", "Vlastní pozice?")
#define TR_CUSTOM_THROTTLE_WARNING_VAL TR("Poz. %", "Pozice %")
#define TR_SWITCHWARNING               TR("* Spínače", "Polohy spínačů")
#define TR_POTWARNINGSTATE             "Kontrola Pot&Slid."
#define TR_POTWARNING                  TR("* Potenc.", "Potenciometry")
#define TR_TIMEZONE                    "Časové pásmo"
#define TR_ADJUST_RTC                  TR("Čas z GPS", "Použít čas z GPS")
#define TR_GPS                         "GPS"
#define TR_DEF_CHAN_ORD                TR("Def řaz kanálu", "Defaultní řazení kanálu")
#define TR_STICKS                      "Osy"
#define TR_POTS                        "Potenciometry"
#define TR_SWITCHES                    "Spínače"
#define TR_SWITCHES_DELAY              TR("Filtr přepínače", "Filtr poloh přepínače")
#define TR_SLAVE                       "Podřízený"
#define TR_MULTIPLIER                  "Násobič"
#define TR_CAL                         "Kal."
#define TR_CALIBRATION                 BUTTON("Kalibrace")
#define TR_VTRIM                       "Trim - +"
#define TR_CALIB_DONE                  "Kalibrace dokončena"
#define TR_MENUTOSTART                 TR_ENTER " = START"
#define TR_MENUWHENDONE                TR_ENTER " > DALŠÍ"
#define TR_AXISDIR                     "AXIS DIR"
#define TR_MENUAXISDIR                 "[ENTER LONG] "  TR_AXISDIR
#define TR_SETMIDPOINT                 TR_BW_COL(TR_SFC_AIR("NASTAVIT STŘED POTU", TR("NASTAVIT STŘED OSY", "STŘED OSY/SLIDERU")), "VYCENTROVAT OSY/SLIDERY")
#define TR_MOVESTICKSPOTS              TR_BW_COL(TR_SFC_AIR("HÝBAT TOČIT/PLYN/POTY/OSY", "HÝBAT OSY/POTY"), "HÝBAT OSY/POTY")
#define TR_NODATA                      "ŽÁDNÁ DATA"
#define TR_US                          "us"
#define TR_HZ                          "Hz"

#define TR_TMIXMAXMS                   "Tmix max"
#define TR_FREE_STACK                  "Free stack"
#define TR_INT_GPS_LABEL               "Vnitřní GPS"
#define TR_HEARTBEAT_LABEL             "Heartbeat"
#define TR_LUA_SCRIPTS_LABEL           "Lua skripty"
#define TR_FREE_MEM_LABEL              "Free mem"
#define TR_DURATION_MS             TR("[D]","Duration(ms): ")
#define TR_INTERVAL_MS             TR("[I]","Interval(ms): ")
#define TR_MEM_USED_SCRIPT         "Script(B): "
#define TR_MEM_USED_WIDGET         "Widget(B): "
#define TR_MEM_USED_EXTRA          "Extra(B): "
#define TR_STACK_MIX                   "Mix: "
#define TR_STACK_AUDIO                 "Audio: "
#define TR_GPS_FIX_YES                 "Fix: Yes"
#define TR_GPS_FIX_NO                  "Fix: No"
#define TR_GPS_SATS                    "Sats: "
#define TR_GPS_HDOP                    "Hdop: "
#define TR_STACK_MENU                  "Menu: "
#define TR_TIMER_LABEL                 "Časovač"
#define TR_THROTTLE_PERCENT_LABEL      "Plyn %"
#define TR_BATT_LABEL                  "Baterie"
#define TR_SESSION                     "Relace"

#define TR_MENUTORESET                 TR_ENTER" >> Reset"
#define TR_PPM_TRAINER                 "TR"
#define TR_CH                          "CH"
#define TR_MODEL                       "MODEL"
#define TR_FM                          TR_SFC_AIR("DM", "LR")
#define TR_PRESS_ANY_KEY_TO_SKIP       TR("\003Klávesa >>> přeskočit", "Klávesa >>> přeskočit")
#define TR_THROTTLE_NOT_IDLE           TR("\003Páka plynu je pohnutá", "Páka plynu není na nule")
#define TR_ALARMSDISABLED              "Alarmy jsou zakázány"
#define TR_PRESSANYKEY                 TR("\006Stiskni klávesu", "Stiskni klávesu")
#define TR_BAD_RADIO_DATA              "Chybějící nebo poškozená data vysílače"
#define TR_RADIO_DATA_RECOVERED        TR3("Použití zálohy dat TX","Použití zálohy dat vysílače","Nastavení vysílače bylo obnoveno ze zálohy")
#define TR_RADIO_DATA_UNRECOVERABLE    TR3("Neplatné nastavení TX","Neplatné nastavení vysílače", "Nelze načíst platné nastavení vysílače")
#define TR_STORAGE_FORMAT              "Příprava úložiště"
#define TR_RADIO_SETUP                 "NASTAVENÍ RÁDIA"
#define TR_MENUVERSION                 "VERZE"
#define TR_MENU_RADIO_ANALOGS_CALIB    "KALIBROVAT ANALOGY"
#define TR_MENU_RADIO_ANALOGS_RAWLOWFPS "RAW ANALOGY (5 Hz)"
#define TR_MENU_FSWITCH                 "NASTAVITELNÉ PŘEPÍNAČE"
#define   TR_TRIMS2OFFSETS              TR_BW_COL("\006Trimy => Subtrimy", "Trimy => Subtrimy")
#define TR_CHANNELS2FAILSAFE           "Kanály=>Failsafe"
#define TR_CHANNEL2FAILSAFE            "Kanál=>Failsafe"
#define TR_MENUMODELSEL                "MODEL"
#define TR_MENU_MODEL_SETUP            "NASTAVENÍ"

#define TR_MENULOGICALSWITCH           "LOG. SPÍNAČ"
#define TR_MENUSTAT                    "STATISTIKA"
#define TR_MENUDEBUG                   "DIAG"
#define TR_MONITOR_CHANNELS            "MONITOR KANÁLŮ %d/%d"
#define TR_MONITOR_OUTPUT_DESC         "Výstupy"
#define TR_MONITOR_MIXER_DESC          "Mixy"
#define TR_RECEIVER_NUM                TR("RX číslo", "Číslo přijímače")
#define TR_RECEIVER                    "Přijímač"
#define TR_MULTI_RFTUNE                TR("Ladění frek", "Jemné ladění frek. RF")
#define TR_MULTI_RFPOWER               "RF výkon"
#define TR_MULTI_WBUS                  "Výstup"
#define TR_MULTI_TELEMETRY             "Telemetrie"
#define TR_MULTI_VIDFREQ               TR("Freq. videa", "Frekvence videa")
#define TR_RF_POWER                    "Výkon RF"
#define TR_MULTI_FIXEDID               TR("PevnéID", "Pevné ID")
#define TR_MULTI_OPTION                TR("Možnosti", "Hodnota")
#define TR_MULTI_AUTOBIND              TR("Bind Ch.","Bind při zapnutí")
#define TR_DISABLE_CH_MAP              TR("No Ch. map", "Vypnout mapování kanálů")
#define TR_DSMP_ENABLE_AETR            TR("Enb. AETR", "Enable AETR")
#define TR_DISABLE_TELEM               TR("No Telem", "Vypnout telemetrii")
#define TR_MULTI_LOWPOWER              TR("Nízký výkon", "Režim nízkého výkonu")
#define TR_MULTI_LNA_DISABLE           "LNA vypnuto"
#define TR_MODULE_TELEMETRY            TR("S.Port", "S.Port link")
#define TR_MODULE_TELEM_ON             TR("Zap", "Zapnuto")
#define TR_DISABLE_INTERNAL            TR("Vypnout int.", "Vypnout interní RF")
#define TR_MODULE_NO_SERIAL_MODE       TR("Nesériový", "Není v sériovém režimu")
#define TR_MODULE_NO_INPUT             TR("Žádný vstup", "Žádný sériový vstup")
#define TR_MODULE_NO_TELEMETRY         TR3("Bez telemetrie", "Bez MULTI_TELEMETIE", "Nedetekována MULTI_TELEMETRIE")
#define TR_MODULE_WAITFORBIND          "Párovat při zavedení protokolu"
#define TR_MODULE_BINDING              TR("Bind...","Párování")
#define TR_MODULE_UPGRADE_ALERT        TR3("Upg. needed", "Aktualizace modulu vyžadována", "Modul\naktualizace vyžadována")
#define TR_MODULE_UPGRADE              TR("Upg. advised", "Aktualizace modulu doporučena")
#define TR_REBIND                      "Nutno přepárovat"
#define TR_REG_OK                      "Registrace OK"
#define TR_BIND_OK                     "Úspěšné párovaní"
#define TR_BINDING_CH1_8_TELEM_ON      "k1-8 telem ZAP"
#define TR_BINDING_CH1_8_TELEM_OFF     "k1-8 telem VYP"
#define TR_BINDING_CH9_16_TELEM_ON     "k9-16 telem ZAP"
#define TR_BINDING_CH9_16_TELEM_OFF    "k9-16 telem VYP"
#define TR_PROTOCOL_INVALID            TR("Špat. protokol", "Špatný protokol")
#define TR_MODULE_STATUS               TR("Stav", "Stav modulu")
#define TR_MODULE_SYNC                 TR("Sync", "Proto Sync stav")
#define TR_MULTI_SERVOFREQ             TR("Frekv. serva", "Obnovovací frekvence serva")
#define TR_MULTI_MAX_THROW             TR("Max. Throw", "Povolit max. throw")
#define TR_MULTI_RFCHAN                TR("RF Kanál", "Vybrat RF kanál")
#define TR_GPS_COORDS_FORMAT           "GPS souřadnice"
#define TR_VARIO                       "Vario"
#define TR_PITCH_AT_ZERO               "Tón na nule"
#define TR_PITCH_AT_MAX                "Tón na maximu"
#define TR_REPEAT_AT_ZERO              TR("Opak. na nule", "Opakování na nule")
#define TR_BATT_CALIB                  "Kalib. bat."
#define TR_VOLTAGE                     "Napětí"
#define TR_MODULE_SENSOR_VOLTAGE       "Napětí"
#define TR_MODULE_SENSOR_CURRENT       "Proud"
#define TR_SELECT_MODEL                "Vyber model"
#define TR_SELECT_MODE                 "Vybrat mód"
#define TR_CREATE_MODEL                "Nový model"
#define TR_FAVORITE_LABEL              "Oblíbené"
#define TR_MODELS_MOVED                "Nepoužívané modely přesunuty do"
#define TR_NEW_MODEL                   "Nový model"
#define TR_LABEL_MODEL                 "Štítek modelu"
#define TR_MOVE_UP                     "Posunout nahoru"
#define TR_MOVE_DOWN                   "Posunout dolů"
#define TR_ENTER_LABEL                 "Vložit štítek"
#define TR_LABELS                      "Štítky"
#define TR_ACTIVE                      "Aktivní"
#define TR_NEW                         "Nový"
#define TR_NEW_LABEL                   "Nový štítek"
#define TR_RENAME_LABEL                "Přejmenovat štítek"
#define TR_DELETE_LABEL                "Odstranit štítek"
#define TR_DUPLICATE_MODEL             "Duplikovat model"
#define TR_COPY_MODEL                  "Kopírovat"
#define TR_MOVE_MODEL                  "Přesunout model"
#define TR_BACKUP_MODEL                "Zálohovat na SD kartu"
#define TR_DELETE_MODEL                "Smazat model"
#define TR_RESTORE_MODEL               "Obnov model z SD karty"
#define TR_DELETE_INPUT_LINE           "Delete input line"
#define TR_DELETE_MIX_LINE             "Delete mix line"
#define TR_SDCARD_ERROR                "Chyba SD karty"
#define TR_SDCARD                      "SD karta"
#define TR_NO_FILES_ON_SD              "Žádné soubory na SD kartě!"
#define TR_NO_SDCARD                   "Není SD karta"
#define TR_WAITING_FOR_RX              "Čekám na RX..."
#define TR_WAITING_FOR_MODULE          TR("Čekání modul", "Čekání na modul...")
#define TR_NO_TOOLS                    TR("Nejsou k dispozici", "Žádné nástroje k dispozici")
#define TR_NORMAL                      "Normální"
#define TR_NOT_INVERTED                "Neinvert"
#define TR_NOT_CONNECTED               "Nepřipojen"
#define TR_CONNECTED                   "Připojen"
#define TR_FLEX_915                    "Flex 915MHz"
#define TR_FLEX_868                    "Flex 868MHz"
#define TR_16CH_WITHOUT_TELEMETRY      TR("16k bez telem.", "16k bez telemetrie")
#define TR_16CH_WITH_TELEMETRY         TR("16k s telem.", "16k s telemetrií")
#define TR_MODULES_RX_VERSION          BUTTON("Verze modulu a RX")
#define TR_SHOW_MIXER_MONITORS         "Zobrazit monitor mixů"
#define TR_MENU_MODULES_RX_VERSION     "VERZE MODULU A RX"
#define TR_MENU_FIRM_OPTIONS           "MOŽNOSTI FIRMWARE"
#define TR_IMU                         "IMU"
#define TR_STICKS_POTS_SLIDERS         "Osa/Pot/Slider"
#define TR_RF_PROTOCOL                 "RF Protokol"
#define TR_MODULE_OPTIONS              "Možnosti modulu"
#define TR_RTC_BATT                    "RTC Bat"
#define TR_SPECTRUM_ANALYSER_EXT       "Spektální an. (EXT)"
#define TR_SPECTRUM_ANALYSER_INT       "Spektální an. (INT)"
#define TR_GHOST_MODULE_CONFIG         "Ghost module config"
#define TR_GPS_MODEL_LOCATOR           "GPS model locator"
#define TR_GPS_URI_STANDARD            "Standard"
#define TR_GPS_URI_APPLE_MAPS          "Apple Maps"
#define TR_REFRESH                     "Refresh"
#define TR_SDCARD_FULL                 "Plná karta SD"
#define TR_SDCARD_FULL_EXT  TR_BW_COL(TR_SDCARD_FULL "\036Logy a " LCDW_128_LINEBREAK " Snímky obrazovky vypnuty", TR_SDCARD_FULL "\nLogování dat a snímky obrazovky vypnuty")
#define TR_NEEDS_FILE                  "Vyžadován soubor"
#define TR_EXT_MULTI_SPEC              "opentx-inv"
#define TR_INT_MULTI_SPEC              "stm-opentx-noinv"
#define TR_INCOMPATIBLE                "Nekompatibilní"
#define TR_WARNING                     "KONTROLA"
#define TR_STORAGE_WARNING             "ÚLOŽIŠTĚ"
#define TR_THROTTLE_UPPERCASE          "PLYNU"
#define TR_ALARMSWARN                  "ALARMU"
#define TR_SWITCHWARN                  "POZICE"
#define TR_FAILSAFEWARN                "FAILSAFE"
#define TR_TEST_WARNING                TR("NOČNÍ", "NOČNÍ SESTAVENÍ")
#define TR_TEST_NOTSAFE                "Pouze pro testování"
#define TR_WARN_RTC_BATTERY_LOW        "Slabá RTC baterie"
#define TR_WARN_MULTI_LOWPOWER         "Režim nízkého výkonu"
#define TR_BATTERY                     "BATERIE"
#define TR_WRONG_PCBREV                "Jiná verze PCB/firmware"
#define TR_EMERGENCY_MODE              "NOUZOVÝ REŽIM"
#define TR_NO_FAILSAFE                 "Failsafe není nastaveno"
#define TR_KEYSTUCK                    "Zaseklá klávesa"
#define TR_VOLUME                      "Hlasitost"
#define TR_BRIGHTNESS                  "Jas"
#define TR_CONTROL                     "Control"
#define TR_SF_OVERRIDDEN               "Overridden by SF/GF"
#define TR_TTL_WARNING                 "Varování: Nepřekračovat napětí 3.3V u pinů pro TX/RX!"
#define TR_FUNC                        "Funkce"
#define TR_V1                          "V1"
#define TR_V2                          "V2"
#define TR_DURATION                    "Trvání"
#define TR_DELAY                       "Zdržet"
#define TR_NO_SOUNDS_ON_SD             "žádný zvuk na SD"
#define TR_NO_MODELS_ON_SD             "žádný model na SD"
#define TR_NO_BITMAPS_ON_SD            "žádné obrázky na SD"
#define TR_NO_SCRIPTS_ON_SD            "žádný skript na SD"
#define TR_SCRIPT_SYNTAX_ERROR         TR("Syntaktická chyba", "Syntaktická chyba skriptu")
#define TR_SCRIPT_PANIC                "Skript zmaten"
#define TR_SCRIPT_ERROR                "Neznámá chyba"
#define TR_PLAY_FILE                   "Přehrát"
#define TR_DELETE_FILE                 "Odstranit"
#define TR_COPY_FILE                   "Kopírovat"
#define TR_RENAME_FILE                 "Přejmenovat"
#define TR_ASSIGN_BITMAP               "Zvolit obrázek"
#define TR_EXECUTE_FILE                "Spustit"
#define TR_REMOVED                     "odstraněn"
#define TR_SD_INFO                     "Informace"
#define TR_NA                          "[X]"
#define TR_TIME                        "Čas"
#define TR_BAUDRATE                    "Baudrate"
#define TR_CRSF_ARMING_MODE            "Arm mód"
#define TR_CRSF_ARMING_MODES           TR_CH"5", TR_SWITCH
#define TR_SAMPLE_MODE                 "Vzorkovací režim"
#define TR_SAMPLE_MODES_1              "Normální"
#define TR_SAMPLE_MODES_2              "OneBit"
#define TR_LOADING                     "Načítání..."
#define TR_DELETE_THEME                "Smazat motiv?"
#define TR_SAVE_THEME                  "Uložit motiv?"
#define TR_EDIT_COLOR                  "Upravit barvu"
#define TR_NO_THEME_IMAGE              "Náhled motivu nedostupný"
#define TR_BACKLIGHT_TIMER             "Čas zhasnutí displeje"

#define TR_MODEL_QUICK_SELECT        "Rychlý výběr modelu"
#define TR_LABELS_SELECT             "Label select"
#define TR_LABELS_MATCH              "Label matching"
#define TR_FAV_MATCH                 "Favorites matching"
#define TR_LABELS_SELECT_MODE_1      "Multi select"
#define TR_LABELS_SELECT_MODE_2      "Single select"
#define TR_LABELS_MATCH_MODE_1       "Match all"
#define TR_LABELS_MATCH_MODE_2       "Match any"
#define TR_FAV_MATCH_MODE_1          "Must match"
#define TR_FAV_MATCH_MODE_2          "Optional match"

#define TR_NO_TEMPLATES                "Žádná šablona modelu v této složce nebyla nalezena"
#define TR_SAVE_TEMPLATE               "Uložit jako šablonu"
#define TR_BLANK_MODEL                 "Prázdný model"
#define TR_BLANK_MODEL_INFO            "Vytvořit prázdný model"
#define TR_FILE_EXISTS                 "SOUBOR JIŽ EXISTUJE"
#define TR_ASK_OVERWRITE               "Chcete přepsat?"

#define TR_BLUETOOTH                   "Bluetooth"
#define TR_BLUETOOTH_INIT              "Init"
#define TR_BLUETOOTH_DIST_ADDR         "Vzdál. addr"
#define TR_BLUETOOTH_LOCAL_ADDR        "Lokál. addr"
#define TR_BLUETOOTH_PIN_CODE          TR("PIN kód", "PIN kód")
#define TR_BLUETOOTH_NODEVICES         "Žádné zařízení nalezeno"
#define TR_BLUETOOTH_SCANNING          "Skenování..."
#define TR_BLUETOOTH_MODES_1           "---"
#define TR_BLUETOOTH_MODES_2           "Telemetrie"
#define TR_BLUETOOTH_MODES_3           "Trenér  "
#define TR_BLUETOOTH_MODES_4           "Povoleno"
#define TR_SD_INFO_TITLE               "SD INFO"
#define TR_SD_SECTORS                  "Sektorů :"
#define TR_SD_SIZE                     "Velikost:"
#define TR_TYPE                        "Typ"
#define TR_GVARS                       "GLOB.PROM."
#define TR_GLOBAL_VAR                  "Globální proměnná"
#define TR_OWN                         "\043"
#define TR_DATE                        "Datum"
#define TR_MONTHS_1                    "Led"
#define TR_MONTHS_2                    "Úno"
#define TR_MONTHS_3                    "Bře"
#define TR_MONTHS_4                    "Dub"
#define TR_MONTHS_5                    "Kvě"
#define TR_MONTHS_6                    "Čvn"
#define TR_MONTHS_7                    "Čvc"
#define TR_MONTHS_8                    "Srp"
#define TR_MONTHS_9                    "Zář"
#define TR_MONTHS_10                   "Říj"
#define TR_MONTHS_11                   "Lis"
#define TR_MONTHS_12                   "Pro"
#define TR_ROTARY_ENCODER              "R.Enko"
#define TR_ROTARY_ENC_MODE             TR("R.Enko mód","Režim otočného tlačítka")
#define TR_CHANNELS_MONITOR            "MONITOR KANÁLU"
#define TR_MIXERS_MONITOR              "MONITOR MIXU"
#define TR_PATH_TOO_LONG               "Cesta je moc dlouhá"
#define TR_VIEW_TEXT                   "Zobrazit text"
#define TR_FLASH_BOOTLOADER            "Flash bootloaderu"
#define TR_FLASH_DEVICE                TR("Flash zař.","Flash zařízení")
#define TR_FLASH_EXTERNAL_DEVICE       TR("Flash S.Portem", "Flash S.Portem")
#define TR_FLASH_RECEIVER_BY_EXTERNAL_MODULE_OTA "Flash RX skrze ext. OTA"
#define TR_FLASH_RECEIVER_BY_INTERNAL_MODULE_OTA "Flash RX skrze int. OTA"
#define TR_FLASH_FLIGHT_CONTROLLER_BY_EXTERNAL_MODULE_OTA "Flash FC skrze ext. OTA"
#define TR_FLASH_FLIGHT_CONTROLLER_BY_INTERNAL_MODULE_OTA "Flash FC skrze int. OTA"
#define TR_FLASH_BLUETOOTH_MODULE      TR("Flash modulu BT", "Flash modulu Bluetooth")
#define TR_DEVICE_NO_RESPONSE          TR("Zařízení neodpovídá", "Zařízení neodpovídá")
#define TR_DEVICE_FILE_ERROR           TR("Zař. soubor problém", "Zařízení-problém se souborem")
#define TR_DEVICE_DATA_REFUSED         TR("Zař. data odmítnuta", "Zařízení-data odmítnuta")
#define TR_DEVICE_WRONG_REQUEST        TR("Zař. přístup problém", "Zařízení-problém s přístupem")
#define TR_DEVICE_FILE_REJECTED        TR("Zař. soubor odmítnut", "Zařízení-soubor odmítnut")
#define TR_DEVICE_FILE_WRONG_SIG       TR("Zař. podpis souboru", "Zařízení-neodpovídá podpis")
#define TR_CURRENT_VERSION             TR("Současná ver. ", "Současná verze: ")
#define TR_FLASH_INTERNAL_MODULE       TR("Flash vnitř. modulu", "Flash interního modulu")
#define TR_FLASH_INTERNAL_MULTI        TR("Flash int. Multi", "Flash interního modulu Multi")
#define TR_FLASH_EXTERNAL_MODULE       TR("Flash ext. modulu", "Flash externího modulu")
#define TR_FLASH_EXTERNAL_MULTI        TR("Flash ext. Multi", "Flash externího modulu Multi")
#define TR_FLASH_EXTERNAL_ELRS         TR("Flash ext. ELRS", "Flash externího modulu ELRS")
#define TR_FIRMWARE_UPDATE_ERROR       TR("Chyba zápisu FW", "Chyba zápisu firmware")
#define TR_FIRMWARE_UPDATE_SUCCESS     "Úspěšný zápis FW"
#define TR_WRITING                     "Zapisuji..."
#define TR_INTERNALRF                  "Interní RF modul"
#define TR_INTERNAL_MODULE             "Interní modul"
#define TR_EXTERNAL_MODULE             "Externí modul"
#define TR_EXTERNALRF                  "Externí RF modul"
#define TR_FAILSAFE                    TR("Failsafe", "Mód Failsafe")
#define TR_FAILSAFESET                 "NASTAVENÍ FAILSAFE"
#define TR_REG_ID                      TR("Reg. ID", "Registrační ID")
#define TR_OWNER_ID                    "ID vlastníka"
#define TR_HOLD                        "Držet"
#define TR_HOLD_UPPERCASE              "DRŽET"
#define TR_NONE                        "Nic"
#define TR_NONE_UPPERCASE              "NIC"
#define TR_MENUSENSOR                  "SENZOR"
#define TR_POWERMETER_FREQ             "Frek."
#define TR_MENUTOOLS                   "NÁSTROJE"
#define TR_MIC_RECORDER                "Záznam mikrofonu"
#define TR_PUSH_TO_RECORD              "Stiskni pro záznam"
#define TR_RECORD                      "Nahrát"
#define TR_STOP                        "Zastavit"
#define TR_REC                         "REC"
#define TR_STARTING_IN                 "Začne za"
#define TR_GET_READY                   "Připravit se..."
#define TR_SAVED                       "Uloženo:"
#define TR_SAVE_AS                     "Uložit jako"
#define TR_AUTO_TRIM                   "Auto-trim"
#define TR_TRIM_START                  "Trim start"
#define TR_TRIM_END                    "Trim end"
#define TR_OPEN_ERROR                  "Chyba otevření"
#define TR_TURN_OFF_RECEIVER           "Vypněte přijímač"
#define TR_STOPPING                    "Zastavuji..."
#define TR_MENU_SPECTRUM_ANALYSER      "SPEKTRÁLNÍ ANALYZÉR"
#define TR_SENSOR                      "SENZOR"
#define TR_COUNTRY_CODE                "Kód regionu"
#define TR_USBMODE                     "Režim USB"
#define TR_USB_CHARGE                  "Nabíjení za chodu"
#define TR_JACK_MODE                   "Režim Jack"
#define TR_VOICE_LANGUAGE              "Jazyk hlasu"
#define TR_TEXT_LANGUAGE               "Text language"
#define TR_UNITS_SYSTEM                "Jednotky"
#define TR_UNITS_PPM                   "PPM jednotky"
#define TR_EDIT                        "Upravit"
#define TR_INSERT_BEFORE               "Vložit před"
#define TR_INSERT_AFTER                "Vložit za"
#define TR_COPY                        "Kopírovat"
#define TR_MOVE                        "Přesunout"
#define TR_PASTE                       "Vložit"
#define TR_PASTE_AFTER                 "Vložit za"
#define TR_PASTE_BEFORE                "Vložit před"
#define TR_DELETE                      "Odstranit"
#define TR_INSERT                      "Přidat"
#define TR_RESET_SESSION               "Reset relace"
#define TR_RESET_TIMER1                "Čas1"
#define TR_RESET_TIMER2                "Čas2"
#define TR_RESET_TIMER3                "Čas3"
#define TR_RESET_TELEMETRY             "Telemetrii"
#define TR_STATISTICS                  "Statistika"
#define TR_ABOUT_US                    "O nás"
#define TR_USB_JOYSTICK                "USB Joystick (HID)"
#define TR_USB_MASS_STORAGE            "USB Disk (SD)"
#define TR_USB_SERIAL                  "USB Serial (VCP)"
#define TR_AND_SWITCH                  "AND Spínač"
#define TR_SF                          "SF"
#define TR_GF                          "GF"
#define TR_ANADIAGS_CALIB              "Kalibrovat analogy"
#define TR_ANADIAGS_FILTRAWDEV         "Filtrované surové hodnoty analogů s odchylkou"
#define TR_ANADIAGS_UNFILTRAW          "Nefiltrované surové hodnoty analogů"
#define TR_ANADIAGS_MINMAX             "Min., max. a rozsah"
#define TR_ANADIAGS_MOVE               "Posuňte analogy do jejich maximálních poloh!"
#define TR_BYTES                       "[B]"
#define TR_MODULE_BIND                 BUTTON(TR("Bnd", "Bind"))
#define TR_MODULE_UNBIND               BUTTON("Odpárovat")
#define TR_PXX2_SELECT_RX              "Vyber RX..."
#define TR_PXX2_DEFAULT                "<výchozí>"
#define TR_BT_SELECT_DEVICE            "Vyberte zařízení"
#define TR_DISCOVER                    BUTTON("Hledat")
#define TR_BUTTON_INIT                 BUTTON("Init")
#define TR_WAITING                     "Čekám..."
#define TR_RECEIVER_DELETE             "Smazat přijímač?"
#define TR_RECEIVER_RESET              "Resetovat přijímač?"
#define TR_SHARE                       "Sdílet"
#define TR_BIND                        "Párovat"
#define TR_PAIRING                     "Pairing"
#define TR_BTAUDIO                     "BT Audio"
#define TR_REGISTER                    BUTTON(TR("Reg", "Registrovat"))
#define TR_MODULE_RANGE                BUTTON(TR("Rng", "Dosah"))
#define TR_RANGE_TEST                  "Test dosahu"
#define TR_RESET_BTN                   BUTTON("Reset")
#define TR_KEYS_BTN                    BUTTON(TR("SW","Přepínače"))
#define TR_ANALOGS_BTN                 BUTTON(TR("Analog","Analogy"))
#define TR_FS_BTN                      BUTTON(TR("Vlastní Sw", TR_FUNCTION_SWITCHES))
#define TR_SET                         BUTTON("Nast")
#define TR_TRAINER                     "Trenér"
#define TR_CHANS                       "Kanály"
#define TR_ANTENNAPROBLEM              "Problém s TX anténou!"
#define TR_MODELIDUSED                 TR("ID již použito","ID modelu je již použito")
#define TR_MODELIDUNIQUE               "ID je unikátní"
#define TR_MODULE                      "Modul"
#define TR_RX_NAME                     "Jméno RX"
#define TR_TELEMETRY_TYPE              TR("Typ tel.", "Typ telemetrie")
#define TR_TELEMETRY_SENSORS           "Senzory"
#define TR_VALUE                       "Hodnota"
#define TR_PERIOD                      "Perioda"
#define TR_INTERVAL                    "Interval"
#define TR_REPEAT                      "Opakovat"
#define TR_ENABLE                      "Povoleno"
#define TR_DISABLE                     "Zakazano"
#define TR_TOPLCDTIMER                 "Stopky horního LCD"
#define TR_UNIT                        "Jednotky"
#define TR_TELEMETRY_NEWSENSOR         "Přidat senzor ručně"
#define TR_CHANNELRANGE                TR("Kanály", "Rozsah kanálů")
#define TR_AFHDS3_ONE_TO_ONE_TELEMETRY TR("Unicast/Tel.", "Unicast/Telemetrie")
#define TR_AFHDS3_ONE_TO_MANY          "Multicast"
#define TR_AFHDS3_ACTUAL_POWER         TR("Act. pow", "Aktuální výkon")
#define TR_IBUS2_SENSORS_MODE_ONLY     "Only in the iBUS2 mode can the sensors be set."
#define TR_REGION                      "Oblast"
#define TR_ANTENNACONFIRM1             "Opravdu přepnout?"
#define TR_ANTENNA_MODES_1           "Interní"
#define TR_ANTENNA_MODES_2           "Zeptat se"
#define TR_ANTENNA_MODES_3           "Dle modelu"
#define TR_ANTENNA_MODES_4           "Interní + Externí"
#define TR_ANTENNA_MODES_5           "Externí"
#define TR_USE_INTERNAL_ANTENNA        TR("Použít int. ant.", "Použít interní anténu")
#define TR_USE_EXTERNAL_ANTENNA        TR("Použít ext. ant.", "Použít externí anténu")
#define TR_ANTENNACONFIRM2             TR("Zkont. anténu", "Ujistěte se, že je anténa připojena!")
#define TR_MODULE_PROTOCOL_FLEX_WARN_LINE1   "Vyžaduje FLEX"
#define TR_MODULE_PROTOCOL_FCC_WARN_LINE1    "Vyžaduje FCC"
#define TR_MODULE_PROTOCOL_EU_WARN_LINE1     "Vyžaduje EU"
#define TR_MODULE_PROTOCOL_WARN_LINE2        "firmware."
#define TR_LOWALARM                    "Nízký Alarm"
#define TR_CRITICALALARM               "Kritický Alarm"
#define TR_DISABLE_ALARM               TR("Vypnout alarmy", "Vypnout alarmy telemetrie")
#define TR_POPUP                       "Vyskočit"
#define TR_MIN                         "Min"
#define TR_MAX                         "Max"
#define TR_CURVE_PRESET                "Šablona"
#define TR_PRESET                      "Šablona"
#define TR_MIRROR                      "Zrcadlit"
#define TR_CLEAR                       "Smazat"
#define TR_CLEAR_BTN                   BUTTON("Smazat")
#define TR_RESET                       "Reset"
#define TR_RESET_SUBMENU               "Inicializovat ..."
#define TR_COUNT                       "Velikost"
#define TR_PT                          "č."
#define TR_PTS                         "b."
#define TR_SMOOTH                      "Hladká"
#define TR_COPY_STICKS_TO_OFS          TR("Kop. osy->subtrim", "Kopírovat osy do subtrimu")
#define TR_COPY_MIN_MAX_TO_OUTPUTS     TR("Kopie min/max do všech",  "Kopírovat min/max/střed do všech výstupů")
#define TR_COPY_TRIMS_TO_OFS           TR("Trimy do subtrimu", "Kopírovat trimy do subtrimů")
#define TR_INCDEC                      "Zvětšit/Zmenšit"
#define TR_GLOBALVAR                   "Glob. proměnná"
#define TR_MIXSOURCE                   "Zdroj (%)"
#define TR_MIXSOURCERAW                "Zdroj (hodnota)"
#define TR_CONSTANT                    "Konstanta"
#define TR_PREFLIGHT_POTSLIDER_CHECK_1 "Vyp"
#define TR_PREFLIGHT_POTSLIDER_CHECK_2 "Zap"
#define TR_PREFLIGHT_POTSLIDER_CHECK_3 "Auto"
#define TR_PREFLIGHT                   "Předletová kontrola"
#define TR_CHECKLIST                   TR("Poznámky", "Zobrazit poznámky")
#define TR_CHECKLIST_INTERACTIVE       TR3("S-interkativni", "Interaktivní seznam", "Interaktivní seznam")
#define TR_AUX_SERIAL_MODE             "Seriový port"
#define TR_AUX_SERIAL_PORT_POWER       "Výkon portu"
#define TR_SCRIPT                      "Skript"
#define TR_INPUTS                      "Vstupy"
#define TR_OUTPUTS                     "Výstupy"
#define TR_TOO_MANY_LUA_SCRIPTS        "Příliš mnoho skriptů!"
#define TR_SPORT_UPDATE_POWER_MODE     "SP výkon"
#define TR_SPORT_UPDATE_POWER_MODES_1  "AUTO"
#define TR_SPORT_UPDATE_POWER_MODES_2  "ON"
#define TR_NO_TELEMETRY_SCREENS        "Žádné obrazovky telemetrie"
#define TR_TOUCH_PANEL                 "Dotyková obrazovka:"
#define TR_FILE_SIZE                   "Velikost souboru"
#define TR_FILE_OPEN                   "Otevřít?"

// Horus and Taranis column headers
#define TR_PHASES_HEADERS_NAME         "Název"
#define TR_PHASES_HEADERS_SW           "Spínač"
#define TR_PHASES_HEADERS_RUD_TRIM     "Trim směrovky"
#define TR_PHASES_HEADERS_ELE_TRIM     "Trim výškovky"
#define TR_PHASES_HEADERS_THT_TRIM     "Trim plynu"
#define TR_PHASES_HEADERS_AIL_TRIM     "Trim křidélek"
#define TR_PHASES_HEADERS_CH5_TRIM     "Trim 5"
#define TR_PHASES_HEADERS_CH6_TRIM     "Trim 6"
#define TR_PHASES_HEADERS_FAD_IN       "Přechod náběhu"
#define TR_PHASES_HEADERS_FAD_OUT      "Přechod konce"

#define TR_LIMITS_HEADERS_NAME         "Název"
#define TR_LIMITS_HEADERS_SUBTRIM      "Subtrim"
#define TR_LIMITS_HEADERS_MIN          "Min"
#define TR_LIMITS_HEADERS_MAX          "Max"
#define TR_LIMITS_HEADERS_DIRECTION    "Invertovat"
#define TR_LIMITS_HEADERS_CURVE        "Křivka"
#define TR_LIMITS_HEADERS_PPMCENTER    "Střed PPM"
#define TR_LIMITS_HEADERS_SUBTRIMMODE  "Symetrické"
#define TR_INVERTED                    "Invertováno"

// Horus layouts and widgets
#define TR_FIRST_CHANNEL             "První kanál"
#define TR_LAST_CHANNEL              "Last channel"
#define TR_FILL_BACKGROUND           "Vyplnit pozadí?"
#define TR_BG_COLOR                  "Barva pozadí"
#define TR_SLIDERS                   "Slidery"
#define TR_FLIGHT_MODE               "Letový režim"
#define TR_TIMER_SOURCE              "Časovač zdroj"
#define TR_SIZE                      "Velikost"
#define TR_SHADOW                    "Stíny"
#define TR_ALIGNMENT                 "Zarovnání"
#define TR_ALIGN_LABEL               "Zarovnat název"
#define TR_ALIGN_VALUE               "Zarovnat hodnotu"
#define TR_ALIGN_OPTS_1              "Vlevo"
#define TR_ALIGN_OPTS_2              "Uprostřed"
#define TR_ALIGN_OPTS_3              "Vpravo"
#define TR_TEXT                      "Text"
#define TR_COLOR                     "Barva"
#define TR_PANEL1_BACKGROUND         "Panel1 pozadí"
#define TR_PANEL2_BACKGROUND         "Panel2 pozadí"
#define TR_PANEL_BACKGROUND          "Background"
#define TR_PANEL_COLOR               "  Color"
#define TR_WIDGET_GAUGE              "Měřidlo"
#define TR_WIDGET_MODELBMP           "Model info"
#define TR_WIDGET_OUTPUTS            "Výstupy"
#define TR_WIDGET_TEXT               "Text"
#define TR_WIDGET_TIMER              "Časovač"
#define TR_WIDGET_VALUE              "Hodnota"

// About screen
#define TR_ABOUTUS                     "O nás"

#define TR_CHR_INPUT                   "I"              // Values between A-I will work

#define TR_BEEP_VOLUME                 "Upozornění"
#define TR_WAV_VOLUME                  "Zvuky WAV"
#define TR_BG_VOLUME                   "WAV na pozadí"

#define TR_TOP_BAR                     "Horní lišta"
#define TR_FLASH_ERASE                 "Mazaní flash..."
#define TR_FLASH_WRITE                 "Zápis flash..."
#define TR_OTA_UPDATE                  "Aktualizace OTA..."
#define TR_MODULE_RESET                "Reset modulu..."
#define TR_UNSUPPORTED_RX              "Nepodporovaný RX"
#define TR_DEVICE_RESET                "Reset zařízení..."
#define TR_ALTITUDE                    "Výška"
#define TR_SCALE                       "Měřítko"
#define TR_VIEW_CHANNELS               "Zobrazit kanály"
#define TR_VIEW_NOTES                  "Zobrazit poznámky"
#define TR_ID                          "ID"
#define TR_PRECISION                   "Přesnost"
#define TR_RATIO                       "Koeficient"
#define TR_FORMULA                     "Operace"
#define TR_CELLINDEX                   "Článek"
#define TR_LOGS                        "Logovat"
#define TR_OPTIONS                     "Možnosti"
#define TR_FIRMWARE_OPTIONS            BUTTON("Možnosti firmwaru")

#define TR_ALTSENSOR                   "Senzor výšky"
#define TR_CELLSENSOR                  "Senzor článků"
#define TR_GPSSENSOR                   "GPS senzor"
#define TR_GYRO                        "Gyro"
#define TR_CURRENTSENSOR               "Senzor"
#define TR_AUTOOFFSET                  "Auto offset"
#define TR_ONLYPOSITIVE                "Jen kladné"
#define TR_FILTER                      "Filtr"
#define TR_TELEMETRYFULL               "Všechny sloty jsou plné!"
#define TR_IGNORE_INSTANCE             TR("Chybné ID", "Ignoruj chyby ID")
#define TR_SHOW_INSTANCE_ID            "Zobrazit ID instance"
#define TR_DISCOVER_SENSORS            "Detekovat nové senzory"
#define TR_STOP_DISCOVER_SENSORS       "Zastavit autodetekci"
#define TR_DELETE_ALL_SENSORS          "Odebrat všechny senzory"
#define TR_CONFIRMDELETE               "Opravdu " LCDW_128_LINEBREAK "odstranit vše?"
#define TR_SELECT_WIDGET               "Zvolit widget"
#define TR_WIDGET_FULLSCREEN           "Celá obrazovka"
#define TR_REMOVE_WIDGET               "Odstranit widget"
#define TR_WIDGET_SETTINGS             "Nastavení widgetu"
#define TR_REMOVE_SCREEN               "Odstranit panel"
#define TR_SETUP_WIDGETS               "Nastavit widgety"
#define TR_THEME                       "Motiv"
#define TR_LAYOUT                      "Rozložení"
#define TR_TEXT_COLOR                  "Barva textu"

#define TR_MENU_INPUTS                 CHAR_INPUT "Vstupy"
#define TR_MENU_LUA                    CHAR_LUA "Lua skripty"
#define TR_MENU_STICKS                 CHAR_STICK "Osa"
#define TR_MENU_POTS                   CHAR_POT "Potenciometry"
#define TR_MENU_MIN                    CHAR_FUNCTION "MIN"
#define TR_MENU_MAX                    CHAR_FUNCTION "MAX"
#define TR_MENU_HELI                   CHAR_CYC "Cyklika"
#define TR_MENU_TRIMS                  CHAR_TRIM "Trimy"
#define TR_MENU_SWITCHES               CHAR_SWITCH "Spínače"
#define TR_MENU_LOGICAL_SWITCHES       CHAR_SWITCH "Logické spínače"
#define TR_MENU_TRAINER                CHAR_TRAINER "Trenér"
#define TR_MENU_CHANNELS               CHAR_CHANNEL "Kanály"
#define TR_MENU_GVARS                  CHAR_SLIDER "Glob.proměnné"
#define TR_MENU_TELEMETRY              CHAR_TELEMETRY "Telemetrie"
#define TR_MENU_DISPLAY                "DISPLAY"
#define TR_MENU_OTHER                  "Ostatní"
#define TR_MENU_INVERT                 "Invertovat"
#define TR_AUDIO_MUTE                  TR("Ztlumení zvuku","Ztlumení, pokud není slyšet zvuk")
#define TR_PWM_OUTPUT                  "PWM output"
#define TR_JITTER_FILTER               "ADC Filtr"
#define TR_DEAD_ZONE                   "Dead zone"
#define TR_RTC_CHECK                   TR("Kontr RTC", "Hlídat RTC napětí")
#define TR_AUTH_FAILURE                "Auth-selhala"
#define TR_RACING_MODE                 "Závodní režim"

#define TR_USE_THEME_COLOR              "Použít barevný motiv"

#define TR_ADD_ALL_TRIMS_TO_SUBTRIMS    "Trimy do subtrimů"
#define TR_DUPLICATE                    "Duplikovat"
#define TR_ACTIVATE                     "Aktivovat"
#define TR_COLOR_PICKER                 "Výběr barvy"
#define TR_FIXED                        "Fixed"
#define TR_EDIT_THEME_DETAILS           "Editovat motiv"
#define TR_THEME_COLOR_PRIMARY1         "PRIMÁRNÍ1"
#define TR_THEME_COLOR_PRIMARY2         "PRIMÁRNÍ2"
#define TR_THEME_COLOR_PRIMARY3         "PRIMÁRNÍ3"
#define TR_THEME_COLOR_SECONDARY1       "SEKUNDÁRNÍ1"
#define TR_THEME_COLOR_SECONDARY2       "SEKUNDÁRNÍ2"
#define TR_THEME_COLOR_SECONDARY3       "SEKUNDÁRNÍ3"
#define TR_THEME_COLOR_FOCUS            "VYBRANÉ"
#define TR_THEME_COLOR_EDIT             "UPRAVIT"
#define TR_THEME_COLOR_ACTIVE           "AKTIVNÍ"
#define TR_THEME_COLOR_WARNING          "VAROVÁNÍ"
#define TR_THEME_COLOR_DISABLED         "VYPNUTÉ"
#define TR_THEME_COLOR_QM_BG           "Quick Menu BG"
#define TR_THEME_COLOR_QM_FG           "Quick Menu FG"
#define TR_THEME_COLOR_CUSTOM           "VLASTNÍ"
#define TR_THEME_CHECKBOX               "Pole výběru"
#define TR_THEME_ACTIVE                 "Aktivní"
#define TR_THEME_REGULAR                "Normální"
#define TR_THEME_WARNING                "Varování"
#define TR_THEME_DISABLED               "Vypnuté"
#define TR_THEME_EDIT                   "Upravit"
#define TR_THEME_FOCUS                  "Vybrané"
#define TR_AUTHOR                       "Autor"
#define TR_DESCRIPTION                  "Popis"
#define TR_SAVE                         "Uložit"
#define TR_CANCEL                       "Zrušit"
#define TR_EDIT_THEME                   "EDITOVAT MOTIV"
#define TR_DETAILS                      "Detaily"

// Voice in native language
#define TR_VOICE_ENGLISH                "Angličtina"
#define TR_VOICE_CHINESE                "Čínština"
#define TR_VOICE_CZECH                  "Čeština"
#define TR_VOICE_DANISH                 "Dánština"
#define TR_VOICE_DEUTSCH                "Němčina"
#define TR_VOICE_DUTCH                  "Nizozemština"
#define TR_VOICE_ESPANOL                "Španělština"
#define TR_VOICE_FINNISH                "Finnish"
#define TR_VOICE_FRANCAIS               "Francouzština"
#define TR_VOICE_HUNGARIAN              "Maďarština"
#define TR_VOICE_ITALIANO               "Italština"
#define TR_VOICE_POLISH                 "Polština"
#define TR_VOICE_PORTUGUES              "Portugalština"
#define TR_VOICE_RUSSIAN                "Ruština"
#define TR_VOICE_SLOVAK                 "Slovenština"
#define TR_VOICE_SWEDISH                "Švédština"
#define TR_VOICE_TAIWANESE              "Tchajwanština"
#define TR_VOICE_JAPANESE               "Japonština"
#define TR_VOICE_ARABIC                 "Arabština"
#define TR_VOICE_HEBREW                 "Hebrejština"
#define TR_VOICE_UKRAINIAN              "Ukrainština"
#define TR_VOICE_KOREAN                 "korejština"

#define TR_USBJOYSTICK_LABEL           "USB Joystick"
#define TR_USBJOYSTICK_EXTMODE         "Mode"
#define TR_VUSBJOYSTICK_EXTMODE_1      "Classic"
#define TR_VUSBJOYSTICK_EXTMODE_2      "Advanced"
#define TR_USBJOYSTICK_SETTINGS        BUTTON("Channel Settings")
#define TR_USBJOYSTICK_IF_MODE         TR("If. mode","Interface mode")
#define TR_VUSBJOYSTICK_IF_MODE_1      "Joystick"
#define TR_VUSBJOYSTICK_IF_MODE_2      "Gamepad"
#define TR_VUSBJOYSTICK_IF_MODE_3      "MultiAxis"
#define TR_USBJOYSTICK_CH_MODE         "Mode"
#define TR_VUSBJOYSTICK_CH_MODE_1      "None"
#define TR_VUSBJOYSTICK_CH_MODE_2      "Btn"
#define TR_VUSBJOYSTICK_CH_MODE_3      "Axis"
#define TR_VUSBJOYSTICK_CH_MODE_4      "Sim"
#define TR_VUSBJOYSTICK_CH_MODE_S_1    "-"
#define TR_VUSBJOYSTICK_CH_MODE_S_2    "B"
#define TR_VUSBJOYSTICK_CH_MODE_S_3    "A"
#define TR_VUSBJOYSTICK_CH_MODE_S_4    "S"
#define TR_USBJOYSTICK_CH_BTNMODE      "Button Mode"
#define TR_VUSBJOYSTICK_CH_BTNMODE_1   "Normal"
#define TR_VUSBJOYSTICK_CH_BTNMODE_2   "Pulse"
#define TR_VUSBJOYSTICK_CH_BTNMODE_3   "SWEmu"
#define TR_VUSBJOYSTICK_CH_BTNMODE_4   "Delta"
#define TR_VUSBJOYSTICK_CH_BTNMODE_5   "Companion"
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_1 TR("Norm","Normal")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_2 TR("Puls","Pulse")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_3 TR("SWEm","SWEmul")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_4 TR("Delt","Delta")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_5 TR("CPN","Companion")
#define TR_USBJOYSTICK_CH_SWPOS        "Positions"
#define TR_VUSBJOYSTICK_CH_SWPOS_1     "Push"
#define TR_VUSBJOYSTICK_CH_SWPOS_2     "2POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_3     "3POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_4     "4POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_5     "5POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_6     "6POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_7     "7POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_8     "8POS"
#define TR_USBJOYSTICK_CH_AXIS         "Axis"
#define TR_VUSBJOYSTICK_CH_AXIS_1      "X"
#define TR_VUSBJOYSTICK_CH_AXIS_2      "Y"
#define TR_VUSBJOYSTICK_CH_AXIS_3      "Z"
#define TR_VUSBJOYSTICK_CH_AXIS_4      "rotX"
#define TR_VUSBJOYSTICK_CH_AXIS_5      "rotY"
#define TR_VUSBJOYSTICK_CH_AXIS_6      "rotZ"
#define TR_VUSBJOYSTICK_CH_AXIS_7      "Slider"
#define TR_VUSBJOYSTICK_CH_AXIS_8      "Dial"
#define TR_VUSBJOYSTICK_CH_AXIS_9      "Wheel"
#define TR_USBJOYSTICK_CH_SIM          "Sim axis"
#define TR_VUSBJOYSTICK_CH_SIM_1       "Ail"
#define TR_VUSBJOYSTICK_CH_SIM_2       "Ele"
#define TR_VUSBJOYSTICK_CH_SIM_3       "Rud"
#define TR_VUSBJOYSTICK_CH_SIM_4       "Thr"
#define TR_VUSBJOYSTICK_CH_SIM_5       "Acc"
#define TR_VUSBJOYSTICK_CH_SIM_6       "Brk"
#define TR_VUSBJOYSTICK_CH_SIM_7       "Steer"
#define TR_VUSBJOYSTICK_CH_SIM_8       "Dpad"
#define TR_USBJOYSTICK_CH_INVERSION    "Inversion"
#define TR_USBJOYSTICK_CH_BTNNUM       "Button no."
#define TR_USBJOYSTICK_BTN_COLLISION   "!Button no. collision!"
#define TR_USBJOYSTICK_AXIS_COLLISION  "!Axis collision!"
#define TR_USBJOYSTICK_CIRC_COUTOUT    TR("Circ. cut", "Circular cutout")
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_1 "Žádný"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_2 "X-Y, Z-rX"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_3 "X-Y, rX-rY"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_4 "X-Y, Z-rZ"
#define TR_USBJOYSTICK_APPLY_CHANGES   BUTTON("Apply changes")

#define TR_DIGITAL_SERVO               "Servo 333Hz"
#define TR_ANALOG_SERVO                "Servo 50Hz"
#define TR_SIGNAL_OUTPUT               "Signal výstup"
#define TR_SERIAL_BUS                  "Serial BUS"
#define TR_SYNC                        "Synchronizovat"

#define TR_ENABLED_FEATURES            "Aktivní funkce"
#define TR_RADIO_MENU_TABS             "Rádiové menu záložky"
#define TR_MODEL_MENU_TABS             "Model menu záložky"

#define TR_SELECT_MENU_ALL        "Vše"
#define TR_SELECT_MENU_CLR        "Vymazat"
#define TR_SELECT_MENU_INV        "Invertovat"

#define TR_SORT_ORDERS_1          "Název A-Z"
#define TR_SORT_ORDERS_2          "Název Z-A"
#define TR_SORT_ORDERS_3          "Nejméne používané"
#define TR_SORT_ORDERS_4          "Nejvíce používané"
#define TR_SORT_MODELS_BY         "Seřadit modely podle"
#define TR_CREATE_NEW             "Vytvořit"

#define TR_MIX_SLOW_PREC          TR("Přesnost zpomal", "Přesnost zpomalení")
#define TR_MIX_DELAY_PREC         TR("Delay prec", "Delay up/dn prec")

#define TR_THEME_EXISTS           "Adresář vzhledu s tímto názvem již existuje."

#define TR_DATE_TIME_WIDGET       "Datum a čas"
#define TR_RADIO_INFO_WIDGET      "Informace o vysílačce"
#define TR_LOW_BATT_COLOR         "Vybitá baterie"
#define TR_MID_BATT_COLOR         "Středně nabitá baterie"
#define TR_HIGH_BATT_COLOR        "Plně nabitá baterie"

#define TR_WIDGET_SIZE            "Velikost widgetu"

#define TR_DEL_DIR_NOT_EMPTY      "Directory must be empty before deletion"

#define TR_KEY_SHORTCUTS          "Key Shortcuts"
#define TR_CURRENT_SCREEN         "Current Screen"
#define TR_SHORT_PRESS            "Short Press"
#define TR_LONG_PRESS             "Long Press"
#define TR_OPEN_QUICK_MENU        "Open Quick Menu"
#define TR_QUICK_MENU_FAVORITES   "Quick Menu Favorites"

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
