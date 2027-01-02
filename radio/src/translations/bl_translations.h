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

 #pragma once

#include "translations/translation_def.h"

// Bootloader strings - ASCII characters only (no extended ASCII or unicode)

#if defined(PCBPL18)
  #if defined(RADIO_NV14_FAMILY)
    #define BL_SELECT_KEY              "[R TRIM]"
    #define BL_EXIT_KEY                "[L TRIM]"
  #elif defined(RADIO_NB4P)
    #define BL_SELECT_KEY              "[SW1A]"
    #define BL_EXIT_KEY                "[SW1B]"
  #elif defined(RADIO_PL18U)
    #define BL_SELECT_KEY              "[KR Dn]"
    #define BL_EXIT_KEY                "[KR Up]"
  #else
    #define BL_SELECT_KEY              "[TR4 Dn]"
    #define BL_EXIT_KEY                "[TR4 Up]"
  #endif
#elif defined(RADIO_ST16) || defined(RADIO_C14)
  #define BL_SELECT_KEY                "[ENT]"
  #define BL_EXIT_KEY                  "[EXIT]"
#else
  #define BL_SELECT_KEY                "[ENT]"
  #define BL_EXIT_KEY                  "[RTN]"
#endif

#if defined(TRANSLATIONS_CZ)

    // ASCII characters only
    
    // Poznamka: nutne pouziti textu bez diakritiky - omezeni velikosti pameti bootloader!
    #define TR_BL_USB_CONNECTED           "USB pripojeno"
    #define TR_BL_USB_PLUGIN              "nebo pripojte USB kabel"
    #define TR_BL_USB_MASS_STORE          "pro pouziti uloziste"
    #define TR_BL_WRITE_FW                "Nahrat firmware"
    #define TR_BL_FORK                    "Fork:"
    #define TR_BL_VERSION                 "Verze:"
    #define TR_BL_RADIO                   "Radio:"
    #define TR_BL_EXIT                    "Ukoncit"
    #define TR_BL_DIR_MISSING             "Adresar chybi"
    #define TR_BL_DIR_EMPTY               "Adresar je prazdny"
    #define TR_BL_WRITING_FW              "Nahravani firmware ..."
    #define TR_BL_WRITING_COMPL           "Nahravani dokonceno"
    #define TR_BL_WRITING_FAILED          TR("Zapis selhal!", "Zapis se nezdaril!")
    #define TR_BL_RETRY_OR_DFU            TR("Zkuste znovu / DFU", "Zkuste znovu, nebo pouzijte USB (DFU)")
    #define TR_BL_ENABLE                  "Povoleno"
    #define TR_BL_DISABLE                 "Zakazano"

    #if !defined(COLORLCD)
      #define TR_BL_HOLD_ENTER_TO_START    TR("Drzet [ENT] pro zahajeni", "Drzet [ENT] pro zahajeni nahravani")
    #endif
    #define TR_BL_INVALID_FIRMWARE         TR("Neplatny firmware!", "Neplatny soubor s firmwarem")

    // Bootloader Taranis specific - ASCII characters only
    #define TR_BL_POWER_KEY                "Stisknete tlacitko napajeni."
    #define TR_BL_FLASH_EXIT               "Ukoncit rezim nahravani."

    // Bootloader Horus specific - ASCII characters only
    #define TR_BL_ERASE_INT_FLASH          "Erase Internal Flash Storage"
    #define TR_BL_ERASE_FLASH              "Erase Flash Storage"
    #define TR_BL_ERASE_FLASH_MSG          "This may take up to 200s"
    #define TR_BL_RF_USB_ACCESS            "RF USB access"
    #define TR_BL_CURRENT_FW               "Aktualni firmware:"

    #define TR_BL_SELECT_KEY               BL_SELECT_KEY " pro vybrani souboru"
    #define TR_BL_FLASH_KEY                "Drzet dlouho " BL_SELECT_KEY " pro nahrani"
    #define TR_BL_ERASE_KEY                "Hold " BL_SELECT_KEY " long to erase"
    #define TR_BL_TOGGLE_KEY               BL_SELECT_KEY " to toggle"
    #define TR_BL_EXIT_KEY                 BL_EXIT_KEY " pro ukonceni"

    // Bootloader UF2 specific - ASCII characters only
    #define TR_BL_DFU_MODE                "DFU rezim"
    #define TR_BL_PLUG_USB                "Pripojit USB kabel"
    #define TR_BL_COPY_UF2                "Kopirovat firmware.uf2 na EDGETX_UF2 uloziste"
    #define TR_BL_NO_VERSION              "Zadna verze"

