/*
 * Thai (TH) translation.
 *
 * Common EdgeTX/RC terms (Inputs, Mixes, Trims, Telemetry, etc.) stay in
 * English where Thai pilots use them. LVGL has no Thai shaping; the fonts'
 * marks are placed by thaiMarks() (gui/colorlcd/thai_text.h).
 *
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

/*
 * Formatting octal codes available in TR_ strings:
 *  \037\x           -sets LCD x-coord (x value in octal)
 *  \036             -newline
 *  \035             -horizontal tab (ARM only)
 *  \001 to \034     -extended spacing (value * FW/2)
 *  \0               -ends current string
 */

// Main menu
#define TR_QM_MANAGE_MODELS             "จัดการ\nโมเดล"
#define TR_QM_MODEL_SETUP               "ตั้งค่า\nโมเดล"
#define TR_QM_RADIO_SETUP               "ตั้งค่า\nวิทยุ"
#define TR_QM_UI_SETUP                  "ตั้งค่า\nหน้าจอ"
#define TR_QM_TOOLS                     "เครื่องมือ"
#define TR_QM_MODEL_SETTINGS            "การตั้งค่า\nโมเดล"
#define TR_QM_RADIO_SETTINGS            "การตั้งค่า\nวิทยุ"
#define TR_QM_FLIGHT_MODES              TR_SFC_AIR("โหมด\nการขับ", "โหมด\nการบิน")
#define TR_QM_INPUTS                    "อินพุต"
#define TR_QM_MIXES                     "มิกซ์"
#define TR_QM_OUTPUTS                   "เอาต์พุต"
#define TR_QM_CURVES                    "เส้นโค้ง"
#define TR_QM_GLOBAL_VARS               "ตัวแปร\nส่วนกลาง"
#define TR_QM_LOGICAL_SW                "สวิตช์\nลอจิก"
#define TR_QM_SPEC_FUNC                 "ฟังก์ชัน\nพิเศษ"
#define TR_QM_CUSTOM_LUA                "สคริปต์\nมิกซ์"
#define TR_QM_TELEM                     "เทเลเมทรี"
#define TR_QM_GLOB_FUNC                 "ฟังก์ชัน\nส่วนกลาง"
#define TR_QM_TRAINER                   "เทรนเนอร์"
#define TR_QM_HARDWARE                  "ฮาร์ดแวร์"
#define TR_QM_ABOUT                     "เกี่ยวกับ\nEdgeTX"
#define TR_QM_THEMES                    "ธีม"
#define TR_QM_TOP_BAR                   "แถบบน"
#define TR_QM_SCREEN_1                  "หน้าจอ 1"
#define TR_QM_SCREEN_2                  "หน้าจอ 2"
#define TR_QM_SCREEN_3                  "หน้าจอ 3"
#define TR_QM_SCREEN_4                  "หน้าจอ 4"
#define TR_QM_SCREEN_5                  "หน้าจอ 5"
#define TR_QM_SCREEN_6                  "หน้าจอ 6"
#define TR_QM_SCREEN_7                  "หน้าจอ 7"
#define TR_QM_SCREEN_8                  "หน้าจอ 8"
#define TR_QM_SCREEN_9                  "หน้าจอ 9"
#define TR_QM_SCREEN_10                 "หน้าจอ 10"
#define TR_QM_ADD_SCREEN                "เพิ่ม\nหน้าจอ"
#define TR_QM_APPS                      "แอป"
#define TR_QM_STORAGE                   "หน่วยความจำ"
#define TR_QM_RESET                     TR_SFC_AIR("รีเซ็ต\nการขับ", "รีเซ็ต\nการบิน")
#define TR_QM_CHAN_MON                  "มอนิเตอร์\nช่อง"
#define TR_QM_LS_MON                    "มอนิเตอร์\nLS"
#define TR_QM_STATS                     "สถิติ"
#define TR_QM_DEBUG                     "ดีบัก"
#define TR_MAIN_MODEL_SETTINGS          "การตั้งค่าโมเดล"
#define TR_MAIN_RADIO_SETTINGS          "การตั้งค่าวิทยุ"
#define TR_MAIN_MENU_MANAGE_MODELS      "จัดการโมเดล"
#define TR_MAIN_MENU_MODEL_NOTES        "บันทึกโมเดล"
#define TR_MAIN_MENU_CHANNEL_MONITOR    "มอนิเตอร์ช่อง"
#define TR_MONITOR_SWITCHES             "มอนิเตอร์ สวิตช์ลอจิก"
#define TR_MAIN_MENU_MODEL_SETTINGS     "ตั้งค่าโมเดล"
#define TR_MAIN_MENU_RADIO_SETTINGS     "ตั้งค่าวิทยุ"
#define TR_MAIN_MENU_SCREEN_SETTINGS    "ตั้งค่าหน้าจอ"
#define TR_MAIN_MENU_STATISTICS         "สถิติ"
#define TR_MAIN_MENU_ABOUT_EDGETX       "เกี่ยวกับ EdgeTX"
#define TR_MAIN_VIEW_X                  "หน้าจอ "
#define TR_MAIN_MENU_THEMES             "ธีม"
#define TR_MAIN_MENU_APPS               "แอป"
#define TR_MENUHELISETUP                TR_BW_COL("HELI SETUP", "ตั้งค่าเฮลิ")
#define TR_MENUFLIGHTMODES              TR_SFC_AIR(TR_BW_COL("DRIVE MODES", "โหมดการขับ"), TR_BW_COL("FLIGHT MODES", "โหมดการบิน"))
#define TR_MENUFLIGHTMODE               TR_SFC_AIR("โหมดการขับ", "โหมดการบิน")
#define TR_MENUINPUTS                   TR_BW_COL("INPUTS", "อินพุต")
#define TR_MENULIMITS                   TR_BW_COL("OUTPUTS", "เอาต์พุต")
#define TR_MENUCURVES                   TR_BW_COL("CURVES", "เส้นโค้ง")
#define TR_MIXES                        TR_BW_COL("MIXES", "มิกซ์")
#define TR_MENU_GLOBAL_VARS             "ตัวแปรส่วนกลาง"
#define TR_MENULOGICALSWITCHES          TR_BW_COL("LOGICAL SWITCHES", "สวิตช์ลอจิก")
#define TR_MENUCUSTOMFUNC               TR_BW_COL("SPECIAL FUNCTIONS", "ฟังก์ชันพิเศษ")
#define TR_MENUCUSTOMSCRIPTS            TR_BW_COL("MIXER SCRIPTS", "สคริปต์มิกซ์")
#define TR_MENUTELEMETRY                TR_BW_COL("TELEMETRY", "เทเลเมทรี")
#define TR_MENUSPECIALFUNCS             TR_BW_COL("GLOBAL FUNCTIONS", "ฟังก์ชันส่วนกลาง")
#define TR_MENUTRAINER                  TR_BW_COL("TRAINER", "เทรนเนอร์")
#define TR_HARDWARE                     TR_BW_COL("HARDWARE", "ฮาร์ดแวร์")
#define TR_USER_INTERFACE               "แถบบน"
#define TR_SD_CARD                      TR_BW_COL("SD CARD", "หน่วยความจำ")
#define TR_DEBUG                        "ดีบัก"
#define TR_MENU_RADIO_SWITCHES          TR_BW_COL("SWITCHES", "ทดสอบสวิตช์")
#define TR_MENUCALIBRATION              TR_BW_COL("CALIBRATION", "การปรับเทียบ")
#define TR_FUNCTION_SWITCHES            "สวิตช์ ปรับแต่งได้"
// End Main menu

#define TR_MINUTE_SINGULAR            "นาที"
#define TR_MINUTE_PLURAL1             "นาที"
#define TR_MINUTE_PLURAL2             "นาที"

#define TR_OFFON_1                     "ปิด"
#define TR_OFFON_2                     "เปิด"
#define TR_MMMINV_1                    "---"
#define TR_MMMINV_2                    "กลับ"
#define TR_VBEEPMODE_1                 "เงียบ"
#define TR_VBEEPMODE_2                 "เตือน"
#define TR_VBEEPMODE_3                 "ไม่มีปุ่ม"
#define TR_VBEEPMODE_4                 "ทั้งหมด"
#define TR_VBLMODE_1                   "ปิด"
#define TR_VBLMODE_2                   "ปุ่ม"
#define TR_VBLMODE_3                   TR("Ctrl","คอนโทรล")
#define TR_VBLMODE_4                   "ทั้งคู่"
#define TR_VBLMODE_5                   "เปิด"
#define TR_TRNMODE_1                   "ปิด"
#define TR_TRNMODE_2                   TR("+=","เพิ่ม")
#define TR_TRNMODE_3                   TR(":=","แทนที่")
#define TR_TRNCHN_1                    "CH1"
#define TR_TRNCHN_2                    "CH2"
#define TR_TRNCHN_3                    "CH3"
#define TR_TRNCHN_4                    "CH4"

#define TR_AUX_SERIAL_MODES_1          "ปิด"
#define TR_AUX_SERIAL_MODES_2          "สะท้อน เทเลเมทรี"
#define TR_AUX_SERIAL_MODES_3          "เทเลเมทรี เข้า"
#define TR_AUX_SERIAL_MODES_4          TR("SBUS Trn Inv.",TR("SBUS Trn Inv.","SBUS เทรนเนอร์ Inv."))
#define TR_AUX_SERIAL_MODES_5          "SBUS เทรนเนอร์"
#define TR_AUX_SERIAL_MODES_6          "LUA"
#define TR_AUX_SERIAL_MODES_7          "CLI"
#define TR_AUX_SERIAL_MODES_8          "GPS"
#define TR_AUX_SERIAL_MODES_9          "ดีบัก"
#define TR_AUX_SERIAL_MODES_10         "SpaceMouse"
#define TR_AUX_SERIAL_MODES_11         "โมดูลภายนอก"
#define TR_GLOBAL                      "ส่วนกลาง"
#define TR_SWTYPES_1                   "ไม่มี"
#define TR_SWTYPES_2                   "กดติด"
#define TR_SWTYPES_3                   "2POS"
#define TR_SWTYPES_4                   "3POS"
#define TR_SWTYPES_5                   TR_GLOBAL
#define TR_POTTYPES_1                  "ไม่มี"
#define TR_POTTYPES_2                  "ปุ่มหมุน"
#define TR_POTTYPES_3                  TR("Pot w. det","ปุ่มหมุน มีบาก")
#define TR_POTTYPES_4                  "สไลเดอร์"
#define TR_POTTYPES_5                  TR("Multipos","สวิตช์ หลายตำแหน่ง")
#define TR_POTTYPES_6                  "แกน X"
#define TR_POTTYPES_7                  "แกน Y"
#define TR_POTTYPES_8                  "สวิตช์"
#define TR_VPERSISTENT_1               "ปิด"
#define TR_VPERSISTENT_2               "การบิน"
#define TR_VPERSISTENT_3               "รีเซ็ตเอง"
#define TR_COUNTRY_CODES_1             TR("US","อเมริกา")
#define TR_COUNTRY_CODES_2             TR("JP","ญี่ปุ่น")
#define TR_COUNTRY_CODES_3             TR("EU","ยุโรป")
#define TR_USBMODES_1                  "ถาม"
#define TR_USBMODES_2                  TR("Joyst","จอยสติ๊ก")
#define TR_USBMODES_3                  TR("SDCard","หน่วยความจำ")
#define TR_USBMODES_4                  "ซีเรียล"
#define TR_MODEL_USBMODES_1            TR_GLOBAL
#define TR_MODEL_USBMODES_2            TR_USBMODES_1
#define TR_MODEL_USBMODES_3            TR_USBMODES_2
#define TR_MODEL_USBMODES_4            TR_USBMODES_3
#define TR_MODEL_USBMODES_5            TR_USBMODES_4
#define TR_JACK_MODES_1                "ถาม"
#define TR_JACK_MODES_2                "เสียง"
#define TR_JACK_MODES_3                "เทรนเนอร์"

