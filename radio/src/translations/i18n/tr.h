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

/*
 * Formatting octal codes available in TR_ strings:
 *  \037\x           -sets LCD x-coord (x value in octal)
 *  \036             -newline
 *  \035             -horizontal tab (ARM only)
 *  \001 to \034     -extended spacing (value * FW/2)
 *  \0               -ends current string
 */

// Main menu
#define TR_QM_MANAGE_MODELS             "Model\nYönetimi"
#define TR_QM_MODEL_SETUP               "Model\nAyarı"
#define TR_QM_RADIO_SETUP               "Kumanda\nAyarı"
#define TR_QM_UI_SETUP                  "Arayüz\nAyarı"
#define TR_QM_TOOLS                     "Araçlar"
#define TR_QM_MODEL_SETTINGS            "Model\nAyarları"
#define TR_QM_RADIO_SETTINGS            "Kumanda\nAyarları"
#define TR_QM_FLIGHT_MODES              TR_SFC_AIR("Sürüş\nModları", "Uçuş\nModları")
#define TR_QM_INPUTS                    "Girişler"
#define TR_QM_MIXES                     "Mixler"
#define TR_QM_OUTPUTS                   "Çıkışlar"
#define TR_QM_CURVES                    "Eğriler"
#define TR_QM_GLOBAL_VARS               "Genel\nDeğişkenler"
#define TR_QM_LOGICAL_SW                "Mantıksal\nAnahtarlar"
#define TR_QM_SPEC_FUNC                 "Özel\nİşlevler"
#define TR_QM_CUSTOM_LUA                "Mix\nBetikleri"
#define TR_QM_TELEM                     "Telemetri"
#define TR_QM_GLOB_FUNC                 "Genel\nİşlevler"
#define TR_QM_TRAINER                   "Eğitim"
#define TR_QM_HARDWARE                  "Donanım"
#define TR_QM_ABOUT                     "EdgeTX\nHakkında"
#define TR_QM_THEMES                    "Temalar"
#define TR_QM_TOP_BAR                   "Üst Çubuk"
#define TR_QM_SCREEN_1                  "Ekran 1"
#define TR_QM_SCREEN_2                  "Ekran 2"
#define TR_QM_SCREEN_3                  "Ekran 3"
#define TR_QM_SCREEN_4                  "Ekran 4"
#define TR_QM_SCREEN_5                  "Ekran 5"
#define TR_QM_SCREEN_6                  "Ekran 6"
#define TR_QM_SCREEN_7                  "Ekran 7"
#define TR_QM_SCREEN_8                  "Ekran 8"
#define TR_QM_SCREEN_9                  "Ekran 9"
#define TR_QM_SCREEN_10                 "Ekran 10"
#define TR_QM_ADD_SCREEN                "Ekran\nEkle"
#define TR_QM_APPS                      "Uygulamalar"
#define TR_QM_STORAGE                   "Depolama"
#define TR_QM_RESET                     TR_SFC_AIR("Sürüşü\nSıfırla", "Uçuşu\nSıfırla")
#define TR_QM_CHAN_MON                  "Kanal\nİzleme"
#define TR_QM_LS_MON                    "Mantık\nİzleme"
#define TR_QM_STATS                     "İstatistik"
#define TR_QM_DEBUG                     "Hata Ayıkla"
#define TR_MAIN_MODEL_SETTINGS          "Model Ayarları"
#define TR_MAIN_RADIO_SETTINGS          "Kumanda Ayarları"
#define TR_MAIN_MENU_MANAGE_MODELS      "Modelleri Yönet"
#define TR_MAIN_MENU_MODEL_NOTES        "Model Notları"
#define TR_MAIN_MENU_CHANNEL_MONITOR    "Kanal İzleme"
#define TR_MONITOR_SWITCHES             TR("Mantıksal anahtarlar", "Mantıksal anahtarları izle")
#define TR_MAIN_MENU_MODEL_SETTINGS     "Model Ayarı"
#define TR_MAIN_MENU_RADIO_SETTINGS     "Kumanda Ayarı"
#define TR_MAIN_MENU_SCREEN_SETTINGS    "Arayüz Ayarı"
#define TR_MAIN_MENU_STATISTICS         "İstatistik"
#define TR_MAIN_MENU_ABOUT_EDGETX       "EdgeTX Hakkında"
#define TR_MAIN_VIEW_X                  "Ekran "
#define TR_MAIN_MENU_THEMES             "Temalar"
#define TR_MAIN_MENU_APPS               "Uygulamalar"
#define TR_MENUHELISETUP                TR_BW_COL("HELİ AYARI", "Heli Ayarları")
#define TR_MENUFLIGHTMODES              TR_SFC_AIR(TR_BW_COL("SÜRÜŞ MODLARI", "Sürüş Modları"), TR_BW_COL("UÇUŞ MODLARI", "Uçuş Modları"))
#define TR_MENUFLIGHTMODE               TR_SFC_AIR("SÜRÜŞ MODU", "UÇUŞ MODU")
#define TR_MENUINPUTS                   TR_BW_COL("GİRİŞLER", "Girişler")
#define TR_MENULIMITS                   TR_BW_COL("ÇIKIŞLAR", "Çıkışlar")
#define TR_MENUCURVES                   TR_BW_COL("EĞRİLER", "Eğriler")
#define TR_MIXES                        TR_BW_COL("MIXLER", "Mixler")
#define TR_MENU_GLOBAL_VARS             "Genel Değişkenler"
#define TR_MENULOGICALSWITCHES          TR_BW_COL("MANTIKSAL ANAHT.", "Mantıksal Anahtarlar")
#define TR_MENUCUSTOMFUNC               TR_BW_COL("ÖZEL İŞLEVLER", "Özel İşlevler")
#define TR_MENUCUSTOMSCRIPTS            TR_BW_COL("MIX BETİKLERİ", "Mix Betikleri")
#define TR_MENUTELEMETRY                TR_BW_COL("TELEMETRİ", "Telemetri")
#define TR_MENUSPECIALFUNCS             TR_BW_COL("GENEL İŞLEVLER", "Genel İşlevler")
#define TR_MENUTRAINER                  TR_BW_COL("EĞİTİM", "Eğitim")
#define TR_HARDWARE                     TR_BW_COL("DONANIM", "Donanım")
#define TR_USER_INTERFACE               "Üst Çubuk"
#define TR_SD_CARD                      TR_BW_COL("SD KART", "Depolama")
#define TR_DEBUG                        "Hata Ayıkla"
#define TR_MENU_RADIO_SWITCHES          TR_BW_COL("ANAHTARLAR", "Anahtar Testi")
#define TR_MENUCALIBRATION              TR_BW_COL("KALİBRASYON", "Kalibrasyon")
#define TR_FUNCTION_SWITCHES            "Özel anahtarlar"
// End Main menu

#define TR_MINUTE_SINGULAR            "dakika"
#define TR_MINUTE_PLURAL1             "dakika"
#define TR_MINUTE_PLURAL2             "dakika"

#define TR_OFFON_1                     TR_BW_COL("KPL", "Kapalı")
#define TR_OFFON_2                     TR_BW_COL("AÇK", "Açık")
#define TR_MMMINV_1                    "---"
#define TR_MMMINV_2                    "TERS"
#define TR_VBEEPMODE_1                 "Sessiz"
#define TR_VBEEPMODE_2                 "Uyarı"
#define TR_VBEEPMODE_3                 "Tuşsuz"
#define TR_VBEEPMODE_4                 "Tümü"
#define TR_VBLMODE_1                   TR_BW_COL("KPL", "Kapalı")
#define TR_VBLMODE_2                   "Tuş"
#define TR_VBLMODE_3                   TR("Kol", "Kontroller")
#define TR_VBLMODE_4                   "İkisi"
#define TR_VBLMODE_5                   TR_BW_COL("AÇK", "Açık")
#define TR_TRNMODE_1                   TR_BW_COL("KPL", "Kapalı")
#define TR_TRNMODE_2                   TR("+=","Ekle")
#define TR_TRNMODE_3                   TR(":=","Değiştir")
#define TR_TRNCHN_1                    "CH1"
#define TR_TRNCHN_2                    "CH2"
#define TR_TRNCHN_3                    "CH3"
#define TR_TRNCHN_4                    "CH4"

#define TR_AUX_SERIAL_MODES_1          TR_BW_COL("KPL", "Kapalı")
#define TR_AUX_SERIAL_MODES_2          "Tel. aktar"
#define TR_AUX_SERIAL_MODES_3          "Tel. girişi"
#define TR_AUX_SERIAL_MODES_4          TR("SBUS ters", "SBUS Eğitim ters")
#define TR_AUX_SERIAL_MODES_5          "SBUS Eğitim"
#define TR_AUX_SERIAL_MODES_6          "LUA"
#define TR_AUX_SERIAL_MODES_7          "CLI"
#define TR_AUX_SERIAL_MODES_8          "GPS"
#define TR_AUX_SERIAL_MODES_9          "Hata Ayıkla"
#define TR_AUX_SERIAL_MODES_10         "SpaceMouse"
#define TR_AUX_SERIAL_MODES_11         "Harici modül"
#define TR_GLOBAL                      "Genel"
#define TR_SWTYPES_1                   "Yok"
#define TR_SWTYPES_2                   "Yaylı"
#define TR_SWTYPES_3                   "2 kon."
#define TR_SWTYPES_4                   "3 kon."
#define TR_SWTYPES_5                   TR_GLOBAL
#define TR_POTTYPES_1                  "Yok"
#define TR_POTTYPES_2                  "Pot"
#define TR_POTTYPES_3                  TR("Çentik", "Çentikli pot")
#define TR_POTTYPES_4                  "Sürgü"
#define TR_POTTYPES_5                  TR("Çok kon.","Çok konumlu anahtar")
#define TR_POTTYPES_6                  "X ekseni"
#define TR_POTTYPES_7                  "Y ekseni"
#define TR_POTTYPES_8                  "Anahtar"
#define TR_VPERSISTENT_1               TR_BW_COL("KPL", "Kapalı")
#define TR_VPERSISTENT_2               "Uçuş"
#define TR_VPERSISTENT_3               "Elle sıfırla"
#define TR_COUNTRY_CODES_1             TR("ABD","Amerika")
#define TR_COUNTRY_CODES_2             TR("JP","Japonya")
#define TR_COUNTRY_CODES_3             TR("AB","Avrupa")
#define TR_USBMODES_1                  "Sor"
#define TR_USBMODES_2                  TR("Joystick","Oyun kolu")
#define TR_USBMODES_3                  TR("SD kart","Depolama")
#define TR_USBMODES_4                  "Seri"
#define TR_MODEL_USBMODES_1            TR_GLOBAL
#define TR_MODEL_USBMODES_2            TR_USBMODES_1
#define TR_MODEL_USBMODES_3            TR_USBMODES_2
#define TR_MODEL_USBMODES_4            TR_USBMODES_3
#define TR_MODEL_USBMODES_5            TR_USBMODES_4
#define TR_JACK_MODES_1                "Sor"
#define TR_JACK_MODES_2                "Ses"
#define TR_JACK_MODES_3                "Eğitim"