#elif defined(TRANSLATIONS_DA)

    // ASCII characters only

    #define TR_BL_USB_CONNECTED           "USB forbundet"
    #define TR_BL_USB_PLUGIN              "eller brug USB kabel"
    #define TR_BL_USB_MASS_STORE          "for USB disk"
    #define TR_BL_WRITE_FW                "Installer firmware"
    #define TR_BL_FORK                    "Fork:"
    #define TR_BL_VERSION                 "Version:"
    #define TR_BL_RADIO                   "Radio:"
    #define TR_BL_EXIT                    "Forlad"
    #define TR_BL_DIR_MISSING             "Katalog mangler"
    #define TR_BL_DIR_EMPTY               "Katalog er tomt"
    #define TR_BL_WRITING_FW              "Installerer..."
    #define TR_BL_WRITING_COMPL           "Installation slut"
    #define TR_BL_WRITING_FAILED          TR("Skrivning fejlede!", "Skrivning mislykkedes!")
    #define TR_BL_RETRY_OR_DFU            TR("Prov igen / DFU", "Prov igen, eller brug USB (DFU)")
    #define TR_BL_ENABLE                  "Aktiver"
    #define TR_BL_DISABLE                 "Deaktiver"

    #if !defined(COLORLCD)
      #define TR_BL_HOLD_ENTER_TO_START    TR("[ENT] for at starte", "[ENT] for at starte installation")
    #endif
    #define TR_BL_INVALID_FIRMWARE         "Ikke en installationsfil!"

    // Bootloader Taranis specific - ASCII characters only
    #define TR_BL_POWER_KEY                "Tryk power knap."
    #define TR_BL_FLASH_EXIT               "Forlad installation tilstand."

    // Bootloader Horus specific - ASCII characters only
    #define TR_BL_ERASE_INT_FLASH          "Slet intern flash lager"
    #define TR_BL_ERASE_FLASH              "Slet flash lager"
    #define TR_BL_ERASE_FLASH_MSG          "Dette kan vare op til 200s"
    #define TR_BL_RF_USB_ACCESS            "RF USB adgang"
    #define TR_BL_CURRENT_FW               "Current firmware:"

    #define TR_BL_SELECT_KEY               BL_SELECT_KEY " for at bruge fil"
    #define TR_BL_FLASH_KEY                "Hold " BL_SELECT_KEY " laenge, for at starte"
    #define TR_BL_ERASE_KEY                "Hold " BL_SELECT_KEY " laenge, for at slette"
    #define TR_BL_TOGGLE_KEY               BL_SELECT_KEY " to toggle"
    #define TR_BL_EXIT_KEY                 BL_EXIT_KEY " for at forlade"

    // Bootloader UF2 specific - ASCII characters only
    #define TR_BL_DFU_MODE                "DFU tilstand"
    #define TR_BL_PLUG_USB                "Forbind USB kabel"
    #define TR_BL_COPY_UF2                "Kopier firmware.uf2 til EDGETX_UF2 drev"
    #define TR_BL_NO_VERSION              "Ingen version"