#define TR_SBUS_INVERSION_VALUES_1     "ปกติ"
#define TR_SBUS_INVERSION_VALUES_2     "ไม่กลับ"
#define TR_MULTI_CUSTOM                "กำหนดเอง"
#define TR_VTRIMINC_1                  TR("Expo","Expo")
#define TR_VTRIMINC_2                  TR("ExFine","ละเอียดมาก")
#define TR_VTRIMINC_3                  "ละเอียด"
#define TR_VTRIMINC_4                  "ปานกลาง"
#define TR_VTRIMINC_5                  "หยาบ"
#define TR_VDISPLAYTRIMS_1             "ไม่"
#define TR_VDISPLAYTRIMS_2             "เมื่อเปลี่ยน"
#define TR_VDISPLAYTRIMS_3             "ใช่"
#define TR_VBEEPCOUNTDOWN_1            "เงียบ"
#define TR_VBEEPCOUNTDOWN_2            "บี๊บ"
#define TR_VBEEPCOUNTDOWN_3            "เสียงพูด"
#define TR_VBEEPCOUNTDOWN_4            "สั่น"
#define TR_VBEEPCOUNTDOWN_5            TR("B & H","บี๊บ & สั่น")
#define TR_VBEEPCOUNTDOWN_6            TR("V & H","เสียงพูด & สั่น")
#define TR_COUNTDOWNVALUES_1           "5s"
#define TR_COUNTDOWNVALUES_2           "10s"
#define TR_COUNTDOWNVALUES_3           "20s"
#define TR_COUNTDOWNVALUES_4           "30s"
#define TR_VVARIOCENTER_1              "โทน"
#define TR_VVARIOCENTER_2              "เงียบ"
#define TR_CURVE_TYPES_1               "มาตรฐาน"
#define TR_CURVE_TYPES_2               "กำหนดเอง"

#define TR_ADCFILTERVALUES_1           TR_GLOBAL
#define TR_ADCFILTERVALUES_2           "ปิด"
#define TR_ADCFILTERVALUES_3           "เปิด"

#define TR_VCURVETYPE_1                "Diff"
#define TR_VCURVETYPE_2                "Expo"
#define TR_VCURVETYPE_3                "ฟังก์ชัน"
#define TR_VCURVETYPE_4                "กำหนด"
#define TR_VMLTPX_1                    "เพิ่ม"
#define TR_VMLTPX_2                    "คูณ"
#define TR_VMLTPX_3                    "แทนที่"

#define TR_CSWTIMER                    TR("Tim", "ตัวจับเวลา")
#define TR_CSWSTICKY                   TR("Stky", "ค้าง")
#define TR_CSWSTAY                     "ขอบ"

#define TR_SF_TRAINER                  "เทรนเนอร์"
#define TR_SF_INST_TRIM                "ทริมทันที"
#define TR_SF_RESET                    "รีเซ็ต"
#define TR_SF_SET_TIMER                "ตั้ง"
#define TR_SF_VOLUME                   "ระดับเสียง"
#define TR_SF_FAILSAFE                 "ตั้ง Failsafe"
#define TR_SF_RANGE_CHECK              "ทดสอบระยะ"
#define TR_SF_MOD_BIND                 "ไบนด์โมดูล"
#define TR_SF_RGBLEDS                  "ไฟ RGB"

#define TR_SOUND                       "เล่นเสียง"
#define TR_PLAY_TRACK                  TR("Ply Trk", "เล่นแทร็ก")
#define TR_PLAY_VALUE                  TR("Play Val","เล่นค่า")
#define TR_SF_HAPTIC                   "การสั่น"
#define TR_SF_PLAY_SCRIPT              TR("Lua", "สคริปต์ Lua")
#define TR_SF_BG_MUSIC                 "เพลงพื้นหลัง"
#define TR_SF_BG_MUSIC_PAUSE           "เพลงพื้นหลัง ||"
#define TR_SF_LOGS                     "บันทึก SD"
#define TR_ADJUST_GVAR                 "ปรับ"
#define TR_SF_BACKLIGHT                "ไฟหน้าจอ"
#define TR_SF_VARIO                    "เสียงวาริโอ"
#define TR_SF_TEST                     "ทดสอบ"

#define TR_SF_SAFETY                   TR("Overr.", "แทนค่า")

#define TR_SF_SCREENSHOT               "จับภาพหน้าจอ"
#define TR_SF_RACING_MODE              "โหมดแข่ง"
#define TR_SF_DISABLE_TOUCH            "ปิดสัมผัส"
#define TR_SF_DISABLE_KEYS             "ปิดปุ่ม"
#define TR_SF_DISABLE_AUDIO_AMP        "ปิดแอมป์เสียง"
#define TR_SF_SET_SCREEN               TR_BW_COL("Set Screen", "ตั้งหน้าจอหลัก")
#define TR_SF_PUSH_CUST_SWITCH         "กด CS"
#define TR_SF_LCD_TO_VIDEO             "LCD ไปวิดีโอ"

#define TR_FSW_RESET_TELEM             TR("Telm", "เทเลเมทรี")
#define TR_FSW_RESET_TRIMS             "ทริม"
#define TR_FSW_RESET_TIMERS_1          "Tmr1"
#define TR_FSW_RESET_TIMERS_2          "Tmr2"
#define TR_FSW_RESET_TIMERS_3          "Tmr3"

#define TR_VFSWRESET_1                 TR_FSW_RESET_TIMERS_1
#define TR_VFSWRESET_2                 TR_FSW_RESET_TIMERS_2
#define TR_VFSWRESET_3                 TR_FSW_RESET_TIMERS_3
#define TR_VFSWRESET_4                 TR("All","การบิน")
#define TR_VFSWRESET_5                 TR_FSW_RESET_TELEM
#define TR_VFSWRESET_6                 TR_FSW_RESET_TRIMS

#define TR_FUNCSOUNDS_1                TR("Bp1","บี๊บ1")
#define TR_FUNCSOUNDS_2                TR("Bp2","บี๊บ2")
#define TR_FUNCSOUNDS_3                TR("Bp3","บี๊บ3")
#define TR_FUNCSOUNDS_4                TR("Wrn1","เตือน1")
#define TR_FUNCSOUNDS_5                TR("Wrn2","เตือน2")
#define TR_FUNCSOUNDS_6                TR("Chee","Cheep")
#define TR_FUNCSOUNDS_7                TR("Rata","Ratata")
#define TR_FUNCSOUNDS_8                "Tick"
#define TR_FUNCSOUNDS_9                TR("Sirn","ไซเรน")
#define TR_FUNCSOUNDS_10               "กริ่ง"
#define TR_FUNCSOUNDS_11               TR("SciF","ไซไฟ")
#define TR_FUNCSOUNDS_12               TR("Robt","หุ่นยนต์")
#define TR_FUNCSOUNDS_13               TR("Chrp","จิ๊บ")
#define TR_FUNCSOUNDS_14               "ทาดา"
#define TR_FUNCSOUNDS_15               TR("Crck","จิ้งหรีด")
#define TR_FUNCSOUNDS_16               TR("Alrm","นาฬิกาปลุก")

#define TR_VUNITSSYSTEM_1              "เมตริก"
#define TR_VUNITSSYSTEM_2              TR("Imper.","อิมพีเรียล")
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

#define TR_VTELEMSCREENTYPE_1          "ไม่มี"
#define TR_VTELEMSCREENTYPE_2          "ตัวเลข"
#define TR_VTELEMSCREENTYPE_3          "แถบ"
#define TR_VTELEMSCREENTYPE_4          "สคริปต์"
#define TR_GPSFORMAT_1                 "DMS"
#define TR_GPSFORMAT_2                 "NMEA"


#define TR_VSWASHTYPE_1                "---"
#define TR_VSWASHTYPE_2                "120"
#define TR_VSWASHTYPE_3                "120X"
#define TR_VSWASHTYPE_4                "140"
#define TR_VSWASHTYPE_5                "90"

#define TR_STICK_NAMES0                "Rud"
#define TR_STICK_NAMES1                "Ele"
#define TR_STICK_NAMES2                "Thr"
#define TR_STICK_NAMES3                "Ail"
#define TR_SURFACE_NAMES0              "ST"
#define TR_SURFACE_NAMES1              "TH"

#define TR_ON_ONE_SWITCHES_1           "ON"
#define TR_ON_ONE_SWITCHES_2           "One"

#define TR_HATSMODE                    "โหมดปุ่ม Hat"
#define TR_HATSOPT_1                   "ทริมเท่านั้น"
#define TR_HATSOPT_2                   "ปุ่มเท่านั้น"
#define TR_HATSOPT_3                   "สลับได้"
#define TR_HATSOPT_4                   TR_GLOBAL
#define TR_HATSMODE_TRIMS              "โหมด Hat: ทริม"
#define TR_HATSMODE_KEYS               "โหมด Hat: ปุ่ม"
#define TR_HATSMODE_KEYS_HELP          "ด้านซ้าย:\n"\
                                       "   ขวา = MDL\n"\
                                       "   ขึ้น = SYS\n"\
                                       "   ลง = TELE\n"\
                                       "\n"\
                                       "ด้านขวา:\n"\
                                       "   ซ้าย = PAGE<\n"\
                                       "   ขวา = PAGE>\n"\
                                       "   ขึ้น = PREV/INC\n"\
                                       "   ลง = NEXT/DEC"

#define TR_ROTARY_ENC_OPT_1       "ปกติ"
#define TR_ROTARY_ENC_OPT_2       "กลับด้าน"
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
#define TR_SRC_TIME                    "เวลา"
#define TR_SRC_GPS                     "GPS"
#define	TR_SRC_LIGHT                    "แสงรอบข้าง"
#define TR_SRC_TIMER                   "Tmr"

#define TR_VTMRMODES_1                 "ปิด"
#define TR_VTMRMODES_2                 "เปิด"
#define TR_VTMRMODES_3                 "Strt"
#define TR_VTMRMODES_4                 "THs"
#define TR_VTMRMODES_5                 "TH%"
#define TR_VTMRMODES_6                 "THt"
#define TR_VTRAINER_MASTER_OFF         "ปิด"
#define TR_VTRAINER_MASTER_JACK        "ครู/แจ็ค"
#define TR_VTRAINER_SLAVE_JACK         "นักเรียน/แจ็ค"
#define TR_VTRAINER_MASTER_SBUS_MODULE "ครู/โมดูล SBUS"
#define TR_VTRAINER_MASTER_CPPM_MODULE "ครู/โมดูล CPPM"
#define TR_VTRAINER_MASTER_BATTERY     "ครู/ซีเรียล"
#define TR_VTRAINER_BLUETOOTH_1        "ครู/" TR("BT","Bluetooth")
#define TR_VTRAINER_BLUETOOTH_2        "นักเรียน/" TR("BT","Bluetooth")
#define TR_VTRAINER_MULTI              "ครู/Multi"
#define TR_VTRAINER_CRSF               "ครู/CRSF"
#define TR_VFAILSAFE_1                 "ไม่ได้ตั้ง"
#define TR_VFAILSAFE_2                 "คงค่า"
#define TR_VFAILSAFE_3                 "กำหนดเอง"
#define TR_VFAILSAFE_4                 "ไม่ส่งพัลส์"
#define TR_VFAILSAFE_5                 "รีซีฟเวอร์"
#define TR_VSENSORTYPES_1              "กำหนดเอง"
#define TR_VSENSORTYPES_2              "คำนวณ"
#define TR_VFORMULAS_1                 "บวก"
#define TR_VFORMULAS_2                 "เฉลี่ย"
#define TR_VFORMULAS_3                 "Min"
#define TR_VFORMULAS_4                 "Max"
#define TR_VFORMULAS_5                 "คูณ"
#define TR_VFORMULAS_6                 "รวมสะสม"
#define TR_VFORMULAS_7                 "เซลล์"
#define TR_VFORMULAS_8                 "การใช้"
#define TR_VFORMULAS_9                 "ระยะทาง"
#define TR_VPREC_1                     "0.--"
#define TR_VPREC_2                     "0.0 "
#define TR_VPREC_3                     "0.00"
#define TR_VCELLINDEX_1                "ต่ำสุด"
#define TR_VCELLINDEX_2                "1"
#define TR_VCELLINDEX_3                "2"
#define TR_VCELLINDEX_4                "3"
#define TR_VCELLINDEX_5                "4"
#define TR_VCELLINDEX_6                "5"
#define TR_VCELLINDEX_7                "6"
#define TR_VCELLINDEX_8                "7"
#define TR_VCELLINDEX_9                "8"
#define TR_VCELLINDEX_10               "สูงสุด"
#define TR_VCELLINDEX_11               "ส่วนต่าง"
#define TR_SUBTRIMMODES_1              CHAR_DELTA " (เฉพาะกลาง)"
#define TR_SUBTRIMMODES_2              "= (สมมาตร)"
#define TR_TIMER_DIR_1                 TR("Remain", "แสดงเวลาที่เหลือ")
#define TR_TIMER_DIR_2                 TR("Elaps.", "แสดงเวลาที่ผ่านไป")

