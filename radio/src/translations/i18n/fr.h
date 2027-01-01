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
// FR translations authors: Andre Bernet <bernet.andre@gmail.com>
// Pat6874 <andropat68@gmail.com>
/*
 * Formatting octal codes available in TR_ strings:
 *  \037\x           -sets LCD x-coord (x value in octal)
 *  \036             -newline
 *  \035             -horizontal tab (ARM only)
 *  \001 to \034     -extended spacing (value * FW/2)
 *  \0               -ends current string
 */

// Main menu
#define TR_QM_MANAGE_MODELS             "Gérer\nModels"
#define TR_QM_MODEL_SETUP               "Modèles\nSetup"
#define TR_QM_RADIO_SETUP               "Radio\nSetup"
#define TR_QM_UI_SETUP                  "UI\nSetup"
#define TR_QM_TOOLS                     "Outils"
#define TR_QM_MODEL_SETTINGS            "Modèles\nSettings"
#define TR_QM_RADIO_SETTINGS            "Radio\nSettings"
#define TR_QM_FLIGHT_MODES              TR_SFC_AIR("Drive\nModes", "Flight\nModes")
#define TR_QM_INPUTS                    "Entrées"
#define TR_QM_MIXES                     "Mixeurs"
#define TR_QM_OUTPUTS                   "Sorties"
#define TR_QM_CURVES                    "Courbes"
#define TR_QM_GLOBAL_VARS               "Global\nVariables"
#define TR_QM_LOGICAL_SW                "Logical\nSwitches"
#define TR_QM_SPEC_FUNC                 "Special\nFunctions"
#define TR_QM_CUSTOM_LUA                "Custom\nScripts"
#define TR_QM_TELEM                     "Télémétrie"
#define TR_QM_GLOB_FUNC                 "Globales\nFunctions"
#define TR_QM_TRAINER                   "Élève"
#define TR_QM_HARDWARE                  "Matériel"
#define TR_QM_ABOUT                     "A propos\nEdgeTX"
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
#define TR_QM_ADD_SCREEN                "Ajouter\nÉcran"
#define TR_QM_APPS                      "Apps"
#define TR_QM_STORAGE                   "Stockage"
#define TR_QM_RESET                     TR_SFC_AIR("Drive\nReset", "Flight\nReset")
#define TR_QM_CHAN_MON                  "Channel\nMonitor"
#define TR_QM_LS_MON                    "LS\nMonitor"
#define TR_QM_STATS                     "Statistics"
#define TR_QM_DEBUG                     "Debug"
#define TR_MAIN_MODEL_SETTINGS          "Param. Modèle"
#define TR_MAIN_RADIO_SETTINGS          "Param. Radio"
#define TR_MAIN_MENU_MANAGE_MODELS      "Modèles"
#define TR_MAIN_MENU_MODEL_NOTES        "Notes Modèles"
#define TR_MAIN_MENU_CHANNEL_MONITOR    "Moniteur Voies"
#define TR_MONITOR_SWITCHES            "INTERS LOGIQUES"
#define TR_MAIN_MENU_MODEL_SETTINGS     "Éditer Modèle"
#define TR_MAIN_MENU_RADIO_SETTINGS     "Param. Radio"
#define TR_MAIN_MENU_SCREEN_SETTINGS    "UI Setup"
#define TR_MAIN_MENU_STATISTICS         "Stats"
#define TR_MAIN_MENU_ABOUT_EDGETX       "A Propos EdgeTX"
#define TR_MAIN_VIEW_X                  "Écran "
#define TR_MAIN_MENU_THEMES             "THÈMES"
#define TR_MAIN_MENU_APPS               "Apps"
#define TR_MENUHELISETUP               TR("CONF.HÉLI", "CONFIGURATION HÉLICO")
#define TR_MENUFLIGHTMODES             TR_SFC_AIR("DRIVE MODES", "PHASES DE VOL")
#define TR_MENUFLIGHTMODE              TR_SFC_AIR("DRIVE MODE", "PHASE DE VOL")
#define TR_MENUINPUTS                  "ENTRÉES"
#define TR_MENULIMITS                  "SORTIES"
#define TR_MENUCURVES                  "COURBES"
#define TR_MIXES                       "MIXEUR"
#define TR_MENU_GLOBAL_VARS            "Variables Globales"
#define TR_MENULOGICALSWITCHES         TR("INTERS LOG.", "INTERS LOGIQUES")
#define TR_MENUCUSTOMFUNC              TR("FONCTIONS SPEC.", "FONCTIONS SPÉCIALES")
#define TR_MENUCUSTOMSCRIPTS           "SCRIPTS PERSOS"
#define TR_MENUTELEMETRY               "TÉLÉMÉTRIE"
#define TR_MENUSPECIALFUNCS            "FONCTIONS GLOBALES"
#define TR_MENUTRAINER                 "ÉCOLAGE"
#define TR_HARDWARE                    "MATÉRIEL"
#define TR_USER_INTERFACE              "Barre sup."
#define TR_SD_CARD                     "Carte SD"
#define TR_DEBUG                       "Debug"
#define TR_MENU_RADIO_SWITCHES         TR("INTERS", "TEST INTERRUPTEURS")
#define TR_MENUCALIBRATION             "CALIBRATION"
#define TR_FUNCTION_SWITCHES           "Inters paramétrables"
// End Main menu

#define TR_MINUTE_SINGULAR             "minute"
#define TR_MINUTE_PLURAL1              "minutes"
#define TR_MINUTE_PLURAL2              "minutes"

// NON ZERO TERMINATED STRINGS
#define TR_OFFON_1                     "OFF"
#define TR_OFFON_2                     "ON"
#define TR_MMMINV_1                    "---"
#define TR_MMMINV_2                    "INV"
#define TR_VBEEPMODE_1                 "Aucun"
#define TR_VBEEPMODE_2                 "Alarme"
#define TR_VBEEPMODE_3                 "NoKey"
#define TR_VBEEPMODE_4                 "Tout"
#define TR_COUNTDOWNVALUES_1           "5s"
#define TR_COUNTDOWNVALUES_2           "10s"
#define TR_COUNTDOWNVALUES_3           "20s"
#define TR_COUNTDOWNVALUES_4           "30s"
#define TR_VBLMODE_1                   "OFF"
#define TR_VBLMODE_2                   TR("Btns","Touches")
#define TR_VBLMODE_3                   TR("Ctrl","Contrôles")
#define TR_VBLMODE_4                   "Tous"
#define TR_VBLMODE_5                   "ON"
#define TR_TRNMODE_1                   "OFF"
#define TR_TRNMODE_2                   TR("+=","Ajoute")
#define TR_TRNMODE_3                   TR(":=","Remplace")
#define TR_TRNCHN_1                    "CH1"
#define TR_TRNCHN_2                    "CH2"
#define TR_TRNCHN_3                    "CH3"
#define TR_TRNCHN_4                    "CH4"
#define TR_AUX_SERIAL_MODES_1          "OFF"
#define TR_AUX_SERIAL_MODES_2          "Recopie Télém."
#define TR_AUX_SERIAL_MODES_3          "Télémétrie In"
#define TR_AUX_SERIAL_MODES_4          "Écolage SBUS Inv."
#define TR_AUX_SERIAL_MODES_5          "Écolage SBUS"
#define TR_AUX_SERIAL_MODES_6          "LUA"
#define TR_AUX_SERIAL_MODES_7          "CLI"
#define TR_AUX_SERIAL_MODES_8          "GPS"
#define TR_AUX_SERIAL_MODES_9          "Debug"
#define TR_AUX_SERIAL_MODES_10         "SpaceMouse"
#define TR_AUX_SERIAL_MODES_11         "Module externe"

#define TR_GLOBAL                      "Global"
#define TR_SWTYPES_1                   "Rien"
#define TR_SWTYPES_2                   "Monostable"
#define TR_SWTYPES_3                   "2-POS"
#define TR_SWTYPES_4                   "3-POS"
#define TR_SWTYPES_5                   TR_GLOBAL

#define TR_POTTYPES_1                  "Rien"
#define TR_POTTYPES_2                  TR("Pots","Potentiomètre")
#define TR_POTTYPES_3                  TR("Pots av. ctr","Pots avec centre")
#define TR_POTTYPES_4                  "Curseurs"
#define TR_POTTYPES_5                  TR("Multipos.","Inter multi-pos""Potentiomètre")
#define TR_POTTYPES_6                  "Axis X"
#define TR_POTTYPES_7                  "Axis Y"
#define TR_POTTYPES_8                  "Switch"

#define TR_VPERSISTENT_1               "OFF"
#define TR_VPERSISTENT_2               "Vol"
#define TR_VPERSISTENT_3               "Reset Manuel"
#define TR_COUNTRY_CODES_1             TR("US","USA")
#define TR_COUNTRY_CODES_2             TR("JP","Japon")
#define TR_COUNTRY_CODES_3             TR("Europe","EU")
#define TR_USBMODES_1                  TR("Popup","Demander")
#define TR_USBMODES_2                  TR("Joyst","Joystick")
#define TR_USBMODES_3                  TR("SDCard","Stockage")
#define TR_USBMODES_4                  "Série"
#define TR_MODEL_USBMODES_1            TR_GLOBAL
#define TR_MODEL_USBMODES_2            TR_USBMODES_1
#define TR_MODEL_USBMODES_3            TR_USBMODES_2
#define TR_MODEL_USBMODES_4            TR_USBMODES_3
#define TR_MODEL_USBMODES_5            TR_USBMODES_4
#define TR_JACK_MODES_1                "Demander"
#define TR_JACK_MODES_2                "Audio"
#define TR_JACK_MODES_3                "Écolage"

#define TR_SBUS_INVERSION_VALUES_1     "normal"
#define TR_SBUS_INVERSION_VALUES_2     "non inversé"
#define TR_MULTI_CUSTOM                "Perso"
#define TR_VTRIMINC_1                  TR("Expo","Exponentiel")
#define TR_VTRIMINC_2                  TR("ExFin","Extra Fin")
#define TR_VTRIMINC_3                  "Fin"
#define TR_VTRIMINC_4                  "Moyen"
#define TR_VTRIMINC_5                  TR("Gros","Grossier")
#define TR_VDISPLAYTRIMS_1             "Non"
#define TR_VDISPLAYTRIMS_2             "Change"
#define TR_VDISPLAYTRIMS_3             "Oui"
#define TR_VBEEPCOUNTDOWN_1            "Aucun"
#define TR_VBEEPCOUNTDOWN_2            "Bips"
#define TR_VBEEPCOUNTDOWN_3            "Voix"
#define TR_VBEEPCOUNTDOWN_4            "Vibreur"
#define TR_VBEEPCOUNTDOWN_5            TR("B & H","Bips & Vibreur")
#define TR_VBEEPCOUNTDOWN_6            TR("V & H","Voix & Vibreur")
#define TR_VVARIOCENTER_1              "Son"
#define TR_VVARIOCENTER_2              "Silencieux"
#define TR_CURVE_TYPES_1               "Standard"
#define TR_CURVE_TYPES_2               "Libre"