#elif defined(TRANSLATIONS_DE)

    // ASCII characters only
    
    #define TR_BL_USB_CONNECTED           "USB verbunden"
    #define TR_BL_USB_PLUGIN              "oder USB-Kabel anschl."
    #define TR_BL_USB_MASS_STORE          "fuer den SD-Speicher an"
    #define TR_BL_WRITE_FW                "Schreibe Firmware"
    #define TR_BL_FORK                    "Fork:"
    #define TR_BL_VERSION                 "Version:"
    #define TR_BL_RADIO                   "Radio:"
    #define TR_BL_EXIT                    "Beenden"
    #define TR_BL_DIR_MISSING             "Verzeichnis fehlt"
    #define TR_BL_DIR_EMPTY               "Verzeichnis leer"
    #define TR_BL_WRITING_FW              "Schreibe..."
    #define TR_BL_WRITING_COMPL           TR("Schreiben fertig","Schreiben abgeschlossen")
    #define TR_BL_WRITING_FAILED          TR("Schreiben Fehler!", "Schreiben fehlgeschlagen!")
    #define TR_BL_RETRY_OR_DFU            TR("Neu vers. / DFU", "Erneut versuchen, oder USB (DFU)")
    #define TR_BL_ENABLE                  "Aktivieren"
    #define TR_BL_DISABLE                 "Deaktivieren"

    #if !defined(COLORLCD)
      #define TR_BL_OR_PLUGIN_USB_CABLE    TR(TR_BL_USB_PLUGIN, "Oder schliessen Sie ein USB-Kabel " TR_BL_USB_MASS_STORE)
      #define TR_BL_HOLD_ENTER_TO_START    TR("Zum Starten [ENT] halten", "Halte [ENT] gedrueckt, um mit dem Schreiben zu beginnen")
    #endif
    #define TR_BL_INVALID_FIRMWARE         TR("Keine gueltige Firmware!", "Keine gueltige Firmwaredatei!")

    // Bootloader Taranis specific - ASCII characters only
    #define TR_BL_POWER_KEY                "Druecke den Power Knopf."
    #define TR_BL_FLASH_EXIT               "Verlasse den Flashmodus."

    // Bootloader Horus specific - ASCII characters only
    #define TR_BL_ERASE_INT_FLASH          "Erase Internal Flash Storage"
    #define TR_BL_ERASE_FLASH              "Erase Flash Storage"
    #define TR_BL_ERASE_FLASH_MSG          "This may take up to 200s"
    #define TR_BL_RF_USB_ACCESS            "RF USB Zugriff"
    #define TR_BL_CURRENT_FW               "Aktuelle Firmware:"

    #define TR_BL_SELECT_KEY               BL_SELECT_KEY " um Datei auszuwaehlen"
    #define TR_BL_FLASH_KEY                "Halte " BL_SELECT_KEY " gedrueckt, zum schreiben"
    #define TR_BL_ERASE_KEY                "Halte " BL_SELECT_KEY " gedrueckt, to erase"
    #define TR_BL_TOGGLE_KEY               BL_SELECT_KEY " to toggle"
    #define TR_BL_EXIT_KEY                 BL_EXIT_KEY " zum beenden"

    // Bootloader UF2 specific - ASCII characters only
    #define TR_BL_DFU_MODE                "DFU Modus"
    #define TR_BL_PLUG_USB                "USB-Kabel einstecken"
    #define TR_BL_COPY_UF2                "Kopiere firmware.uf2 nach EDGETX_UF2"
    #define TR_BL_NO_VERSION              "Keine Version"