#define TR_FONT_SIZES_1                "STD"
#define TR_FONT_SIZES_2                "BOLD"
#define TR_FONT_SIZES_3                "XXS"
#define TR_FONT_SIZES_4                "XS"
#define TR_FONT_SIZES_5                "L"
#define TR_FONT_SIZES_6                "XL"
#define TR_FONT_SIZES_7                "XXL"
#define TR_FONT_SIZES_8                "LXL"

#define TR_ENTER                       "[ENTER]"
#define TR_OK                          TR_BW_COL(TR("\010\010\010[OK]", "\010\010\010\010\010[OK]"), "ตกลง")
#define TR_EXIT                        TR_BW_COL("EXIT", "กลับ")

#define TR_YES                         "ใช่"
#define TR_NO                          "ไม่"
#define TR_DELETEMODEL                 "ลบโมเดล"
#define TR_COPYINGMODEL                "กำลังคัดลอกโมเดล..."
#define TR_MOVINGMODEL                 "กำลังย้ายโมเดล..."
#define TR_LOADINGMODEL                "กำลังโหลดโมเดล..."
#define TR_UNLABELEDMODEL              "ไม่มีป้าย"
#define TR_NAME                        "ชื่อ"
#define TR_MODELNAME                   "ชื่อโมเดล"
#define TR_PHASENAME                   "ชื่อโหมด"
#define TR_MIXNAME                     "ชื่อมิกซ์"
#define TR_INPUTNAME                   TR("Input", "ชื่ออินพุต")
#define TR_EXPONAME                    TR("Name", "ชื่อบรรทัด")
#define TR_BITMAP                      "รูปโมเดล"
#define TR_NO_PICTURE                  "ไม่มีรูป"
#define TR_TIMER                       TR("Timer", "ตัวจับเวลา ")
#define TR_NO_TIMERS                   "ไม่มีตัวจับเวลา"
#define TR_START                       "เริ่ม"
#define TR_NEXT                        "ถัดไป"
#define TR_ELIMITS                     TR("E.Limits", "ขยายขีดจำกัด")
#define TR_ETRIMS                      TR("E.Trims", "ขยายทริม")
#define TR_TRIMINC                     "ขั้นทริม"
#define TR_DISPLAY_TRIMS               TR("Show Trims", "แสดงทริม")
#define TR_TTRACE                      TR("T-Source", "แหล่ง")
#define TR_TTRIM                       TR("T-Trim-Idle", "ทริมเฉพาะรอบเดินเบา")
#define TR_TTRIM_SW                    TR("T-Trim-Sw", "สวิตช์ทริม")
#define TR_BEEPCTR                     TR("Ctr Beep", "บี๊บเมื่ออยู่กลาง")
#define TR_PROTOCOL                    TR("Proto", "โปรโตคอล")
  #define TR_PPMFRAME                  "เฟรม PPM"
  #define TR_REFRESHRATE               TR("Refresh", "อัตรารีเฟรช")
  #define TR_WARN_BATTVOLTAGE         TR("Output is VBAT: ", "คำเตือน: ระดับเอาต์พุตเป็น VBAT: ")
#define TR_WARN_5VOLTS                 "คำเตือน: ระดับเอาต์พุตเป็น 5 โวลต์"
#define TR_MS                          "ms"
#define TR_SWITCH                      "สวิตช์"
#define TR_FS_COLOR_LIST_1             "กำหนดเอง"
#define TR_FS_COLOR_LIST_2             "ปิด"
#define TR_FS_COLOR_LIST_3             "ขาว"
#define TR_FS_COLOR_LIST_4             "แดง"
#define TR_FS_COLOR_LIST_5             "เขียว"
#define TR_FS_COLOR_LIST_6             "เหลือง"
#define TR_FS_COLOR_LIST_7             "ส้ม"
#define TR_FS_COLOR_LIST_8             "น้ำเงิน"
#define TR_FS_COLOR_LIST_9             "ชมพู"
#define TR_GROUP                       "กลุ่ม"
#define TR_GROUP_ALWAYS_ON             "เปิดตลอด"
#define TR_LUA_OVERRIDE                "ให้ Lua แทนที่ได้"
#define TR_LAST                        "ล่าสุด"
#define TR_MORE_INFO                   "ข้อมูลเพิ่ม"
#define TR_SWITCH_TYPE                 "ชนิด"
#define TR_SWITCH_STARTUP              "ตอนเปิดเครื่อง"
#define TR_SWITCH_GROUP                "กลุ่ม"
#define TR_SF_SWITCH                   "ตัวกระตุ้น"
#define TR_TRIMS                       "ทริม"
#define TR_FADEIN                      "ค่อยๆ เข้า"
#define TR_FADEOUT                     "ค่อยๆ ออก"
#define TR_CHECKTRIMS                  TR("\006Check\012trims", "ตรวจทริมโหมดบิน")
#define TR_SWASHTYPE                   "ชนิดสวอช"
#define TR_COLLECTIVE                  TR("Collective", "แหล่งพิทช์รวม")
#define TR_AILERON                     TR("Lateral cyc.", "แหล่งไซคลิกข้าง")
#define TR_ELEVATOR                    TR("Long. cyc.", "แหล่งไซคลิกหน้าหลัง")
#define TR_SWASHRING                   "วงจำกัดสวอช"
#define TR_MODE                        "โหมด"
#define TR_LEFT_STICK                  "ซ้าย"
#define TR_SUBTYPE                     "ชนิดย่อย"
#define TR_NOFREEEXPO                  "Expo เต็มแล้ว!"
#define TR_NOFREEMIXER                 "มิกซ์เต็มแล้ว!"
#define TR_SOURCE                       "แหล่ง"
#define TR_WEIGHT                      "น้ำหนัก"
#define TR_SIDE                        "ด้าน"
#define TR_OFFSET                       "ออฟเซ็ต"
#define TR_TRIM                        "ทริม"
#define TR_CURVE                       "เส้นโค้ง"
#define TR_FLMODE                      TR("Mode", "โหมด")
#define TR_MIXWARNING                  "คำเตือน"
#define TR_OFF                         "ปิด"
#define TR_ANTENNA                     "เสาอากาศ"
#define TR_NO_INFORMATION              TR("No info", "ไม่มีข้อมูล")
#define TR_MULTPX                      "การรวม"
#define TR_DELAYDOWN                   TR("Delay dn", "หน่วงลง")
#define TR_DELAYUP                     "หน่วงขึ้น"
#define TR_SLOWDOWN                    TR("Slow dn", "ชะลอลง")
#define TR_SLOWUP                      "ชะลอขึ้น"
#define TR_CV                          "CV"
#define TR_GV                          TR("G", "GV")
#define TR_RANGE                       "ช่วง"
#define TR_CENTER                      "กลาง"
#define TR_ALARM                       "การเตือน"
#define TR_BLADES                      "ใบพัด/ขั้ว"
#define TR_SCREEN                      "หน้าจอ\001"
#define TR_SOUND_LABEL                 "เสียง"
#define TR_LENGTH                      "ความยาว"
#define TR_BEEP_LENGTH                 "ความยาวบี๊บ"
#define TR_BEEP_PITCH                  "ระดับเสียงบี๊บ"
#define TR_HAPTIC_LABEL                "การสั่น"
#define TR_STRENGTH                    "ความแรง"
#define TR_IMU_LABEL                   "IMU"
#define TR_IMU_OFFSET                  "ออฟเซ็ต"
#define TR_IMU_MAX                     "Max"
#define TR_CONTRAST                    "คอนทราสต์"
#define TR_ALARMS_LABEL                "การเตือน"
#define TR_BATTERY_RANGE               TR("Batt. range", "ช่วงมาตรวัดแบตเตอรี่")
#define TR_BATTERYCHARGING             "กำลังชาร์จ..."
#define TR_BATTERYFULL                 "แบตเตอรี่เต็ม"
#define TR_CHARGE_DETECTING            "กำลังตรวจหา..."
#define TR_CHARGE_TOPPING_OFF          "กำลังชาร์จเติม..."
#define TR_CHARGE_NOT_CHARGING         "ไม่ได้ชาร์จ"
#define TR_PRESS_RTN_TO_CLOSE          "กด RTN เพื่อปิด"
#define TR_PRESS_RTN_TO_POWER_OFF      "กด RTN เพื่อปิดเครื่อง"
#define TR_BATTERYNONE                 "ไม่มี!"
#define TR_BATTERYWARNING              "แบตเตอรี่ต่ำ"
#define TR_INACTIVITYALARM             "ไม่มีการใช้งาน"
#define TR_MEMORYWARNING               "หน่วยความจำต่ำ"
#define TR_ALARMWARNING                "ปิดเสียงอยู่"
#define TR_RSSI_SHUTDOWN_ALARM         TR("RSSI shutdown", "ตรวจ RSSI ตอนปิดเครื่อง")
#define TR_TRAINER_SHUTDOWN_ALARM      TR("Trainer shutdown", "ตรวจเทรนเนอร์ ตอนปิดเครื่อง")
#define TR_MODEL_STILL_POWERED         "โมเดลยังเปิดอยู่"
#define TR_TRAINER_STILL_CONNECTED     TR("เทรนเนอร์ยังเปิด","เทรนเนอร์ยังเชื่อมต่อ")
#define TR_TRAINER_JACK_MODE           "สายเทรนเนอร์"
#define TR_TRAINER_JACK_MODES_1        "ไขว้"
#define TR_TRAINER_JACK_MODES_2        "มาตรฐาน"
#define TR_USB_STILL_CONNECTED         "USB ยังเชื่อมต่ออยู่"
#define TR_MODEL_SHUTDOWN              "ปิดเครื่อง?"
#define TR_PRESS_ENTER_TO_CONFIRM      "กด Enter เพื่อยืนยัน"
#define TR_THROTTLE_LABEL              "คันเร่ง"
#define TR_THROTTLE_START              "เริ่มด้วยคันเร่ง"
#define TR_THROTTLEREVERSE             TR("T-Reverse", "กลับทิศ")
#define TR_MINUTEBEEP                  TR("Minute", "แจ้งทุกนาที")
#define TR_BEEPCOUNTDOWN               "นับถอยหลัง"
#define TR_PERSISTENT                  TR("Persist.", "คงค่าไว้")
#define TR_BACKLIGHT_LABEL             "ไฟหน้าจอ"
#define TR_STATUS_LED                  "ไฟ LED สถานะ"
#define TR_STATUS_LED_ERROR            "ผิดพลาด"
#define TR_STATUS_LED_READY            "พร้อม"
#define TR_STATUS_LED_EMIT             "กำลังส่ง"
#define TR_STATUS_LED_COLORS_1         "แดง"
#define TR_STATUS_LED_COLORS_2         "เขียว"
#define TR_STATUS_LED_COLORS_3         "น้ำเงิน"
#define TR_STATUS                      "สถานะ"
#define TR_BLONBRIGHTNESS              "ความสว่างตอนเปิด"
#define TR_BLOFFBRIGHTNESS             "ความสว่างตอนปิด"
#define TR_KEYS_BACKLIGHT              "ไฟปุ่มกด"
#define TR_BLCOLOR                     "สี"
#define TR_ONE_LOG_PER_DAY             "วันละหนึ่งล็อก"
#define TR_KEY_LOCK_FMT                "ล็อกปุ่ม (กด %s+%s ค้าง)"
#define TR_KEYS_LOCKED                 "ล็อกปุ่มแล้ว"
#define TR_KEYS_LOCKED_FMT             TR_BW_COL("%s+%s to unlock", "ล็อกปุ่มแล้ว (%s+%s เพื่อปลดล็อก)")
#define TR_KEYS_UNLOCKED               "ปลดล็อกปุ่มแล้ว"
#define TR_TOUCH_ENABLED               "เปิดใช้จอสัมผัสแล้ว"
#define TR_TOUCH_DISABLED              "ปิดใช้จอสัมผัสแล้ว"
#define TR_SPLASHSCREEN                "หน้าจอเริ่มต้น"
#define TR_PLAY_HELLO                  "เสียงเปิดเครื่อง"
#define TR_PWR_ON_DELAY                "หน่วงเปิดเครื่อง"
#define TR_PWR_OFF_DELAY               "หน่วงปิดเครื่อง"
#define TR_PWR_AUTO_OFF                TR("Pwr Auto Off","ปิดเครื่องอัตโนมัติ")
#define TR_PWR_ON_OFF_HAPTIC           TR("Pwr ON/OFF Haptic","สั่นเมื่อเปิด/ปิดเครื่อง")
#define TR_THROTTLE_WARNING            TR("T-Warning", "สถานะคันเร่ง")
#define TR_CUSTOM_THROTTLE_WARNING     TR("Cust-Pos", "ตำแหน่งกำหนดเอง?")
#define TR_CUSTOM_THROTTLE_WARNING_VAL TR("Pos. %", "ตำแหน่ง %")
#define TR_SWITCHWARNING               TR("S-Warning", "ตำแหน่งสวิตช์")
#define TR_POTWARNINGSTATE             "ปุ่มหมุน/สไลเดอร์"
#define TR_POTWARNING                  TR("Pot warn.", "ตำแหน่งปุ่มหมุน")
#define TR_TIMEZONE                    "เขตเวลา"
#define TR_ADJUST_RTC                  "ปรับ RTC"
#define TR_GPS                         "GPS"
#define TR_DEF_CHAN_ORD                TR("Def chan order", "ลำดับช่องเริ่มต้น")
#define TR_STICKS                      "แกน"
#define TR_POTS                        "ปุ่มหมุน"
#define TR_SWITCHES                    "สวิตช์"
#define TR_SWITCHES_DELAY              TR("Play delay", "หน่วงเสียง (สวิตช์ตำแหน่งกลาง)")
#define TR_SLAVE                       "นักเรียน"
#define TR_MULTIPLIER                  "ตัวคูณ"
#define TR_CAL                         "Cal"
#define TR_CALIBRATION                 BUTTON("ปรับเทียบ")
#define TR_VTRIM                       "ทริม - +"
#define TR_CALIB_DONE                  "ปรับเทียบเสร็จแล้ว"
#define TR_MENUTOSTART                 TR_ENTER " เพื่อเริ่ม"
#define TR_MENUWHENDONE                TR_ENTER " เมื่อเสร็จ"
#define TR_AXISDIR                     "ทิศแกน"
#define TR_MENUAXISDIR                 "[ENTER ค้าง] " TR_AXISDIR
#define TR_SETMIDPOINT                 TR_BW_COL(TR_SFC_AIR("SET POTS MIDPOINT", TR("SET AXIS MIDPOINT", "CENTER AXIS/SLIDERS")), "ตั้งแกน/สไลเดอร์ ไว้กลาง")
#define TR_MOVESTICKSPOTS              TR_BW_COL(TR_SFC_AIR("MOVE ST/TH/POTS/AXIS", "MOVE AXIS/POTS"), "ขยับแกน/ปุ่มหมุน")
#define TR_NODATA                      "ไม่มีข้อมูล"
#define TR_US                          "us"
#define TR_HZ                          "Hz"
#define TR_TMIXMAXMS                   "Tmix สูงสุด"
#define TR_FREE_STACK                  "สแตกว่าง"
#define TR_INT_GPS_LABEL               "GPS ภายใน"
#define TR_HEARTBEAT_LABEL             "Heartbeat"
#define TR_LUA_SCRIPTS_LABEL           "สคริปต์ Lua"
#define TR_FREE_MEM_LABEL              "หน่วยความจำว่าง"
#define TR_DURATION_MS             TR("[D]","ระยะเวลา(ms): ")
#define TR_INTERVAL_MS             TR("[I]","ช่วงห่าง(ms): ")
#define TR_MEM_USED_SCRIPT         "สคริปต์(B): "
#define TR_MEM_USED_WIDGET         "วิดเจ็ต(B): "
#define TR_MEM_USED_EXTRA          "อื่นๆ(B): "
#define TR_STACK_MIX                   "มิกซ์: "
#define TR_STACK_AUDIO                 "เสียง: "
#define TR_GPS_FIX_YES                 "Fix: ใช่"
#define TR_GPS_FIX_NO                  "Fix: ไม่"
#define TR_GPS_SATS                    "ดาวเทียม: "
#define TR_GPS_HDOP                    "Hdop: "
#define TR_STACK_MENU                  "เมนู: "
#define TR_TIMER_LABEL                 "ตัวจับเวลา"
#define TR_THROTTLE_PERCENT_LABEL      "คันเร่ง %"
#define TR_BATT_LABEL                  "แบตเตอรี่"
#define TR_SESSION                     "เซสชัน"
#define TR_MENUTORESET                 TR_ENTER " เพื่อรีเซ็ต"
#define TR_PPM_TRAINER                 "TR"
#define TR_CH                          "CH"
#define TR_MODEL                       "MODEL"
#define TR_FM                          TR_SFC_AIR("DM", "FM")
#define TR_PRESS_ANY_KEY_TO_SKIP       "กดปุ่มใดก็ได้ เพื่อข้าม"
#define TR_THROTTLE_NOT_IDLE           "คันเร่งไม่อยู่ที่ต่ำสุด"
#define TR_ALARMSDISABLED              "ปิดการเตือนอยู่"
#define TR_PRESSANYKEY                 TR("\010Press any Key", "กดปุ่มใดก็ได้")
#define TR_BAD_RADIO_DATA              "ข้อมูลวิทยุ หายหรือเสียหาย"
#define TR_RADIO_DATA_RECOVERED        TR3("ใช้ข้อมูลวิทยุสำรอง","ใช้การตั้งค่าวิทยุสำรอง","กู้การตั้งค่าวิทยุ จากข้อมูลสำรองแล้ว")
#define TR_RADIO_DATA_UNRECOVERABLE    TR3("การตั้งค่าวิทยุผิด","การตั้งค่าวิทยุไม่ถูกต้อง", "อ่านการตั้งค่าวิทยุ ที่ถูกต้องไม่ได้")
#define TR_STORAGE_FORMAT              "กำลังเตรียมที่เก็บข้อมูล"
#define TR_RADIO_SETUP                 "ตั้งค่าวิทยุ"
#define TR_MENUVERSION                 "เวอร์ชัน"
#define TR_MENU_RADIO_ANALOGS_CALIB    "อนาล็อกที่ปรับเทียบแล้ว"
#define TR_MENU_RADIO_ANALOGS_RAWLOWFPS "อนาล็อกดิบ (5 Hz)"
#define TR_MENU_FSWITCH                "สวิตช์ที่ปรับแต่งได้"
#define   TR_TRIMS2OFFSETS              TR_BW_COL("\006Trims => Subtrims", "ทริม => ซับทริม")
#define TR_CHANNELS2FAILSAFE           "ทุกช่อง=>Failsafe"
#define TR_CHANNEL2FAILSAFE            "ช่อง=>Failsafe"
#define TR_MENUMODELSEL                TR("MODELSEL", "เลือกโมเดล")
#define TR_MENU_MODEL_SETUP            TR("SETUP", "ตั้งค่าโมเดล")