#define TR_ADCFILTERVALUES_1           TR_GLOBAL
#define TR_ADCFILTERVALUES_2           "Off"
#define TR_ADCFILTERVALUES_3           "On"

#define TR_VCURVETYPE_1                "Diff"
#define TR_VCURVETYPE_2                "Expo"
#define TR_VCURVETYPE_3                "Fonct"
#define TR_VCURVETYPE_4                "Perso."
#define TR_VMLTPX_1                    TR("Ajoute","Additionner")
#define TR_VMLTPX_2                    TR("Multipl.","Multiplier")
#define TR_VMLTPX_3                    TR("Remplace","Remplacer")

#define TR_CSWTIMER                    "Chrono"
#define TR_CSWSTICKY                   TR("Bist", "Bistb")
#define TR_CSWSTAY                     "Edge"

#define TR_SF_TRAINER                  "Écolage"
#define TR_SF_INST_TRIM                "Instant Trim"
#define TR_SF_RESET                    "Remise à 0"
#define TR_SF_SET_TIMER                "Déf."
#define TR_SF_VOLUME                   "Volume"
#define TR_SF_FAILSAFE                 "Régler Failsafe"
#define TR_SF_RANGE_CHECK              "Test Port."
#define TR_SF_MOD_BIND                 "Bind"
#define TR_SF_RGBLEDS                  "RGB leds"

#define TR_SOUND                       "Jouer son"
#define TR_PLAY_TRACK                  TR("Ply Trk", "Jouer fichier")
#define TR_PLAY_VALUE                  "Lire valeur"
#define TR_SF_HAPTIC                   "Vibreur"
#define TR_SF_PLAY_SCRIPT              TR("Lua", "Script Lua")
#define TR_SF_BG_MUSIC                 "Musique"
#define TR_SF_BG_MUSIC_PAUSE           "Pause Musique"
#define TR_SF_LOGS                     "Logs SD"
#define TR_ADJUST_GVAR                 "Ajuster"
#define TR_SF_BACKLIGHT                "Rétroécl."
#define TR_SF_VARIO                    "Vario"
#define TR_SF_TEST                     "Test"
#define TR_SF_SAFETY                   TR("Rempl.", "Remplace")

#define TR_SF_SCREENSHOT               "Photo Écran"
#define TR_SF_RACING_MODE              "Racing Mode"
#define TR_SF_DISABLE_TOUCH            "Non Tactile"
#define TR_SF_DISABLE_KEYS             "No Keys"
#define TR_SF_DISABLE_AUDIO_AMP        "Désact. Ampli Audio"
#define TR_SF_SET_SCREEN               TR_BW_COL("Aff. écran", "Définir Écran Princ.")
#define TR_SF_PUSH_CUST_SWITCH         "Push CS"
#define TR_SF_LCD_TO_VIDEO             "LCD to Video"

#define TR_FSW_RESET_TELEM             TR("Télem.", "Télémétrie")
#define TR_FSW_RESET_TRIMS             "Trims"
#define TR_FSW_RESET_TIMERS_1          "Chr1"
#define TR_FSW_RESET_TIMERS_2          "Chr2"
#define TR_FSW_RESET_TIMERS_3          "Chr3"


#define TR_VFSWRESET_1                 TR_FSW_RESET_TIMERS_1
#define TR_VFSWRESET_2                 TR_FSW_RESET_TIMERS_2
#define TR_VFSWRESET_3                 TR_FSW_RESET_TIMERS_3
#define TR_VFSWRESET_4                 "Tout"
#define TR_VFSWRESET_5                 TR_FSW_RESET_TELEM
#define TR_VFSWRESET_6                 TR_FSW_RESET_TRIMS
#define TR_FUNCSOUNDS_1                TR("Bp1","Beep1")
#define TR_FUNCSOUNDS_2                TR("Bp2","Beep2")
#define TR_FUNCSOUNDS_3                TR("Bp3","Beep3")
#define TR_FUNCSOUNDS_4                TR("Wrn1","Warn1")
#define TR_FUNCSOUNDS_5                TR("Wrn2","Warn2")
#define TR_FUNCSOUNDS_6                TR("Chee","Cheep")
#define TR_FUNCSOUNDS_7                TR("Rata","Ratata")
#define TR_FUNCSOUNDS_8                "Tick"
#define TR_FUNCSOUNDS_9                TR("Sirn","Siren")
#define TR_FUNCSOUNDS_10               "Ring"
#define TR_FUNCSOUNDS_11               TR("SciF","SciFi")
#define TR_FUNCSOUNDS_12               TR("Robt","Robot")
#define TR_FUNCSOUNDS_13               TR("Chrp","Chirp")
#define TR_FUNCSOUNDS_14               "Tada"
#define TR_FUNCSOUNDS_15               TR("Crck","Crickt")
#define TR_FUNCSOUNDS_16               TR("Alrm","AlmClk")

#define TR_VUNITSSYSTEM_1              TR("Métr.","Métriques")
#define TR_VUNITSSYSTEM_2              TR("Impér.","Impériales")
#define TR_VTELEMUNIT_1                "-"
#define TR_VTELEMUNIT_2                "V"
#define TR_VTELEMUNIT_3                "A"
#define TR_VTELEMUNIT_4                "mA"
#define TR_VTELEMUNIT_5                "kts"
#define TR_VTELEMUNIT_6                "m/s"
#define TR_VTELEMUNIT_7                "f/s"
#define TR_VTELEMUNIT_8                "km/h"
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

#define TR_VTELEMSCREENTYPE_1          "Rien"
#define TR_VTELEMSCREENTYPE_2          "Valeurs"
#define TR_VTELEMSCREENTYPE_3          "Barres"
#define TR_VTELEMSCREENTYPE_4          "Script"
#define TR_GPSFORMAT_1                 "DMS"
#define TR_GPSFORMAT_2                 "NMEA"


#define TR_VSWASHTYPE_1                "--- "
#define TR_VSWASHTYPE_2                "120"
#define TR_VSWASHTYPE_3                "120X"
#define TR_VSWASHTYPE_4                "140"
#define TR_VSWASHTYPE_5                "90"

#define TR_STICK_NAMES0                "Dir"
#define TR_STICK_NAMES1                "Prf"
#define TR_STICK_NAMES2                "Gaz"
#define TR_STICK_NAMES3                "Ail"
#define TR_SURFACE_NAMES0              "Dir"
#define TR_SURFACE_NAMES1              "Gaz"

#define TR_ON_ONE_SWITCHES_1           "ON"
#define TR_ON_ONE_SWITCHES_2           "Un"

#define TR_HATSMODE                    "Mode joystick"
#define TR_HATSOPT_1                   "Trims uniquement"
#define TR_HATSOPT_2                   "Touches uniquement"
#define TR_HATSOPT_3                   "Commutable"
#define TR_HATSOPT_4                   TR_GLOBAL
#define TR_HATSMODE_TRIMS              "Mode joystick: trims"
#define TR_HATSMODE_KEYS               "Mode joystick: touches"
#define TR_HATSMODE_KEYS_HELP          "Left side:\n"\
                                       "   Right = MDL\n"\
                                       "   Up = SYS\n"\
                                       "   Down = TELE\n"\
                                       "\n"\
                                       "Right side:\n"\
                                       "   Left = PAGE<\n"\
                                       "   Right = PAGE>\n"\
                                       "   Up = PREV/INC\n"\
                                       "   Down = NEXT/DEC"

#define TR_ROTARY_ENC_OPT_1       "Normal"
#define TR_ROTARY_ENC_OPT_2       "Inversé"
#define TR_ROTARY_ENC_OPT_3       "V-I H-N"
#define TR_ROTARY_ENC_OPT_4       "V-I H-A"
#define TR_ROTARY_ENC_OPT_5       "V-N E-I"

#define TR_IMU_VSRCRAW_1             "TltX"
#define TR_IMU_VSRCRAW_2             "TltY"
#define TR_IMU_VSRCRAW_3             "Accl"
#define TR_CYC_VSRCRAW_1             "CYC1"
#define TR_CYC_VSRCRAW_2             "CYC2"
#define TR_CYC_VSRCRAW_3             "CYC3"

#define TR_SRC_BATT                    "Batt"
#define TR_SRC_BAT_CURRENT             "BatI"
#define TR_SRC_BAT_POWER               "BatP"
#define TR_SRC_TIME                    "H_M"
#define TR_SRC_GPS                     "GPS"
#define	TR_SRC_LIGHT                   "Ambient light"
#define TR_SRC_TIMER                   "Chrono"

#define TR_VTMRMODES_1                 "OFF"
#define TR_VTMRMODES_2                 "ON"
#define TR_VTMRMODES_3                 "Strt"
#define TR_VTMRMODES_4                 "GZs"
#define TR_VTMRMODES_5                 "GZ%"
#define TR_VTMRMODES_6                 "GZt"
#define TR_VTRAINER_MASTER_OFF         "OFF"
#define TR_VTRAINER_MASTER_JACK        "Maître/Jack"
#define TR_VTRAINER_SLAVE_JACK         "Élève/Jack"
#define TR_VTRAINER_MASTER_SBUS_MODULE "Maître/SBUS Module"
#define TR_VTRAINER_MASTER_CPPM_MODULE "Maître/CPPM Module"
#define TR_VTRAINER_MASTER_BATTERY     "Maître/Série"
#define TR_VTRAINER_BLUETOOTH_1        TR("Maître/BT","Maître/Bluetooth")
#define TR_VTRAINER_BLUETOOTH_2        TR("Élève/BT","Élève/Bluetooth")
#define TR_VTRAINER_MULTI              "Maître/Multi"
#define TR_VTRAINER_CRSF               "Maître/CRSF"
#define TR_VFAILSAFE_1                 "Pas déf."
#define TR_VFAILSAFE_2                 "Maintien"
#define TR_VFAILSAFE_3                 TR("Prédéf.","Prédéfini")
#define TR_VFAILSAFE_4                 "Pas d'imp"
#define TR_VFAILSAFE_5                 "Récepteur"
#define TR_VSENSORTYPES_1              "Perso"
#define TR_VSENSORTYPES_2              "Calculé"
#define TR_VFORMULAS_1                 "Addition"
#define TR_VFORMULAS_2                 "Moyenne"
#define TR_VFORMULAS_3                 "Min"
#define TR_VFORMULAS_4                 "Max"
#define TR_VFORMULAS_5                 "Multipl."
#define TR_VFORMULAS_6                 "Totalise"
#define TR_VFORMULAS_7                 "Élém."
#define TR_VFORMULAS_8                 "Consomm."
#define TR_VFORMULAS_9                 "Distance"
#define TR_VPREC_1                     "0.--"
#define TR_VPREC_2                     "0.0"
#define TR_VPREC_3                     "0.00"
#define TR_VCELLINDEX_1                "Mini."
#define TR_VCELLINDEX_2                "1"
#define TR_VCELLINDEX_3                "2"
#define TR_VCELLINDEX_4                "3"
#define TR_VCELLINDEX_5                "4"
#define TR_VCELLINDEX_6                "5"
#define TR_VCELLINDEX_7                "6"
#define TR_VCELLINDEX_8                "7"
#define TR_VCELLINDEX_9                "8"
#define TR_VCELLINDEX_10               "Maxi."
#define TR_VCELLINDEX_11               "Diff."
#define TR_SUBTRIMMODES_1              CHAR_DELTA " (centre seulement)"
#define TR_SUBTRIMMODES_2              "= (symétrique)"
#define TR_TIMER_DIR_1                 TR("Reste", "Voir restant")
#define TR_TIMER_DIR_2                 TR("Écoulé", "Voir écoulé")