#elif defined(TRANSLATIONS_FR)

    // ASCII characters only
    
    #define TR_BL_USB_CONNECTED           "USB Connecte"
    #define TR_BL_USB_PLUGIN              "ou branchez cable USB"
    #define TR_BL_USB_MASS_STORE          "pour stockage de masse"
    #define TR_BL_WRITE_FW                "Ecriture Firmware"
    #define TR_BL_FORK                    "Fork:"
    #define TR_BL_VERSION                 "Version:"
    #define TR_BL_RADIO                   "Radio:"
    #define TR_BL_EXIT                    "Quitter"
    #define TR_BL_DIR_MISSING             "Repertoire absent"
    #define TR_BL_DIR_EMPTY               "Repertoire vide"
    #define TR_BL_WRITING_FW              "Ecriture Firmware ..."
    #define TR_BL_WRITING_COMPL           "Ecriture terminée"
    #define TR_BL_WRITING_FAILED          TR("Echec ecriture!", "Echec de l'ecriture!")
    #define TR_BL_RETRY_OR_DFU            TR("Reessayer / DFU", "Reessayez, ou utilisez USB (DFU)")
    #define TR_BL_ENABLE                  "Activer"
    #define TR_BL_DISABLE                 "Désactiver"

    #if !defined(COLORLCD)
      #define TR_BL_HOLD_ENTER_TO_START    TR("Appui [ENT] pour demarrer", "Appui [ENT] pour demarrer ecriture")
    #endif
    #define TR_BL_INVALID_FIRMWARE         TR("Firmware non valide!", "Fichier firmware non valide!")

    // Bootloader Taranis specific - ASCII characters only
    #define TR_BL_POWER_KEY                "Appuyez sur le bouton power."
    #define TR_BL_FLASH_EXIT               "Quitter mode flashage."

    // Bootloader Horus specific - ASCII characters only
    #define TR_BL_ERASE_INT_FLASH          "Effacer memoire flash interne"
    #define TR_BL_ERASE_FLASH              "Effacer memoire flash"
    #define TR_BL_ERASE_FLASH_MSG          "Cela peut durer jusqu'a 200s"
    #define TR_BL_RF_USB_ACCESS            "RF USB access"
    #define TR_BL_CURRENT_FW               "Firmware actuel:"

    #define TR_BL_SELECT_KEY               BL_SELECT_KEY " pour select. fichier"
    #define TR_BL_FLASH_KEY                "Appui long " BL_SELECT_KEY " pour flasher"
    #define TR_BL_ERASE_KEY                "Appui long " BL_SELECT_KEY " pour effacer"
    #define TR_BL_TOGGLE_KEY               BL_SELECT_KEY " to toggle"
    #define TR_BL_EXIT_KEY                 BL_EXIT_KEY " pour quitter"

    // Bootloader UF2 specific - ASCII characters only
    #define TR_BL_DFU_MODE                "Mode DFU"
    #define TR_BL_PLUG_USB                "Inserer cable USB"
    #define TR_BL_COPY_UF2                "Copier firmware.uf2 vers disque EDGETX_UF2"
    #define TR_BL_NO_VERSION              "Pas de version"

#elif defined(TRANSLATIONS_IT)

    // ASCII characters only
    
    #define TR_BL_USB_CONNECTED           "USB Connessa"
    #define TR_BL_USB_PLUGIN              "O connetti il cavo USB"
    #define TR_BL_USB_MASS_STORE          "per memoria di massa"
    #define TR_BL_WRITE_FW                "Scrivo il Firmware"
    #define TR_BL_FORK                    "Fork:"
    #define TR_BL_VERSION                 "Versione:"
    #define TR_BL_RADIO                   "Radio:"
    #define TR_BL_EXIT                    "Esci"
    #define TR_BL_DIR_MISSING             "Cartella non trovata"
    #define TR_BL_DIR_EMPTY               "Cartella vuota"
    #define TR_BL_WRITING_FW              "Scrittura..."
    #define TR_BL_WRITING_COMPL           "Scrittura completata"
    #define TR_BL_WRITING_FAILED          TR("Scrittura fallita!", "Scrittura fallita!")
    #define TR_BL_RETRY_OR_DFU            TR("Riprova / DFU", "Riprova, oppure usa USB (DFU)")
    #define TR_BL_ENABLE                  "Abilita"
    #define TR_BL_DISABLE                 "Disabilita"

    #if !defined(COLORLCD)
      #define TR_BL_HOLD_ENTER_TO_START    TR("Premi [ENT] per partire", "Premi [ENT] per iniziare la scrittura")
    #endif
    #define TR_BL_INVALID_FIRMWARE         "Non è un file Firmware valido!"

    // Bootloader Taranis specific - ASCII characters only
    #define TR_BL_POWER_KEY                "Premi il bottone d'accensione"
    #define TR_BL_FLASH_EXIT               "Esci dal modo scrittura."

    // Bootloader Horus specific - ASCII characters only
    #define TR_BL_ERASE_INT_FLASH          "Cancella la Flash Interna"
    #define TR_BL_ERASE_FLASH              "Cancella la Flash"
    #define TR_BL_ERASE_FLASH_MSG          "Durata fino a 200s"
    #define TR_BL_RF_USB_ACCESS            "Accesso RF USB"
    #define TR_BL_CURRENT_FW               "Firmware corrente:"

    #define TR_BL_SELECT_KEY               BL_SELECT_KEY " per scegliere il file"
    #define TR_BL_FLASH_KEY                "Tenere premuto " BL_SELECT_KEY " per scrivere"
    #define TR_BL_ERASE_KEY                "Premi " BL_SELECT_KEY " a lungo per cancellare"
    #define TR_BL_TOGGLE_KEY               BL_SELECT_KEY " per cambiare"
    #define TR_BL_EXIT_KEY                 BL_EXIT_KEY " per uscire"
    
    // Bootloader UF2 specific - ASCII characters only
    #define TR_BL_DFU_MODE                "Modo DFU"
    #define TR_BL_PLUG_USB                "Inserisci connettore USB"
    #define TR_BL_COPY_UF2                "Copia firmware.uf2 sul disco EDGETX_UF2"
    #define TR_BL_NO_VERSION              "Nessuna versione"