#define TR_MENULOGICALSWITCH           "สวิตช์ลอจิก"
#define TR_MENUSTAT                    "สถิติ"
#define TR_MENUDEBUG                   "ดีบัก"
#define TR_MONITOR_CHANNELS            "ช่อง %d-%d"
#define TR_MONITOR_OUTPUT_DESC         "เอาต์พุต"
#define TR_MONITOR_MIXER_DESC          "มิกซ์"
  #define TR_RECEIVER_NUM              TR("RxNum", "เลขรีซีฟเวอร์")
  #define TR_RECEIVER                  "รีซีฟเวอร์"
#define TR_MULTI_RFTUNE                TR("Freq tune", "จูนความถี่ RF ละเอียด")
#define TR_MULTI_RFPOWER               "กำลังส่ง RF"
#define TR_MULTI_WBUS                  "เอาต์พุต"
#define TR_MULTI_TELEMETRY             "เทเลเมทรี"
#define TR_MULTI_VIDFREQ               TR("Vid. freq.", "ความถี่วิดีโอ")
#define TR_RF_POWER                    "กำลังส่ง RF"
#define TR_MULTI_FIXEDID               TR("FixedID", "ID คงที่")
#define TR_MULTI_OPTION                TR("Option", "ค่าตัวเลือก")
#define TR_MULTI_AUTOBIND              TR("Bind Ch.", "ไบนด์ด้วยช่อง")
#define TR_DISABLE_CH_MAP              TR("No Ch. map", "ปิดการแมปช่อง")
#define TR_DSMP_ENABLE_AETR            TR("Enb. AETR", "เปิดใช้ AETR")
#define TR_DISABLE_TELEM               TR("No Telem", "ปิดเทเลเมทรี")
#define TR_MULTI_LOWPOWER              TR("Low power", "โหมดกำลังต่ำ")
#define TR_MULTI_LNA_DISABLE           "ปิด LNA"
#define TR_MODULE_TELEMETRY            TR("S.Port", "ลิงก์ S.Port")
#define TR_MODULE_TELEM_ON             TR("ON", "เปิดใช้")
#define TR_DISABLE_INTERNAL            TR("Disable int.", "ปิด RF ภายใน")
#define TR_MODULE_NO_SERIAL_MODE       TR("!serial mode", "ไม่อยู่ในโหมดซีเรียล")
#define TR_MODULE_NO_INPUT             TR("No input", "ไม่มีอินพุตซีเรียล")
#define TR_MODULE_NO_TELEMETRY         TR3("ไม่มีเทเลเมทรี", "ไม่มี MULTI_TELEMETRY", "ไม่พบ MULTI_TELEMETRY")
#define TR_MODULE_WAITFORBIND          "ไบนด์เพื่อโหลดโปรโตคอล"
#define TR_MODULE_BINDING              TR("Bind...","กำลังไบนด์")
#define TR_MODULE_UPGRADE_ALERT        TR3("Upg. needed", "ต้องอัปเกรดโมดูล", "โมดูล\nต้องอัปเกรด")
#define TR_MODULE_UPGRADE              TR("Upg. advised", "ควรอัปเดตโมดูล")
#define TR_REBIND                      "ต้องไบนด์ใหม่"
#define TR_REG_OK                      "ลงทะเบียนสำเร็จ"
#define TR_BIND_OK                     "ไบนด์สำเร็จ"
#define TR_BINDING_CH1_8_TELEM_ON      "Ch1-8 เทเลเมทรี เปิด"
#define TR_BINDING_CH1_8_TELEM_OFF     "Ch1-8 เทเลเมทรี ปิด"
#define TR_BINDING_CH9_16_TELEM_ON     "Ch9-16 เทเลเมทรี เปิด"
#define TR_BINDING_CH9_16_TELEM_OFF    "Ch9-16 เทเลเมทรี ปิด"
#define TR_PROTOCOL_INVALID            TR("Prot. invalid", "โปรโตคอลไม่ถูกต้อง")
#define TR_MODULE_STATUS               TR("สถานะ", "สถานะโมดูล")
#define TR_MODULE_SYNC                 TR("Sync", "สถานะซิงก์โปรโตคอล")
#define TR_MULTI_SERVOFREQ             TR("Servo rate", "อัตราอัปเดตเซอร์โว")
#define TR_MULTI_MAX_THROW             TR("Max. Throw", "เปิดระยะสูงสุด")
#define TR_MULTI_RFCHAN                TR("RF Channel", "เลือกช่อง RF")
#define TR_AFHDS3_ONE_TO_ONE_TELEMETRY TR("Unicast/Tel.", "Unicast/เทเลเมทรี")
#define TR_AFHDS3_ONE_TO_MANY          "Multicast"
#define TR_AFHDS3_ACTUAL_POWER         TR("Act. pow", "กำลังส่งจริง")
#define TR_IBUS2_SENSORS_MODE_ONLY     "ตั้งค่าเซ็นเซอร์ได้ เฉพาะในโหมด iBUS2"
#define TR_REGION                      "ภูมิภาค"
#define TR_GPS_COORDS_FORMAT           TR("GPS Coords", "รูปแบบพิกัด")
#define TR_VARIO                       TR("วาริโอ", "วาริโอมิเตอร์")
#define TR_PITCH_AT_ZERO               "โทนที่ศูนย์"
#define TR_PITCH_AT_MAX                "โทนสูงสุด"
#define TR_REPEAT_AT_ZERO              "ซ้ำที่ศูนย์"
#define TR_BATT_CALIB                  TR("Batt. calib", "ปรับเทียบแบตเตอรี่")
#define TR_VOLTAGE                     TR("Voltage", "แหล่งแรงดัน")
#define TR_MODULE_SENSOR_VOLTAGE       "แรงดัน"
#define TR_MODULE_SENSOR_CURRENT       "กระแส"
#define TR_SELECT_MODEL                "เลือกโมเดล"
#define TR_SELECT_MODE                 "เลือกโหมด"
#define TR_CREATE_MODEL                "สร้างโมเดล"
#define TR_FAVORITE_LABEL              "รายการโปรด"
#define TR_MODELS_MOVED                "ย้ายโมเดลที่ไม่ใช้ไปที่"
#define TR_NEW_MODEL                   "โมเดลใหม่"
#define TR_LABEL_MODEL                 "ติดป้ายโมเดล"
#define TR_MOVE_UP                     "ย้ายขึ้น"
#define TR_MOVE_DOWN                   "ย้ายลง"
#define TR_ENTER_LABEL                 "ใส่ป้ายกำกับ"
#define TR_LABELS                      "ป้ายกำกับ"
#define TR_ACTIVE                      "ใช้งาน"
#define TR_NEW                         "ใหม่"
#define TR_NEW_LABEL                   "ป้ายใหม่"
#define TR_RENAME_LABEL                "เปลี่ยนชื่อป้าย"
#define TR_DELETE_LABEL                "ลบป้าย"
#define TR_DUPLICATE_MODEL             "ทำสำเนาโมเดล"
#define TR_COPY_MODEL                  "คัดลอกโมเดล"
#define TR_MOVE_MODEL                  "ย้ายโมเดล"
#define TR_BACKUP_MODEL                "สำรองโมเดล"
#define TR_DELETE_MODEL                "ลบโมเดล"
#define TR_RESTORE_MODEL               "กู้คืนโมเดล"
#define TR_DELETE_INPUT_LINE           "ลบบรรทัดอินพุต"
#define TR_DELETE_MIX_LINE             "ลบบรรทัดมิกซ์"
#define TR_SDCARD_ERROR                TR("SD error", "การ์ด SD ผิดพลาด")
#define TR_SDCARD                      "การ์ด SD"
#define TR_NO_FILES_ON_SD              "ไม่มีไฟล์ใน SD!"
#define TR_NO_SDCARD                   "ไม่มีการ์ด SD"
#define TR_WAITING_FOR_RX              "กำลังรอ RX..."
#define TR_WAITING_FOR_MODULE          TR("Waiting module", "กำลังรอโมดูล...")
#define TR_NO_TOOLS                    "ไม่มีเครื่องมือ"
#define TR_NORMAL                      "ปกติ"
#define TR_NOT_INVERTED                "ไม่กลับ"
#define TR_NOT_CONNECTED               TR("!Connected", "ไม่ได้เชื่อมต่อ")
#define TR_CONNECTED                   "เชื่อมต่อแล้ว"
#define TR_FLEX_915                    "Flex 915MHz"
#define TR_FLEX_868                    "Flex 868MHz"
#define TR_16CH_WITHOUT_TELEMETRY      TR("16CH without telem.", "16CH ไม่มีเทเลเมทรี")
#define TR_16CH_WITH_TELEMETRY         TR("16CH with telem.", "16CH มีเทเลเมทรี")
#define TR_MODULES_RX_VERSION          BUTTON("เวอร์ชันโมดูล / RX")
#define TR_SHOW_MIXER_MONITORS         "แสดงมอนิเตอร์มิกซ์"
#define TR_MENU_MODULES_RX_VERSION     "เวอร์ชันโมดูล / RX"
#define TR_MENU_FIRM_OPTIONS           "ตัวเลือกเฟิร์มแวร์"
#define TR_IMU                        "IMU"
#define TR_STICKS_POTS_SLIDERS         "แกน/ปุ่มหมุน/สไลเดอร์"
#define TR_RF_PROTOCOL                 "โปรโตคอล RF"
#define TR_MODULE_OPTIONS              "ตัวเลือกโมดูล"
#define TR_RTC_BATT                    "แบต RTC"
#define TR_SPECTRUM_ANALYSER_EXT       "สเปกตรัม (EXT)"
#define TR_SPECTRUM_ANALYSER_INT       "สเปกตรัม (INT)"
#define TR_GHOST_MODULE_CONFIG         "ตั้งค่าโมดูล Ghost"
#define TR_GPS_MODEL_LOCATOR           "หาโมเดลด้วย GPS"
#define TR_GPS_URI_STANDARD            "มาตรฐาน"
#define TR_GPS_URI_APPLE_MAPS          "Apple Maps"
#define TR_REFRESH                     "รีเฟรช"
#define TR_SDCARD_FULL                 "การ์ด SD เต็ม"
#define TR_SDCARD_FULL_EXT              TR_BW_COL(TR_SDCARD_FULL "\036Logs & Screenshots" LCDW_128_LINEBREAK "disabled", TR_SDCARD_FULL "\nปิดการบันทึกล็อก และภาพหน้าจอแล้ว")
#define TR_NEEDS_FILE                  "ต้องมีไฟล์"
#define TR_EXT_MULTI_SPEC              "opentx-inv"
#define TR_INT_MULTI_SPEC              "stm-opentx-noinv"
#define TR_INCOMPATIBLE                "เข้ากันไม่ได้"
#define TR_WARNING                     "คำเตือน"
#define TR_STORAGE_WARNING             "ที่เก็บข้อมูล"
#define TR_THROTTLE_UPPERCASE          "คันเร่ง"
#define TR_ALARMSWARN                  "การเตือน"
#define TR_SWITCHWARN                  TR("SWITCH", "ตัวควบคุม")
#define TR_FAILSAFEWARN                "Failsafe"
#define TR_TEST_WARNING                TR("TESTING", "รุ่นทดสอบ")
#define TR_TEST_NOTSAFE                "ใช้ทดสอบเท่านั้น"
#define TR_WARN_RTC_BATTERY_LOW        "แบต RTC ต่ำ"
#define TR_WARN_MULTI_LOWPOWER         "โหมดกำลังต่ำ"
#define TR_BATTERY                     "แบตเตอรี่"
#define TR_WRONG_PCBREV                "ตรวจพบ PCB ไม่ถูกต้อง"
#define TR_EMERGENCY_MODE              "โหมดฉุกเฉิน"
#define TR_NO_FAILSAFE                 "ยังไม่ตั้ง Failsafe"
#define TR_KEYSTUCK                    "ปุ่มค้าง"
#define TR_VOLUME                      "ระดับเสียง"
#define TR_BRIGHTNESS                  "ความสว่าง"
#define TR_CONTROL                     "ตัวควบคุม"
#define TR_SF_OVERRIDDEN               "ถูกแทนที่โดย SF/GF"
#define TR_TTL_WARNING                 "คำเตือน: ห้ามเกิน 3.3V ที่ขา TX/RX!"
#define TR_FUNC                        "ฟังก์ชัน"
#define TR_V1                          "V1"
#define TR_V2                          "V2"
#define TR_DURATION                    "ระยะเวลา"
#define TR_DELAY                       "หน่วงเวลา"
#define TR_NO_SOUNDS_ON_SD             "ไม่มีเสียงใน SD"
#define TR_NO_MODELS_ON_SD             "ไม่มีโมเดลใน SD"
#define TR_NO_BITMAPS_ON_SD            "ไม่มีรูปภาพใน SD"
#define TR_NO_SCRIPTS_ON_SD            "ไม่มีสคริปต์ใน SD"
#define TR_SCRIPT_SYNTAX_ERROR         TR("Syntax error", "สคริปต์ผิดไวยากรณ์")
#define TR_SCRIPT_PANIC                "สคริปต์ล่ม"
#define TR_SCRIPT_ERROR                "ข้อผิดพลาดไม่ทราบสาเหตุ"
#define TR_PLAY_FILE                   "เล่น"
#define TR_DELETE_FILE                 "ลบ"
#define TR_COPY_FILE                   "คัดลอก"
#define TR_RENAME_FILE                 "เปลี่ยนชื่อ"
#define TR_ASSIGN_BITMAP               "กำหนดรูปภาพ"
#define TR_EXECUTE_FILE                "เรียกใช้"
#define TR_REMOVED                     " ถูกลบแล้ว"
#define TR_SD_INFO                     "ข้อมูล"
#define TR_NA                          "ไม่มีข้อมูล"
#define TR_TIME                        "เวลา"
#define TR_BAUDRATE                    "อัตราบอด"
#define TR_CRSF_ARMING_MODE            "อาร์มด้วย"
#define TR_CRSF_ARMING_MODES           TR_CH"5", TR_SWITCH
#define TR_SAMPLE_MODE                 TR("Sampling","โหมดสุ่มตัวอย่าง")
#define TR_SAMPLE_MODES_1              "ปกติ"
#define TR_SAMPLE_MODES_2              "OneBit"
#define TR_LOADING                     "กำลังโหลด..."
#define TR_DELETE_THEME                "ลบธีม?"
#define TR_SAVE_THEME                  "บันทึกธีม?"
#define TR_EDIT_COLOR                  "แก้ไขสี"
#define TR_NO_THEME_IMAGE              "ไม่มีภาพธีม"
#define TR_BACKLIGHT_TIMER             "หมดเวลาเมื่อไม่ใช้งาน"