#define TR_SBUS_INVERSION_VALUES_1     "normal"
#define TR_SBUS_INVERSION_VALUES_2     "düz"
#define TR_MULTI_CUSTOM                "Özel"
#define TR_VTRIMINC_1                  TR("Expo","Üstel")
#define TR_VTRIMINC_2                  TR("Hassas","Çok ince")
#define TR_VTRIMINC_3                  "İnce"
#define TR_VTRIMINC_4                  "Orta"
#define TR_VTRIMINC_5                  "Kaba"
#define TR_VDISPLAYTRIMS_1             "Hayır"
#define TR_VDISPLAYTRIMS_2             "Değiştir"
#define TR_VDISPLAYTRIMS_3             "Evet"
#define TR_VBEEPCOUNTDOWN_1            "Sessiz"
#define TR_VBEEPCOUNTDOWN_2            "Bip"
#define TR_VBEEPCOUNTDOWN_3            "Sesli"
#define TR_VBEEPCOUNTDOWN_4            "Titreşim"
#define TR_VBEEPCOUNTDOWN_5            TR("B+T","Bip ve titreşim")
#define TR_VBEEPCOUNTDOWN_6            TR("S+T","Ses ve titreşim")
#define TR_COUNTDOWNVALUES_1           "5sn"
#define TR_COUNTDOWNVALUES_2           "10sn"
#define TR_COUNTDOWNVALUES_3           "20sn"
#define TR_COUNTDOWNVALUES_4           "30sn"
#define TR_VVARIOCENTER_1              "Ton"
#define TR_VVARIOCENTER_2              "Sessiz"
#define TR_CURVE_TYPES_1               "Standart"
#define TR_CURVE_TYPES_2               "Özel"

#define TR_ADCFILTERVALUES_1           TR_GLOBAL
#define TR_ADCFILTERVALUES_2           "Kapalı"
#define TR_ADCFILTERVALUES_3           "Açık"

#define TR_VCURVETYPE_1                "Fark"
#define TR_VCURVETYPE_2                "Expo"
#define TR_VCURVETYPE_3                "İşlev"
#define TR_VCURVETYPE_4                "Özel"
#define TR_VMLTPX_1                    "Ekle"
#define TR_VMLTPX_2                    "Çarp"
#define TR_VMLTPX_3                    "Değiştir"

#define TR_CSWTIMER                    TR("Say", "Sayaç")
#define TR_CSWSTICKY                   "Kilit"
#define TR_CSWSTAY                     "Kenar"

#define TR_SF_TRAINER                  "Eğitim"
#define TR_SF_INST_TRIM                "Anlık Trim"
#define TR_SF_RESET                    "Sıfırla"
#define TR_SF_SET_TIMER                "Ayarla"
#define TR_SF_VOLUME                   TR("Ses", "Ses düzeyi")
#define TR_SF_FAILSAFE                 TR("Failsafe", "Failsafe ayarla")
#define TR_SF_RANGE_CHECK              TR("Menzil", "Menzil testi")
#define TR_SF_MOD_BIND                 TR("Eşleştir", "Modülü eşleştir")
#define TR_SF_RGBLEDS                  "RGB LED"

#define TR_SOUND                       "Ses çal"
#define TR_PLAY_TRACK                  TR("Dosya çal", "Ses dosyası çal")
#define TR_PLAY_VALUE                  TR("Değer oku","Değeri oku")
#define TR_SF_HAPTIC                   "Titreşim"
#define TR_SF_PLAY_SCRIPT              TR("Lua", "Lua betiği")
#define TR_SF_BG_MUSIC                 "Müzik"
#define TR_SF_BG_MUSIC_PAUSE           "Müzik ||"
#define TR_SF_LOGS                     "SD kaydı"
#define TR_ADJUST_GVAR                 "Değiştir"
#define TR_SF_BACKLIGHT                "Arka ışık"
#define TR_SF_VARIO                    "Varyo"
#define TR_SF_TEST                     "Test"

#define TR_SF_SAFETY                   TR_BW_COL("Sabitle", "Kanala değer ata")

#define TR_SF_SCREENSHOT               TR_BW_COL("Ekr. resmi", "Ekran görüntüsü")
#define TR_SF_RACING_MODE              "Yarış modu"
#define TR_SF_DISABLE_TOUCH            TR("Dok. kapat", "Dokunmatiği kapat")
#define TR_SF_DISABLE_KEYS             "Tuş kilidi"
#define TR_SF_DISABLE_AUDIO_AMP        TR("Amfi kapat", "Amfiyi kapat")
#define TR_SF_SET_SCREEN               TR_BW_COL("Ekran seç", "Ana ekranı seç")
#define TR_SF_PUSH_CUST_SWITCH         TR_BW_COL(TR("Ö.An.bas", "Ö.An. bas"), "Özel anahtara bas")
#define TR_SF_LCD_TO_VIDEO             "LCD'yi aktar"

#define TR_FSW_RESET_TELEM             TR("Tele", "Telemetri")
#define TR_FSW_RESET_TRIMS             "Trimler"
#define TR_FSW_RESET_TIMERS_1          "Say1"
#define TR_FSW_RESET_TIMERS_2          "Say2"
#define TR_FSW_RESET_TIMERS_3          "Say3"

#define TR_VFSWRESET_1                 TR_FSW_RESET_TIMERS_1
#define TR_VFSWRESET_2                 TR_FSW_RESET_TIMERS_2
#define TR_VFSWRESET_3                 TR_FSW_RESET_TIMERS_3
#define TR_VFSWRESET_4                 TR("Tümü","Uçuş")
#define TR_VFSWRESET_5                 TR_FSW_RESET_TELEM
#define TR_VFSWRESET_6                 TR_FSW_RESET_TRIMS

#define TR_FUNCSOUNDS_1                TR("Bp1","Bip1")
#define TR_FUNCSOUNDS_2                TR("Bp2","Bip2")
#define TR_FUNCSOUNDS_3                TR("Bp3","Bip3")
#define TR_FUNCSOUNDS_4                TR("Uyr1","Uyar1")
#define TR_FUNCSOUNDS_5                TR("Uyr2","Uyar2")
#define TR_FUNCSOUNDS_6                "Cik"
#define TR_FUNCSOUNDS_7                TR("Tak","Tak tak")
#define TR_FUNCSOUNDS_8                "Tik"
#define TR_FUNCSOUNDS_9                TR("Srn","Siren")
#define TR_FUNCSOUNDS_10               "Zil"
#define TR_FUNCSOUNDS_11               "Uzay"
#define TR_FUNCSOUNDS_12               TR("Rbt","Robot")
#define TR_FUNCSOUNDS_13               "Kuş"
#define TR_FUNCSOUNDS_14               "Ta da"
#define TR_FUNCSOUNDS_15               TR("Cır","Cırcır")
#define TR_FUNCSOUNDS_16               TR("Alrm","Alarm")

#define TR_VUNITSSYSTEM_1              "Metrik"
#define TR_VUNITSSYSTEM_2              TR("Emp.","Emperyal")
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
#define TR_VTELEMUNIT_36               "sa"
#define TR_VTELEMUNIT_37               "dk"
#define TR_VTELEMUNIT_38               "sn"

#define TR_VTELEMSCREENTYPE_1          "Yok"
#define TR_VTELEMSCREENTYPE_2          "Sayı"
#define TR_VTELEMSCREENTYPE_3          "Çubuk"
#define TR_VTELEMSCREENTYPE_4          "Betik"
#define TR_GPSFORMAT_1                 "DMS"
#define TR_GPSFORMAT_2                 "NMEA"


#define TR_VSWASHTYPE_1                "---"
#define TR_VSWASHTYPE_2                "120"
#define TR_VSWASHTYPE_3                "120X"
#define TR_VSWASHTYPE_4                "140"
#define TR_VSWASHTYPE_5                "90"

#define TR_STICK_NAMES0                "Rud"
#define TR_STICK_NAMES1                "Ele"
#define TR_STICK_NAMES2                "Gaz"
#define TR_STICK_NAMES3                "Ail"
#define TR_SURFACE_NAMES0              "ST"
#define TR_SURFACE_NAMES1              "TH"

#define TR_ON_ONE_SWITCHES_1           TR_BW_COL("AÇK", "Açık")
#define TR_ON_ONE_SWITCHES_2           TR_BW_COL("Bir", "Bir kez")

#define TR_HATSMODE                    "Hat modu"
#define TR_HATSOPT_1                   "Yalnız Trim"
#define TR_HATSOPT_2                   "Yalnız tuş"
#define TR_HATSOPT_3                   "Seçimli"
#define TR_HATSOPT_4                   TR_GLOBAL
#define TR_HATSMODE_TRIMS              "Hat modu: Trim"
#define TR_HATSMODE_KEYS               "Hat modu: Tuş"
#define TR_HATSMODE_KEYS_HELP          "Sol taraf:\n"\
                                       "   Sağ = MDL\n"\
                                       "   Yukarı = SYS\n"\
                                       "   Aşağı = TELE\n"\
                                       "\n"\
                                       "Sağ taraf:\n"\
                                       "   Sol = PAGE<\n"\
                                       "   Sağ = PAGE>\n"\
                                       "   Yukarı = ÖNCEKİ/ARTIR\n"\
                                       "   Aşağı = SONRAKİ/AZALT"

#define TR_ROTARY_ENC_OPT_1       "Normal"
#define TR_ROTARY_ENC_OPT_2       "Ters"
#define TR_ROTARY_ENC_OPT_3       "V-I H-N"
#define TR_ROTARY_ENC_OPT_4       "V-I H-A"
#define TR_ROTARY_ENC_OPT_5       "V-N E-I"

#define TR_IMU_VSRCRAW_1             "EğX"
#define TR_IMU_VSRCRAW_2             "EğY"
#define TR_IMU_VSRCRAW_3             "İvme"

#define TR_CYC_VSRCRAW_1             "CYC1"
#define TR_CYC_VSRCRAW_2             "CYC2"
#define TR_CYC_VSRCRAW_3             "CYC3"

#define TR_SRC_BATT                    "Pil"
#define TR_SRC_BAT_CURRENT             "PilI"
#define TR_SRC_BAT_POWER               "PilP"
#define TR_SRC_TIME                    "Saat"
#define TR_SRC_GPS                     "GPS"
#define	TR_SRC_LIGHT                    "Ortam ışığı"
#define TR_SRC_TIMER                   "Say"