#elif defined(TRANSLATIONS_PL)

    // ASCII characters only
    
    #define TR_BL_USB_CONNECTED           "USB polaczone"
    #define TR_BL_USB_PLUGIN              "lub podlacz kabel USB"
    #define TR_BL_USB_MASS_STORE          "dla trybu danych"
    #define TR_BL_WRITE_FW                "Zapis firmware"
    #define TR_BL_FORK                    "Fork:"
    #define TR_BL_VERSION                 "Wersja:"
    #define TR_BL_RADIO                   "Radio:"
    #define TR_BL_EXIT                    "Wyjdz"
    #define TR_BL_DIR_MISSING             "Brak katalogu"
    #define TR_BL_DIR_EMPTY               "Katalog jest pusty"
    #define TR_BL_WRITING_FW              "Zapis firmware ..."
    #define TR_BL_WRITING_COMPL           "Zapis ukonczony"
    #define TR_BL_WRITING_FAILED          TR("Zapis nieudany!", "Zapis nie powiodl sie!")
    #define TR_BL_RETRY_OR_DFU            TR("Powtorz / DFU", "Powtorz, lub uzyj USB (DFU)")
    #define TR_BL_ENABLE                  "Enable"
    #define TR_BL_DISABLE                 "Disable"

    #if !defined(COLORLCD)
      #define TR_BL_HOLD_ENTER_TO_START    TR("Przytrzymaj [ENT] by zaczac", "Przytrzymaj [ENT] by zaczac zapis")
    #endif
    #define TR_BL_INVALID_FIRMWARE         TR("Nieprawidlowy firmware!", "Nieprawidlowy plik firmware!")

    // Bootloader Taranis specific - ASCII characters only
    #define TR_BL_POWER_KEY                "Nacisnij przycisk Power"
    #define TR_BL_FLASH_EXIT               "Wyjdz z trybu flashowania"

    // Bootloader Horus specific - ASCII characters only
    #define TR_BL_ERASE_INT_FLASH          "Erase Internal Flash Storage"
    #define TR_BL_ERASE_FLASH              "Erase Flash Storage"
    #define TR_BL_ERASE_FLASH_MSG          "This may take up to 200s"
    #define TR_BL_RF_USB_ACCESS            "RF USB access"
    #define TR_BL_CURRENT_FW               "Obecny firmware:"

    #define TR_BL_SELECT_KEY               BL_SELECT_KEY " aby wybrac plik"
    #define TR_BL_FLASH_KEY                "Przytrzymaj " BL_SELECT_KEY " aby flashowac"
    #define TR_BL_ERASE_KEY                "Przytrzymaj " BL_SELECT_KEY " long to erase"
    #define TR_BL_TOGGLE_KEY               BL_SELECT_KEY " to toggle"
    #define TR_BL_EXIT_KEY                 BL_EXIT_KEY " aby wyjsc"

    // Bootloader UF2 specific - ASCII characters only
    #define TR_BL_DFU_MODE                "Tryb DFU"
    #define TR_BL_PLUG_USB                "Podlacz kabel USB"
    #define TR_BL_COPY_UF2                "Skopiuj firmware.uf2 na dysk EDGETX_UF2"
    #define TR_BL_NO_VERSION              "Brak wersji"