#define TR_MODEL_QUICK_SELECT        "เลือกโมเดลด่วน"
#define TR_LABELS_SELECT             "เลือกป้าย"
#define TR_LABELS_MATCH              "การจับคู่ป้าย"
#define TR_FAV_MATCH                 "การจับคู่รายการโปรด"
#define TR_LABELS_SELECT_MODE_1      "เลือกหลายรายการ"
#define TR_LABELS_SELECT_MODE_2      "เลือกรายการเดียว"
#define TR_LABELS_MATCH_MODE_1       "ตรงทั้งหมด"
#define TR_LABELS_MATCH_MODE_2       "ตรงอย่างใดก็ได้"
#define TR_FAV_MATCH_MODE_1          "ต้องตรง"
#define TR_FAV_MATCH_MODE_2          "ไม่บังคับ"

#define TR_NO_TEMPLATES                "ไม่พบเทมเพลตโมเดล ในโฟลเดอร์นี้"
#define TR_SAVE_TEMPLATE               "บันทึกเป็นเทมเพลต"
#define TR_BLANK_MODEL                 "โมเดลเปล่า"
#define TR_BLANK_MODEL_INFO            "สร้างโมเดลเปล่า"
#define TR_FILE_EXISTS                 "มีไฟล์นี้อยู่แล้ว"
#define TR_ASK_OVERWRITE               "ต้องการเขียนทับหรือไม่?"

#define TR_BLUETOOTH                   "Bluetooth"
#define TR_BLUETOOTH_INIT              "เริ่มต้น"
#define TR_BLUETOOTH_DIST_ADDR         "แอดเดรสปลายทาง"
#define TR_BLUETOOTH_LOCAL_ADDR        "แอดเดรสเครื่อง"
#define TR_BLUETOOTH_PIN_CODE          "รหัส PIN"
#define TR_BLUETOOTH_NODEVICES         "ไม่พบอุปกรณ์"
#define TR_BLUETOOTH_SCANNING          "กำลังสแกน..."
#define TR_BLUETOOTH_MODES_1           "---"
#define TR_BLUETOOTH_MODES_2           "เทเลเมทรี"
#define TR_BLUETOOTH_MODES_3           "เทรนเนอร์"
#define TR_BLUETOOTH_MODES_4           "เปิดใช้"

