#pragma once
// =====================================================================
//  Gartenbahn – Funkprotokoll (ESP-NOW)
//  WICHTIG: Diese Datei muss in "Zentrale" und "Slave" IDENTISCH sein!
//
//  Sicherheit: Jedes Paket endet mit einer 8-Byte-Signatur (HMAC-SHA256)
//  mit dem Funk-Schlüssel der Anlage. Pakete der Zentrale tragen eine
//  Startnummer (epoch) und eine laufende Nummer (seq); Slaves nehmen nur
//  neuere Pakete an. Der Funk-Schlüssel wird beim Koppeln per
//  X25519-Schlüsselaustausch übertragen, nie im Klartext.
// =====================================================================
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <esp_wifi.h>

// Funk-Region Europa: Kanäle 1–13 (ab Werk erlaubt der ESP32 nur 1–11, dann
// startet z. B. das Gartenbahn-WLAN nicht, wenn der Router auf Kanal 12/13 funkt).
// Nach jedem WiFi.mode() aufrufen.
static inline int gbSetCountry() {
  int e = esp_wifi_set_country_code("DE", false);   // „EU“ kennt die IDF nicht
  wifi_country_t c = {};
  esp_wifi_get_country(&c);
  printf("Funk-Region %c%c, Kanaele %d-%d (err %d)\n", c.cc[0], c.cc[1], c.schan, c.schan + c.nchan - 1, e);
  return e;
}

// Netz-Kennung (unterscheidet Gartenbahn-Pakete von anderem ESP-NOW-Verkehr)
#define GB_MAGIC       0x47424148UL   // "GBAH"
#define GB_PROTO_VER   7
#define GB_MAX_LOCOS   16             // Lok-Nummern 1..16
#define GB_MAX_MODULES 4              // Weichenmodule 1..4
#define GB_MAX_FUNCS   8              // Zusatzfunktionen pro Lok (Fahrstandlicht, Rauch, ...)

// Rolle eines Slaves (wird beim Hinzufügen in der Weboberfläche gewählt)
enum : uint8_t { ROLE_NONE = 0, ROLE_LOCO = 1, ROLE_SWITCH = 2 };

enum : uint8_t {
  PKT_CMD      = 1,   // Zentrale -> alle   : Fahrbefehle der Loks
  PKT_STATUS   = 2,   // Slave -> Zentrale  : Ist-Zustand
  PKT_ASSIGN   = 3,   // Zentrale -> Slave  : Rolle + Nummer korrigieren
  PKT_UNASSIGN = 4,   // Zentrale -> Slave  : entfernt -> Kopplungsmodus
  PKT_IDENTIFY = 5,   // Zentrale -> Slave  : Licht/LED blinken lassen
  PKT_UPDATE   = 6,   // Zentrale -> Slave  : Firmware von der Zentrale laden
  PKT_CREDS    = 7,   // Zentrale -> Slave  : WLAN-Zugangsdaten (verschlüsselt)
  PKT_PINS     = 8,   // Zentrale -> Lok    : neue Pinbelegung (data[0..4])
  PKT_MODCFG   = 9,   // Zentrale -> Modul  : Ausgänge (data[0]=aktiv HIGH, [1]=Anzahl, [2..]=Pins)
  PKT_SWITCH   = 10,  // Zentrale -> Modul  : Weiche schalten
  PKT_PAIR     = 11,  // Zentrale -> neuer Slave : Kopplung + Funk-Schlüssel (verschlüsselt)
  PKT_REKEY    = 12,  // Zentrale -> Slave  : neuer Funk-Schlüssel (data[0..15], verschlüsselt)
  PKT_HELLO    = 13,  // neuer Slave -> Zentrale : "ich möchte gekoppelt werden"
  PKT_FUNCCFG  = 14,  // Zentrale -> Lok    : Zusatzfunktionen (data[0]=Anzahl, [1..8]=Pins,
                      //                      [9]=Bitmaske "bei Nothalt/Verbindungsverlust aus")
};

#define GB_TAG 8      // Länge der Signatur am Paketende

// ---------- Zentrale -> alle Loks (Broadcast, ca. 5x pro Sekunde) ----------
#define LOCO_FLAG_LIGHT  0x01
#define LOCO_FLAG_ESTOP  0x02   // Nothalt nur für diese Lok (ohne Rampe)

struct __attribute__((packed)) LocoCmd {
  uint8_t speed;   // 0..100 %
  int8_t  dir;     // -1 = rückwärts, 0 = stop (mit Rampe), 1 = vorwärts
  uint8_t flags;   // LOCO_FLAG_*
  uint8_t fn;      // Zusatzfunktionen, Bit 0 = Funktion 1 ... Bit 7 = Funktion 8
  uint8_t acc;     // Anfahrzeit 0 -> 100 % in Zehntelsekunden (1..250)
  uint8_t brk;     // Bremszeit 100 % -> 0 in Zehntelsekunden (1..250), gilt auch für Stop
  uint16_t pwmHz;  // PWM-Frequenz des Motors in Hz (GB_PWM_MIN..GB_PWM_MAX, 0 = Standard der Lok)
};
#define GB_PWM_MIN   30
#define GB_PWM_MAX   20000