#define TR_FONT_SIZES_1                "STD"
#define TR_FONT_SIZES_2                "GRAS"
#define TR_FONT_SIZES_3                "XXS"
#define TR_FONT_SIZES_4                "XS"
#define TR_FONT_SIZES_5                "L"
#define TR_FONT_SIZES_6                "XL"
#define TR_FONT_SIZES_7                "XXL"
#define TR_FONT_SIZES_8                "LXL"

#define TR_ENTER                       "[ENTER]"
#define TR_OK                          TR_BW_COL(TR("\010\010\010[OK]", "\010\010\010\010\010[OK]"), "Ok")
#define TR_EXIT                        TR_BW_COL("EXIT", "QUITTER")

#define TR_YES                         "Oui"
#define TR_NO                          "Non"
#define TR_DELETEMODEL                 "SUPPR. MODÈLE"
#define TR_COPYINGMODEL                "Copie modèle"
#define TR_MOVINGMODEL                 "Déplacer modèle"
#define TR_LOADINGMODEL                "Charger modèle"
#define TR_UNLABELEDMODEL              "Non catégorisé"
#define TR_NAME                        "Nom"
#define TR_MODELNAME                   TR("Nom Modèle", "Nom du Modèle")
#define TR_PHASENAME                   "Nom Phase"
#define TR_MIXNAME                     TR("Nom mixeur", "Nom du mixeur")
#define TR_INPUTNAME                   TR("Entrée", "Nom entrée")
#define TR_EXPONAME                    TR("Nom", "Nom ligne")
#define TR_BITMAP                      "Image Modèle"
#define TR_NO_PICTURE                  "Pas d'image"
#define TR_TIMER                       "Chrono "
#define TR_NO_TIMERS                   "Pas de chronos"
#define TR_START                       "Start"
#define TR_NEXT                        "Suivant"
#define TR_ELIMITS                     TR("Limites ét.", "Limites étendues")
#define TR_ETRIMS                      TR("Trims ét.", "Trims étendus")
#define TR_TRIMINC                     TR("Pas Trim", "Pas du trim")
#define TR_DISPLAY_TRIMS               TR("Aff. trims", "Affichage trims")
#define TR_TTRACE                      TR("Source gaz", "Source")
#define TR_TTRIM                       TR("Trim gaz", "Trim ralenti uniq.")
#define TR_TTRIM_SW                    TR("T-Trim-Sw", "Trim switch")
#define TR_BEEPCTR                     TR("Ctr Beep", "Bip quand centré")
#define TR_PROTOCOL                    TR("Proto.", "Protocole")
#define TR_PPMFRAME                    "Trame PPM"
#define TR_REFRESHRATE                 "Période"
#define TR_WARN_BATTVOLTAGE           TR("Signal is VBAT: ", "ATTENTION: niveau sortie est VBAT: ")
#define TR_WARN_5VOLTS                 "Attention: niveau de sortie 5 volts"
#define TR_MS                          "ms"
#define TR_SWITCH                      TR("Inter", "Interrupteur")
#define TR_FS_COLOR_LIST_1             "Perso"
#define TR_FS_COLOR_LIST_2             "Off"
#define TR_FS_COLOR_LIST_3             "Blanc"
#define TR_FS_COLOR_LIST_4             "Rouge"
#define TR_FS_COLOR_LIST_5             "Vert"
#define TR_FS_COLOR_LIST_6             "Jaune"
#define TR_FS_COLOR_LIST_7             "Orange"
#define TR_FS_COLOR_LIST_8             "Bleu"
#define TR_FS_COLOR_LIST_9             "Rose"
#define TR_GROUP                       "Group"
#define TR_GROUP_ALWAYS_ON             "Always on"
#define TR_LUA_OVERRIDE                "Allow Lua override"
#define TR_LAST                        "Last"
#define TR_MORE_INFO                   "Plus d'infos"
#define TR_SWITCH_TYPE                 "Type"
#define TR_SWITCH_STARTUP              "Startup"
#define TR_SWITCH_GROUP                "Group"
#define TR_SF_SWITCH                   "Interrupteur"
#define TR_TRIMS                       "Trims"
#define TR_FADEIN                      "Fondu ON"
#define TR_FADEOUT                     "Fondu OFF"
#define   TR_CHECKTRIMS                 TR_BW_COL("\006Vérif\012Trims", "Vérif. Trims")
#define TR_SWASHTYPE                   "Type de plateau"
#define TR_COLLECTIVE                  TR("Collectif", "Source collectif")
#define TR_AILERON                     "Source cyc. lat."
#define TR_ELEVATOR                    "Source cyc. lon."
#define TR_SWASHRING                   TR("Limite Cycl.", "Limite du cyclique")
#define TR_MODE                        "Mode"
#define TR_LEFT_STICK                  "Gauche"
#define TR_SUBTYPE                     "Sous-type"
#define TR_NOFREEEXPO                  "Max expos atteint!"
#define TR_NOFREEMIXER                 "Max mixages atteint!"
#define TR_SOURCE                      "Source"
#define TR_WEIGHT                      "Ratio"
#define TR_SIDE                        "Coté"
#define TR_OFFSET                      "Décalage"
#define TR_TRIM                        "Trim"
#define TR_CURVE                       "Courbe"
#define TR_FLMODE                      TR("Phase", "Phases")
#define TR_MIXWARNING                  "Alerte"
#define TR_OFF                         "OFF"
#define TR_ANTENNA                     "Antenne"
#define TR_NO_INFORMATION              TR("Pas d'info", "Pas d'information")
#define TR_MULTPX                      "Opération"
#define TR_DELAYDOWN                   "Retard bas"
#define TR_DELAYUP                     "Retard haut"
#define TR_SLOWDOWN                    "Ralenti bas"
#define TR_SLOWUP                      "Ralenti haut"
#define TR_CV                          "CV"
#define TR_GV                          TR("G", "VG")
#define TR_RANGE                       "Plage"
#define TR_CENTER                      "Centre"
#define TR_ALARM                       "Alarme"
#define TR_BLADES                      "Pales/Poles"
#define TR_SCREEN                      "Écran "
#define TR_SOUND_LABEL                 "Son"
#define TR_LENGTH                      "Durée"
#define TR_BEEP_LENGTH                 "Durée bips"
#define TR_BEEP_PITCH                  "Tonalité"
#define TR_HAPTIC_LABEL                "Vibreur"
#define TR_STRENGTH                    "Force"
#define TR_IMU_LABEL                   "IMU"
#define TR_IMU_OFFSET                  "Décalage"
#define TR_IMU_MAX                     "Max"
#define TR_CONTRAST                    "Contraste"
#define TR_ALARMS_LABEL                "Alarmes"
#define TR_BATTERY_RANGE               "Plage batterie"
#define TR_BATTERYCHARGING             "En charge..."
#define TR_BATTERYFULL                 "Batterie chargée"
#define TR_CHARGE_DETECTING            "Détection..."
#define TR_CHARGE_TOPPING_OFF          "Fin de charge..."
#define TR_CHARGE_NOT_CHARGING         "Pas de charge"
#define TR_PRESS_RTN_TO_CLOSE          "Appui RTN pour fermer"
#define TR_PRESS_RTN_TO_POWER_OFF      "Appui RTN pour éteindre"
#define TR_BATTERYNONE                 "Pas de batterie !"
#define TR_BATTERYWARNING              TR("Batterie", "Batterie faible")
#define TR_INACTIVITYALARM             "Inactivité"
#define TR_MEMORYWARNING               "Mémoire pleine"
#define TR_ALARMWARNING                TR("Silence", "Sons désact.")
#define TR_RSSI_SHUTDOWN_ALARM         TR("RSSI extinct.", "Vérif. RSSI à l'extinction")
#define TR_TRAINER_SHUTDOWN_ALARM      TR("Trainer shutdown", "Vérifier écolage avant extinction")
#define TR_MODEL_STILL_POWERED         TR("Modèle alimenté", "Modèle encore alimenté")
#define TR_TRAINER_STILL_CONNECTED     "Élève encore connecté"
#define TR_TRAINER_JACK_MODE           "Trainer lead"
#define TR_TRAINER_JACK_MODES_1        "Crossover"
#define TR_TRAINER_JACK_MODES_2        "Standard"
#define TR_USB_STILL_CONNECTED         "USB encore connecté"
#define TR_MODEL_SHUTDOWN              "Éteindre ?"
#define TR_PRESS_ENTER_TO_CONFIRM      "Appui [Enter] pour confirmer"
#define TR_THROTTLE_LABEL              "Gaz"
#define TR_THROTTLE_START              "Gaz Start"
#define TR_THROTTLEREVERSE             TR("Inv. gaz", "Inversion gaz")
#define TR_MINUTEBEEP                  TR("Bip min.", "Annonces minutes")
#define TR_BEEPCOUNTDOWN               TR("Bip fin", "Compte à rebours")
#define TR_PERSISTENT                  TR("Persist.", "Persistant")
#define TR_BACKLIGHT_LABEL             "Rétroéclairage"
#define TR_STATUS_LED                  "LED d'état"
#define TR_STATUS_LED_ERROR            "Erreur"
#define TR_STATUS_LED_READY            "Prêt"
#define TR_STATUS_LED_EMIT             "Émission"
#define TR_STATUS_LED_COLORS_1         "Rouge"
#define TR_STATUS_LED_COLORS_2         "Vert"
#define TR_STATUS_LED_COLORS_3         "Bleu"
#define TR_STATUS                      "Version"
#define TR_BLONBRIGHTNESS              "Luminosité ON"
#define TR_BLOFFBRIGHTNESS             "Luminosité OFF"
#define TR_KEYS_BACKLIGHT              "Rétroéclairage touches"
#define TR_BLCOLOR                     "Couleur"
#define TR_ONE_LOG_PER_DAY             "Un log par jour"
#define TR_KEY_LOCK_FMT                TR_BW_COL("Verr. %s+%s", "Verrouillage (maintenir %s+%s)")
#define TR_KEYS_LOCKED                 TR("Touches verr.", "Touches verrouillées")
#define TR_KEYS_LOCKED_FMT             TR_BW_COL("%s+%s : déverr.", "Verrouillé (%s+%s pour déverrouiller)")
#define TR_KEYS_UNLOCKED               TR("Touches déverr.", "Touches déverrouillées")
#define TR_TOUCH_ENABLED               "Touch screen enabled"
#define TR_TOUCH_DISABLED              "Touch screen disabled"
#define TR_SPLASHSCREEN                "Écran d'accueil"
#define TR_PLAY_HELLO                  "Son de démarrage"
#define TR_PWR_ON_DELAY                "Délai btn ON"
#define TR_PWR_OFF_DELAY               "Délai btn OFF"
#define TR_PWR_AUTO_OFF                TR("Pwr Auto Off","Power Auto Off")
#define TR_PWR_ON_OFF_HAPTIC           TR("Pwr ON/OFF Vibreur","Power ON/OFF Vibreur")
#define TR_THROTTLE_WARNING            TR("Alerte gaz", "Alerte gaz")
#define TR_CUSTOM_THROTTLE_WARNING     TR("Pos. Perso", "Position perso ?")
#define TR_CUSTOM_THROTTLE_WARNING_VAL TR("Pos. %", "Position %")
#define TR_SWITCHWARNING               TR("Alerte int", "Pos. Interrupteurs")
#define TR_POTWARNINGSTATE             "Pots & Curseurs"
#define TR_POTWARNING                  TR("Alerte pots", "Pos. Potentios")
#define TR_TIMEZONE                    "Fuseau horaire"
#define TR_ADJUST_RTC                  TR("Ajust. RTC", "Ajust. heure auto")
#define TR_GPS                         "GPS"
#define TR_DEF_CHAN_ORD                TR("Ordre ch déf.", "Ordre canaux prédéfinis")
#define TR_STICKS                      "Manches"
#define TR_POTS                        "Potentiomètres"
#define TR_SWITCHES                    "Inters"
#define TR_SWITCHES_DELAY              "Délai inter son"
#define TR_SLAVE                       "Élève"
#define TR_MULTIPLIER                  "Multiplier"
#define TR_CAL                         "Cal"
#define TR_CALIBRATION                 BUTTON("Calibration")
#define TR_VTRIM                       "Trim - +"
#define TR_CALIB_DONE                  "Calibration terminée"
#define TR_MENUTOSTART                 TR_ENTER " POUR DÉBUT"
#define TR_MENUWHENDONE                TR_ENTER " QUAND PRÊT"
#define TR_AXISDIR                     "AXIS DIR"
#define TR_MENUAXISDIR                 "[ENTER LONG] "  TR_AXISDIR
#define TR_SETMIDPOINT                 TR_BW_COL(TR_SFC_AIR("SET POTS MIDPOINT", "REGLER NEUTRES"), "RÉGLER NEUTRES")
#define TR_MOVESTICKSPOTS              TR_BW_COL(TR_SFC_AIR("MOVE ST/TH/POTS/AXIS", "BOUGER STICKS/POTS"), "BOUGER STICKS/POTS")
#define TR_NODATA                      "NO DATA"
#define TR_US                          "us"
#define TR_HZ                          "Hz"