#define TR_SD_INFO_TITLE               "ข้อมูล SD"
#define TR_SD_SECTORS                  "เซกเตอร์:"
#define TR_SD_SIZE                     "ขนาด:"
#define TR_TYPE                        "ชนิด"
#define TR_GVARS                       "ตัวแปรส่วนกลาง"
#define TR_GLOBAL_VAR                  "ตัวแปรส่วนกลาง"
#define TR_OWN                         "ของตัวเอง"
#define TR_DATE                        "วันที่"
#define TR_MONTHS_1                    "ม.ค."
#define TR_MONTHS_2                    "ก.พ."
#define TR_MONTHS_3                    "มี.ค."
#define TR_MONTHS_4                    "เม.ย."
#define TR_MONTHS_5                    "พ.ค."
#define TR_MONTHS_6                    "มิ.ย."
#define TR_MONTHS_7                    "ก.ค."
#define TR_MONTHS_8                    "ส.ค."
#define TR_MONTHS_9                    "ก.ย."
#define TR_MONTHS_10                   "ต.ค."
#define TR_MONTHS_11                   "พ.ย."
#define TR_MONTHS_12                   "ธ.ค."
#define TR_ROTARY_ENCODER              "R.E."
#define TR_ROTARY_ENC_MODE             TR("RotEnc Mode","โหมดปุ่มหมุนเอนโค้ดเดอร์")
#define TR_CHANNELS_MONITOR            "มอนิเตอร์ช่อง"
#define TR_MIXERS_MONITOR              "มอนิเตอร์มิกซ์"
#define TR_PATH_TOO_LONG               "พาธยาวเกินไป"
#define TR_VIEW_TEXT                   "ดูข้อความ"
#define TR_FLASH_BOOTLOADER            "แฟลช bootloader"
#define TR_FLASH_DEVICE                TR("Flash device","แฟลชอุปกรณ์")
#define TR_FLASH_EXTERNAL_DEVICE       TR("Flash S.Port", "แฟลชอุปกรณ์ S.Port")
#define TR_FLASH_RECEIVER_BY_EXTERNAL_MODULE_OTA "แฟลช RX ผ่าน OTA ภายนอก"
#define TR_FLASH_RECEIVER_BY_INTERNAL_MODULE_OTA "แฟลช RX ผ่าน OTA ภายใน"
#define TR_FLASH_FLIGHT_CONTROLLER_BY_EXTERNAL_MODULE_OTA "แฟลช FC ผ่าน OTA ภายนอก"
#define TR_FLASH_FLIGHT_CONTROLLER_BY_INTERNAL_MODULE_OTA "แฟลช FC ผ่าน OTA ภายใน"
#define TR_FLASH_BLUETOOTH_MODULE      TR("Flash BT module", "แฟลชโมดูล Bluetooth")
#define TR_DEVICE_NO_RESPONSE          TR("Device not responding", "อุปกรณ์ไม่ตอบสนอง")
#define TR_DEVICE_FILE_ERROR           TR("Device file prob.", "ไฟล์อุปกรณ์มีปัญหา")
#define TR_DEVICE_DATA_REFUSED         TR("Device data refused", "อุปกรณ์ปฏิเสธข้อมูล")
#define TR_DEVICE_WRONG_REQUEST        TR("Device access problem", "เข้าถึงอุปกรณ์ไม่ได้")
#define TR_DEVICE_FILE_REJECTED        TR("Device file refused", "อุปกรณ์ปฏิเสธไฟล์")
#define TR_DEVICE_FILE_WRONG_SIG       TR("Device file sig.", "ลายเซ็นไฟล์ผิด")
#define TR_CURRENT_VERSION             TR("Curr Vers: ", "เวอร์ชันปัจจุบัน: ")
#define TR_FLASH_INTERNAL_MODULE       TR("Flash int. module", "แฟลชโมดูลภายใน")
#define TR_FLASH_INTERNAL_MULTI        TR("Flash Int. Multi", "แฟลช Multi ภายใน")
#define TR_FLASH_EXTERNAL_MODULE       TR("Flash ext. module", "แฟลชโมดูลภายนอก")
#define TR_FLASH_EXTERNAL_MULTI        TR("Flash Ext. Multi", "แฟลช Multi ภายนอก")
#define TR_FLASH_EXTERNAL_ELRS         TR("Flash Ext. ELRS", "แฟลช ELRS ภายนอก")
#define TR_FIRMWARE_UPDATE_ERROR       TR("FW update error", "อัปเดตเฟิร์มแวร์ผิดพลาด")
#define TR_FIRMWARE_UPDATE_SUCCESS     "แฟลชสำเร็จ"
#define TR_WRITING                     "กำลังเขียน..."
#define TR_INTERNALRF                  "RF ภายใน"
#define TR_INTERNAL_MODULE             TR("Int. module", "โมดูลภายใน")
#define TR_EXTERNAL_MODULE             TR("Ext. module", "โมดูลภายนอก")
#define TR_EXTERNALRF                  "RF ภายนอก"
#define TR_FAILSAFE                    TR("Failsafe", "โหมด Failsafe")
#define TR_FAILSAFESET                 "การตั้งค่า Failsafe"
#define TR_REG_ID                      "Reg. ID"
#define TR_OWNER_ID                    "ID เจ้าของ"
#define TR_HOLD                        "คงค่า"
#define TR_HOLD_UPPERCASE              "คงค่า"
#define TR_NONE                        "ไม่มี"
#define TR_NONE_UPPERCASE              "ไม่มี"
#define TR_MENUSENSOR                  "เซ็นเซอร์"
#define TR_POWERMETER_FREQ             "ความถี่"
#define TR_MENUTOOLS                   "เครื่องมือ"
#define TR_MIC_RECORDER                "บันทึกเสียงไมค์"
#define TR_PUSH_TO_RECORD              "กดเพื่ออัด"
#define TR_RECORD                      "อัด"
#define TR_STOP                        "หยุด"
#define TR_REC                         "REC"
#define TR_STARTING_IN                 "เริ่มใน"
#define TR_GET_READY                   "เตรียมพร้อม..."
#define TR_SAVED                       "บันทึกแล้ว:"
#define TR_SAVE_AS                     "บันทึกเป็น"
#define TR_AUTO_TRIM                   "ทริมอัตโนมัติ"
#define TR_TRIM_START                  "ตัดต้น"
#define TR_TRIM_END                    "ตัดท้าย"
#define TR_OPEN_ERROR                  "เปิดไม่ได้"
#define TR_TURN_OFF_RECEIVER           "ปิดรีซีฟเวอร์"
#define TR_STOPPING                    "กำลังหยุด..."
#define TR_MENU_SPECTRUM_ANALYSER      "ตัววิเคราะห์สเปกตรัม"
#define TR_SENSOR                      "เซ็นเซอร์"
#define TR_COUNTRY_CODE                "รหัสประเทศ"
#define TR_USBMODE                     "โหมด USB"
#define TR_USB_CHARGE                  TR("Charge when on", "ชาร์จขณะเปิดวิทยุ")
#define TR_JACK_MODE                   "โหมดแจ็ค"
#define TR_VOICE_LANGUAGE              "ภาษาเสียงพูด"
#define TR_TEXT_LANGUAGE               "ภาษาข้อความ"
#define TR_UNITS_SYSTEM                "หน่วย"
#define TR_UNITS_PPM                   "หน่วย PPM"
#define TR_EDIT                        "แก้ไข"
#define TR_INSERT_BEFORE               "แทรกก่อน"
#define TR_INSERT_AFTER                "แทรกหลัง"
#define TR_COPY                        "คัดลอก"
#define TR_MOVE                        "ย้าย"
#define TR_PASTE                       "วาง"
#define TR_PASTE_AFTER                 "วางหลัง"
#define TR_PASTE_BEFORE                "วางก่อน"
#define TR_DELETE                      "ลบ"
#define TR_INSERT                      "แทรก"
#define TR_RESET_SESSION               "รีเซ็ตเซสชัน"
#define TR_RESET_TIMER1                "รีเซ็ตตัวจับเวลา1"
#define TR_RESET_TIMER2                "รีเซ็ตตัวจับเวลา2"
#define TR_RESET_TIMER3                "รีเซ็ตตัวจับเวลา3"
#define TR_RESET_TELEMETRY             "รีเซ็ตเทเลเมทรี"
#define TR_STATISTICS                  "สถิติ"
#define TR_ABOUT_US                    "เกี่ยวกับ"
#define TR_USB_JOYSTICK                "จอยสติ๊ก USB (HID)"
#define TR_USB_MASS_STORAGE            "ที่เก็บข้อมูล USB (SD)"
#define TR_USB_SERIAL                  "USB Serial (VCP)"
#define TR_AND_SWITCH                  "สวิตช์ AND"
#define TR_SF                          "SF"
#define TR_GF                          "GF"
#define TR_ANADIAGS_CALIB              "อนาล็อกที่ปรับเทียบแล้ว"
#define TR_ANADIAGS_FILTRAWDEV         "อนาล็อกดิบที่กรองแล้ว พร้อมค่าเบี่ยงเบน"
#define TR_ANADIAGS_UNFILTRAW          "อนาล็อกดิบไม่กรอง"
#define TR_ANADIAGS_MINMAX             "ต่ำสุด, สูงสุด และช่วง"
#define TR_ANADIAGS_MOVE               "โยกอนาล็อก ไปจนสุดทุกทาง!"
#define TR_BYTES                       "ไบต์"
#define TR_MODULE_BIND                 BUTTON(TR("Bnd", "ไบนด์"))
#define TR_MODULE_UNBIND               BUTTON("เลิกไบนด์")
#define TR_PXX2_SELECT_RX              "เลือก RX"
#define TR_PXX2_DEFAULT                "<ค่าเริ่มต้น>"
#define TR_BT_SELECT_DEVICE            "เลือกอุปกรณ์"
#define TR_DISCOVER                    BUTTON("ค้นหา")
#define TR_BUTTON_INIT                 BUTTON("เริ่มต้น")
#define TR_WAITING                     "กำลังรอ..."
#define TR_RECEIVER_DELETE             "ลบรีซีฟเวอร์?"
#define TR_RECEIVER_RESET              "รีเซ็ตรีซีฟเวอร์?"
#define TR_SHARE                       "แชร์"
#define TR_BIND                        "ไบนด์"
#define TR_PAIRING                     "จับคู่"
#define TR_BTAUDIO                     "เสียง BT"
#define TR_REGISTER                    BUTTON(TR("Reg", "ลงทะเบียน"))
#define TR_MODULE_RANGE                BUTTON(TR("Rng", "ช่วง"))
#define TR_RANGE_TEST                  "ทดสอบระยะ"
#define TR_RESET_BTN                   BUTTON("รีเซ็ต")
#define TR_KEYS_BTN                    BUTTON("ปุ่ม")
#define TR_ANALOGS_BTN                 BUTTON(TR("Anas", "อนาล็อก"))
#define TR_FS_BTN                      BUTTON(TR("Custom sw", TR_FUNCTION_SWITCHES))
#define TR_SET                         BUTTON("ตั้ง")
#define TR_TRAINER                     "เทรนเนอร์"
#define TR_CHANS                       "ช่อง"
#define TR_ANTENNAPROBLEM              "เสาอากาศ TX มีปัญหา!"
#define TR_MODELIDUSED                 "ID ใช้แล้วใน:"
#define TR_MODELIDUNIQUE               "ID ไม่ซ้ำ"
#define TR_MODULE                      "โมดูล"
#define TR_RX_NAME                     "ชื่อ Rx"
#define TR_TELEMETRY_TYPE              TR("Tel. type", "ชนิดเทเลเมทรี")
#define TR_TELEMETRY_SENSORS           "เซ็นเซอร์"
#define TR_VALUE                       "ค่า"
#define TR_PERIOD                      "คาบ"
#define TR_INTERVAL                    "ช่วงเวลา"
#define TR_REPEAT                      "ทำซ้ำ"
#define TR_ENABLE                      "เปิดใช้"
#define TR_DISABLE                     "ปิดใช้"
#define TR_TOPLCDTIMER                 "ตัวจับเวลา LCD บน"
#define TR_UNIT                        "หน่วย"
#define TR_TELEMETRY_NEWSENSOR         "เพิ่มใหม่"
#define TR_CHANNELRANGE                TR("Ch. Range", "ช่วงช่อง")
#define TR_ANTENNACONFIRM1             "เสาอากาศภายนอก"
#define TR_ANTENNA_MODES_1           "ภายใน"
#define TR_ANTENNA_MODES_2           "ถาม"
#define TR_ANTENNA_MODES_3           "ตามโมเดล"
#define TR_ANTENNA_MODES_4           "ภายใน + ภายนอก"
#define TR_ANTENNA_MODES_5           "ภายนอก"
#define TR_USE_INTERNAL_ANTENNA        TR("Use int. antenna", "ใช้เสาอากาศภายใน")
#define TR_USE_EXTERNAL_ANTENNA        TR("Use ext. antenna", "ใช้เสาอากาศภายนอก")
#define TR_ANTENNACONFIRM2             TR("Check antenna", "ตรวจว่า ติดเสาอากาศแล้ว!")
#define TR_MODULE_PROTOCOL_FLEX_WARN_LINE1   "ต้องใช้ FLEX ไม่"
#define TR_MODULE_PROTOCOL_FCC_WARN_LINE1    "ต้องใช้ FCC"
#define TR_MODULE_PROTOCOL_EU_WARN_LINE1     "ต้องใช้ EU"
#define TR_MODULE_PROTOCOL_WARN_LINE2        "เฟิร์มแวร์รับรอง"
#define TR_LOWALARM                    "เตือนต่ำ"
#define TR_CRITICALALARM               "เตือนวิกฤต"
#define TR_DISABLE_ALARM               TR("Disable alarms", "ปิดการเตือนเทเลเมทรี")
#define TR_POPUP                       "ป๊อปอัป"
#define TR_MIN                         "ต่ำสุด"
#define TR_MAX                         "สูงสุด"
#define TR_CURVE_PRESET                "พรีเซ็ต..."
#define TR_PRESET                      "พรีเซ็ต"
#define TR_MIRROR                      "สะท้อน"
#define TR_CLEAR                       "ล้าง"
#define TR_CLEAR_BTN                   BUTTON("ล้าง")
#define TR_RESET                       "รีเซ็ต"
#define TR_RESET_SUBMENU               "รีเซ็ต..."
#define TR_COUNT                       "จำนวน"
#define TR_PT                          "จุด"
#define TR_PTS                         "จุด"
#define TR_SMOOTH                      "เรียบ"
#define TR_COPY_STICKS_TO_OFS          TR("Cpy stick->subtrim", "คัดลอกแกนไปซับทริม")
#define TR_COPY_MIN_MAX_TO_OUTPUTS     TR("Cpy min/max to all",  "คัดลอก ต่ำสุด/สูงสุด/กลาง ไปทุกเอาต์พุต")
#define TR_COPY_TRIMS_TO_OFS           TR("Cpy trim->subtrim", "คัดลอกทริมไปซับทริม")
#define TR_INCDEC                      "เพิ่ม/ลด"
#define TR_GLOBALVAR                   "ตัวแปรส่วนกลาง"
#define TR_MIXSOURCE                   "แหล่ง (%)"
#define TR_MIXSOURCERAW                "แหล่ง (ค่า)"
#define TR_CONSTANT                    "ค่าคงที่"
#define TR_PREFLIGHT_POTSLIDER_CHECK_1 "ปิด"
#define TR_PREFLIGHT_POTSLIDER_CHECK_2 "เปิด"
#define TR_PREFLIGHT_POTSLIDER_CHECK_3 "อัตโนมัติ"
#define TR_PREFLIGHT                   "ตรวจก่อนเริ่ม"
#define TR_CHECKLIST                   TR("Checklist", "แสดงเช็กลิสต์")
#define TR_CHECKLIST_INTERACTIVE       TR3("C-Interact", "เช็กลิสต์โต้ตอบ", "เช็กลิสต์แบบโต้ตอบ")
#define TR_AUX_SERIAL_MODE             "พอร์ตอนุกรม"
#define TR_AUX_SERIAL_PORT_POWER       "ไฟพอร์ต"
#define TR_SCRIPT                      "สคริปต์"
#define TR_INPUTS                      "อินพุต"
#define TR_OUTPUTS                     "เอาต์พุต"
#define TR_TOO_MANY_LUA_SCRIPTS        "สคริปต์ Lua มากเกินไป!"
#define TR_SPORT_UPDATE_POWER_MODE     "ไฟ SP"
#define TR_SPORT_UPDATE_POWER_MODES_1  "อัตโนมัติ"
#define TR_SPORT_UPDATE_POWER_MODES_2  "เปิด"
#define TR_NO_TELEMETRY_SCREENS        "ไม่มีหน้าจอเทเลเมทรี"
#define TR_TOUCH_PANEL                 "แผงสัมผัส:"
#define TR_FILE_SIZE                   "ขนาดไฟล์"
#define TR_FILE_OPEN                   "เปิดต่อไหม?"

