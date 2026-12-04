#pragma once
// =====================================================================
//  Gartenbahn – Slave: Einstellungen
//  Alle Loks UND Weichenmodule bekommen DENSELBEN Sketch. Ob ein Board
//  Lok oder Weichenmodul wird, legst du beim Hinzufügen im Browser fest.
//  Der Slave findet die Zentrale von selbst; Nummer, Zugangsdaten und
//  (bei Modulen) die Weichen-Ausgänge bekommt er von der Zentrale.
//
//  Arduino IDE: Board "WEMOS D1 MINI ESP32",
//               Partition Scheme "Minimal SPIFFS (Large APPS with OTA)"
// =====================================================================

// ---------- Notfall-WLAN ----------
// Findet der Slave FALLBACK_AFTER_MS lang keine Zentrale, öffnet er das WLAN
// "Lok-XXXXXX". Dort: http://192.168.4.1 -> Status & Update.
// Passwort (auch für Updates aus der Arduino IDE): das Passwort deines
// Gartenbahn-WLANs, sobald der Slave einmal gekoppelt war. Nur ein noch nie
// gekoppeltes Board nutzt das folgende Standard-Passwort:
#define FALLBACK_AP_PASS   "gartenbahn"
#define FALLBACK_AFTER_MS  120000         // 2 Minuten ohne Zentrale
#define FALLBACK_IDLE_MS   300000         // 5 Min. niemand verbunden -> wieder suchen

// ---------- Lok-Pins: Standardwerte (wie im bisherigen Sketch) ----------
// Können später in der Weboberfläche (Info-Knopf der Lok) geändert werden.
#define DEFAULT_PIN_FWD         22   // D1 – vorwärts
#define DEFAULT_PIN_BWD         21   // D2 – rückwärts
#define DEFAULT_PIN_ENA         17   // D3 – Geschwindigkeit (PWM)
#define DEFAULT_PIN_LIGHT       16   // D4 – Fahrlicht
#define DEFAULT_PIN_STATUS_LED  18   // D5 – Status-LED (auch bei Weichenmodulen)

// ---------- PWM (wie bisher) ----------
#define PWM_FREQ     15000
#define PWM_RES      8       // 0..255
#define PWM_CHANNEL  1       // nur für ESP32-Core 2.x

// ---------- Rampe (gilt für "Stop" und Geschwindigkeitsänderungen) ----------
// Anfahr- und Bremszeit stellt man pro Lok in der Weboberfläche ein (ⓘ → Fahrverhalten);
// die Zentrale schickt sie mit jedem Fahrbefehl. Bis dahin gelten diese Werte
// (Zehntelsekunden für 0 <-> 100 %). Nothalt und Verbindungsverlust stoppen sofort.
#define DEFAULT_ACC_DS  80    // 8 s
#define DEFAULT_BRK_DS  60    // 6 s
#define RAMP_STEP_MS     5    // so oft wird die PWM nachgeführt

// ---------- Sicherheit / Funk ----------
#define FAILSAFE_MS         2000  // so lange ohne Befehl -> sofortiger Halt
#define LINK_LOST_MS        3000  // danach Zentrale auf allen Kanälen suchen
#define HOP_MS               300  // Verweildauer pro Kanal bei der Suche
#define STATUS_INTERVAL_MS   300  // Statusmeldung an die Zentrale
#define IDENTIFY_MS         3000  // so lange blinkt Licht/LED bei "Blinken"
#define ORPHAN_MS          30000  // eigene Zentrale nur noch mit fremdem Schlüssel
                                  // -> Kopplung löschen und neu koppeln lassen
