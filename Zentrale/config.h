#pragma once
// =====================================================================
//  Gartenbahn – Zentrale: Einstellungen
//  WLAN-Namen und Passwörter werden beim ersten Start im Browser
//  eingerichtet (Einrichtungsassistent) und nicht mehr hier eingetragen.
// =====================================================================

// ---------- WLAN ----------
#define SETUP_AP_SSID      "Gartenbahn-Setup"  // offenes WLAN beim allerersten Start
#define DEFAULT_AP_SSID    "Gartenbahn"        // Vorschlag im Assistenten
#define AP_CHANNEL         6                   // Kanal ohne Heimnetz (1..13)
#define HOSTNAME           "gartenbahn"        // -> http://gartenbahn.local
#define SETUP_OTA_PASS     "gartenbahn"        // OTA-Passwort NUR bis zur Einrichtung;
                                               // danach gilt das Passwort des Gartenbahn-WLANs
#define HOME_RETRY_MS      60000               // Heimnetz weg -> so oft neu versuchen

// ---------- Update von GitHub ----------
// Repository, aus dem „Nach Update suchen“ die neueste Veröffentlichung lädt (Inhaber/Name).
// Leer ("") schaltet die Funktion ab. Wer eine eigene Variante veröffentlicht, trägt hier sein
// Repository ein und erzeugt einen eigenen Signierschlüssel (Flasher\src\new-signing-key.ps1).
#define GB_UPDATE_REPO     "timstent/Gartenbahn"

// ---------- Pins (wie im bisherigen Sketch) ----------
// Board in der Arduino IDE: "WEMOS D1 MINI ESP32"
// Werkzeuge -> Partition Scheme: "Minimal SPIFFS (Large APPS with OTA)"
// Weichen und ihre Pins werden in der Weboberfläche verwaltet ("+ Weiche",
// Info-Knopf). Die Werte hier gelten nur beim allerersten Start.
#define PIN_STATUS_LED  D0              // fest
#define DEFAULT_POLARITY_PIN  D8        // Umschaltrelais links/rechts (änderbar)
static const uint8_t DEFAULT_SWITCH_PINS[] = { D1, D2, D3, D4, D5, D6, D7 };  // Weiche 1..7
#define MAX_SWITCHES      48
#define MODULE_DEFAULT_POLARITY_PIN  5  // Umschaltrelais an einem Weichenmodul (D8)

// 1 = Relais zieht bei HIGH an (wie bisher), 0 = Relaismodul ist LOW-aktiv
#define RELAY_ACTIVE_HIGH  1

// ---------- Weichen-Timing (wie bisher) ----------
#define PULSE_MS          500   // Dauer des Spulenimpulses
#define RELAY_SETTLE_MS    10   // Umschaltrelais vor/nach dem Impuls
#define SWITCH_GAP_MS     100   // Pause zwischen zwei Weichen

// Verhalten beim Einschalten:
//   0 = nichts schalten (nur letzte Stellung anzeigen)
//   1 = alle Weichen nacheinander auf LINKS (wie bisher gedacht)
//   2 = zuletzt bekannte Stellung erneut schalten
#define BOOT_SWITCH_MODE   1

// ---------- Funk ----------
#define CMD_INTERVAL_MS     200   // Fahrbefehle zyklisch wiederholen
// Standard-Rampe neuer Loks (pro Lok unter ⓘ → Fahrverhalten änderbar), Zehntelsekunden
#define DEFAULT_ACC_DS       80   // 0 -> 100 % in 8 s
#define DEFAULT_BRK_DS       60   // 100 % -> 0 in 6 s (Stop)
#define DEFAULT_PWM_HZ    15000   // PWM-Frequenz neuer Loks (wie im alten Sketch)
#define VMIN_MAX             60   // höchste einstellbare Anfahrleistung in %
#define GB_STR_(x) #x
#define GB_STR(x)  GB_STR_(x)
#define LOCO_OFFLINE_MS    2500   // Lok gilt als offline, wenn so lange nichts kommt
#define LOCO_UPDATE_TIMEOUT 150000 // max. Dauer eines Lok-Updates