// Horus and Taranis column headers
#define TR_PHASES_HEADERS_NAME         "ชื่อ"
#define TR_PHASES_HEADERS_SW           "สวิตช์"
#define TR_PHASES_HEADERS_RUD_TRIM     "ทริมรัดเดอร์"
#define TR_PHASES_HEADERS_ELE_TRIM     "ทริมอีเลเวเตอร์"
#define TR_PHASES_HEADERS_THT_TRIM     "ทริมคันเร่ง"
#define TR_PHASES_HEADERS_AIL_TRIM     "ทริมเอเลอรอน"
#define TR_PHASES_HEADERS_CH5_TRIM     "ทริม 5"
#define TR_PHASES_HEADERS_CH6_TRIM     "ทริม 6"
#define TR_PHASES_HEADERS_FAD_IN       "ค่อยๆ เข้า"
#define TR_PHASES_HEADERS_FAD_OUT      "ค่อยๆ ออก"

#define TR_LIMITS_HEADERS_NAME         "ชื่อ"
#define TR_LIMITS_HEADERS_SUBTRIM      "ซับทริม"
#define TR_LIMITS_HEADERS_MIN          "ต่ำสุด"
#define TR_LIMITS_HEADERS_MAX          "สูงสุด"
#define TR_LIMITS_HEADERS_DIRECTION    "ทิศทาง"
#define TR_LIMITS_HEADERS_CURVE        "เส้นโค้ง"
#define TR_LIMITS_HEADERS_PPMCENTER    "กลาง PPM"
#define TR_LIMITS_HEADERS_SUBTRIMMODE  "โหมดซับทริม"
#define TR_INVERTED                    "กลับทิศ"

// Horus layouts and widgets
#define TR_FIRST_CHANNEL             "ช่องแรก"
#define TR_LAST_CHANNEL              "ช่องสุดท้าย"
#define TR_FILL_BACKGROUND           "เติมพื้นหลัง?"
#define TR_BG_COLOR                  "สีพื้นหลัง"
#define TR_SLIDERS                   "สไลเดอร์"
#define TR_FLIGHT_MODE               "โหมดการบิน"
#define TR_TIMER_SOURCE              "แหล่งตัวจับเวลา"
#define TR_SIZE                      "ขนาด"
#define TR_SHADOW                    "เงา"
#define TR_ALIGNMENT                 "การจัดแนว"
#define TR_ALIGN_LABEL               "จัดแนวป้าย"
#define TR_ALIGN_VALUE               "จัดแนวค่า"
#define TR_ALIGN_OPTS_1              "ซ้าย"
#define TR_ALIGN_OPTS_2              "กลาง"
#define TR_ALIGN_OPTS_3              "ขวา"
#define TR_TEXT                      "ข้อความ"
#define TR_COLOR                     "สี"
#define TR_PANEL1_BACKGROUND         "พื้นหลังแผง 1"
#define TR_PANEL2_BACKGROUND         "พื้นหลังแผง 2"
#define TR_PANEL_BACKGROUND          "พื้นหลัง"
#define TR_PANEL_COLOR               "  สี"
#define TR_WIDGET_GAUGE              "เกจ"
#define TR_WIDGET_MODELBMP           "ข้อมูลโมเดล"
#define TR_WIDGET_OUTPUTS            "เอาต์พุต"
#define TR_WIDGET_TEXT               "ข้อความ"
#define TR_WIDGET_TIMER              "ตัวจับเวลา"
#define TR_WIDGET_VALUE              "ค่า"

// About screen
#define TR_ABOUTUS                     TR(" ABOUT ", "เกี่ยวกับ")

#define TR_CHR_INPUT                   "I"   // Values between A-I will work

#define TR_BEEP_VOLUME                 "ระดับเสียงบี๊บ"
#define TR_WAV_VOLUME                  "ระดับเสียง Wav"
#define TR_BG_VOLUME                   TR("Bg volume", "ระดับเสียงพื้นหลัง")

#define TR_TOP_BAR                     "แถบด้านบน"
#define TR_FLASH_ERASE                 "ลบแฟลช..."
#define TR_FLASH_WRITE                 "เขียนแฟลช..."
#define TR_OTA_UPDATE                  "อัปเดต OTA..."
#define TR_MODULE_RESET                "รีเซ็ตโมดูล..."
#define TR_UNSUPPORTED_RX              "ไม่รองรับ RX นี้"
#define TR_DEVICE_RESET                "รีเซ็ตอุปกรณ์..."
#define TR_ALTITUDE                    "ความสูง"
#define TR_SCALE                       "สเกล"
#define TR_VIEW_CHANNELS               "ดูช่อง"
#define TR_VIEW_NOTES                  "ดูบันทึก"
#define TR_ID                          "ID"
#define TR_PRECISION                   "ความละเอียด"
#define TR_RATIO                       "อัตราส่วน"
#define TR_FORMULA                     "สูตร"
#define TR_CELLINDEX                   "ลำดับเซลล์"
#define TR_LOGS                        "บันทึกข้อมูล"
#define TR_OPTIONS                     "ตัวเลือก"
#define TR_FIRMWARE_OPTIONS            BUTTON("ตัวเลือกเฟิร์มแวร์")

#define TR_ALTSENSOR                   "เซ็นเซอร์ความสูง"
#define TR_CELLSENSOR                  "เซ็นเซอร์เซลล์"
#define TR_GPSSENSOR                   "เซ็นเซอร์ GPS"
#define TR_GYRO                        "ไจโร"
#define TR_CURRENTSENSOR               "เซ็นเซอร์"
#define TR_AUTOOFFSET                  "ออฟเซ็ตอัตโนมัติ"
#define TR_ONLYPOSITIVE                "ค่าบวก"
#define TR_FILTER                      "ตัวกรอง"
#define TR_TELEMETRYFULL               TR("All slots full!", "ช่องเทเลเมทรีเต็มแล้ว!")
#define TR_IGNORE_INSTANCE             TR("ไม่แยกหมายเลข", "ไม่สนใจหมายเลขเซนเซอร์")
#define TR_SHOW_INSTANCE_ID            "แสดงหมายเลขเซนเซอร์"
#define TR_DISCOVER_SENSORS            "ค้นหาใหม่"
#define TR_STOP_DISCOVER_SENSORS       "หยุด"
#define TR_DELETE_ALL_SENSORS          "ลบทั้งหมด"
#define TR_CONFIRMDELETE               "ต้องการ " LCDW_128_LINEBREAK "ลบทั้งหมด?"
#define TR_SELECT_WIDGET               "เลือกวิดเจ็ต"
#define TR_WIDGET_FULLSCREEN           "เต็มหน้าจอ"
#define TR_REMOVE_WIDGET               "เอาวิดเจ็ตออก"
#define TR_WIDGET_SETTINGS             "การตั้งค่าวิดเจ็ต"
#define TR_REMOVE_SCREEN               "เอาหน้าจอออก"
#define TR_SETUP_WIDGETS               "ตั้งค่าวิดเจ็ต"
#define TR_THEME                       "ธีม"
#define TR_LAYOUT                      "เลย์เอาต์"
#define TR_TEXT_COLOR                  "สีข้อความ"
#define TR_MENU_INPUTS                 CHAR_INPUT "อินพุต"
#define TR_MENU_LUA                    CHAR_LUA "สคริปต์ Lua"
#define TR_MENU_STICKS                 CHAR_STICK "แกน"
#define TR_MENU_POTS                   CHAR_POT "ปุ่มหมุน"
#define TR_MENU_MIN                    CHAR_FUNCTION "MIN"
#define TR_MENU_MAX                    CHAR_FUNCTION "MAX"
#define TR_MENU_HELI                   CHAR_CYC "ไซคลิก"
#define TR_MENU_TRIMS                  CHAR_TRIM "ทริม"
#define TR_MENU_SWITCHES               CHAR_SWITCH "สวิตช์"
#define TR_MENU_LOGICAL_SWITCHES       CHAR_SWITCH "สวิตช์ลอจิก"
#define TR_MENU_TRAINER                CHAR_TRAINER "เทรนเนอร์"
#define TR_MENU_CHANNELS               CHAR_CHANNEL "ช่อง"
#define TR_MENU_GVARS                  CHAR_SLIDER "ตัวแปรส่วนกลาง"
#define TR_MENU_TELEMETRY              CHAR_TELEMETRY "เทเลเมทรี"
#define TR_MENU_DISPLAY                "การแสดงผล"
#define TR_MENU_OTHER                  "อื่นๆ"
#define TR_MENU_INVERT                 "กลับค่า"
#define TR_AUDIO_MUTE                  TR("Audio mute","ปิดเสียงเมื่อไม่มีเสียง")
#define TR_PWM_OUTPUT                  "เอาต์พุต PWM"
#define TR_JITTER_FILTER               "ตัวกรอง ADC"
#define TR_DEAD_ZONE                   "เดดโซน"
#define TR_RTC_CHECK                   TR("Check RTC", "ตรวจแรงดัน RTC")
#define TR_AUTH_FAILURE                "ยืนยันตัวตนล้มเหลว"
#define TR_RACING_MODE                 "โหมดเรซซิ่ง"