#define TR_VTMRMODES_1                 TR_BW_COL("KPL", "Kapalı")
#define TR_VTMRMODES_2                 TR_BW_COL("AÇK", "Açık")
#define TR_VTMRMODES_3                 "Başl"
#define TR_VTMRMODES_4                 "THs"
#define TR_VTMRMODES_5                 "TH%"
#define TR_VTMRMODES_6                 "THt"
#define TR_VTRAINER_MASTER_OFF         TR_BW_COL("KPL", "Kapalı")
#define TR_VTRAINER_MASTER_JACK        "Eğitmen/Jak"
#define TR_VTRAINER_SLAVE_JACK         "Öğrenci/Jak"
#define TR_VTRAINER_MASTER_SBUS_MODULE "Eğitmen/SBUS modül"
#define TR_VTRAINER_MASTER_CPPM_MODULE "Eğitmen/CPPM modül"
#define TR_VTRAINER_MASTER_BATTERY     "Eğitmen/Seri"
#define TR_VTRAINER_BLUETOOTH_1        "Eğitmen/" TR("BT","Bluetooth")
#define TR_VTRAINER_BLUETOOTH_2        "Öğrenci/" TR("BT","Bluetooth")
#define TR_VTRAINER_MULTI              "Eğitmen/Multi"
#define TR_VTRAINER_CRSF               "Eğitmen/CRSF"
#define TR_VFAILSAFE_1                 "Ayarsız"
#define TR_VFAILSAFE_2                 "Tut"
#define TR_VFAILSAFE_3                 "Özel"
#define TR_VFAILSAFE_4                 "Darbe yok"
#define TR_VFAILSAFE_5                 "Alıcı"
#define TR_VSENSORTYPES_1              "Özel"
#define TR_VSENSORTYPES_2              "Hesaplanan"
#define TR_VFORMULAS_1                 "Topla"
#define TR_VFORMULAS_2                 "Ortalama"
#define TR_VFORMULAS_3                 "En az"
#define TR_VFORMULAS_4                 "En çok"
#define TR_VFORMULAS_5                 "Çarp"
#define TR_VFORMULAS_6                 "Birikimli"
#define TR_VFORMULAS_7                 "Hücre"
#define TR_VFORMULAS_8                 "Tüketim"
#define TR_VFORMULAS_9                 "Mesafe"
#define TR_VPREC_1                     "0.--"
#define TR_VPREC_2                     "0.0 "
#define TR_VPREC_3                     "0.00"
#define TR_VCELLINDEX_1                "En düşük"
#define TR_VCELLINDEX_2                "1"
#define TR_VCELLINDEX_3                "2"
#define TR_VCELLINDEX_4                "3"
#define TR_VCELLINDEX_5                "4"
#define TR_VCELLINDEX_6                "5"
#define TR_VCELLINDEX_7                "6"
#define TR_VCELLINDEX_8                "7"
#define TR_VCELLINDEX_9                "8"
#define TR_VCELLINDEX_10               "En yüksek"
#define TR_VCELLINDEX_11               "Fark"
#define TR_SUBTRIMMODES_1              CHAR_DELTA " (yalnız orta)"
#define TR_SUBTRIMMODES_2              "= (simetrik)"
#define TR_TIMER_DIR_1                 TR("Kalan", "Kalanı göster")
#define TR_TIMER_DIR_2                 TR("Geçen", "Geçeni göster")

#define TR_FONT_SIZES_1                "STD"
#define TR_FONT_SIZES_2                "KALIN"
#define TR_FONT_SIZES_3                "XXS"
#define TR_FONT_SIZES_4                "XS"
#define TR_FONT_SIZES_5                "L"
#define TR_FONT_SIZES_6                "XL"
#define TR_FONT_SIZES_7                "XXL"
#define TR_FONT_SIZES_8                "LXL"

#define TR_ENTER                       "[ENTER]"
#define TR_OK                          TR_BW_COL(TR("\010\010\010[OK]", "\010\010\010\010\010[OK]"), "Tamam")
#define TR_EXIT                        TR_BW_COL("ÇIK", "RTN")

#define TR_YES                         "Evet"
#define TR_NO                          "Hayır"
#define TR_DELETEMODEL                 "MODELİ SİL"
#define TR_COPYINGMODEL                "Model kopyalanıyor"
#define TR_MOVINGMODEL                 "Model taşınıyor"
#define TR_LOADINGMODEL                "Model yükleniyor"
#define TR_UNLABELEDMODEL              "Etiketsiz"
#define TR_NAME                        "Ad"
#define TR_MODELNAME                   "Model adı"
#define TR_PHASENAME                   "Mod adı"
#define TR_MIXNAME                     "Mix adı"
#define TR_INPUTNAME                   TR("Giriş", "Giriş adı")
#define TR_EXPONAME                    TR("Ad", "Satır adı")
#define TR_BITMAP                      "Model resmi"
#define TR_NO_PICTURE                  "Resim yok"
#define TR_TIMER                       TR("Sayaç", "Sayaç ")
#define TR_NO_TIMERS                   "Sayaç yok"
#define TR_START                       "Başlat"
#define TR_NEXT                        "İleri"
#define TR_ELIMITS                     TR("Ek sınır", "Geniş sınırlar")
#define TR_ETRIMS                      TR("Ek Trim", "Geniş Trim")
#define TR_TRIMINC                     "Trim adımı"
#define TR_DISPLAY_TRIMS               TR("Trimler", "Trimleri göster")
#define TR_TTRACE                      TR("Gaz kayn.", "Gaz kaynağı")
#define TR_TTRIM                       TR("Röl. Trim", "Yalnız rölantide")
#define TR_TTRIM_SW                    TR("Trim an.", "Trim anahtarı")
#define TR_BEEPCTR                     TR("Orta bip", "Ortada bip sesi")
#define TR_PROTOCOL                    TR("Proto", "Protokol")
  #define TR_PPMFRAME                  TR("PPM süre", "PPM çerçevesi")
  #define TR_REFRESHRATE               TR("Yenile", "Yenileme hızı")
  #define TR_WARN_BATTVOLTAGE         TR("Çıkış VBAT: ", "Uyarı: Çıkış gerilimi VBAT: ")