#define TR_TMIXMAXMS                   "Tmix max"
#define TR_FREE_STACK                  "Pile libre"
#define TR_INT_GPS_LABEL               "GPS interne"
#define TR_HEARTBEAT_LABEL             "Heartbeat"
#define TR_LUA_SCRIPTS_LABEL           "Lua scripts"
#define TR_FREE_MEM_LABEL              "Mémoire libre"
#define TR_DURATION_MS                 TR("[D]","Durée(ms): ")
#define TR_INTERVAL_MS                 TR("[I]","Intervalle(ms): ")
#define TR_MEM_USED_SCRIPT             "Script(B): "
#define TR_MEM_USED_WIDGET             "Widget(B): "
#define TR_MEM_USED_EXTRA              "Extra(B): "
#define TR_STACK_MIX                   "Mixeurs: "
#define TR_STACK_AUDIO                 "Audio: "
#define TR_GPS_FIX_YES                 "Fix: Oui"
#define TR_GPS_FIX_NO                  "Fix: Non"
#define TR_GPS_SATS                    "Sats: "
#define TR_GPS_HDOP                    "Hdop: "
#define TR_STACK_MENU                  "Menu: "
#define TR_TIMER_LABEL                 "Chrono"
#define TR_THROTTLE_PERCENT_LABEL      "Gaz %"
#define TR_BATT_LABEL                  "Batterie"
#define TR_SESSION                     "Session"