#elif defined(TRANSLATIONS_SE)

    // ASCII characters only

    #define TR_BL_USB_CONNECTED            "USB ansluten"
    #define TR_BL_USB_PLUGIN               "Eller anslut med USB-kabel"
    #define TR_BL_USB_MASS_STORE           "foer masslagring"
    #define TR_BL_WRITE_FW                 "Skriv firmware"
    #define TR_BL_FORK                     "Gren:"
    #define TR_BL_VERSION                  "Version:"
    #define TR_BL_RADIO                    "Radio:"
    #define TR_BL_EXIT                     "Avsluta"
    #define TR_BL_DIR_MISSING              "Katalogen saknas"
    #define TR_BL_DIR_EMPTY                "Katalogen aer tom"
    #define TR_BL_WRITING_FW               "Skriver..."
    #define TR_BL_WRITING_COMPL            "Skrivning klar"
    #define TR_BL_WRITING_FAILED           TR("Skrivning fel!", "Skrivningen misslyckades!")
    #define TR_BL_RETRY_OR_DFU             TR("Forsok igen / DFU", "Forsok igen, eller anvand USB (DFU)")
    #define TR_BL_ENABLE                   "Aktivera"
    #define TR_BL_DISABLE                  "Inaktivera"

    #if !defined(COLORLCD)
      #define TR_BL_HOLD_ENTER_TO_START     TR("Tryck [ENT] för att boerja", "Tryck [ENT] foer att boerja skriva")
    #endif
    #define TR_BL_INVALID_FIRMWARE          TR("Ej en giltig firmware!", "Ej en giltig firmwarefil!")

    // Bootloader Taranis specific - ASCII characters only
    #define TR_BL_POWER_KEY                 "Tryck paa startknappen."
    #define TR_BL_FLASH_EXIT                "Avsluta flashningslaeget."

    // Bootloader Horus specific - ASCII characters only
    #define TR_BL_ERASE_INT_FLASH           "Radera interna flashminnet"
    #define TR_BL_ERASE_FLASH               "Radera flashminnet"
    #define TR_BL_ERASE_FLASH_MSG           "Detta kan ta upp till 200s"
    #define TR_BL_RF_USB_ACCESS             "RF USB-access"
    #define TR_BL_CURRENT_FW                "Nuvarande firmware:"

    #define TR_BL_SELECT_KEY               BL_SELECT_KEY " foer att vaelja fil"
    #define TR_BL_FLASH_KEY                "Haall ner " BL_SELECT_KEY " foer att flasha"
    #define TR_BL_ERASE_KEY                "Haall ner " BL_SELECT_KEY " foer att radera"
    #define TR_BL_TOGGLE_KEY               BL_SELECT_KEY " to toggle"
    #define TR_BL_EXIT_KEY                 BL_EXIT_KEY " foer att avbryta"

    // Bootloader UF2 specific - ASCII characters only
    #define TR_BL_DFU_MODE                "DFU-laege"
    #define TR_BL_PLUG_USB                "Plugga in USB-kabeln"
    #define TR_BL_COPY_UF2                "Kopiera firmware.uf2 till enhet EDGETX_UF2"
    #define TR_BL_NO_VERSION              "Ingen version"