#define TR_WARN_5VOLTS                 "Uyarı: Çıkış 5 volt!"
#define TR_MS                          "ms"
#define TR_SWITCH                      "Anahtar"
#define TR_FS_COLOR_LIST_1             "Özel"
#define TR_FS_COLOR_LIST_2             "Kapalı"
#define TR_FS_COLOR_LIST_3             "Beyaz"
#define TR_FS_COLOR_LIST_4             "Kırmızı"
#define TR_FS_COLOR_LIST_5             "Yeşil"
#define TR_FS_COLOR_LIST_6             "Sarı"
#define TR_FS_COLOR_LIST_7             "Turuncu"
#define TR_FS_COLOR_LIST_8             "Mavi"
#define TR_FS_COLOR_LIST_9             "Pembe"
#define TR_GROUP                       "Grup"
#define TR_GROUP_ALWAYS_ON             "Hep açık"
#define TR_LUA_OVERRIDE                "Lua değiştirebilsin"
#define TR_LAST                        "Son"
#define TR_MORE_INFO                   "Ayrıntılar"
#define TR_SWITCH_TYPE                 "Tür"
#define TR_SWITCH_STARTUP              "Açılış"
#define TR_SWITCH_GROUP                "Grup"
#define TR_SF_SWITCH                   "Tetik"
#define TR_TRIMS                       "Trimler"
#define TR_FADEIN                      "Giriş süresi"
#define TR_FADEOUT                     "Çıkış süresi"
#define TR_CHECKTRIMS                  TR("\006Trim\012kontrolü", "Mod Trimlerini denetle")
#define TR_SWASHTYPE                   "Swash tipi"
#define TR_COLLECTIVE                  TR("Kolektif", "Kolektif açı kaynağı")
#define TR_AILERON                     TR("Yanal", "Yanal döngüsel kaynak")
#define TR_ELEVATOR                    TR("Boyuna", "Boyuna döngüsel kaynak")
#define TR_SWASHRING                   "Swash halkası"
#define TR_MODE                        "Mod"
#define TR_LEFT_STICK                  "Sol"
#define TR_SUBTYPE                     "Alt tür"
#define TR_NOFREEEXPO                  "Expo yeri yok!"
#define TR_NOFREEMIXER                 "Mix yeri yok!"
#define TR_SOURCE                       "Kaynak"
#define TR_WEIGHT                      "Ağırlık"
#define TR_SIDE                        "Taraf"
#define TR_OFFSET                       "Ofset"
#define TR_TRIM                        "Trim"
#define TR_CURVE                       "Eğri"
#define TR_FLMODE                      TR("Mod", "Modlar")
#define TR_MIXWARNING                  "Uyarı"
#define TR_OFF                         TR_BW_COL("KPL", "Kapalı")
#define TR_ANTENNA                     "Anten"
#define TR_NO_INFORMATION              "Bilgi yok"
#define TR_MULTPX                      "Birleştir"
#define TR_DELAYDOWN                   TR("Gecik. -", "Azalış gecikmesi")
#define TR_DELAYUP                     TR("Gecik. +", "Artış gecikmesi")
#define TR_SLOWDOWN                    TR("Yavaş -", "Azalış süresi")
#define TR_SLOWUP                      TR("Yavaş +", "Artış süresi")
#define TR_CV                          "CV"
#define TR_GV                          TR("G", "GV")
#define TR_RANGE                       "Aralık"
#define TR_CENTER                      "Orta"
#define TR_ALARM                       "Uyarı"
#define TR_BLADES                      "Pal/Kutup"
#define TR_SCREEN                      "Ekran\001"
#define TR_SOUND_LABEL                 "Ses"
#define TR_LENGTH                      "Süre"
#define TR_BEEP_LENGTH                 "Bip süresi"
#define TR_BEEP_PITCH                  "Bip tonu"
#define TR_HAPTIC_LABEL                "Titreşim"
#define TR_STRENGTH                    "Şiddet"
#define TR_IMU_LABEL                   "IMU"
#define TR_IMU_OFFSET                  "Ofset"
#define TR_IMU_MAX                     "En çok"
#define TR_CONTRAST                    "Kontrast"
#define TR_ALARMS_LABEL                "Uyarılar"
#define TR_BATTERY_RANGE               TR("Pil aralığı", "Pil gösterge aralığı")
#define TR_BATTERYCHARGING             "Şarj oluyor..."
#define TR_BATTERYFULL                 "Pil dolu"
#define TR_CHARGE_DETECTING            "Algılanıyor..."
#define TR_CHARGE_TOPPING_OFF          "Son şarj aşaması"
#define TR_CHARGE_NOT_CHARGING         "Şarj olmuyor"
#define TR_PRESS_RTN_TO_CLOSE          "Kapatmak için RTN"
#define TR_PRESS_RTN_TO_POWER_OFF      "Kapatmak için RTN"
#define TR_BATTERYNONE                 "Yok!"
#define TR_BATTERYWARNING              "Pil zayıf"
#define TR_INACTIVITYALARM             "Hareketsizlik"
#define TR_MEMORYWARNING               "Bellek az"
#define TR_ALARMWARNING                "Ses kapalı"
#define TR_RSSI_SHUTDOWN_ALARM         TR("RSSI uyarısı", "Kapanışta RSSI kontrolü")
#define TR_TRAINER_SHUTDOWN_ALARM      TR("Eğitim uyarısı", "Kapanışta eğitim kontrolü")
#define TR_MODEL_STILL_POWERED         "Model halen açık"
#define TR_TRAINER_STILL_CONNECTED     TR("Eğitim halen açık","Eğitim kablosu takılı")
#define TR_TRAINER_JACK_MODE           "Eğitim kablosu"
#define TR_TRAINER_JACK_MODES_1        "Çapraz"
#define TR_TRAINER_JACK_MODES_2        "Standart"
#define TR_USB_STILL_CONNECTED         "USB halen bağlı"
#define TR_MODEL_SHUTDOWN              "Kapatılsın mı?"
#define TR_PRESS_ENTER_TO_CONFIRM      "Onay için ENTER"
#define TR_THROTTLE_LABEL              "Gaz"
#define TR_THROTTLE_START              TR("Gazla başla", "Gazla başlat")
#define TR_THROTTLEREVERSE             TR("Ters gaz", "Ters")
#define TR_MINUTEBEEP                  TR("Dakika", "Dakika uyarısı")
#define TR_BEEPCOUNTDOWN               "Geri sayım"
#define TR_PERSISTENT                  "Kalıcı"
#define TR_BACKLIGHT_LABEL             "Arka ışık"
#define TR_STATUS_LED                  "Durum LED'i"
#define TR_STATUS_LED_ERROR            "Hata"
#define TR_STATUS_LED_READY            "Hazır"
#define TR_STATUS_LED_EMIT             "Yayında"
#define TR_STATUS_LED_COLORS_1         "Kırmızı"
#define TR_STATUS_LED_COLORS_2         "Yeşil"
#define TR_STATUS_LED_COLORS_3         "Mavi"
#define TR_STATUS                      "Durum"
#define TR_BLONBRIGHTNESS              TR("Parlaklık", "Açıkken parlaklık")
#define TR_BLOFFBRIGHTNESS             TR("Kısık ışık", "Kısılınca parlaklık")
#define TR_KEYS_BACKLIGHT              "Tuş ışığı"
#define TR_BLCOLOR                     "Renk"
#define TR_ONE_LOG_PER_DAY             "Günde bir kayıt"
#define TR_KEY_LOCK_FMT                TR("Kilit %s+%s", "Kilit (%s+%s basılı)")
#define TR_KEYS_LOCKED                 "Tuşlar kilitli"
#define TR_KEYS_LOCKED_FMT             TR_BW_COL("Aç: %s+%s", "Tuşlar kilitli (açmak için %s+%s)")
#define TR_KEYS_UNLOCKED               "Tuş kilidi açıldı"
#define TR_TOUCH_ENABLED               "Dokunmatik açık"
#define TR_TOUCH_DISABLED              "Dokunmatik kapalı"
#define TR_SPLASHSCREEN                TR("Açılış", "Açılış ekranı")
#define TR_PLAY_HELLO                  "Açılış sesi"
#define TR_PWR_ON_DELAY                "Açılış gecik."
#define TR_PWR_OFF_DELAY               "Kapanış gecik."
#define TR_PWR_AUTO_OFF                TR("Oto. kapanma","Otomatik kapanma")
#define TR_PWR_ON_OFF_HAPTIC           TR("Güç titreşimi", "Açılış/kapanış titreşimi")
#define TR_THROTTLE_WARNING            TR("Gaz uyarısı", "Gaz konumu")
#define TR_CUSTOM_THROTTLE_WARNING     TR("Özel kon.", "Özel konum mu?")
#define TR_CUSTOM_THROTTLE_WARNING_VAL "Konum %"
#define TR_SWITCHWARNING               TR("Anahtar", "Anahtar konumları")
#define TR_POTWARNINGSTATE             "Pot ve sürgüler"
#define TR_POTWARNING                  TR("Pot uyarı", "Pot konumları")
#define TR_TIMEZONE                    "Saat dilimi"
#define TR_ADJUST_RTC                  "Saati ayarla"
#define TR_GPS                         "GPS"
#define TR_DEF_CHAN_ORD                TR("Kanal sırası", "Varsayılan kanal sırası")
#define TR_STICKS                      "Eksen"
#define TR_POTS                        "Potlar"
#define TR_SWITCHES                    "Anahtarlar"
#define TR_SWITCHES_DELAY              TR("Ses gecikmesi", "Ses gecikmesi (orta konum)")
#define TR_SLAVE                       "Öğrenci"
#define TR_MULTIPLIER                  "Çarpan"
#define TR_CAL                         "Kal."
#define TR_CALIBRATION                 BUTTON("Kalibrasyon")
#define TR_VTRIM                       "Trim - +"
#define TR_CALIB_DONE                  "Kalibrasyon bitti"
#define TR_MENUTOSTART                 TR_ENTER " İLE BAŞLA"
#define TR_MENUWHENDONE                TR_ENTER " İLE BİTİR"
#define TR_AXISDIR                     "EKSEN YÖNÜ"
#define TR_MENUAXISDIR                 "[ENT uzun] " TR_AXISDIR
#define TR_SETMIDPOINT                 TR_BW_COL(TR_SFC_AIR("POTLARI ORTALA", TR("EKSENLERİ ORTALA", "EKSEN/SÜRGÜ ORTALA")), "EKSEN/SÜRGÜ ORTALA")
#define TR_MOVESTICKSPOTS              TR_BW_COL(TR_SFC_AIR("ST/TH/POT/EKSEN OYNAT", "EKSEN/POT OYNAT"), "EKSEN/POT OYNAT")
#define TR_NODATA                      "VERİ YOK"
#define TR_US                          "us"
#define TR_HZ                          "Hz"
#define TR_TMIXMAXMS                   "Mix azami"
#define TR_FREE_STACK                  "Boş yığın"
#define TR_INT_GPS_LABEL               "Dahili GPS"
#define TR_HEARTBEAT_LABEL             "Nabız"
#define TR_LUA_SCRIPTS_LABEL           "Lua betikleri"
#define TR_FREE_MEM_LABEL              "Boş RAM"
#define TR_DURATION_MS             TR("[D]","Süre(ms): ")
#define TR_INTERVAL_MS             TR("[I]","Aralık(ms): ")
#define TR_MEM_USED_SCRIPT         "Betik(B): "
#define TR_MEM_USED_WIDGET         "Bileşen(B): "
#define TR_MEM_USED_EXTRA          "Ek(B): "
#define TR_STACK_MIX                   "Mix: "
#define TR_STACK_AUDIO                 "Ses: "
#define TR_GPS_FIX_YES                 "Konum var"
#define TR_GPS_FIX_NO                  "Konum yok"
#define TR_GPS_SATS                    "Uydu: "
#define TR_GPS_HDOP                    "Hdop: "
#define TR_STACK_MENU                  "Menü: "
#define TR_TIMER_LABEL                 "Sayaç"
#define TR_THROTTLE_PERCENT_LABEL      "Gaz %"
#define TR_BATT_LABEL                  "Pil"
#define TR_SESSION                     "Oturum"
#define TR_MENUTORESET                 TR_ENTER " ile sıfırla"
#define TR_PPM_TRAINER                 "TR"
#define TR_CH                          "CH"
#define TR_MODEL                       "MODEL"
#define TR_FM                          TR_SFC_AIR("DM", "FM")
#define TR_PRESS_ANY_KEY_TO_SKIP       "Bir tuşla geç"
#define TR_THROTTLE_NOT_IDLE           "Gaz rölantide değil"
#define TR_ALARMSDISABLED              "Uyarılar kapalı"
#define TR_PRESSANYKEY                 TR("\010Bir tuşa bas", "Bir tuşa bas")
#define TR_BAD_RADIO_DATA              "Kumanda verisi bozuk"
#define TR_RADIO_DATA_RECOVERED        TR3("Yedek kullanılıyor","Yedek ayarlar etkin","Ayarlar yedekten geri yüklendi")
#define TR_RADIO_DATA_UNRECOVERABLE    TR3("Ayarlar geçersiz","Geçersiz ayarlar", "Ayarlar okunamadı")
#define TR_STORAGE_FORMAT              "Bellek hazırlanıyor"
#define TR_RADIO_SETUP                 "KUMANDA AYARI"
#define TR_MENUVERSION                 "SÜRÜM"
#define TR_MENU_RADIO_ANALOGS_CALIB    "KALİBRE ANALOG"
#define TR_MENU_RADIO_ANALOGS_RAWLOWFPS "HAM ANALOG (5 Hz)"
#define TR_MENU_FSWITCH                "ÖZEL ANAHTARLAR"
#define   TR_TRIMS2OFFSETS              TR_BW_COL("\006Trim => Subtrim", "Trim => Subtrim")
#define TR_CHANNELS2FAILSAFE           "Kanallar=>Failsafe"
#define TR_CHANNEL2FAILSAFE            "Kanal=>Failsafe"
#define TR_MENUMODELSEL                TR("MODEL SEÇ", "MODEL SEÇİMİ")
#define TR_MENU_MODEL_SETUP            TR("AYAR", "MODEL AYARI")

#define TR_MENULOGICALSWITCH           "MANTIKSAL ANAHTAR"
#define TR_MENUSTAT                    "İSTATİSTİK"
#define TR_MENUDEBUG                   "HATA AYIKLA"
#define TR_MONITOR_CHANNELS            "KANAL %d-%d"
#define TR_MONITOR_OUTPUT_DESC         "Çıkışlar"
#define TR_MONITOR_MIXER_DESC          "Mixler"
  #define TR_RECEIVER_NUM              TR("RX No", "Alıcı no.")
  #define TR_RECEIVER                  "Alıcı"