#define TR_MENUTORESET                 TR_ENTER" pour RAZ"
#define TR_PPM_TRAINER                 "TR"
#define TR_CH                          "CH"
#define TR_MODEL                       "MODÈLE"
#define TR_FM                          TR_SFC_AIR("DM", "PV")
#define TR_PRESS_ANY_KEY_TO_SKIP       "Touche pour ignorer"
#define TR_THROTTLE_NOT_IDLE           "Gaz pas à zéro"
#define TR_ALARMSDISABLED              "Alarmes désactivées"
#define TR_PRESSANYKEY                 "Appuyez sur une touche"
#define TR_BAD_RADIO_DATA              "Données invalides"
#define TR_RADIO_DATA_RECOVERED        TR3("Utilisation des données radio sauvegardées","Utilisation des paramètres radio sauvegardées","Réglages Radio restaurés de la Sauvegarde")
#define TR_RADIO_DATA_UNRECOVERABLE    TR3("Réglages Radio invalides","Réglages Radio invalides", "Impossible lire réglages radio valides")
#define TR_STORAGE_FORMAT              "Préparation stockage"
#define TR_RADIO_SETUP                 "CONFIG RADIO"
#define TR_MENUVERSION                 "VERSION"
#define TR_MENU_RADIO_ANALOGS_CALIB    "ANALOG. CALIBRÉS"
#define TR_MENU_RADIO_ANALOGS_RAWLOWFPS "RAW ANALOGS (5 Hz)"
#define TR_MENU_FSWITCH                "INTERS PARAMÉTRABLES"
#define   TR_TRIMS2OFFSETS              TR_BW_COL("\006Trims => Subtrims", "Trims => Subtrims")
#define TR_CHANNELS2FAILSAFE          "Channels=>Failsafe"
#define TR_CHANNEL2FAILSAFE            "Channel=>Failsafe"
#define TR_MENUMODELSEL                "MODÈLES"
#define TR_MENU_MODEL_SETUP            TR("CONF. MODÈLE", "CONFIGURATION")
#define TR_MENULOGICALSWITCH           "INTER LOG."
#define TR_MENUSTAT                    TR("STATS", "STATISTIQUES")
#define TR_MENUDEBUG                   "DEBUG"
#define TR_MONITOR_CHANNELS            "VOIES %d-%d"
#define TR_MONITOR_OUTPUT_DESC         "Sorties"
#define TR_MONITOR_MIXER_DESC          "Mixeurs"
#define TR_RECEIVER_NUM                TR("NumRx", "No. Récepteur")
#define TR_RECEIVER                    "Récept."
#define TR_MULTI_RFTUNE                TR("Ajust.fréq", "Ajust. fin fréq.")
#define TR_MULTI_RFPOWER               "Puissance RF"
#define TR_MULTI_WBUS                  "Sortie"
#define TR_MULTI_TELEMETRY             "Télémétrie"
#define TR_MULTI_VIDFREQ               TR("Fréq. vidéo", "Fréquence vidéo")
#define TR_RF_POWER                     TR("Puiss. RF", "Puissance RF")
#define TR_MULTI_FIXEDID               "ID fixe"
#define TR_MULTI_OPTION                TR("Option", "Option perso")
#define TR_MULTI_AUTOBIND              TR("Bind voie", "Bind sur voie")
#define TR_DISABLE_CH_MAP              TR("No Ch. map", "Désact. réorg. voies")
#define TR_DSMP_ENABLE_AETR            TR("Enb. AETR", "Enable AETR")
#define TR_DISABLE_TELEM               TR("Pas de Télém.", "Désact. Télémétrie")
#define TR_MULTI_LOWPOWER              TR("Basse puis.", "Mode basse puiss.")
#define TR_MULTI_LNA_DISABLE           "LNA désactivé"
#define TR_MODULE_TELEMETRY            TR("S.Port", "Lien S.Port")
#define TR_MODULE_TELEM_ON             TR("ON", "Actif")
#define TR_DISABLE_INTERNAL            TR("Désact intRF", "Désact. RF interne")
#define TR_MODULE_NO_SERIAL_MODE       TR("Mode série?", "Pas en mode série")
#define TR_MODULE_NO_INPUT             TR("Pas de sign.", "Aucun signal série")
#define TR_MODULE_NO_TELEMETRY         TR3("Pas de télém.", "Télémétrie absente", "Télémétrie absente(act. MULTI_TELEMETRY)")
#define TR_MODULE_WAITFORBIND          "Binder d'abord"
#define TR_MODULE_BINDING              "Bind..."
#define TR_MODULE_UPGRADE_ALERT              "Mise à jour requise"
#define TR_MODULE_UPGRADE              TR("Upg. advised", "MàJ Disponible")
#define TR_REBIND                      "Rebind requis"
#define TR_REG_OK                      "Enregistr. ok"
#define TR_BIND_OK                     "Bind ok"
#define TR_BINDING_CH1_8_TELEM_ON      "Ch1-8 Télem ON"
#define TR_BINDING_CH1_8_TELEM_OFF     "Ch1-8 Télem OFF"
#define TR_BINDING_CH9_16_TELEM_ON     "Ch9-16 Télem ON"
#define TR_BINDING_CH9_16_TELEM_OFF    "Ch9-16 Télem OFF"
#define TR_PROTOCOL_INVALID            TR("Sél. invalide", "Protocole invalide")
#define TR_MODULE_STATUS               TR("Etat", "État Module")
#define TR_MODULE_SYNC                 TR("Sync", "Statut Proto Sync.")
#define TR_MULTI_SERVOFREQ             TR("Fréq.servo", "Màj fréq. servos")
#define TR_MULTI_MAX_THROW             TR("Max. Throw", "Activer max. throw")
#define TR_MULTI_RFCHAN                TR("RF Channel", "Sélection canal RF")
#define TR_GPS_COORDS_FORMAT           TR("Coordonnées", "Coordonnées GPS")
#define TR_VARIO                       TR("Vario", "Variomètre")
#define TR_PITCH_AT_ZERO               "Tonalité min"
#define TR_PITCH_AT_MAX                "Tonalité max"
#define TR_REPEAT_AT_ZERO              TR("Répét. zéro", "Répéter zéro")
#define TR_BATT_CALIB                  TR("Calib. batt", "Calib. batterie")
#define TR_VOLTAGE                     TR("Tension","Source tension")
#define TR_MODULE_SENSOR_VOLTAGE       "Tension"
#define TR_MODULE_SENSOR_CURRENT       "Courant"
#define TR_SELECT_MODEL                "Sélection Modèle"
#define TR_SELECT_MODE                 "Sélection mode"
#define TR_CREATE_MODEL                "Créer modèle"
#define TR_FAVORITE_LABEL              "Favoris"
#define TR_MODELS_MOVED                "Modèles non utilisés déplacés vers"
#define TR_NEW_MODEL                   "Nouveau Modèle"
#define TR_LABEL_MODEL                 "Catégorie Modèle"
#define TR_MOVE_UP                     "Déplacer -> haut"
#define TR_MOVE_DOWN                   "Déplacer -> bas"
#define TR_ENTER_LABEL                 "Entrer Catégorie"
#define TR_LABELS                      "Catégories"
#define TR_ACTIVE                      "Actif"
#define TR_NEW                         "Nouveau"
#define TR_NEW_LABEL                   "Nouv. Catégorie"
#define TR_RENAME_LABEL                "Renom. Catégorie"
#define TR_DELETE_LABEL                "Effacer Catégorie"
#define TR_DUPLICATE_MODEL             "Dupliquer Modèle"
#define TR_COPY_MODEL                  "Copier Modèle"
#define TR_MOVE_MODEL                  "Déplacer Modèle"
#define TR_BACKUP_MODEL                "Archiver Modèle"
#define TR_DELETE_MODEL                "Supprimer Modèle"
#define TR_RESTORE_MODEL               "Restaurer Modèle"
#define TR_DELETE_INPUT_LINE           "Delete input line"
#define TR_DELETE_MIX_LINE             "Delete mix line"
#define TR_SDCARD_ERROR                "Erreur carte SD"
#define TR_SDCARD                      "SD Card"
#define TR_NO_FILES_ON_SD              "Pas de fichiers sur SD!"
#define TR_NO_SDCARD                   "Pas de Carte SD"
#define TR_WAITING_FOR_RX              "Attente du RX..."
#define TR_WAITING_FOR_MODULE          TR("Attente module", "Attente du module...")
#define TR_NO_TOOLS                    "Pas d'outils dispo."
#define TR_NORMAL                      "Normal"
#define TR_NOT_INVERTED                "Non inv."
#define TR_NOT_CONNECTED               "!Connecté"
#define TR_CONNECTED                   "Connecté"
#define TR_FLEX_915                    "Flex 915MHz"
#define TR_FLEX_868                    "Flex 868MHz"
#define TR_16CH_WITHOUT_TELEMETRY      TR("16CH sans télém.", "16CH sans télémétrie")
#define TR_16CH_WITH_TELEMETRY         TR("16CH avec télém.", "16CH avec télémétrie")
#define TR_MODULES_RX_VERSION          BUTTON("Versions modules / RX")
#define TR_SHOW_MIXER_MONITORS         "Voir monit. mixeurs"
#define TR_MENU_MODULES_RX_VERSION     "VERSIONS MODULES / RX "
#define TR_MENU_FIRM_OPTIONS           "OPTIONS FIRMWARE"
#define TR_IMU                         "IMU"
#define TR_STICKS_POTS_SLIDERS         "Manches/Pots/Inters"
#define TR_RF_PROTOCOL                 "Protocole RF"
#define TR_MODULE_OPTIONS              "Options Module"
#define TR_RTC_BATT                    "Pile RTC"
#define TR_SPECTRUM_ANALYSER_EXT       TR("Spectre (EXT)", "Analyseur Spectre (EXT)")
#define TR_SPECTRUM_ANALYSER_INT       TR("Spectre (INT)", "Analyseur Spectre (INT)")
#define TR_GHOST_MODULE_CONFIG         "Ghost module config"
#define TR_GPS_MODEL_LOCATOR           "GPS model locator"
#define TR_GPS_URI_STANDARD            "Standard"
#define TR_GPS_URI_APPLE_MAPS          "Apple Maps"
#define TR_REFRESH                     "Refresh"
#define TR_SDCARD_FULL                 "SD carte pleine"
#define TR_SDCARD_FULL_EXT              TR_BW_COL(TR_SDCARD_FULL "\036Journaux et" LCDW_128_LINEBREAK "Impr. écran désactivé", TR_SDCARD_FULL "\nJournaux et Impr. écran désactivé")
#define TR_NEEDS_FILE                  "FICHIER EXIGE"
#define TR_EXT_MULTI_SPEC              "opentx-inv"
#define TR_INT_MULTI_SPEC              "stm-opentx-noinv"
#define TR_INCOMPATIBLE                "Incompatible"
#define TR_WARNING                     "ALERTE"
#define TR_STORAGE_WARNING             "STOCKAGE"
#define TR_THROTTLE_UPPERCASE          "GAZ"
#define TR_ALARMSWARN                  "SON"
#define TR_SWITCHWARN                  TR("INTERS","CONTRÔLES")
#define TR_FAILSAFEWARN                "FAILSAFE"
#define TR_TEST_WARNING                TR("TESTING", "TEST BUILD")
#define TR_TEST_NOTSAFE                "Version de test uniq."
#define TR_WARN_RTC_BATTERY_LOW        "Pile RTC faible"
#define TR_WARN_MULTI_LOWPOWER         "Mode basse puiss."
#define TR_BATTERY                     "BATTERIE"
#define TR_WRONG_PCBREV                "PCB incorrect détecté"
#define TR_EMERGENCY_MODE              "MODE SECOURS"
#define TR_NO_FAILSAFE                 TR3("Failsafe pas déf.", "Failsafe pas déf.", "Failsafe pas défini")
#define TR_KEYSTUCK                    "Touche bloquée"
#define TR_VOLUME                      "Volume"
#define TR_BRIGHTNESS                  "Luminosité"
#define TR_CONTROL                     "Control"
#define TR_SF_OVERRIDDEN               "Overridden by SF/GF"
#define TR_TTL_WARNING                 "Attention: Ne pas excéder 3.3V aux pins TX/RX !"
#define TR_FUNC                        "Fonction"
#define TR_V1                          "V1"
#define TR_V2                          "V2"
#define TR_DURATION                    "Durée"
#define TR_DELAY                       "Délai"
#define TR_NO_SOUNDS_ON_SD             "Aucun son sur SD"
#define TR_NO_MODELS_ON_SD             "Aucun modèle SD"
#define TR_NO_BITMAPS_ON_SD            "Aucun Bitmap SD"
#define TR_NO_SCRIPTS_ON_SD            "Aucun Script SD"
#define TR_SCRIPT_SYNTAX_ERROR          TR("Erreur syntaxe", "Erreur syntaxe script")
#define TR_SCRIPT_PANIC                "Script bloqué"
#define TR_SCRIPT_ERROR                "Erreur inconnue"
#define TR_PLAY_FILE                   "Lire"
#define TR_DELETE_FILE                 "Supprimer"
#define TR_COPY_FILE                   "Copier"
#define TR_RENAME_FILE                 "Renommer"
#define TR_ASSIGN_BITMAP               "Assigner image"
#define TR_EXECUTE_FILE                "Exécuter"
#define TR_REMOVED                     " supprimé"
#define TR_SD_INFO                     "Information"
#define TR_NA                          "N/D"
#define TR_TIME                        "Heure"
#define TR_BAUDRATE                    "Baudrate"
#define TR_CRSF_ARMING_MODE            TR("Mod. Arm.", "Mode d'armement")
#define TR_CRSF_ARMING_MODES           TR_CH"5", TR_SWITCH
#define TR_SAMPLE_MODE                 "Mode"
#define TR_SAMPLE_MODES_1              "Normal"
#define TR_SAMPLE_MODES_2              "OneBit"
#define TR_LOADING                     "Chargement..."
#define TR_DELETE_THEME                "Supprimer Thème?"
#define TR_SAVE_THEME                  "Sauvegarder Thème?"
#define TR_EDIT_COLOR                  "Éditer Couleur"
#define TR_NO_THEME_IMAGE              "Pas d'image de thème"
#define TR_BACKLIGHT_TIMER             "Durée du rétroéclairage"

#define TR_MODEL_QUICK_SELECT        "Sélect. rapide modèle"
#define TR_LABELS_SELECT             "Label select"
#define TR_LABELS_MATCH              "Label matching"
#define TR_FAV_MATCH                 "Favorites matching"
#define TR_LABELS_SELECT_MODE_1      "Select. multiple"
#define TR_LABELS_SELECT_MODE_2      "Select. unique"
#define TR_LABELS_MATCH_MODE_1       "Match all"
#define TR_LABELS_MATCH_MODE_2       "Match any"
#define TR_FAV_MATCH_MODE_1          "Must match"
#define TR_FAV_MATCH_MODE_2          "Optional match"

#define TR_NO_TEMPLATES                "Aucun ex. de modèle trouvé dans ce dossier"
#define TR_SAVE_TEMPLATE               "Sauvegarder comme exemple"
#define TR_BLANK_MODEL                 "Modèle vierge"
#define TR_BLANK_MODEL_INFO            "Création modèle vierge"
#define TR_FILE_EXISTS                 "FICHIER DÉJÀ EXISTANT"
#define TR_ASK_OVERWRITE               "Voulez-vous écraser?"