#define TR_USE_THEME_COLOR              "ใช้สีของธีม"

#define TR_ADD_ALL_TRIMS_TO_SUBTRIMS    "เพิ่มทริมทั้งหมด ไปยังซับทริม"
#define TR_DUPLICATE                    "ทำสำเนา"
#define TR_ACTIVATE                     "ตั้งเป็นใช้งาน"
#define TR_COLOR_PICKER                 "ตัวเลือกสี"
#define TR_FIXED                        "คงที่"
#define TR_EDIT_THEME_DETAILS           "แก้ไขรายละเอียดธีม"
#define TR_THEME_COLOR_PRIMARY1        "หลัก1"
#define TR_THEME_COLOR_PRIMARY2        "หลัก2"
#define TR_THEME_COLOR_PRIMARY3        "หลัก3"
#define TR_THEME_COLOR_SECONDARY1      "รอง1"
#define TR_THEME_COLOR_SECONDARY2      "รอง2"
#define TR_THEME_COLOR_SECONDARY3      "รอง3"
#define TR_THEME_COLOR_FOCUS           "โฟกัส"
#define TR_THEME_COLOR_EDIT            "แก้ไข"
#define TR_THEME_COLOR_ACTIVE          "ใช้งาน"
#define TR_THEME_COLOR_WARNING         "คำเตือน"
#define TR_THEME_COLOR_DISABLED        "ปิดใช้"
#define TR_THEME_COLOR_QM_BG           "พื้นหลังเมนูด่วน"
#define TR_THEME_COLOR_QM_FG           "ตัวอักษรเมนูด่วน"
#define TR_THEME_COLOR_CUSTOM          "กำหนดเอง"
#define TR_THEME_CHECKBOX              "ช่องทำเครื่องหมาย"
#define TR_THEME_ACTIVE                "ใช้งาน"
#define TR_THEME_REGULAR               "ปกติ"
#define TR_THEME_WARNING               "คำเตือน"
#define TR_THEME_DISABLED              "ปิดใช้"
#define TR_THEME_EDIT                  "แก้ไข"
#define TR_THEME_FOCUS                 "โฟกัส"
#define TR_AUTHOR                       "ผู้สร้าง"
#define TR_DESCRIPTION                  "คำอธิบาย"
#define TR_SAVE                         "บันทึก"
#define TR_CANCEL                       "ยกเลิก"
#define TR_EDIT_THEME                   "แก้ไขธีม"
#define TR_DETAILS                      "รายละเอียด"

// Voice in native language
#define TR_VOICE_ENGLISH                "อังกฤษ"
#define TR_VOICE_CHINESE                "จีน"
#define TR_VOICE_CZECH                  "เช็ก"
#define TR_VOICE_DANISH                 "เดนมาร์ก"
#define TR_VOICE_DEUTSCH                "เยอรมัน"
#define TR_VOICE_DUTCH                  "ดัตช์"
#define TR_VOICE_ESPANOL                "สเปน"
#define TR_VOICE_FINNISH                "ฟินแลนด์"
#define TR_VOICE_FRANCAIS               "ฝรั่งเศส"
#define TR_VOICE_HUNGARIAN              "ฮังการี"
#define TR_VOICE_ITALIANO               "อิตาลี"
#define TR_VOICE_POLISH                 "โปแลนด์"
#define TR_VOICE_PORTUGUES              "โปรตุเกส"
#define TR_VOICE_RUSSIAN                "รัสเซีย"
#define TR_VOICE_SLOVAK                 "สโลวัก"
#define TR_VOICE_SWEDISH                "สวีเดน"
#define TR_VOICE_TAIWANESE              "ไต้หวัน"
#define TR_VOICE_THAI                   "ไทย"
#define TR_VOICE_JAPANESE               "ญี่ปุ่น"
#define TR_VOICE_ARABIC                 "อาหรับ"
#define TR_VOICE_HEBREW                 "ฮีบรู"
#define TR_VOICE_UKRAINIAN              "ยูเครน"
#define TR_VOICE_KOREAN                 "เกาหลี"

#define TR_USBJOYSTICK_LABEL           "จอยสติ๊ก USB"
#define TR_USBJOYSTICK_EXTMODE         "โหมด"
#define TR_VUSBJOYSTICK_EXTMODE_1      "คลาสสิก"
#define TR_VUSBJOYSTICK_EXTMODE_2      "ขั้นสูง"
#define TR_USBJOYSTICK_SETTINGS        BUTTON("การตั้งค่าช่อง")
#define TR_USBJOYSTICK_IF_MODE         TR("If. mode","โหมดอินเทอร์เฟซ")
#define TR_VUSBJOYSTICK_IF_MODE_1      "จอยสติ๊ก"
#define TR_VUSBJOYSTICK_IF_MODE_2      "เกมแพด"
#define TR_VUSBJOYSTICK_IF_MODE_3      "หลายแกน"
#define TR_USBJOYSTICK_CH_MODE         "โหมด"
#define TR_VUSBJOYSTICK_CH_MODE_1      "ไม่มี"
#define TR_VUSBJOYSTICK_CH_MODE_2      "ปุ่ม"
#define TR_VUSBJOYSTICK_CH_MODE_3      "แกน"
#define TR_VUSBJOYSTICK_CH_MODE_4      "Sim"
#define TR_VUSBJOYSTICK_CH_MODE_S_1    "-"
#define TR_VUSBJOYSTICK_CH_MODE_S_2    "B"
#define TR_VUSBJOYSTICK_CH_MODE_S_3    "A"
#define TR_VUSBJOYSTICK_CH_MODE_S_4    "S"
#define TR_USBJOYSTICK_CH_BTNMODE      "โหมดปุ่ม"
#define TR_VUSBJOYSTICK_CH_BTNMODE_1   "ปกติ"
#define TR_VUSBJOYSTICK_CH_BTNMODE_2   "พัลส์"
#define TR_VUSBJOYSTICK_CH_BTNMODE_3   "SWEmu"
#define TR_VUSBJOYSTICK_CH_BTNMODE_4   "เดลตา"
#define TR_VUSBJOYSTICK_CH_BTNMODE_5   "Companion"
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_1 TR("Norm","ปกติ")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_2 TR("Puls","พัลส์")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_3 TR("SWEm","SWEmul")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_4 TR("Delt","เดลตา")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_5 TR("CPN","Companion")
#define TR_USBJOYSTICK_CH_SWPOS        "ตำแหน่ง"
#define TR_VUSBJOYSTICK_CH_SWPOS_1     "กด"
#define TR_VUSBJOYSTICK_CH_SWPOS_2     "2POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_3     "3POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_4     "4POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_5     "5POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_6     "6POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_7     "7POS"
#define TR_VUSBJOYSTICK_CH_SWPOS_8     "8POS"
#define TR_USBJOYSTICK_CH_AXIS         "แกน"
#define TR_VUSBJOYSTICK_CH_AXIS_1      "X"
#define TR_VUSBJOYSTICK_CH_AXIS_2      "Y"
#define TR_VUSBJOYSTICK_CH_AXIS_3      "Z"
#define TR_VUSBJOYSTICK_CH_AXIS_4      "rotX"
#define TR_VUSBJOYSTICK_CH_AXIS_5      "rotY"
#define TR_VUSBJOYSTICK_CH_AXIS_6      "rotZ"
#define TR_VUSBJOYSTICK_CH_AXIS_7      "สไลเดอร์"
#define TR_VUSBJOYSTICK_CH_AXIS_8      "หน้าปัด"
#define TR_VUSBJOYSTICK_CH_AXIS_9      "ล้อ"
#define TR_USBJOYSTICK_CH_SIM          "แกนจำลอง"
#define TR_VUSBJOYSTICK_CH_SIM_1       "Ail"
#define TR_VUSBJOYSTICK_CH_SIM_2       "Ele"
#define TR_VUSBJOYSTICK_CH_SIM_3       "Rud"
#define TR_VUSBJOYSTICK_CH_SIM_4       "Thr"
#define TR_VUSBJOYSTICK_CH_SIM_5       "Acc"
#define TR_VUSBJOYSTICK_CH_SIM_6       "Brk"
#define TR_VUSBJOYSTICK_CH_SIM_7       "Steer"
#define TR_VUSBJOYSTICK_CH_SIM_8       "Dpad"
#define TR_USBJOYSTICK_CH_INVERSION    "กลับทิศ"
#define TR_USBJOYSTICK_CH_BTNNUM       "หมายเลขปุ่ม"
#define TR_USBJOYSTICK_BTN_COLLISION   "!หมายเลขปุ่มซ้ำกัน!"
#define TR_USBJOYSTICK_AXIS_COLLISION  "!แกนซ้ำกัน!"
#define TR_USBJOYSTICK_CIRC_COUTOUT    TR("Circ. cut", "ตัดขอบวงกลม")
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_1 "ไม่มี"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_2 "X-Y, Z-rX"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_3 "X-Y, rX-rY"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_4 "X-Y, Z-rZ"
#define TR_USBJOYSTICK_APPLY_CHANGES   BUTTON("ใช้การเปลี่ยนแปลง")

#define TR_DIGITAL_SERVO          "Servo333HZ"
#define TR_ANALOG_SERVO           "Servo 50HZ"
#define TR_SIGNAL_OUTPUT          "เอาต์พุตสัญญาณ"
#define TR_SERIAL_BUS             "บัสอนุกรม"
#define TR_SYNC                   "ซิงค์"

#define TR_ENABLED_FEATURES       "ฟีเจอร์ที่เปิดใช้"
#define TR_RADIO_MENU_TABS        "เมนูวิทยุ"
#define TR_MODEL_MENU_TABS        "เมนูโมเดล"

#define TR_SELECT_MENU_ALL        "ทั้งหมด"
#define TR_SELECT_MENU_CLR        "ล้าง"
#define TR_SELECT_MENU_INV        "กลับค่า"

#define TR_SORT_ORDERS_1          "ชื่อ A-Z"
#define TR_SORT_ORDERS_2          "ชื่อ Z-A"
#define TR_SORT_ORDERS_3          "ใช้น้อยสุด"
#define TR_SORT_ORDERS_4          "ใช้มากสุด"
#define TR_SORT_MODELS_BY         "เรียงโมเดลตาม"
#define TR_CREATE_NEW             "สร้าง"

#define TR_MIX_SLOW_PREC          TR("Slow prec", "ความละเอียด ช้าขึ้น/ลง")
#define TR_MIX_DELAY_PREC         TR("Delay prec", "ความละเอียด หน่วงขึ้น/ลง")

#define TR_THEME_EXISTS           "มีโฟลเดอร์ธีม ชื่อเดียวกันอยู่แล้ว"

#define TR_DATE_TIME_WIDGET       "วันที่และเวลา"
#define TR_RADIO_INFO_WIDGET      "ข้อมูลวิทยุ"
#define TR_LOW_BATT_COLOR         "แบตต่ำ"
#define TR_MID_BATT_COLOR         "แบตปานกลาง"
#define TR_HIGH_BATT_COLOR        "แบตสูง"

#define TR_WIDGET_SIZE            "ขนาดวิดเจ็ต"

#define TR_DEL_DIR_NOT_EMPTY      "ต้องล้างโฟลเดอร์ ให้ว่างก่อนลบ"

#define TR_KEY_SHORTCUTS          "ปุ่มลัด"
#define TR_CURRENT_SCREEN         "หน้าจอปัจจุบัน"
#define TR_SHORT_PRESS            "กดสั้น"
#define TR_LONG_PRESS             "กดค้าง"
#define TR_OPEN_QUICK_MENU        "เปิดเมนูด่วน"
#define TR_QUICK_MENU_FAVORITES   "รายการโปรดเมนูด่วน"