#define TR_MULTI_RFTUNE                TR("Frek. ayarı", "RF ince frekans ayarı")
#define TR_MULTI_RFPOWER               "RF gücü"
#define TR_MULTI_WBUS                  "Çıkış"
#define TR_MULTI_TELEMETRY             "Telemetri"
#define TR_MULTI_VIDFREQ               TR("Video fr.", "Video frekansı")
#define TR_RF_POWER                    "RF gücü"
#define TR_MULTI_FIXEDID               "Sabit ID"
#define TR_MULTI_OPTION                TR("Seçenek", "Seçenek değeri")
#define TR_MULTI_AUTOBIND              TR("Kn. eşl.", "Kanalda eşleştir")
#define TR_DISABLE_CH_MAP              TR("Eşleme yok", "Kanal eşlemesini kapat")
#define TR_DSMP_ENABLE_AETR            TR("AETR aç", "AETR'yi aç")
#define TR_DISABLE_TELEM               TR("Tel. yok", "Telemetriyi kapat")
#define TR_MULTI_LOWPOWER              TR("Düşük güç", "Düşük güç modu")
#define TR_MULTI_LNA_DISABLE           "LNA kapat"
#define TR_MODULE_TELEMETRY            TR("S.Port", "S.Port bağlantısı")
#define TR_MODULE_TELEM_ON             TR("AÇK", "Etkin")
#define TR_DISABLE_INTERNAL            TR("Dah. RF kes", "Dahili RF'yi kapat")
#define TR_MODULE_NO_SERIAL_MODE       TR("Seri değil", "Seri modda değil")
#define TR_MODULE_NO_INPUT             TR("Giriş yok", "Seri giriş yok")
#define TR_MODULE_NO_TELEMETRY         TR3("Telemetri yok", "MULTI_TELEMETRY yok", "MULTI_TELEMETRY algılanmadı")
#define TR_MODULE_WAITFORBIND          TR("Önce eşleştir", "Protokol için eşleştir")
#define TR_MODULE_BINDING              "Eşleşiyor"
#define TR_MODULE_UPGRADE_ALERT        TR3("Güncelle!", "Modül güncellenmeli", "Modül\ngüncellenmeli")
#define TR_MODULE_UPGRADE              TR("Güncel değil", "Modül güncellemesi önerilir")
#define TR_REBIND                      "Yeniden eşleştir"
#define TR_REG_OK                      "Kayıt tamam"
#define TR_BIND_OK                     "Eşleşti"
#define TR_BINDING_CH1_8_TELEM_ON      "CH1-8 Tel. açık"
#define TR_BINDING_CH1_8_TELEM_OFF     "CH1-8 Tel. kapalı"
#define TR_BINDING_CH9_16_TELEM_ON     "CH9-16 Tel. açık"
#define TR_BINDING_CH9_16_TELEM_OFF    "CH9-16 Tel. kapalı"
#define TR_PROTOCOL_INVALID            TR("Prot. geçersiz", "Geçersiz protokol")
#define TR_MODULE_STATUS               TR("Durum", "Modül durumu")
#define TR_MODULE_SYNC                 TR("Eşzaman", "Protokol eşzamanlama")
#define TR_MULTI_SERVOFREQ             TR("Servo hızı", "Servo yenileme hızı")
#define TR_MULTI_MAX_THROW             TR("Tam atım", "Tam atımı aç")
#define TR_MULTI_RFCHAN                TR("RF kanalı", "RF kanalı seç")
#define TR_AFHDS3_ONE_TO_ONE_TELEMETRY TR("Tekli/Tel.", "Tekli/Telemetri")
#define TR_AFHDS3_ONE_TO_MANY          "Çoklu yayın"
#define TR_AFHDS3_ACTUAL_POWER         "Anlık güç"
#define TR_IBUS2_SENSORS_MODE_ONLY     TR_BW_COL("Yalnız iBUS2 modunda", "Sensörler yalnızca iBUS2 modunda ayarlanabilir.")
#define TR_REGION                      "Bölge"
#define TR_GPS_COORDS_FORMAT           TR("GPS konumu", "Koordinat biçimi")
#define TR_VARIO                       TR("Varyo", "Varyometre")
#define TR_PITCH_AT_ZERO               "Sıfır tonu"
#define TR_PITCH_AT_MAX                "En tiz ton"
#define TR_REPEAT_AT_ZERO              "Sıfırda tekrar"
#define TR_BATT_CALIB                  TR("Pil kalib.", "Pil kalibrasyonu")
#define TR_VOLTAGE                     TR("Gerilim", "Gerilim kaynağı")
#define TR_MODULE_SENSOR_VOLTAGE       "Gerilim"
#define TR_MODULE_SENSOR_CURRENT       "Akım"
#define TR_SELECT_MODEL                "Model seç"
#define TR_SELECT_MODE                 "Mod seç"
#define TR_CREATE_MODEL                "Model oluştur"
#define TR_FAVORITE_LABEL              "Favoriler"
#define TR_MODELS_MOVED                TR("Boşta olanlar burada:", "Kullanılmayan modeller taşındı:")
#define TR_NEW_MODEL                   "Yeni model"
#define TR_LABEL_MODEL                 "Etiket ata"
#define TR_MOVE_UP                     "Yukarı taşı"
#define TR_MOVE_DOWN                   "Aşağı taşı"
#define TR_ENTER_LABEL                 "Etiket gir"
#define TR_LABELS                      "Etiketler"
#define TR_ACTIVE                      "Etkin"
#define TR_NEW                         "Yeni"
#define TR_NEW_LABEL                   "Yeni etiket"
#define TR_RENAME_LABEL                "Etiket adını değiştir"
#define TR_DELETE_LABEL                "Etiketi sil"
#define TR_DUPLICATE_MODEL             "Modeli çoğalt"
#define TR_COPY_MODEL                  "Modeli kopyala"
#define TR_MOVE_MODEL                  "Modeli taşı"
#define TR_BACKUP_MODEL                "Modeli yedekle"
#define TR_DELETE_MODEL                "Modeli sil"
#define TR_RESTORE_MODEL               "Modeli geri yükle"
#define TR_DELETE_INPUT_LINE           "Giriş satırını sil"
#define TR_DELETE_MIX_LINE             "Mix satırını sil"
#define TR_SDCARD_ERROR                TR("SD hatası", "SD kart hatası")
#define TR_SDCARD                      "SD kart"
#define TR_NO_FILES_ON_SD              "SD'de dosya yok!"
#define TR_NO_SDCARD                   "SD kart yok"
#define TR_WAITING_FOR_RX              "Alıcı bekleniyor"
#define TR_WAITING_FOR_MODULE          TR("Modül bekleniyor", "Modül bekleniyor...")
#define TR_NO_TOOLS                    "Araç yok"
#define TR_NORMAL                      "Normal"
#define TR_NOT_INVERTED                "Düz"
#define TR_NOT_CONNECTED               "Bağlı değil"
#define TR_CONNECTED                   "Bağlı"
#define TR_FLEX_915                    "Flex 915MHz"
#define TR_FLEX_868                    "Flex 868MHz"
#define TR_16CH_WITHOUT_TELEMETRY      TR("16CH tel. kapalı", "16CH telemetrisiz")
#define TR_16CH_WITH_TELEMETRY         TR("16CH tel. açık", "16CH telemetrili")
#define TR_MODULES_RX_VERSION          BUTTON("Modül / RX sürümü")
#define TR_SHOW_MIXER_MONITORS         "Mixleri izle"
#define TR_MENU_MODULES_RX_VERSION     "MODÜL / RX SÜRÜMÜ"
#define TR_MENU_FIRM_OPTIONS           "YAZILIM SEÇENEKLERİ"
#define TR_IMU                        "IMU"
#define TR_STICKS_POTS_SLIDERS         "Eksen/Pot/Sürgü"
#define TR_RF_PROTOCOL                 "RF protokolü"
#define TR_MODULE_OPTIONS              "Modül seçenekleri"
#define TR_RTC_BATT                    "RTC pili"
#define TR_SPECTRUM_ANALYSER_EXT       "Spektrum (Har.)"
#define TR_SPECTRUM_ANALYSER_INT       "Spektrum (Dah.)"
#define TR_GHOST_MODULE_CONFIG         "Ghost modül ayarı"
#define TR_GPS_MODEL_LOCATOR           "GPS ile model bul"
#define TR_GPS_URI_STANDARD            "Standart"
#define TR_GPS_URI_APPLE_MAPS          "Apple Haritalar"
#define TR_REFRESH                     "Yenile"
#define TR_SDCARD_FULL                 "SD kart dolu"
#define TR_SDCARD_FULL_EXT              TR_BW_COL(TR_SDCARD_FULL "\036Kayıt ve ekran alma" LCDW_128_LINEBREAK " kapalı", TR_SDCARD_FULL "\nKayıt ve ekran görüntüsü kapalı")
#define TR_NEEDS_FILE                  "DOSYA GEREKLİ"
#define TR_EXT_MULTI_SPEC              "opentx-inv"
#define TR_INT_MULTI_SPEC              "stm-opentx-noinv"
#define TR_INCOMPATIBLE                "Uyumsuz"
#define TR_WARNING                     "UYARI"
#define TR_STORAGE_WARNING             "DEPOLAMA"
#define TR_THROTTLE_UPPERCASE          "GAZ"
#define TR_ALARMSWARN                  "UYARILAR"
#define TR_SWITCHWARN                  TR("ANAHTAR", "KONTROL")
#define TR_FAILSAFEWARN                "FAILSAFE"
#define TR_TEST_WARNING                TR("TEST", "TEST SÜRÜMÜ")
#define TR_TEST_NOTSAFE                "Yalnızca test için"
#define TR_WARN_RTC_BATTERY_LOW        "RTC pili zayıf"
#define TR_WARN_MULTI_LOWPOWER         "Düşük güç modu"
#define TR_BATTERY                     "PİL"
#define TR_WRONG_PCBREV                "Yanlış kart"
#define TR_EMERGENCY_MODE              "ACİL DURUM MODU"
#define TR_NO_FAILSAFE                 "Failsafe ayarsız"
#define TR_KEYSTUCK                    "Tuş takılı"
#define TR_VOLUME                      "Ses düzeyi"
#define TR_BRIGHTNESS                  "Parlaklık"
#define TR_CONTROL                     "Kontrol"
#define TR_SF_OVERRIDDEN               TR("SF/GF etkin", "SF/GF ile değişti")
#define TR_TTL_WARNING                 TR("TX/RX en çok 3,3 V!", "Uyarı: TX/RX en çok 3,3 V!")
#define TR_FUNC                        "İşlev"
#define TR_V1                          "V1"
#define TR_V2                          "V2"
#define TR_DURATION                    "Süre"
#define TR_DELAY                       "Gecikme"
#define TR_NO_SOUNDS_ON_SD             "SD'de ses yok"
#define TR_NO_MODELS_ON_SD             "SD'de model yok"
#define TR_NO_BITMAPS_ON_SD            "SD'de resim yok"
#define TR_NO_SCRIPTS_ON_SD            "SD'de betik yok"
#define TR_SCRIPT_SYNTAX_ERROR         TR("Sözdizimi hatası", "Betik sözdizimi bozuk")
#define TR_SCRIPT_PANIC                "Betik çöktü"
#define TR_SCRIPT_ERROR                "Bilinmeyen hata"
#define TR_PLAY_FILE                   "Çal"
#define TR_DELETE_FILE                 "Sil"
#define TR_COPY_FILE                   "Kopyala"
#define TR_RENAME_FILE                 "Adını değiştir"
#define TR_ASSIGN_BITMAP               "Resim ata"
#define TR_EXECUTE_FILE                "Çalıştır"
#define TR_REMOVED                     " kaldırıldı"
#define TR_SD_INFO                     "Bilgi"
#define TR_NA                          "Yok"
#define TR_TIME                        "Saat"
#define TR_BAUDRATE                    "Baud hızı"
#define TR_CRSF_ARMING_MODE            TR("Arm", "Arm yöntemi")
#define TR_CRSF_ARMING_MODES           TR_CH"5", TR_SWITCH
#define TR_SAMPLE_MODE                 TR("Örnekleme","Örnekleme modu")
#define TR_SAMPLE_MODES_1              "Normal"
#define TR_SAMPLE_MODES_2              "Tek bit"
#define TR_LOADING                     "Yükleniyor..."
#define TR_DELETE_THEME                "Tema silinsin mi?"
#define TR_SAVE_THEME                  "Tema kaydedilsin mi?"
#define TR_EDIT_COLOR                  "Rengi düzenle"
#define TR_NO_THEME_IMAGE              "Tema resmi yok"
#define TR_BACKLIGHT_TIMER             "Hareketsizlik süresi"

#define TR_MODEL_QUICK_SELECT        "Hızlı model seçimi"
#define TR_LABELS_SELECT             "Etiket seçimi"
#define TR_LABELS_MATCH              "Etiket eşleştirme"
#define TR_FAV_MATCH                 "Favori eşleştirme"
#define TR_LABELS_SELECT_MODE_1      "Çoklu seçim"
#define TR_LABELS_SELECT_MODE_2      "Tek seçim"
#define TR_LABELS_MATCH_MODE_1       "Tümü eşleşsin"
#define TR_LABELS_MATCH_MODE_2       "Biri eşleşsin"
#define TR_FAV_MATCH_MODE_1          "Zorunlu"
#define TR_FAV_MATCH_MODE_2          "İsteğe bağlı"

#define TR_NO_TEMPLATES                TR_BW_COL("Klasörde şablon yok", "Bu klasörde model şablonu bulunamadı")
#define TR_SAVE_TEMPLATE               "Şablon olarak kaydet"
#define TR_BLANK_MODEL                 "Boş model"
#define TR_BLANK_MODEL_INFO            "Boş model oluştur"
#define TR_FILE_EXISTS                 "DOSYA ZATEN VAR"
#define TR_ASK_OVERWRITE               "Üzerine yazılsın mı?"

#define TR_BLUETOOTH                   "Bluetooth"
#define TR_BLUETOOTH_INIT              "Başlat"
#define TR_BLUETOOTH_DIST_ADDR         "Hedef adres"
#define TR_BLUETOOTH_LOCAL_ADDR        "Yerel adres"
#define TR_BLUETOOTH_PIN_CODE          "PIN kodu"
#define TR_BLUETOOTH_NODEVICES         "Cihaz bulunamadı"
#define TR_BLUETOOTH_SCANNING          "Taranıyor..."
#define TR_BLUETOOTH_MODES_1           "---"
#define TR_BLUETOOTH_MODES_2           "Telemetri"
#define TR_BLUETOOTH_MODES_3           "Eğitim"
#define TR_BLUETOOTH_MODES_4           "Etkin"