#define TR_BLUETOOTH                   "Bluetooth"
#define TR_BLUETOOTH_INIT              "Init"
#define TR_BLUETOOTH_DIST_ADDR         "Adr. dist."
#define TR_BLUETOOTH_LOCAL_ADDR        "Adr. locale"
#define TR_BLUETOOTH_PIN_CODE          "Code PIN"
#define TR_BLUETOOTH_NODEVICES         "Aucun périph. trouvé"
#define TR_BLUETOOTH_SCANNING          "Scanning..."
#define TR_BLUETOOTH_MODES_1           "---"
#define TR_BLUETOOTH_MODES_2           "Télémétrie"
#define TR_BLUETOOTH_MODES_3           "Écolage"
#define TR_BLUETOOTH_MODES_4           "Activé"
#define TR_SD_INFO_TITLE               "INFO SD"
#define TR_SD_SECTORS                  "Secteurs:"
#define TR_SD_SIZE                     "Taille:"
#define TR_TYPE                        "Type"
#define TR_GVARS                       "V. GLOBALES"
#define TR_GLOBAL_VAR                  "Variable globale"
#define TR_OWN                         "Perso"
#define TR_DATE                        "Date"
#define TR_MONTHS_1                    "Jan"
#define TR_MONTHS_2                    "Fév"
#define TR_MONTHS_3                    "Mar"
#define TR_MONTHS_4                    "Avr"
#define TR_MONTHS_5                    "Mai"
#define TR_MONTHS_6                    "Jun"
#define TR_MONTHS_7                    "Jul"
#define TR_MONTHS_8                    "Aou"
#define TR_MONTHS_9                    "Sep"
#define TR_MONTHS_10                   "Oct"
#define TR_MONTHS_11                   "Nov"
#define TR_MONTHS_12                   "Dec"
#define TR_ROTARY_ENCODER              "Enc.Rot."
#define TR_ROTARY_ENC_MODE             TR("RotEnc Mode","Mode Encod. Rotatif")
#define TR_CHANNELS_MONITOR            "MONITEUR CANAUX"
#define TR_MIXERS_MONITOR              "MONITEUR MIXAGES "
#define TR_PATH_TOO_LONG               "Chemin trop long"
#define TR_VIEW_TEXT                   "Voir texte"
#define TR_FLASH_BOOTLOADER            "Flasher BootLoader"
#define TR_FLASH_DEVICE                TR("Flash device","Flasher Périph.")
#define TR_FLASH_EXTERNAL_DEVICE       TR("Flash S.Port", "Flasher S.Port ext.")
#define TR_FLASH_RECEIVER_BY_EXTERNAL_MODULE_OTA "Flasher RX par ext. OTA"
#define TR_FLASH_RECEIVER_BY_INTERNAL_MODULE_OTA "Flasher RX par int. OTA"
#define TR_FLASH_FLIGHT_CONTROLLER_BY_EXTERNAL_MODULE_OTA "Flasher via OTA Ext."
#define TR_FLASH_FLIGHT_CONTROLLER_BY_INTERNAL_MODULE_OTA "Flasher via OTA Int"
#define TR_FLASH_BLUETOOTH_MODULE      TR("Flash module BT", "Flasher Module Bluetooth")
#define TR_DEVICE_NO_RESPONSE          TR("Device not responding", "Pas de réponse du Périph.")
#define TR_DEVICE_FILE_ERROR           TR("Device file prob.", "Prob. fichier Périph.")
#define TR_DEVICE_DATA_REFUSED         TR("Device data refused", "Data Périph. refusés")
#define TR_DEVICE_WRONG_REQUEST        TR("Device access problem", "Prob. accès au Périph.")
#define TR_DEVICE_FILE_REJECTED        TR("Device file refused", "Fichier Périph. refusé")
#define TR_DEVICE_FILE_WRONG_SIG       TR("Device file sig.", " Signat. Fich. Périph. Incomp.")
#define TR_CURRENT_VERSION             "Version courante :"
#define TR_FLASH_INTERNAL_MODULE       TR("Flash int. Module", "Flasher module interne")
#define TR_FLASH_INTERNAL_MULTI        TR("Flash Int. Multi", "Flasher Module Interne")
#define TR_FLASH_EXTERNAL_MODULE       TR("Flash ext. module", "Flasher module Externe")
#define TR_FLASH_EXTERNAL_MULTI        TR("Flash Ext. Multi", "Flasher Mod Ext.")
#define TR_FLASH_EXTERNAL_ELRS         TR("Flash Ext. ELRS", "Flasher ELRS Ext. ")
#define TR_FIRMWARE_UPDATE_ERROR       TR("Erreur màj FW","Erreur de mise à jour")
#define TR_FIRMWARE_UPDATE_SUCCESS     "Flash ok"
#define TR_WRITING                     "Écriture..."
#define TR_INTERNALRF                  "HF interne"
#define TR_INTERNAL_MODULE             TR("Module int.","Module interne")
#define TR_EXTERNAL_MODULE             TR("Module ext.","Module externe")
#define TR_EXTERNALRF                  "HF externe"
#define TR_FAILSAFE                    TR("Failsafe", "Type failsafe")
#define TR_FAILSAFESET                 "RÉGLAGES FAILSAFE"
#define TR_REG_ID                      TR("ID Enr.", "ID Enregistr.")
#define TR_OWNER_ID                    "ID Radio"
#define TR_HOLD                        "Maintien"
#define TR_HOLD_UPPERCASE              "MAINTIEN"
#define TR_NONE                        "Aucun"
#define TR_NONE_UPPERCASE              "AUCUN"
#define TR_MENUSENSOR                  "CAPTEUR"
#define TR_POWERMETER_FREQ             "Fréq."
#define TR_MENUTOOLS                   "OUTILS"
#define TR_MIC_RECORDER                "Enregistreur micro"
#define TR_PUSH_TO_RECORD              "Appuyer pour enregistrer"
#define TR_RECORD                      "Enregistrer"
#define TR_STOP                        "Arrêter"
#define TR_REC                         "REC"
#define TR_STARTING_IN                 "Démarrage dans"
#define TR_GET_READY                   "Tenez-vous prêt..."
#define TR_SAVED                       "Enregistré:"
#define TR_SAVE_AS                     "Enregistrer sous"
#define TR_AUTO_TRIM                   "Auto-rogner"
#define TR_TRIM_START                  "Rogner début"
#define TR_TRIM_END                    "Rogner fin"
#define TR_OPEN_ERROR                  "Erreur ouverture"
#define TR_TURN_OFF_RECEIVER           "Éteindre Récepteur."
#define TR_STOPPING                    "Arrêt..."
#define TR_MENU_SPECTRUM_ANALYSER      "ANALYSEUR SPECTRE"
#define TR_SENSOR                      "CAPTEUR"
#define TR_COUNTRY_CODE                 TR("Zone géo.", "Zone géographique")
#define TR_USBMODE                     "Mode USB"
#define TR_USB_CHARGE                  "Charge radio allumée"
#define TR_JACK_MODE                   "Mode Jack"
#define TR_VOICE_LANGUAGE               TR("Langue voix", "Langue annonces vocales")
#define TR_TEXT_LANGUAGE               "Text language"
#define TR_UNITS_SYSTEM                "Unités"
#define TR_UNITS_PPM                   "PPM Units"
#define TR_EDIT                        "Éditer"
#define TR_INSERT_BEFORE               "Insérer avant"
#define TR_INSERT_AFTER                "Insérer après"
#define TR_COPY                        "Copier"
#define TR_MOVE                        "Déplacer"
#define TR_PASTE                       "Coller"
#define TR_PASTE_AFTER                 "Coller Après"
#define TR_PASTE_BEFORE                "Coller Avant"
#define TR_DELETE                      "Supprimer"
#define TR_INSERT                      "Insérer"
#define TR_RESET_SESSION               TR("Réinit. vol", "Réinit. vol")
#define TR_RESET_TIMER1                TR("Réinit. Timer1", "Réinit. Chrono1")
#define TR_RESET_TIMER2                TR("Réinit. Timer2", "Réinit. Chrono2")
#define TR_RESET_TIMER3                TR("Réinit. Timer3", "Réinit. Chrono3")
#define TR_RESET_TELEMETRY             TR("Réinit. Télém.", "Réinit. Télém.")
#define TR_STATISTICS                  "Statistiques"
#define TR_ABOUT_US                    "A propos"
#define TR_USB_JOYSTICK                "Joystick USB (HID)"
#define TR_USB_MASS_STORAGE            "Stockage USB (SD)"
#define TR_USB_SERIAL                  "Port série (VCP)"
#define TR_AND_SWITCH                  "ET suppl."
#define TR_SF                          "FS"
#define TR_GF                          "FG"
#define TR_ANADIAGS_CALIB              "Analog. calibrés"
#define TR_ANADIAGS_FILTRAWDEV         "Analog. bruts filtrés avec déviation"
#define TR_ANADIAGS_UNFILTRAW          "Analog. bruts non filtrés"
#define TR_ANADIAGS_MINMAX             "Min., max. et courses"
#define TR_ANADIAGS_MOVE               "Déplacer les analogiques à leurs extrêmes!"
#define TR_BYTES                       "bytes"
#define TR_MODULE_BIND                 BUTTON(TR("Bnd", "Bind"))
#define TR_MODULE_UNBIND               BUTTON("Délier")
#define TR_PXX2_SELECT_RX              "Sélection RX..."
#define TR_PXX2_DEFAULT                "<défaut>"
#define TR_BT_SELECT_DEVICE            "Sélect. périph."
#define TR_DISCOVER                    BUTTON("Découvrir")
#define TR_BUTTON_INIT                 BUTTON("Init")
#define TR_WAITING                     "Attente..."
#define TR_RECEIVER_DELETE             "Suppr. récept.?"
#define TR_RECEIVER_RESET              "Réinit. récept.?"
#define TR_SHARE                       "Partager"
#define TR_BIND                        "Bind"
#define TR_PAIRING                     "Pairing"
#define TR_BTAUDIO                     "BT Audio"
#define TR_REGISTER                    BUTTON(TR("Enr.", "Enregistr."))
#define TR_MODULE_RANGE                BUTTON(TR("Prt", "Port."))
#define TR_RANGE_TEST                  "Test de portée"
#define TR_RESET_BTN                   BUTTON("RAZ")
#define TR_KEYS_BTN                    BUTTON(TR("Btns","Inters"))
#define TR_ANALOGS_BTN                 BUTTON(TR("Anas", "Analogs"))
#define TR_FS_BTN                      BUTTON(TR("Custom sw", TR_FUNCTION_SWITCHES))
#define TR_SET                         BUTTON("Déf")
#define TR_TRAINER                     "Écolage"
#define TR_CHANS                       "Aléat."
#define TR_ANTENNAPROBLEM              "Antenne radio défect.!"
#define TR_MODELIDUSED                 TR("ID affecté à :", "No de récepteur utilisé par:")
#define TR_MODELIDUNIQUE               "ID est unique"
#define TR_MODULE                      "Module"
#define TR_RX_NAME                     "Nom Rx"
#define TR_TELEMETRY_TYPE              TR("Type tél.", "Type télémétrie")
#define TR_TELEMETRY_SENSORS           "Capteurs"
#define TR_VALUE                       "Valeur"
#define TR_PERIOD                      "Période"
#define TR_INTERVAL                    "Intervalle"
#define TR_REPEAT                      "Répéter"
#define TR_ENABLE                      "Activer"
#define TR_DISABLE                     "Désactiver"
#define TR_TOPLCDTIMER                 "Chrono LCD haut"
#define TR_UNIT                        "Unité"
#define TR_TELEMETRY_NEWSENSOR         TR("Nouveau capteur...", "Ajouter nouveau")
#define TR_CHANNELRANGE                TR("Canaux", "Plage de canaux")
#define TR_AFHDS3_ONE_TO_ONE_TELEMETRY TR("Unicast/Tel.", "Unicast/Telemetrie")
#define TR_AFHDS3_ONE_TO_MANY          "Multicast"
#define TR_AFHDS3_ACTUAL_POWER         TR("Act. pow", "Puissance actuelle")
#define TR_IBUS2_SENSORS_MODE_ONLY     "Only in the iBUS2 mode can the sensors be set."
#define TR_REGION                      "Région"
#define TR_ANTENNACONFIRM1             "Vraiment changer ?"
#define TR_ANTENNA_MODES_1             "Interne"
#define TR_ANTENNA_MODES_2             "Demander"
#define TR_ANTENNA_MODES_3             "Par modèle"
#define TR_ANTENNA_MODES_4             "Interne + Externe"
#define TR_ANTENNA_MODES_5             "Externe"
#define TR_USE_INTERNAL_ANTENNA        TR("Util antenne int", "Utiliser antenne interne")
#define TR_USE_EXTERNAL_ANTENNA        TR("Util antenne ext", "Utiliser antenne externe")
#define TR_ANTENNACONFIRM2             TR("Vérif antenne", "Installer l'antenne d'abord!")
#define TR_MODULE_PROTOCOL_FLEX_WARN_LINE1        "Nécessite FLEX"
#define TR_MODULE_PROTOCOL_FCC_WARN_LINE1         "Nécessite FCC"
#define TR_MODULE_PROTOCOL_EU_WARN_LINE1          "Nécessite EU"
#define TR_MODULE_PROTOCOL_WARN_LINE2             "R9M non certifié"
#define TR_LOWALARM                    "Alarme basse"
#define TR_CRITICALALARM               "Alarme critique"
#define TR_DISABLE_ALARM               TR("Désact. alarme", "Désact. alarme télém.")
#define TR_POPUP                       "Popup"
#define TR_MIN                         "Min"
#define TR_MAX                         "Max"
#define TR_CURVE_PRESET                "Courbe standard..."
#define TR_PRESET                      "Pente"
#define TR_MIRROR                      "Miroir"
#define TR_CLEAR                       "Effacer"
#define TR_CLEAR_BTN                   BUTTON("Effacer")
#define TR_RESET                       "Réinit."
#define TR_RESET_SUBMENU               "Réinit..."
#define TR_COUNT                       "Nb points"
#define TR_PT                          "pt"
#define TR_PTS                         "pts"
#define TR_SMOOTH                      "Lissage"
#define TR_COPY_STICKS_TO_OFS          TR("Cpy stick->subtrim", "Copier Manche-> subtrim")
#define TR_COPY_MIN_MAX_TO_OUTPUTS     TR("Cpy min/max to all",  "Copier min/max/centre-> toutes sorties")
#define TR_COPY_TRIMS_TO_OFS           TR("Cpy trim->subtrim", "Trim vers subtrim")
#define TR_INCDEC                      "Inc/décrémenter"
#define TR_GLOBALVAR                   "Var. globale"
#define TR_MIXSOURCE                   "Source (%)"
#define TR_MIXSOURCERAW                "Source (valeur)"
#define TR_CONSTANT                    "Constante"
#define TR_PREFLIGHT_POTSLIDER_CHECK_1 "Off"
#define TR_PREFLIGHT_POTSLIDER_CHECK_2 "On"
#define TR_PREFLIGHT_POTSLIDER_CHECK_3 "Auto"
#define TR_PREFLIGHT                   "Vérifs avant vol"
#define TR_CHECKLIST                   TR("checklist", "Afficher checklist")
#define TR_CHECKLIST_INTERACTIVE       TR3("C-Interact", "Interact. checklist", "Interactive checklist")
#define TR_AUX_SERIAL_MODE             "Port série"
#define TR_AUX_SERIAL_PORT_POWER       "Port power"
#define TR_SCRIPT                      "Script"
#define TR_INPUTS                      "Entrées"
#define TR_OUTPUTS                     "Sorties"
#define TR_TOO_MANY_LUA_SCRIPTS         "Trop de scripts lua!"
#define TR_SPORT_UPDATE_POWER_MODE     "SP Power"
#define TR_SPORT_UPDATE_POWER_MODES_1  "AUTO"
#define TR_SPORT_UPDATE_POWER_MODES_2  "ON"
#define TR_NO_TELEMETRY_SCREENS        "Pas d’Écrans de Télém."
#define TR_TOUCH_PANEL                 "Écran Tactile:"
#define TR_FILE_SIZE                   "Taille fichier"
#define TR_FILE_OPEN                   "Ouvrir quand même?"