#elif defined(TRANSLATIONS_SK)

    // Poznamka: nutne pouzitie textu bez diakritiky - obmedzenie velkosti pameti bootloader!
    #define TR_BL_USB_CONNECTED           "USB pripojene"
    #define TR_BL_USB_PLUGIN              "alebo pripojte USB kabel"
    #define TR_BL_USB_MASS_STORE          "pre pouzitie uloziska"
    #define TR_BL_WRITE_FW                "Nahrat firmware"
    #define TR_BL_FORK                    "Fork:"
    #define TR_BL_VERSION                 "Verzia:"
    #define TR_BL_RADIO                   "Radio:"
    #define TR_BL_EXIT                    "Ukoncit"
    #define TR_BL_DIR_MISSING             "Adresar chyba"
    #define TR_BL_DIR_EMPTY               "Adresar je prazdny"
    #define TR_BL_WRITING_FW              "Nahravanie firmware ..."
    #define TR_BL_WRITING_COMPL           "Nahravanie dokoncene"
    #define TR_BL_WRITING_FAILED          TR("Zapis zlyhal!", "Zapis sa nepodaril!")
    #define TR_BL_RETRY_OR_DFU            TR("Skuste znova / DFU", "Skuste znova, alebo pouzite USB (DFU)")
    #define TR_BL_ENABLE                  "Povolene"
    #define TR_BL_DISABLE                 "Zakazane"

    #if !defined(COLORLCD)
      #define TR_BL_HOLD_ENTER_TO_START    TR("Drzat [ENT] pre zahajenie", "Drzat [ENT] pre zahajenie nahravania")
    #endif
    #define TR_BL_INVALID_FIRMWARE         TR("Neplatny firmware!", "Neplatny subor s firmwerom")

    // Bootloader Taranis specific - ASCII characters only
    #define TR_BL_POWER_KEY                "Stlacte tlacitko napajanie."
    #define TR_BL_FLASH_EXIT               "Ukoncit rezim nahravania."

    // Bootloader Horus specific - ASCII characters only
    #define TR_BL_ERASE_INT_FLASH          "Vymazat internu pamat Flash"
    #define TR_BL_ERASE_FLASH              "Vymazat pamat Flash"
    #define TR_BL_ERASE_FLASH_MSG          "Moze to trvat az 200s"
    #define TR_BL_RF_USB_ACCESS            "RF USB access"
    #define TR_BL_CURRENT_FW               "Aktualny firmware:"

    #define TR_BL_SELECT_KEY               BL_SELECT_KEY " pre vybranie suboru"
    #define TR_BL_FLASH_KEY                "Drzat dlho " BL_SELECT_KEY " pre nahranie"
    #define TR_BL_ERASE_KEY                "Drzat " BL_SELECT_KEY " pre zmazanie"
    #define TR_BL_TOGGLE_KEY               BL_SELECT_KEY " prepnut"
    #define TR_BL_EXIT_KEY                 BL_EXIT_KEY " pre ukoncenie"

    // Bootloader UF2 specific - ASCII characters only
    #define TR_BL_DFU_MODE                "DFU rezim"
    #define TR_BL_PLUG_USB                "Pripojit USB kabel"
    #define TR_BL_COPY_UF2                "Kopirovat firmware.uf2 na EDGETX_UF2 uloziste"
    #define TR_BL_NO_VERSION              "Zadna verzia"

#elif defined(TRANSLATIONS_TR)

    #define TR_BL_USB_CONNECTED           "USB bagli"
    #define TR_BL_USB_PLUGIN              TR("USB kablosunu takin", "Depolama icin")
    #define TR_BL_USB_MASS_STORE          "USB kablosunu takin"
    #define TR_BL_WRITE_FW                "Yazilim yukle"
    #define TR_BL_FORK                    "Fork:"
    #define TR_BL_VERSION                 "Surum:"
    #define TR_BL_RADIO                   "Kumanda:"
    #define TR_BL_EXIT                    "Cikis"
    #define TR_BL_DIR_MISSING             "Klasor yok"
    #define TR_BL_DIR_EMPTY               "Klasor bos"
    #define TR_BL_WRITING_FW              "Yaziliyor..."
    #define TR_BL_WRITING_COMPL           "Yazma tamamlandi"
    #define TR_BL_WRITING_FAILED          "Yazma basarisiz!"
    #define TR_BL_RETRY_OR_DFU            TR("Tekrar dene veya DFU", "Tekrar dene veya USB ile yukle (DFU)")
    #define TR_BL_ENABLE                  "Ac"
    #define TR_BL_DISABLE                 "Kapat"

    #if !defined(COLORLCD)
      #define TR_BL_HOLD_ENTER_TO_START    TR("[ENT] basili tut", "Yazmak icin [ENT] basili tut")
    #endif
    #define TR_BL_INVALID_FIRMWARE         TR("Gecersiz yazilim!", "Gecersiz yazilim dosyasi!")

    // Bootloader Taranis specific - ASCII characters only
    #define TR_BL_POWER_KEY                "Guc tusuna basin."
    #define TR_BL_FLASH_EXIT               "Yukleme modundan cik."

    // Bootloader Horus specific - ASCII characters only
    #define TR_BL_ERASE_INT_FLASH          "Dahili flash bellegi sil"
    #define TR_BL_ERASE_FLASH              "Flash bellegi sil"
    #define TR_BL_ERASE_FLASH_MSG          "En cok 200 sn surebilir"
    #define TR_BL_RF_USB_ACCESS            "RF USB erisimi"
    #define TR_BL_CURRENT_FW               "Mevcut yazilim:"

    #define TR_BL_SELECT_KEY               "Dosya secmek icin " BL_SELECT_KEY
    #define TR_BL_FLASH_KEY                "Yukle: " BL_SELECT_KEY " basili tut"
    #define TR_BL_ERASE_KEY                "Sil: " BL_SELECT_KEY " basili tut"
    #define TR_BL_TOGGLE_KEY               "Degistirmek icin " BL_SELECT_KEY
    #define TR_BL_EXIT_KEY                 "Cikis icin " BL_EXIT_KEY

    // Bootloader UF2 specific - ASCII characters only
    #define TR_BL_DFU_MODE                "DFU modu"
    #define TR_BL_PLUG_USB                "USB kablosunu takin"
    #define TR_BL_COPY_UF2                "firmware.uf2 dosyasini EDGETX_UF2'ye at"
    #define TR_BL_NO_VERSION              "Surum yok"