struct __attribute__((packed)) CmdPacket {
  uint32_t magic;
  uint8_t  ver;
  uint8_t  type;     // PKT_CMD
  uint8_t  estop;    // 1 = sofortiger Nothalt ALLER Loks (ohne Rampe)
  uint8_t  ch;       // Funkkanal der Zentrale – Slaves wechseln sofort dorthin
                     // (Nachbarkanäle empfangen auf kurze Distanz auch noch etwas)
  uint16_t epoch;    // Startnummer der Zentrale
  uint32_t seq;      // laufende Nummer
  LocoCmd  loco[GB_MAX_LOCOS];  // Index 0 = Lok-Nr. 1
  uint8_t  tag[GB_TAG];
};

// ---------- Gekoppelter Slave -> Zentrale (Broadcast, ca. 3x pro Sekunde) ----------
#define STATUS_FLAG_LIGHT    0x01
#define STATUS_FLAG_LATCHED  0x02   // Lok steht wegen Verbindungsverlust/Neustart
#define STATUS_FLAG_UPDATING 0x04   // lädt gerade neue Firmware
#define STATUS_FLAG_BUSY     0x08   // Weichenmodul schaltet gerade
#define STATUS_FLAG_HUNTING  0x10   // Slave hört die Zentrale nicht (sucht noch) -> nicht "online"

// Reihenfolge der Lok-Pins in pins[] / PKT_PINS
enum : uint8_t { LP_FWD = 0, LP_BWD, LP_ENA, LP_LIGHT, LP_LED, LP_COUNT };

struct __attribute__((packed)) StatusPacket {
  uint32_t magic;
  uint8_t  ver;
  uint8_t  type;     // PKT_STATUS
  uint8_t  role;     // ROLE_*
  uint8_t  id;       // Nummer innerhalb der Rolle
  uint8_t  pwm;      // Lok: aktuelle PWM 0..255 (inkl. Rampe)
  int8_t   dir;      // Lok: aktuelle Fahrtrichtung
  uint8_t  flags;
  uint8_t  reserved;
  uint16_t credCrc;  // Prüfsumme der gespeicherten Zugangsdaten (0 = keine)
  uint16_t cfgCrc;   // Modul: Prüfsumme der Ausgangs-Konfiguration
  uint16_t ack;      // Modul: zuletzt empfangene Weichenbefehl-Nummer
  uint16_t fnCrc;    // Lok: Prüfsumme der Zusatzfunktions-Konfiguration
  uint8_t  fn;       // Lok: aktuell eingeschaltete Zusatzfunktionen
  uint32_t uptime;   // Sekunden seit Start
  char     fw[12];   // Firmware-Version
  uint8_t  pins[LP_COUNT];  // Lok-Pins (bei Modulen nur LP_LED belegt)
  uint8_t  tag[GB_TAG];
};

// ---------- Ungekoppelter Slave -> Zentrale (unsigniert, nur zum Koppeln) ----------
struct __attribute__((packed)) HelloPacket {
  uint32_t magic;
  uint8_t  ver;
  uint8_t  type;     // PKT_HELLO
  uint8_t  reserved[2];
  char     fw[12];
  uint8_t  pub[32];  // öffentlicher X25519-Schlüssel des Slaves
};

// ---------- Verwaltung: Zentrale -> ein bestimmter Slave (per MAC) ----------
struct __attribute__((packed)) MgmtPacket {
  uint32_t magic;
  uint8_t  ver;
  uint8_t  type;     // PKT_ASSIGN ... PKT_SWITCH, PKT_REKEY
  uint8_t  role;     // PKT_ASSIGN: Rolle
  uint8_t  id;       // PKT_ASSIGN: Nummer
  uint8_t  mac[6];   // Ziel
  uint16_t epoch;
  uint32_t seq;
  uint8_t  data[24];
  uint8_t  tag[GB_TAG];
};
// PKT_SWITCH: data[0..1]=Befehlsnummer, [2]=Spulen-Pin, [3]=Umschaltrelais-Pin,
//             [4]=Stellung (0 links/1 rechts), [5..6]=Impuls ms, [7]=Relais-Vorlauf ms

// ---------- Zugangsdaten: Zentrale -> Slave (ssid+pass AES-verschlüsselt) ----------
struct __attribute__((packed)) CredsPacket {
  uint32_t magic;
  uint8_t  ver;
  uint8_t  type;     // PKT_CREDS
  uint8_t  reserved[2];
  uint8_t  mac[6];
  uint16_t epoch;
  uint32_t seq;
  char     ssid[33];
  char     pass[65];
  uint8_t  tag[GB_TAG];
};