// Horus and Taranis column headers
#define TR_PHASES_HEADERS_NAME         "Nom"
#define TR_PHASES_HEADERS_SW           "Inter"
#define TR_PHASES_HEADERS_RUD_TRIM     "Trim Dir."
#define TR_PHASES_HEADERS_ELE_TRIM     "Trim Prf."
#define TR_PHASES_HEADERS_THT_TRIM     "Trim Gaz"
#define TR_PHASES_HEADERS_AIL_TRIM     "Trim Ail."
#define TR_PHASES_HEADERS_CH5_TRIM     "Trim 5"
#define TR_PHASES_HEADERS_CH6_TRIM     "Trim 6"
#define TR_PHASES_HEADERS_FAD_IN       "Fondu ON"
#define TR_PHASES_HEADERS_FAD_OUT      "Fondu OFF"

#define TR_LIMITS_HEADERS_NAME         "Nom"
#define TR_LIMITS_HEADERS_SUBTRIM      "Subtrim"
#define TR_LIMITS_HEADERS_MIN          "Min"
#define TR_LIMITS_HEADERS_MAX          "Max"
#define TR_LIMITS_HEADERS_DIRECTION    "Direction"
#define TR_LIMITS_HEADERS_CURVE        "Courbe"
#define TR_LIMITS_HEADERS_PPMCENTER    "Neutre PPM"
#define TR_LIMITS_HEADERS_SUBTRIMMODE  "Mode subtrim"
#define TR_INVERTED                    "Inversé"

// Horus layouts and widgets
#define TR_FIRST_CHANNEL             "Premier Canal"
#define TR_LAST_CHANNEL              "Last channel"
#define TR_FILL_BACKGROUND           "Remplir arrière-plan?"
#define TR_BG_COLOR                  "BG Color"
#define TR_SLIDERS                   "Curseurs"
#define TR_FLIGHT_MODE               "Mode de vol"
#define TR_TIMER_SOURCE              "Source Chrono"
#define TR_SIZE                      "Taille"
#define TR_SHADOW                    "Ombre"
#define TR_ALIGNMENT                 "Alignement"
#define TR_ALIGN_LABEL               "Aligner Catégorie"
#define TR_ALIGN_VALUE               "Aligner Valeur"
#define TR_ALIGN_OPTS_1              "Gauche"
#define TR_ALIGN_OPTS_2              "Centre"
#define TR_ALIGN_OPTS_3              "Droite"
#define TR_TEXT                      "Texte"
#define TR_COLOR                     "Couleur"
#define TR_PANEL1_BACKGROUND         "Arrière-plan Écran1"
#define TR_PANEL2_BACKGROUND         "Arrière-plan Écran2"
#define TR_PANEL_BACKGROUND          "Background"
#define TR_PANEL_COLOR               "  Color"
#define TR_WIDGET_GAUGE              "Jauge"
#define TR_WIDGET_MODELBMP           "Modèle"
#define TR_WIDGET_OUTPUTS            "Sorties"
#define TR_WIDGET_TEXT               "Texte"
#define TR_WIDGET_TIMER              "Chrono"
#define TR_WIDGET_VALUE              "Valeur"

// About screen
#define TR_ABOUTUS                     TR(" A PROPOS ", "A PROPOS")

#define TR_CHR_INPUT                   "E"   // Values between A-I will work

#define TR_BEEP_VOLUME                 "Volume bips"
#define TR_WAV_VOLUME                  "Volume audio"
#define TR_BG_VOLUME                   TR("Volume musique", "Volume musique de fond")

#define TR_TOP_BAR                     "Barre titre"
#define TR_FLASH_ERASE                 "Effacer Flash..."
#define TR_FLASH_WRITE                 "Écrire Flash..."
#define TR_OTA_UPDATE                  "MàJ via OTA ..."
#define TR_MODULE_RESET                "RAZ Module..."
#define TR_UNSUPPORTED_RX              "RX non supporté"
#define TR_DEVICE_RESET                "RAZ Périphérique..."
#define TR_ALTITUDE                    "Altitude"
#define TR_SCALE                       "Échelle"
#define TR_VIEW_CHANNELS               "Voir voies"
#define TR_VIEW_NOTES                  "Voir notes"
#define TR_ID                          "ID"
#define TR_PRECISION                   "Précision"
#define TR_RATIO                       "Ratio"
#define TR_FORMULA                     "Formule"
#define TR_CELLINDEX                   "Index élém."
#define TR_LOGS                        "Logs"
#define TR_OPTIONS                     "Options"
#define TR_FIRMWARE_OPTIONS            BUTTON("Options Firmware")

#define TR_ALTSENSOR                   "Capteur Alt."
#define TR_CELLSENSOR                  "Capteur Elém."
#define TR_GPSSENSOR                   "Capteur GPS"
#define TR_GYRO                        "Gyro"
#define TR_CURRENTSENSOR               "Capteur"
#define TR_AUTOOFFSET                  "Offset auto"
#define TR_ONLYPOSITIVE                "Positif"
#define TR_FILTER                      "Filtre"
#define TR_TELEMETRYFULL               "Plus de capteurs libres!"
#define TR_IGNORE_INSTANCE             TR("Ign. inst", "Ignorer instance")
#define TR_SHOW_INSTANCE_ID            "Voir instance ID"
#define TR_DISCOVER_SENSORS            "Découvrir capteurs"
#define TR_STOP_DISCOVER_SENSORS       "Terminer découverte"
#define TR_DELETE_ALL_SENSORS          TR("Suppr. tous capteurs", "Suppr. tous capteurs")
#define TR_CONFIRMDELETE               TR("Tout effacer?", "Vraiment tout " LCDW_128_LINEBREAK "effacer ?")
#define TR_SELECT_WIDGET               "Sélection widget"
#define TR_WIDGET_FULLSCREEN           "Plein Écran"
#define TR_REMOVE_WIDGET               "Supprimer widget"
#define TR_WIDGET_SETTINGS             "Réglages widget"
#define TR_REMOVE_SCREEN               "Supprimer écran"
#define TR_SETUP_WIDGETS               "Configurer widgets"
#define TR_THEME                       "Thème"
#define TR_LAYOUT                      "Disposition"
#define TR_TEXT_COLOR                  "Couleur Texte"

#define TR_MENU_INPUTS                  CHAR_INPUT "Entrées"
#define TR_MENU_LUA                     CHAR_LUA "Scripts Lua"
#define TR_MENU_STICKS                   CHAR_STICK "Manches"
#define TR_MENU_POTS                    CHAR_POT "Pots"
#define TR_MENU_MIN                     CHAR_FUNCTION "MIN"
#define TR_MENU_MAX                     CHAR_FUNCTION "MAX"
#define TR_MENU_HELI                    CHAR_CYC "Cyclique"
#define TR_MENU_TRIMS                    CHAR_TRIM "Trims"
#define TR_MENU_SWITCHES                CHAR_SWITCH "Inters"
#define TR_MENU_LOGICAL_SWITCHES        CHAR_SWITCH "Inters logiques"
#define TR_MENU_TRAINER                 CHAR_TRAINER "Écolage"
#define TR_MENU_CHANNELS                CHAR_CHANNEL "Canaux"
#define TR_MENU_GVARS                   CHAR_SLIDER "Var. Glob."
#define TR_MENU_TELEMETRY               CHAR_TELEMETRY "Télémétrie"
#define TR_MENU_DISPLAY                "AFFICHAGE"
#define TR_MENU_OTHER                  "Autres"
#define TR_MENU_INVERT                 "Inverser"
#define TR_AUDIO_MUTE                  TR("Audio muet","Muet si pas de son")
#define TR_PWM_OUTPUT                  "PWM output"
#define TR_JITTER_FILTER               "Filtre ADC"
#define TR_DEAD_ZONE                   "Zone Neutre"
#define TR_RTC_CHECK                   TR("Vérif. RTC", "Vérif. pile RTC")
#define TR_AUTH_FAILURE                "Échec authentification"
#define TR_RACING_MODE                 "Mode Racing"