#else  // EN

    // ASCII characters only
    
    #define TR_BL_USB_CONNECTED           "USB Connected"
    #define TR_BL_USB_PLUGIN              "Or plug in a USB cable"
    #define TR_BL_USB_MASS_STORE          "for mass storage"
    #define TR_BL_WRITE_FW                "Write Firmware"
    #define TR_BL_FORK                    "Fork:"
    #define TR_BL_VERSION                 "Version:"
    #define TR_BL_RADIO                   "Radio:"
    #define TR_BL_EXIT                    "Exit"
    #define TR_BL_DIR_MISSING             "Directory is missing"
    #define TR_BL_DIR_EMPTY               "Directory is empty"
    #define TR_BL_WRITING_FW              "Writing..."
    #define TR_BL_WRITING_COMPL           "Writing complete"
    #define TR_BL_WRITING_FAILED          TR("Writing failed!", "Writing failed!")
    #define TR_BL_RETRY_OR_DFU            TR("Retry or use DFU", "Retry, or flash over USB (DFU)")
    #define TR_BL_ENABLE                  "Enable"
    #define TR_BL_DISABLE                 "Disable"

    #if !defined(COLORLCD)
      #define TR_BL_HOLD_ENTER_TO_START    TR("Hold [ENT] to start", "Hold [ENT] to start writing")
    #endif
    #define TR_BL_INVALID_FIRMWARE         TR("Not a valid firmware!", "Not a valid firmware file!")

    // Bootloader Taranis specific - ASCII characters only
    #define TR_BL_POWER_KEY                "Press the power button."
    #define TR_BL_FLASH_EXIT               "Exit the flashing mode."

    // Bootloader Horus specific - ASCII characters only
    #define TR_BL_ERASE_INT_FLASH          "Erase Internal Flash Storage"
    #define TR_BL_ERASE_FLASH              "Erase Flash Storage"
    #define TR_BL_ERASE_FLASH_MSG          "This may take up to 200s"
    #define TR_BL_RF_USB_ACCESS            "RF USB access"
    #define TR_BL_CURRENT_FW               "Current Firmware:"

    #define TR_BL_SELECT_KEY               BL_SELECT_KEY " to select file"
    #define TR_BL_FLASH_KEY                "Hold " BL_SELECT_KEY " long to flash"
    #define TR_BL_ERASE_KEY                "Hold " BL_SELECT_KEY " long to erase"
    #define TR_BL_TOGGLE_KEY               BL_SELECT_KEY " to toggle"
    #define TR_BL_EXIT_KEY                 BL_EXIT_KEY " to exit"

    // Bootloader UF2 specific - ASCII characters only
    #define TR_BL_DFU_MODE                "DFU mode"
    #define TR_BL_PLUG_USB                "Plug USB cable"
    #define TR_BL_COPY_UF2                "Copy firmware.uf2 to EDGETX_UF2 drive"
    #define TR_BL_NO_VERSION              "No version"

#endif

#if !defined(COLORLCD) && !defined(TR_BL_OR_PLUGIN_USB_CABLE)
  #define TR_BL_OR_PLUGIN_USB_CABLE  TR(TR_BL_USB_PLUGIN, TR_BL_USB_PLUGIN " " TR_BL_USB_MASS_STORE)
#endif