#define TR_SD_INFO_TITLE               "SD BİLGİSİ"
#define TR_SD_SECTORS                  "Sektör:"
#define TR_SD_SIZE                     "Boyut:"
#define TR_TYPE                        "Tür"
#define TR_GVARS                       "GENEL DEĞ."
#define TR_GLOBAL_VAR                  "Genel değişken"
#define TR_OWN                         "Kendi"
#define TR_DATE                        "Tarih"
#define TR_MONTHS_1                    "Oca"
#define TR_MONTHS_2                    "Şub"
#define TR_MONTHS_3                    "Mar"
#define TR_MONTHS_4                    "Nis"
#define TR_MONTHS_5                    "May"
#define TR_MONTHS_6                    "Haz"
#define TR_MONTHS_7                    "Tem"
#define TR_MONTHS_8                    "Ağu"
#define TR_MONTHS_9                    "Eyl"
#define TR_MONTHS_10                   "Eki"
#define TR_MONTHS_11                   "Kas"
#define TR_MONTHS_12                   "Ara"
#define TR_ROTARY_ENCODER              "R.E."
#define TR_ROTARY_ENC_MODE             TR("Enkoder modu","Döner enkoder modu")
#define TR_CHANNELS_MONITOR            "KANAL İZLEME"
#define TR_MIXERS_MONITOR              "MIX İZLEME"
#define TR_PATH_TOO_LONG               "Yol çok uzun"
#define TR_VIEW_TEXT                   "Metni göster"
#define TR_FLASH_BOOTLOADER            "Önyükleyici yaz"
#define TR_FLASH_DEVICE                "Cihaza yaz"
#define TR_FLASH_EXTERNAL_DEVICE       TR("S.Port'a yaz", "S.Port cihazına yaz")
#define TR_FLASH_RECEIVER_BY_EXTERNAL_MODULE_OTA "RX yaz (Har. OTA)"
#define TR_FLASH_RECEIVER_BY_INTERNAL_MODULE_OTA "RX yaz (Dah. OTA)"
#define TR_FLASH_FLIGHT_CONTROLLER_BY_EXTERNAL_MODULE_OTA "FC yaz (Har. OTA)"
#define TR_FLASH_FLIGHT_CONTROLLER_BY_INTERNAL_MODULE_OTA "FC yaz (Dah. OTA)"
#define TR_FLASH_BLUETOOTH_MODULE      TR("BT modülüne yaz", "Bluetooth modülüne yaz")
#define TR_DEVICE_NO_RESPONSE          "Cihaz yanıt vermiyor"
#define TR_DEVICE_FILE_ERROR           "Dosya hatası"
#define TR_DEVICE_DATA_REFUSED         "Veri reddedildi"
#define TR_DEVICE_WRONG_REQUEST        "Cihaza erişilemiyor"
#define TR_DEVICE_FILE_REJECTED        "Dosya reddedildi"
#define TR_DEVICE_FILE_WRONG_SIG       "İmza hatalı"
#define TR_CURRENT_VERSION             TR("Sürüm: ", "Mevcut sürüm: ")
#define TR_FLASH_INTERNAL_MODULE       TR("Dah. modüle yaz", "Dahili modüle yaz")
#define TR_FLASH_INTERNAL_MULTI        TR("Dah. Multi'ye yaz", "Dahili Multi'ye yaz")
#define TR_FLASH_EXTERNAL_MODULE       TR("Har. modüle yaz", "Harici modüle yaz")
#define TR_FLASH_EXTERNAL_MULTI        TR("Har. Multi'ye yaz", "Harici Multi'ye yaz")
#define TR_FLASH_EXTERNAL_ELRS         TR("Har. ELRS'ye yaz", "Harici ELRS'ye yaz")
#define TR_FIRMWARE_UPDATE_ERROR       TR("Güncelleme hatası", "Yazılım güncellenemedi")
#define TR_FIRMWARE_UPDATE_SUCCESS     "Yazma başarılı"
#define TR_WRITING                     "Yazılıyor..."
#define TR_INTERNALRF                  "Dahili RF"
#define TR_INTERNAL_MODULE             TR("Dah. modül", "Dahili modül")
#define TR_EXTERNAL_MODULE             TR("Har. modül", "Harici modül")
#define TR_EXTERNALRF                  "Harici RF"
#define TR_FAILSAFE                    TR("Failsafe", "Failsafe modu")
#define TR_FAILSAFESET                 "FAILSAFE AYARLARI"
#define TR_REG_ID                      "Kayıt ID"
#define TR_OWNER_ID                    "Sahip ID"
#define TR_HOLD                        "Tut"
#define TR_HOLD_UPPERCASE              "TUT"
#define TR_NONE                        "Yok"
#define TR_NONE_UPPERCASE              "YOK"
#define TR_MENUSENSOR                  "SENSÖR"
#define TR_POWERMETER_FREQ             "Frek."
#define TR_MENUTOOLS                   "ARAÇLAR"
#define TR_MIC_RECORDER                "Ses kaydı"
#define TR_PUSH_TO_RECORD              "Basarak kaydet"
#define TR_RECORD                      "Kaydet"
#define TR_STOP                        "Durdur"
#define TR_REC                         "REC"
#define TR_STARTING_IN                 "Başlıyor:"
#define TR_GET_READY                   "Hazır ol..."
#define TR_SAVED                       "Kayıt:"
#define TR_SAVE_AS                     "Farklı kaydet"
#define TR_AUTO_TRIM                   "Oto Trim"
#define TR_TRIM_START                  "Trim başı"
#define TR_TRIM_END                    "Trim sonu"
#define TR_OPEN_ERROR                  "Açılamadı"
#define TR_TURN_OFF_RECEIVER           "Alıcıyı kapat"
#define TR_STOPPING                    "Duruyor..."
#define TR_MENU_SPECTRUM_ANALYSER      "SPEKTRUM ANALİZİ"
#define TR_SENSOR                      "SENSÖR"
#define TR_COUNTRY_CODE                "Ülke kodu"
#define TR_USBMODE                     "USB modu"
#define TR_USB_CHARGE                  TR("Açıkken şarj", "Kumanda açıkken şarj")
#define TR_JACK_MODE                   "Jak modu"
#define TR_VOICE_LANGUAGE              "Ses dili"
#define TR_TEXT_LANGUAGE               "Menü dili"
#define TR_UNITS_SYSTEM                "Birimler"
#define TR_UNITS_PPM                   "PPM birimi"
#define TR_EDIT                        "Düzenle"
#define TR_INSERT_BEFORE               "Önüne ekle"
#define TR_INSERT_AFTER                "Arkasına ekle"
#define TR_COPY                        "Kopyala"
#define TR_MOVE                        "Taşı"
#define TR_PASTE                       "Yapıştır"
#define TR_PASTE_AFTER                 "Arkasına yapıştır"
#define TR_PASTE_BEFORE                "Önüne yapıştır"
#define TR_DELETE                      "Sil"
#define TR_INSERT                      "Ekle"
#define TR_RESET_SESSION               "Oturumu sıfırla"
#define TR_RESET_TIMER1                "Sayaç 1'i sıfırla"
#define TR_RESET_TIMER2                "Sayaç 2'yi sıfırla"
#define TR_RESET_TIMER3                "Sayaç 3'ü sıfırla"
#define TR_RESET_TELEMETRY             "Telemetriyi sıfırla"
#define TR_STATISTICS                  "İstatistik"
#define TR_ABOUT_US                    "Hakkında"
#define TR_USB_JOYSTICK                "USB oyun kolu (HID)"
#define TR_USB_MASS_STORAGE            "USB bellek (SD)"
#define TR_USB_SERIAL                  "USB seri (VCP)"
#define TR_AND_SWITCH                  "VE anahtarı"
#define TR_SF                          "SF"
#define TR_GF                          "GF"
#define TR_ANADIAGS_CALIB              "Kalibre analoglar"
#define TR_ANADIAGS_FILTRAWDEV         TR_BW_COL("Filtreli ham + sapma", "Filtreli ham analog değerler ve sapma")
#define TR_ANADIAGS_UNFILTRAW          "Filtresiz ham analoglar"
#define TR_ANADIAGS_MINMAX             "Alt, üst ve aralık"
#define TR_ANADIAGS_MOVE               TR("Uçlara götür!", "Analogları uçlara götürün!")
#define TR_BYTES                       "bayt"
#define TR_MODULE_BIND                 BUTTON(TR_BW_COL(TR("Eş", "Eşle"), "Eşleştir"))
#define TR_MODULE_UNBIND               BUTTON(TR("Ayır", "Eşleşmeyi sil"))
#define TR_PXX2_SELECT_RX              "Alıcı seç"
#define TR_PXX2_DEFAULT                TR("<standart>", "<varsayılan>")
#define TR_BT_SELECT_DEVICE            "Cihaz seç"
#define TR_DISCOVER                    BUTTON("Ara")
#define TR_BUTTON_INIT                 BUTTON("Başlat")
#define TR_WAITING                     "Bekleniyor..."
#define TR_RECEIVER_DELETE             "Alıcı silinsin mi?"
#define TR_RECEIVER_RESET              "Alıcı sıfırlansın mı?"
#define TR_SHARE                       "Paylaş"
#define TR_BIND                        "Eşleştir"
#define TR_PAIRING                     "Eşleştirme"
#define TR_BTAUDIO                     "BT ses"
#define TR_REGISTER                    BUTTON(TR("Kay", "Kaydet"))
#define TR_MODULE_RANGE                BUTTON(TR("Menz", "Menzil"))
#define TR_RANGE_TEST                  "Menzil testi"
#define TR_RESET_BTN                   BUTTON("Sıfırla")
#define TR_KEYS_BTN                    BUTTON("Tuş")
#define TR_ANALOGS_BTN                 BUTTON(TR("Ana.", "Analoglar"))
#define TR_FS_BTN                      BUTTON(TR("Özel an.", TR_FUNCTION_SWITCHES))
#define TR_SET                         BUTTON("Ayarla")
#define TR_TRAINER                     "Eğitim"
#define TR_CHANS                       "Kanal"
#define TR_ANTENNAPROBLEM              "TX anten hatası!"
#define TR_MODELIDUSED                 "ID kullanımda:"
#define TR_MODELIDUNIQUE               "ID benzersiz"
#define TR_MODULE                      "Modül"
#define TR_RX_NAME                     "Alıcı adı"
#define TR_TELEMETRY_TYPE              TR("Tel. tipi", "Telemetri tipi")
#define TR_TELEMETRY_SENSORS           "Sensörler"
#define TR_VALUE                       "Değer"
#define TR_PERIOD                      "Periyot"
#define TR_INTERVAL                    "Aralık"
#define TR_REPEAT                      "Tekrar"
#define TR_ENABLE                      "Aç"
#define TR_DISABLE                     "Kapat"
#define TR_TOPLCDTIMER                 "Üst LCD sayacı"
#define TR_UNIT                        "Birim"
#define TR_TELEMETRY_NEWSENSOR         "Yeni ekle"
#define TR_CHANNELRANGE                TR("Kn. aralığı", "Kanal aralığı")
#define TR_ANTENNACONFIRM1             "HARİCİ ANTEN"
#define TR_ANTENNA_MODES_1           "Dahili"
#define TR_ANTENNA_MODES_2           "Sor"
#define TR_ANTENNA_MODES_3           "Modele göre"
#define TR_ANTENNA_MODES_4           TR("Dah. + Har.", "Dahili + Harici")
#define TR_ANTENNA_MODES_5           "Harici"
#define TR_USE_INTERNAL_ANTENNA        TR("Dah. anteni kullan", "Dahili anteni kullan")
#define TR_USE_EXTERNAL_ANTENNA        TR("Har. anteni kullan", "Harici anteni kullan")
#define TR_ANTENNACONFIRM2             TR("Anteni kontrol et", "Anten takılı mı? Kontrol edin!")
#define TR_MODULE_PROTOCOL_FLEX_WARN_LINE1   "Sertifikasız FLEX"
#define TR_MODULE_PROTOCOL_FCC_WARN_LINE1    "FCC onaylı"
#define TR_MODULE_PROTOCOL_EU_WARN_LINE1     "AB onaylı"
#define TR_MODULE_PROTOCOL_WARN_LINE2        "yazılım gerekli"
#define TR_LOWALARM                    "Alt eşik"
#define TR_CRITICALALARM               "Kritik eşik"
#define TR_DISABLE_ALARM               TR("Uyarıları kapat", "Telemetri uyarılarını kapat")
#define TR_POPUP                       TR("Pencere", "Açılır pencere")
#define TR_MIN                         "En az"
#define TR_MAX                         "En çok"
#define TR_CURVE_PRESET                "Ön ayar..."
#define TR_PRESET                      "Ön ayar"
#define TR_MIRROR                      "Aynala"
#define TR_CLEAR                       "Temizle"
#define TR_CLEAR_BTN                   BUTTON("Temizle")
#define TR_RESET                       "Sıfırla"
#define TR_RESET_SUBMENU               "Sıfırla..."
#define TR_COUNT                       "Sayı"
#define TR_PT                          "nkt"
#define TR_PTS                         "nkt"
#define TR_SMOOTH                      "Yumuşat"
#define TR_COPY_STICKS_TO_OFS          TR("Kol -> Subtrim", "Ekseni Subtrim'e kopyala")
#define TR_COPY_MIN_MAX_TO_OUTPUTS     TR("Sınırları kopyala", "Min/maks/ortayı tümüne kopyala")
#define TR_COPY_TRIMS_TO_OFS           TR("Trim -> Subtrim", "Trimleri Subtrim'e kopyala")
#define TR_INCDEC                      "Artır/Azalt"
#define TR_GLOBALVAR                   "Genel değ."
#define TR_MIXSOURCE                   "Kaynak (%)"
#define TR_MIXSOURCERAW                "Kaynak (değer)"
#define TR_CONSTANT                    "Sabit"
#define TR_PREFLIGHT_POTSLIDER_CHECK_1 TR_BW_COL("KPL", "Kapalı")
#define TR_PREFLIGHT_POTSLIDER_CHECK_2 TR_BW_COL("AÇK", "Açık")
#define TR_PREFLIGHT_POTSLIDER_CHECK_3 "OTO"
#define TR_PREFLIGHT                   "Ön kontroller"
#define TR_CHECKLIST                   TR("Liste", "Listeyi göster")
#define TR_CHECKLIST_INTERACTIVE       TR3("Etkileşim", "Etkileşimli liste", "Etkileşimli kontrol listesi")
#define TR_AUX_SERIAL_MODE             "Seri port"
#define TR_AUX_SERIAL_PORT_POWER       "Port gücü"
#define TR_SCRIPT                      "Betik"
#define TR_INPUTS                      "Girişler"
#define TR_OUTPUTS                     "Çıkışlar"
#define TR_TOO_MANY_LUA_SCRIPTS        "Fazla Lua betiği!"
#define TR_SPORT_UPDATE_POWER_MODE     "SP gücü"
#define TR_SPORT_UPDATE_POWER_MODES_1  "OTO"
#define TR_SPORT_UPDATE_POWER_MODES_2  TR_BW_COL("AÇK", "Açık")
#define TR_NO_TELEMETRY_SCREENS        "Telemetri ekranı yok"
#define TR_TOUCH_PANEL                 "Dokunmatik:"
#define TR_FILE_SIZE                   "Dosya boyutu"
#define TR_FILE_OPEN                   "Yine de açılsın mı?"