// ---------- Kopplung: Zentrale -> neuer Slave ----------
// Signiert mit dem aus dem X25519-Austausch abgeleiteten Schlüssel.
struct __attribute__((packed)) PairPacket {
  uint32_t magic;
  uint8_t  ver;
  uint8_t  type;     // PKT_PAIR
  uint8_t  role;
  uint8_t  id;
  uint8_t  mac[6];
  uint8_t  slavePub[32];  // an welchen Schlüssel sich das Paket richtet
  uint8_t  zPub[32];      // öffentlicher Schlüssel der Zentrale
  uint8_t  encKey[16];    // Funk-Schlüssel, verschlüsselt
  uint8_t  tag[GB_TAG];
};

// ---------- Sichere Ausgangs-Pins des WEMOS D1 Mini ESP32 ----------
// Nicht enthalten: 0, 2, 12, 15 (beeinflussen den Start), 1, 3 (USB-Seriell),
// 6–11 (Flash-Speicher), 34–39 (nur Eingänge).
static const uint8_t GB_SAFE_PINS[] = { 4, 5, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33 };
#define GB_SAFE_COUNT (sizeof(GB_SAFE_PINS) / sizeof(GB_SAFE_PINS[0]))

static inline bool gbPinSafe(uint8_t p) {
  for (size_t i = 0; i < GB_SAFE_COUNT; i++) if (GB_SAFE_PINS[i] == p) return true;
  return false;
}

// CRC-16/CCITT über Bytes (nur für Vergleiche, nicht für Sicherheit)
static inline uint16_t gbCrc16(uint16_t crc, const uint8_t *d, size_t n) {
  for (size_t k = 0; k < n; k++) {
    crc ^= (uint16_t)d[k] << 8;
    for (int i = 0; i < 8; i++) crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
  }
  return crc;
}

static inline uint16_t gbCredCrc(const char *ssid, const char *pass) {
  if (!ssid || !ssid[0]) return 0;
  uint16_t crc = gbCrc16(0xFFFF, (const uint8_t *)ssid, strlen(ssid));
  crc = gbCrc16(crc, (const uint8_t *)"\n", 1);
  if (pass) crc = gbCrc16(crc, (const uint8_t *)pass, strlen(pass));
  return crc ? crc : 1;
}

static inline uint16_t gbCfgCrc(uint8_t activeHigh, const uint8_t *pins, uint8_t n) {
  uint16_t crc = gbCrc16(0xFFFF, &activeHigh, 1);
  crc = gbCrc16(crc, &n, 1);
  crc = gbCrc16(crc, pins, n);
  return crc ? crc : 1;
}

// Prüfsumme der Zusatzfunktions-Konfiguration einer Lok
static inline uint16_t gbFnCrc(uint8_t n, const uint8_t *pins, uint8_t offMask) {
  uint16_t crc = gbCrc16(0xFFFF, &n, 1);
  crc = gbCrc16(crc, pins, n);
  crc = gbCrc16(crc, &offMask, 1);
  return crc ? crc : 1;
}

// Vergleich von Versionsnummern "a.b.c[-beta]": nur die Zahlen zählen
static inline int gbVerCmp(const char *a, const char *b) {
  int x[3] = {0, 0, 0}, y[3] = {0, 0, 0};
  sscanf(a ? a : "", "%d.%d.%d", &x[0], &x[1], &x[2]);
  sscanf(b ? b : "", "%d.%d.%d", &y[0], &y[1], &y[2]);
  for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
  return 0;
}

// Sucht eine Kennung (z. B. "GBLOKFW:") in einem Datenstrom und liest die
// Version dahinter. Die Kennung wird verschlüsselt übergeben (jedes Zeichen +1),
// damit sie im Programm selbst nicht im Klartext vorkommt.
struct GbMarkerScan {
  char    pat[16];
  uint8_t plen = 0, idx = 0, vlen = 0;
  bool    found = false, verDone = false;
  char    ver[16];
  void begin(const char *enc) {
    plen = 0;
    while (enc[plen] && plen < 15) { pat[plen] = enc[plen] - 1; plen++; }
    pat[plen] = 0; idx = 0; vlen = 0; found = false; verDone = false; ver[0] = 0;
  }
  void feed(const uint8_t *d, size_t n) {
    for (size_t i = 0; i < n; i++) {
      char c = (char)d[i];
      if (found) {
        if (verDone) return;
        bool okc = (c >= '0' && c <= '9') || c == '.' || c == '-' || (c >= 'a' && c <= 'z');
        if (!okc || vlen >= 11) verDone = true;
        else { ver[vlen++] = c; ver[vlen] = 0; }
        continue;
      }
      if (c == pat[idx]) { if (++idx == plen) found = true; }
      else idx = (c == pat[0]) ? 1 : 0;
    }
  }
};
#define GB_PAT_SLAVE    "HCMPLGX;"      // "GBLOKFW:"    (+1 verschlüsselt)
#define GB_PAT_ZENTRALE "HC[FOUSBMF;"   // "GBZENTRALE:" (+1 verschlüsselt)