// The following content is Untranslated)

#define TR_USE_THEME_COLOR              "Utiliser couleur du thème"

#define TR_ADD_ALL_TRIMS_TO_SUBTRIMS    "Ajouter tous trims aux sub-trims"
#define TR_DUPLICATE                    "Dupliquer"
#define TR_ACTIVATE                     "Activer"
#define TR_COLOR_PICKER                 "Pipette à couleurs"
#define TR_FIXED                        "Fixed"
#define TR_EDIT_THEME_DETAILS           "Éditer Détails Thème"
#define TR_THEME_COLOR_PRIMARY1         "PRIMAIRE 1"
#define TR_THEME_COLOR_PRIMARY2         "PRIMAIRE 2"
#define TR_THEME_COLOR_PRIMARY3         "PRIMAIRE 3"
#define TR_THEME_COLOR_SECONDARY1       "SECONDAIRE 1"
#define TR_THEME_COLOR_SECONDARY2       "SECONDAIRE 2"
#define TR_THEME_COLOR_SECONDARY3       "SECONDAIRE 3"
#define TR_THEME_COLOR_FOCUS            "FOCUS"
#define TR_THEME_COLOR_EDIT             "ÉDITER"
#define TR_THEME_COLOR_ACTIVE           "ACTIF"
#define TR_THEME_COLOR_WARNING          "ATTENTION"
#define TR_THEME_COLOR_DISABLED         "DESACTIVE"
#define TR_THEME_COLOR_QM_BG           "Quick Menu BG"
#define TR_THEME_COLOR_QM_FG           "Quick Menu FG"
#define TR_THEME_COLOR_CUSTOM           "PERSO"
#define TR_THEME_CHECKBOX               "Case à cocher"
#define TR_THEME_ACTIVE                 "Actif"
#define TR_THEME_REGULAR                "Par défaut"
#define TR_THEME_WARNING                "Attention"
#define TR_THEME_DISABLED               "Désactivé"
#define TR_THEME_EDIT                   "Editer"
#define TR_THEME_FOCUS                  "Focus"
#define TR_AUTHOR                       "Auteur"
#define TR_DESCRIPTION                  "Description"
#define TR_SAVE                         "Sauvegarder"
#define TR_CANCEL                       "Annuler"
#define TR_EDIT_THEME                   "ÉDITER THÈME"
#define TR_DETAILS                      "Détails"

// Voice in native language
#define TR_VOICE_ENGLISH                "English"
#define TR_VOICE_CHINESE                "Chinese"
#define TR_VOICE_CZECH                  "Czech"
#define TR_VOICE_DANISH                 "Danish"
#define TR_VOICE_DEUTSCH                "Deutsch"
#define TR_VOICE_DUTCH                  "Dutch"
#define TR_VOICE_ESPANOL                "Espanol"
#define TR_VOICE_FINNISH                "Finnish"
#define TR_VOICE_FRANCAIS               "Francais"
#define TR_VOICE_HUNGARIAN              "Hungarian"
#define TR_VOICE_ITALIANO               "Italiano"
#define TR_VOICE_POLISH                 "Polish"
#define TR_VOICE_PORTUGUES              "Portugues"
#define TR_VOICE_RUSSIAN                "Russian"
#define TR_VOICE_SLOVAK                 "Slovak"
#define TR_VOICE_SWEDISH                "Swedish"
#define TR_VOICE_TAIWANESE              "Taiwanese"
#define TR_VOICE_JAPANESE               "Japanese"
#define TR_VOICE_ARABIC                 "Arabe"
#define TR_VOICE_HEBREW                 "Hébreu"
#define TR_VOICE_UKRAINIAN              "Ukrainian"
#define TR_VOICE_KOREAN                 "coréen"

#define TR_USBJOYSTICK_LABEL           "Joystick USB"
#define TR_USBJOYSTICK_EXTMODE         "Mode"
#define TR_VUSBJOYSTICK_EXTMODE_1      "Classique"
#define TR_VUSBJOYSTICK_EXTMODE_2      "Avancé"
#define TR_USBJOYSTICK_SETTINGS        BUTTON("Paramètre voies")
#define TR_USBJOYSTICK_IF_MODE         TR("If. mode","Mode interface")
#define TR_VUSBJOYSTICK_IF_MODE_1      "Joystick"
#define TR_VUSBJOYSTICK_IF_MODE_2      "Gamepad"
#define TR_VUSBJOYSTICK_IF_MODE_3      "MultiAxes"
#define TR_USBJOYSTICK_CH_MODE         "Mode"
#define TR_VUSBJOYSTICK_CH_MODE_1      "Aucun"
#define TR_VUSBJOYSTICK_CH_MODE_2      "Btn"
#define TR_VUSBJOYSTICK_CH_MODE_3      "Axes"
#define TR_VUSBJOYSTICK_CH_MODE_4      "Sim"
#define TR_VUSBJOYSTICK_CH_MODE_S_1    "-"
#define TR_VUSBJOYSTICK_CH_MODE_S_2    "B"
#define TR_VUSBJOYSTICK_CH_MODE_S_3    "A"
#define TR_VUSBJOYSTICK_CH_MODE_S_4    "S"
#define TR_USBJOYSTICK_CH_BTNMODE      "Mode Bouton"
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
#define TR_VUSBJOYSTICK_CH_SWPOS_1     "Pousser"
#define TR_VUSBJOYSTICK_CH_SWPOS_2     "2POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_3     "3POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_4     "4POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_5     "5POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_6     "6POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_7     "7POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_8     "8POS"
#define TR_USBJOYSTICK_CH_AXIS         "Axes"
#define TR_VUSBJOYSTICK_CH_AXIS_1      "X"
#define TR_VUSBJOYSTICK_CH_AXIS_2      "Y"
#define TR_VUSBJOYSTICK_CH_AXIS_3      "Z"
#define TR_VUSBJOYSTICK_CH_AXIS_4      "rotX"
#define TR_VUSBJOYSTICK_CH_AXIS_5      "rotY"
#define TR_VUSBJOYSTICK_CH_AXIS_6      "rotZ"
#define TR_VUSBJOYSTICK_CH_AXIS_7      "Curseur"
#define TR_VUSBJOYSTICK_CH_AXIS_8      "Cadran"
#define TR_VUSBJOYSTICK_CH_AXIS_9      "Volant"
#define TR_USBJOYSTICK_CH_SIM          "Voies Simu"
#define TR_VUSBJOYSTICK_CH_SIM_1       "Ail"
#define TR_VUSBJOYSTICK_CH_SIM_2       "Prof"
#define TR_VUSBJOYSTICK_CH_SIM_3       "Dir"
#define TR_VUSBJOYSTICK_CH_SIM_4       "Gaz"
#define TR_VUSBJOYSTICK_CH_SIM_5       "Acc"
#define TR_VUSBJOYSTICK_CH_SIM_6       "Frein"
#define TR_VUSBJOYSTICK_CH_SIM_7       "Gouv"
#define TR_VUSBJOYSTICK_CH_SIM_8       "Dpad"
#define TR_USBJOYSTICK_CH_INVERSION    "Inversion"
#define TR_USBJOYSTICK_CH_BTNNUM       "Bouton num."
#define TR_USBJOYSTICK_BTN_COLLISION   "!Bouton anti collision!"
#define TR_USBJOYSTICK_AXIS_COLLISION  "!Collision des Axes!"
#define TR_USBJOYSTICK_CIRC_COUTOUT    TR("Déc. Circ.", "Découpe circulaire")
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_1 "Aucun"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_2 "X-Y, Z-rX"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_3 "X-Y, rX-rY"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_4 "X-Y, Z-rZ"
#define TR_USBJOYSTICK_APPLY_CHANGES   BUTTON("Appliquer changement")

#define TR_DIGITAL_SERVO          "Servo 333HZ"
#define TR_ANALOG_SERVO           "Servo 50HZ"
#define TR_SIGNAL_OUTPUT          "Sortie Signal"
#define TR_SERIAL_BUS             "Serial bus"
#define TR_SYNC                   "Sync"

#define TR_ENABLED_FEATURES       TR("Fonctions activées", "Fonctionnalités activées")
#define TR_RADIO_MENU_TABS        "Onglets Menu Radio"
#define TR_MODEL_MENU_TABS        "Onglets Menu Modèles"

#define TR_SELECT_MENU_ALL        "Tout"
#define TR_SELECT_MENU_CLR        "Effacer"
#define TR_SELECT_MENU_INV        "Inverser"

#define TR_SORT_ORDERS_1          "Nom A-Z"
#define TR_SORT_ORDERS_2          "Nom Z-A"
#define TR_SORT_ORDERS_3          "Dernier utilisé"
#define TR_SORT_ORDERS_4          "Couramment utilisé"
#define TR_SORT_MODELS_BY         "Trier modèles par"
#define TR_CREATE_NEW             "Créer"

#define TR_MIX_SLOW_PREC          TR("Slow prec", "Slow up/dn prec")
#define TR_MIX_DELAY_PREC         TR("Delay prec", "Delay up/dn prec")

#define TR_THEME_EXISTS           "Un thème avec le même nom existe déjà."

#define TR_DATE_TIME_WIDGET       "Date & Heure"
#define TR_RADIO_INFO_WIDGET      "Info Radio"
#define TR_LOW_BATT_COLOR         "Batterie faible"
#define TR_MID_BATT_COLOR         "Batterie moyenne"
#define TR_HIGH_BATT_COLOR        "Batterie chargée"

#define TR_WIDGET_SIZE            "Taille Widget"

#define TR_DEL_DIR_NOT_EMPTY      "Répertoire doit être vide avant suppression"

#define TR_KEY_SHORTCUTS          "Raccourcis Touches"
#define TR_CURRENT_SCREEN         "Écran actuel"
#define TR_SHORT_PRESS            "Appui court"
#define TR_LONG_PRESS             "Appui long"
#define TR_OPEN_QUICK_MENU        "Ouvert. Menu Rapide"
#define TR_QUICK_MENU_FAVORITES   "Menu Favoris Rapide"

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