// Horus and Taranis column headers
#define TR_PHASES_HEADERS_NAME         "Ad"
#define TR_PHASES_HEADERS_SW           "Anahtar"
#define TR_PHASES_HEADERS_RUD_TRIM     "Yön Trimi"
#define TR_PHASES_HEADERS_ELE_TRIM     "İrtifa Trimi"
#define TR_PHASES_HEADERS_THT_TRIM     "Gaz Trimi"
#define TR_PHASES_HEADERS_AIL_TRIM     "Kanatçık Trimi"
#define TR_PHASES_HEADERS_CH5_TRIM     "Trim 5"
#define TR_PHASES_HEADERS_CH6_TRIM     "Trim 6"
#define TR_PHASES_HEADERS_FAD_IN       "Giriş süresi"
#define TR_PHASES_HEADERS_FAD_OUT      "Çıkış süresi"

#define TR_LIMITS_HEADERS_NAME         "Ad"
#define TR_LIMITS_HEADERS_SUBTRIM      "Subtrim"
#define TR_LIMITS_HEADERS_MIN          "En az"
#define TR_LIMITS_HEADERS_MAX          "En çok"
#define TR_LIMITS_HEADERS_DIRECTION    "Yön"
#define TR_LIMITS_HEADERS_CURVE        "Eğri"
#define TR_LIMITS_HEADERS_PPMCENTER    "PPM orta"
#define TR_LIMITS_HEADERS_SUBTRIMMODE  "Subtrim modu"
#define TR_INVERTED                    "Ters"

// Horus layouts and widgets
#define TR_FIRST_CHANNEL             "İlk kanal"
#define TR_LAST_CHANNEL              "Son kanal"
#define TR_FILL_BACKGROUND           "Arka plan dolsun mu?"
#define TR_BG_COLOR                  "Zemin rengi"
#define TR_SLIDERS                   "Sürgüler"
#define TR_FLIGHT_MODE               "Uçuş modu"
#define TR_TIMER_SOURCE              "Sayaç kaynağı"
#define TR_SIZE                      "Boyut"
#define TR_SHADOW                    "Gölge"
#define TR_ALIGNMENT                 "Hizalama"
#define TR_ALIGN_LABEL               "Etiketi hizala"
#define TR_ALIGN_VALUE               "Değeri hizala"
#define TR_ALIGN_OPTS_1              "Sol"
#define TR_ALIGN_OPTS_2              "Orta"
#define TR_ALIGN_OPTS_3              "Sağ"
#define TR_TEXT                      "Metin"
#define TR_COLOR                     "Renk"
#define TR_PANEL1_BACKGROUND         "Panel 1 zemini"
#define TR_PANEL2_BACKGROUND         "Panel 2 zemini"
#define TR_PANEL_BACKGROUND          "Arka plan"
#define TR_PANEL_COLOR               "  Renk"
#define TR_WIDGET_GAUGE              "Gösterge"
#define TR_WIDGET_MODELBMP           "Model bilgisi"
#define TR_WIDGET_OUTPUTS            "Çıkışlar"
#define TR_WIDGET_TEXT               "Metin"
#define TR_WIDGET_TIMER              "Sayaç"
#define TR_WIDGET_VALUE              "Değer"

// About screen
#define TR_ABOUTUS                     TR(" HAKKINDA ", "HAKKINDA")

#define TR_CHR_INPUT                   "I"   // Values between A-I will work

#define TR_BEEP_VOLUME                 "Bip düzeyi"
#define TR_WAV_VOLUME                  "Konuşma sesi"
#define TR_BG_VOLUME                   TR("Müzik sesi", "Arka plan sesi")

#define TR_TOP_BAR                     "Üst çubuk"
#define TR_FLASH_ERASE                 "Siliniyor..."
#define TR_FLASH_WRITE                 "Yazılıyor..."
#define TR_OTA_UPDATE                  "OTA güncellemesi..."
#define TR_MODULE_RESET                "Modül sıfırlanıyor"
#define TR_UNSUPPORTED_RX              "Desteksiz RX"
#define TR_DEVICE_RESET                "Cihaz sıfırlanıyor"
#define TR_ALTITUDE                    "İrtifa"
#define TR_SCALE                       "Ölçek"
#define TR_VIEW_CHANNELS               "Kanalları göster"
#define TR_VIEW_NOTES                  "Notları göster"
#define TR_ID                          "ID"
#define TR_PRECISION                   "Hassasiyet"
#define TR_RATIO                       "Oran"
#define TR_FORMULA                     "Formül"
#define TR_CELLINDEX                   "Hücre no."
#define TR_LOGS                        "Kayıtlar"
#define TR_OPTIONS                     "Seçenekler"
#define TR_FIRMWARE_OPTIONS            BUTTON("Yazılım seçenekleri")

#define TR_ALTSENSOR                   "İrtifa sensörü"
#define TR_CELLSENSOR                  "Hücre sensörü"
#define TR_GPSSENSOR                   "GPS sensörü"
#define TR_GYRO                        "Gyro"
#define TR_CURRENTSENSOR               "Sensör"
#define TR_AUTOOFFSET                  TR("Oto ofset", "Otomatik ofset")
#define TR_ONLYPOSITIVE                "Pozitif"
#define TR_FILTER                      "Filtre"
#define TR_TELEMETRYFULL               TR("Yer kalmadı!", "Telemetri listesi dolu!")
#define TR_IGNORE_INSTANCE             TR("No. atla", "Örnek no. yok say")
#define TR_SHOW_INSTANCE_ID            "Örnek no. göster"
#define TR_DISCOVER_SENSORS            "Yeni ara"
#define TR_STOP_DISCOVER_SENSORS       "Durdur"
#define TR_DELETE_ALL_SENSORS          "Tümünü sil"
#define TR_CONFIRMDELETE               "Tümü " LCDW_128_LINEBREAK "silinsin mi?"
#define TR_SELECT_WIDGET               "Bileşen seç"
#define TR_WIDGET_FULLSCREEN           "Tam ekran"
#define TR_REMOVE_WIDGET               "Bileşeni kaldır"
#define TR_WIDGET_SETTINGS             "Bileşen ayarları"
#define TR_REMOVE_SCREEN               "Ekranı kaldır"
#define TR_SETUP_WIDGETS               "Bileşenleri ayarla"
#define TR_THEME                       "Tema"
#define TR_LAYOUT                      "Düzen"
#define TR_TEXT_COLOR                  "Metin rengi"
#define TR_MENU_INPUTS                 CHAR_INPUT "Girişler"
#define TR_MENU_LUA                    CHAR_LUA "Lua betikleri"
#define TR_MENU_STICKS                 CHAR_STICK "Eksen"
#define TR_MENU_POTS                   CHAR_POT "Potlar"
#define TR_MENU_MIN                    CHAR_FUNCTION "MİN"
#define TR_MENU_MAX                    CHAR_FUNCTION "MAKS"
#define TR_MENU_HELI                   CHAR_CYC "Döngüsel"
#define TR_MENU_TRIMS                  CHAR_TRIM "Trimler"
#define TR_MENU_SWITCHES               CHAR_SWITCH "Anahtarlar"
#define TR_MENU_LOGICAL_SWITCHES       CHAR_SWITCH "Mantıksal anahtarlar"
#define TR_MENU_TRAINER                CHAR_TRAINER "Eğitim"
#define TR_MENU_CHANNELS               CHAR_CHANNEL "Kanallar"
#define TR_MENU_GVARS                  CHAR_SLIDER "Genel değ."
#define TR_MENU_TELEMETRY              CHAR_TELEMETRY "Telemetri"
#define TR_MENU_DISPLAY                "EKRAN"
#define TR_MENU_OTHER                  "Diğer"
#define TR_MENU_INVERT                 "Ters çevir"
#define TR_AUDIO_MUTE                  TR("Sessiz","Ses yoksa sustur")
#define TR_PWM_OUTPUT                  "PWM çıkışı"
#define TR_JITTER_FILTER               TR("ADC filtre", "ADC filtresi")
#define TR_DEAD_ZONE                   "Ölü bölge"
#define TR_RTC_CHECK                   TR("RTC kontrol", "RTC gerilimini denetle")
#define TR_AUTH_FAILURE                "Yetki hatası"
#define TR_RACING_MODE                 "Yarış modu"

#define TR_USE_THEME_COLOR              "Tema rengini kullan"

#define TR_ADD_ALL_TRIMS_TO_SUBTRIMS    TR_BW_COL("Trimleri ekle", "Tüm Trimleri Subtrim'e ekle")
#define TR_DUPLICATE                    "Çoğalt"
#define TR_ACTIVATE                     "Etkinleştir"
#define TR_COLOR_PICKER                 "Renk seçici"
#define TR_FIXED                        "Sabit"
#define TR_EDIT_THEME_DETAILS           TR_BW_COL("Temayı düzenle", "Tema ayrıntılarını düzenle")
#define TR_THEME_COLOR_PRIMARY1        "ANA1"
#define TR_THEME_COLOR_PRIMARY2        "ANA2"
#define TR_THEME_COLOR_PRIMARY3        "ANA3"
#define TR_THEME_COLOR_SECONDARY1      "İKİNCİL1"
#define TR_THEME_COLOR_SECONDARY2      "İKİNCİL2"
#define TR_THEME_COLOR_SECONDARY3      "İKİNCİL3"
#define TR_THEME_COLOR_FOCUS           "ODAK"
#define TR_THEME_COLOR_EDIT            "DÜZENLE"
#define TR_THEME_COLOR_ACTIVE          "ETKİN"
#define TR_THEME_COLOR_WARNING         "UYARI"
#define TR_THEME_COLOR_DISABLED        "KAPALI"
#define TR_THEME_COLOR_QM_BG           "Hızlı menü zemin"
#define TR_THEME_COLOR_QM_FG           "Hızlı menü yazı"
#define TR_THEME_COLOR_CUSTOM          "ÖZEL"
#define TR_THEME_CHECKBOX              "Onay kutusu"
#define TR_THEME_ACTIVE                "Etkin"
#define TR_THEME_REGULAR               "Normal"
#define TR_THEME_WARNING               "Uyarı"
#define TR_THEME_DISABLED              "Devre dışı"
#define TR_THEME_EDIT                  "Düzenle"
#define TR_THEME_FOCUS                 "Odak"
#define TR_AUTHOR                       "Yazar"
#define TR_DESCRIPTION                  "Açıklama"
#define TR_SAVE                         "Kaydet"
#define TR_CANCEL                       "İptal"
#define TR_EDIT_THEME                   "TEMAYI DÜZENLE"
#define TR_DETAILS                      "Ayrıntılar"

// Voice in native language
#define TR_VOICE_ENGLISH                "İngilizce"
#define TR_VOICE_CHINESE                "Çince"
#define TR_VOICE_CZECH                  "Çekçe"
#define TR_VOICE_DANISH                 "Danca"
#define TR_VOICE_DEUTSCH                "Almanca"
#define TR_VOICE_DUTCH                  "Felemenkçe"
#define TR_VOICE_ESPANOL                "İspanyolca"
#define TR_VOICE_FINNISH                "Fince"
#define TR_VOICE_FRANCAIS               "Fransızca"
#define TR_VOICE_HUNGARIAN              "Macarca"
#define TR_VOICE_ITALIANO               "İtalyanca"
#define TR_VOICE_POLISH                 "Lehçe"
#define TR_VOICE_PORTUGUES              "Portekizce"
#define TR_VOICE_RUSSIAN                "Rusça"
#define TR_VOICE_SLOVAK                 "Slovakça"
#define TR_VOICE_SWEDISH                "İsveççe"
#define TR_VOICE_TAIWANESE              "Tayvanca"
#define TR_VOICE_JAPANESE               "Japonca"
#define TR_VOICE_ARABIC                 "Arapça"
#define TR_VOICE_HEBREW                 "İbranice"
#define TR_VOICE_UKRAINIAN              "Ukraynaca"
#define TR_VOICE_KOREAN                 "Korece"

#define TR_USBJOYSTICK_LABEL           "USB oyun kolu"
#define TR_USBJOYSTICK_EXTMODE         "Mod"
#define TR_VUSBJOYSTICK_EXTMODE_1      "Klasik"
#define TR_VUSBJOYSTICK_EXTMODE_2      "Gelişmiş"
#define TR_USBJOYSTICK_SETTINGS        BUTTON("Kanal ayarları")
#define TR_USBJOYSTICK_IF_MODE         TR("Arayüz","Arayüz modu")
#define TR_VUSBJOYSTICK_IF_MODE_1      "Oyun kolu"
#define TR_VUSBJOYSTICK_IF_MODE_2      "Oyun kolu"
#define TR_VUSBJOYSTICK_IF_MODE_3      "Çok eksen"
#define TR_USBJOYSTICK_CH_MODE         "Mod"
#define TR_VUSBJOYSTICK_CH_MODE_1      "Yok"
#define TR_VUSBJOYSTICK_CH_MODE_2      "Tuş"
#define TR_VUSBJOYSTICK_CH_MODE_3      "Eksen"
#define TR_VUSBJOYSTICK_CH_MODE_4      "Sim"
#define TR_VUSBJOYSTICK_CH_MODE_S_1    "-"
#define TR_VUSBJOYSTICK_CH_MODE_S_2    "T"
#define TR_VUSBJOYSTICK_CH_MODE_S_3    "A"
#define TR_VUSBJOYSTICK_CH_MODE_S_4    "S"
#define TR_USBJOYSTICK_CH_BTNMODE      "Tuş modu"
#define TR_VUSBJOYSTICK_CH_BTNMODE_1   "Normal"
#define TR_VUSBJOYSTICK_CH_BTNMODE_2   "Darbe"
#define TR_VUSBJOYSTICK_CH_BTNMODE_3   "Anh. taklit"
#define TR_VUSBJOYSTICK_CH_BTNMODE_4   "Fark"
#define TR_VUSBJOYSTICK_CH_BTNMODE_5   "Companion"
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_1 TR("Norm","Normal")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_2 TR("Darb.", "Darbe")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_3 TR("Takl.", "Taklit")
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_4 "Fark"
#define TR_VUSBJOYSTICK_CH_BTNMODE_S_5 TR("CPN","Companion")
#define TR_USBJOYSTICK_CH_SWPOS        "Konumlar"
#define TR_VUSBJOYSTICK_CH_SWPOS_1     "Bas"
#define TR_VUSBJOYSTICK_CH_SWPOS_2     "2 kon."
#define TR_VUSBJOYSTICK_CH_SWPOS_3     "3 kon."
#define TR_VUSBJOYSTICK_CH_SWPOS_4     "4 kon."
#define TR_VUSBJOYSTICK_CH_SWPOS_5     "5 kon."
#define TR_VUSBJOYSTICK_CH_SWPOS_6     "6 kon."
#define TR_VUSBJOYSTICK_CH_SWPOS_7     "7 kon."
#define TR_VUSBJOYSTICK_CH_SWPOS_8     "8 kon."
#define TR_USBJOYSTICK_CH_AXIS         "Eksen"
#define TR_VUSBJOYSTICK_CH_AXIS_1      "X"
#define TR_VUSBJOYSTICK_CH_AXIS_2      "Y"
#define TR_VUSBJOYSTICK_CH_AXIS_3      "Z"
#define TR_VUSBJOYSTICK_CH_AXIS_4      "rotX"
#define TR_VUSBJOYSTICK_CH_AXIS_5      "rotY"
#define TR_VUSBJOYSTICK_CH_AXIS_6      "rotZ"
#define TR_VUSBJOYSTICK_CH_AXIS_7      "Sürgü"
#define TR_VUSBJOYSTICK_CH_AXIS_8      "Kadran"
#define TR_VUSBJOYSTICK_CH_AXIS_9      "Teker"
#define TR_USBJOYSTICK_CH_SIM          "Sim ekseni"
#define TR_VUSBJOYSTICK_CH_SIM_1       "Ail"
#define TR_VUSBJOYSTICK_CH_SIM_2       "Ele"
#define TR_VUSBJOYSTICK_CH_SIM_3       "Rud"
#define TR_VUSBJOYSTICK_CH_SIM_4       "Gaz"
#define TR_VUSBJOYSTICK_CH_SIM_5       TR("İvme", "Gaz pedalı")
#define TR_VUSBJOYSTICK_CH_SIM_6       "Fren"
#define TR_VUSBJOYSTICK_CH_SIM_7       TR("Yön", "Direksiyon")
#define TR_VUSBJOYSTICK_CH_SIM_8       "Dpad"
#define TR_USBJOYSTICK_CH_INVERSION    "Tersleme"
#define TR_USBJOYSTICK_CH_BTNNUM       "Tuş no."
#define TR_USBJOYSTICK_BTN_COLLISION   "Tuş no. çakışıyor!"
#define TR_USBJOYSTICK_AXIS_COLLISION  "Eksen çakışması!"
#define TR_USBJOYSTICK_CIRC_COUTOUT    TR("Daire sın.", "Dairesel sınır")
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_1 "Yok"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_2 "X-Y, Z-rX"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_3 "X-Y, rX-rY"
#define TR_VUSBJOYSTICK_CIRC_COUTOUT_4 "X-Y, Z-rZ"
#define TR_USBJOYSTICK_APPLY_CHANGES   BUTTON(TR("Uygula", "Değişiklikleri uygula"))

#define TR_DIGITAL_SERVO          "Servo333Hz"
#define TR_ANALOG_SERVO           "Servo 50Hz"
#define TR_SIGNAL_OUTPUT          "Sinyal çıkışı"
#define TR_SERIAL_BUS             "Seri hat"
#define TR_SYNC                   "Eşzaman"

#define TR_ENABLED_FEATURES       "Etkin özellikler"
#define TR_RADIO_MENU_TABS        "Kumanda menüsü"
#define TR_MODEL_MENU_TABS        "Model menüsü"

#define TR_SELECT_MENU_ALL        "Tümü"
#define TR_SELECT_MENU_CLR        "Temizle"
#define TR_SELECT_MENU_INV        "Ters çevir"

#define TR_SORT_ORDERS_1          "Ad A-Z"
#define TR_SORT_ORDERS_2          "Ad Z-A"
#define TR_SORT_ORDERS_3          "En az kullanılan"
#define TR_SORT_ORDERS_4          "En çok kullanılan"
#define TR_SORT_MODELS_BY         "Model sıralaması"
#define TR_CREATE_NEW             "Oluştur"

#define TR_MIX_SLOW_PREC          TR("Hız hass.", "Hız hassasiyeti")
#define TR_MIX_DELAY_PREC         TR("Gec. hass.", "Gecikme hassasiyeti")

#define TR_THEME_EXISTS           "Bu adla tema var"

#define TR_DATE_TIME_WIDGET       "Tarih ve saat"
#define TR_RADIO_INFO_WIDGET      "Kumanda bilgisi"
#define TR_LOW_BATT_COLOR         "Pil düşük"
#define TR_MID_BATT_COLOR         "Pil orta"
#define TR_HIGH_BATT_COLOR        "Pil yüksek"

#define TR_WIDGET_SIZE            "Bileşen boyutu"

#define TR_DEL_DIR_NOT_EMPTY      "Önce klasörü boşalt"

#define TR_KEY_SHORTCUTS          "Tuş kısayolları"
#define TR_CURRENT_SCREEN         "Geçerli ekran"
#define TR_SHORT_PRESS            "Kısa basış"
#define TR_LONG_PRESS             "Uzun basış"
#define TR_OPEN_QUICK_MENU        "Hızlı menüyü aç"
#define TR_QUICK_MENU_FAVORITES   "Hızlı menü favorileri"
