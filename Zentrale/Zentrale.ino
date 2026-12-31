/*
  =====================================================================
   Gartenbahn – ZENTRALE (Main Board)            WEMOS D1 Mini ESP32
  =====================================================================
   - Erster Start: offenes WLAN "Gartenbahn-Setup" mit Einrichtungsassistent
   - Danach: eigenes Gartenbahn-WLAN (immer an) + optional Heimnetz
   - Weboberfläche: Züge, Weichen, Geräte koppeln, Einstellungen, Updates,
     Hilfe & Anzeigen, Ereignisprotokoll
   - Weichen an der Zentrale und an Weichenmodulen (per Funk)
   - Funk zu Loks und Weichenmodulen per ESP-NOW, alle Pakete signiert mit
     einem zufälligen Funk-Schlüssel pro Anlage
   - Passwörter und Schlüssel verschlüsselt im Flash, nie über Web/Seriell lesbar

   Arduino IDE: Board "WEMOS D1 MINI ESP32",
                Partition Scheme "Minimal SPIFFS (Large APPS with OTA)"
   Weboberfläche:  http://192.168.4.1   oder   http://gartenbahn.local

   Lizenz: GPL-3.0 (geplant für die Veröffentlichung)
  =====================================================================
*/
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <errno.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include <Update.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <stdarg.h>

#include "version.h"
#include "config.h"
#include "protocol.h"
#include "gbsecure.h"
#include "webui.h"

// Update von GitHub (ghupdate.h, am Ende dieser Datei eingebunden)
void ghSetup(); void ghLoop(); bool ghBusy(); bool ghInstalling(); void ghMarkValid();
void handleGhCheck(); void handleGhInstall(); void addGhJson(String &o);
bool upActive = false;   // Upload einer Firmware über die Weboberfläche läuft

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  #define CORE_V3 1
#else
  #define CORE_V3 0
#endif

// Kennung im Programm – daran erkennt die Update-Funktion eine Zentrale-Firmware
const char FW_ID[] = "GBZENTRALE:" FW_VERSION;

#define NAME_LEN        25
#define MAX_NEW          8     // gleichzeitig angezeigte ungekoppelte Slaves
#define MAX_REMOVED      8     // gemerkte entfernte Slaves (offline entfernt)
#define NEW_TIMEOUT   5000
#define NUM_DEVICES   (GB_MAX_LOCOS + GB_MAX_MODULES)
#define SRC_ZENTRALE     0     // Weichen-Quelle: 0 = Zentrale, 1..4 = Weichenmodul
#define LOG_SIZE        60

static const uint8_t BROADCAST_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static const uint8_t DEFAULT_LOCO_PINS[LP_COUNT] = {22, 21, 17, 16, 18};

// Webserver mit zwei Korrekturen für den ESP32-Kern 3.0.7 (gemessen an der echten Zentrale):
// 1. NetworkClient::connected() prüft eine frisch angenommene Verbindung mit recv(…, 0 Bytes)
//    und wertet dann errno aus – ohne dass recv errno gesetzt hat. Steht dort noch ein Fehler
//    der vorigen Verbindung (z. B. ENOTCONN), wird die neue, gültige Verbindung verworfen und
//    zurückgesetzt. Folge: Von zwei gleichzeitigen Anfragen ging fast immer eine verloren.
//    Abhilfe: errno vor jeder Runde löschen.
// 2. Eine Verbindung ohne Anfrage (Browser öffnen solche auf Vorrat) blockiert den Server bis
//    zu 5 s (HTTP_MAX_DATA_WAIT). Wartet schon eine andere Verbindung, wird die stumme nach
//    WEB_IDLE_DROP_MS geschlossen. Eine einzelne langsame Verbindung bekommt weiter die vollen 5 s.
#define WEB_IDLE_DROP_MS 500
class GbWebServer : public WebServer {
public:
  using WebServer::WebServer;
  void handleClient() override {
    if (_currentStatus == HC_WAIT_READ && !_currentClient.available() &&
        millis() - _statusChange > WEB_IDLE_DROP_MS && _server.hasClient()) {
      _currentClient = NetworkClient();   // stumme Verbindung schließen, nächste annehmen
      _currentStatus = HC_NONE;
    }
    errno = 0;
    WebServer::handleClient();
  }
};

GbWebServer server(80);
DNSServer   dns;
Preferences prefs;
portMUX_TYPE rxMux = portMUX_INITIALIZER_UNLOCKED;

// ------------------------------------------------------------- Netzwerk
struct NetCfg {
  bool    setupDone;
  char    apSsid[33];
  char    apPass[65];
  char    homeSsid[33];
  char    homePass[65];
  uint8_t homeCh;
} net;

const char *activeApSsid = SETUP_AP_SSID;
const char *activeApPass = "";
uint16_t    credCrc = 0;
uint8_t     apChannel = AP_CHANNEL;

enum HomeState : uint8_t { HOME_OFF, HOME_CONNECTING, HOME_OK, HOME_WAIT };
HomeState homeState = HOME_OFF;
uint32_t  homeT = 0;
uint8_t   homeFails = 0;
uint32_t  restartAt = 0;

// ------------------------------------------------------------- Funk-Schlüssel
uint8_t  netKey[GB_KEY_LEN];        // aktueller Funk-Schlüssel
uint8_t  prevKey[GB_KEY_LEN];       // vorheriger Schlüssel (kurz nach einem Wechsel)
uint32_t prevKeyUntil = 0;
uint8_t  keySalt[16];
uint8_t  keyMode = 0;               // 0 = zufällig, 1 = aus eigenem Passwort
uint16_t epoch = 0;                 // Startnummer (steigt bei jedem Neustart)
uint32_t txSeq = 0;                 // laufende Nummer aller gesendeten Pakete

// ------------------------------------------------------------- Ereignisprotokoll
struct LogEv { uint32_t t; char m[100]; };
LogEv   logs[LOG_SIZE];
uint8_t logHead = 0, logCount = 0;

// ------------------------------------------------- Slaves (Loks & Module)
enum : uint8_t { UPD_NONE, UPD_QUEUED, UPD_RUNNING, UPD_DONE, UPD_FAILED };

struct Device {
  bool     known;
  uint8_t  mac[6];
  char     name[NAME_LEN];
  uint8_t  speed;
  int8_t   dir;
  bool     light;
  uint32_t estopUntil;
  uint8_t  pol;
  uint32_t lastSeen, lastBadKey;
  uint8_t  pwm;
  int8_t   adir;
  uint8_t  flags;
  uint16_t cfgCrc, ack;
  uint32_t uptime;
  char     fw[12];
  uint8_t  pins[LP_COUNT];
  bool     online, pairing;
  uint32_t lastCredSent, lastCfgSent;
  uint8_t  upd;
  uint32_t updT, updLastSend;
  uint8_t  updTries;
  // Lok: Zusatzfunktionen (Fahrstandlicht, Rauch, ...)
  uint8_t  fnState;          // eingeschaltete Funktionen (Bitmaske)
  uint16_t fnCrcRep;         // von der Lok gemeldete Prüfsumme
  uint32_t lastFnSent;
  // Lok: Fahrverhalten (Zehntelsekunden für 0 <-> 100 %)
  uint8_t  acc, brk;
  uint16_t pwmHz;
  uint8_t  vmin;             // Anfahrleistung in %: Regler 1 % = vmin, 100 % = 100 %
  // Lok: beim Hinzufügen gewählte Pinbelegung, wird nach der Kopplung übertragen (nur im RAM)
  bool     pinsWanted;
  uint8_t  wantPins[LP_COUNT];
  uint8_t  pinsTries;
  uint32_t lastPinsSent;
};
#define FN_NAME_LEN 20
struct FnCfg {               // wird so im Flash gespeichert (pro Lok)
  uint8_t count;
  uint8_t pins[GB_MAX_FUNCS];
  uint8_t offMask;           // bei Nothalt / Verbindungsverlust ausschalten
  char    names[GB_MAX_FUNCS][FN_NAME_LEN];
};
FnCfg   fnCfg[GB_MAX_LOCOS];
Device locos[GB_MAX_LOCOS];
Device mods[GB_MAX_MODULES];

Device &devAt(int k) { return k < GB_MAX_LOCOS ? locos[k] : mods[k - GB_MAX_LOCOS]; }
uint8_t roleAt(int k) { return k < GB_MAX_LOCOS ? ROLE_LOCO : ROLE_SWITCH; }
int     numAt(int k)  { return k < GB_MAX_LOCOS ? k + 1 : k - GB_MAX_LOCOS + 1; }

struct NewDev { uint8_t mac[6]; uint32_t lastSeen; bool used; char fw[12]; uint8_t pub[32]; };
NewDev newDevs[MAX_NEW];

uint8_t removed[MAX_REMOVED][6];
uint8_t removedCount = 0;

// Empfangspuffer: rohe Pakete aus dem Funk-Callback, ausgewertet in loop()
struct RxItem { uint8_t mac[6]; uint8_t len; uint8_t data[64]; };
static_assert(sizeof(StatusPacket) <= 64 && sizeof(HelloPacket) <= 64, "Empfangspuffer der Zentrale zu klein");
RxItem  rxRing[16];
uint8_t rxHead = 0, rxCount = 0;

// Laufende Kopplung (Paket wird wiederholt, bis der Slave antwortet)
struct PendingPair { bool active; int k; PairPacket pkt; uint32_t t0, last; } pend;

// Gespeicherte Slave-Firmware (liegt im freien Update-Bereich der Zentrale)
uint32_t slaveFwLen = 0;
char     slaveFwVer[16] = "";

// --------------------------------------------------------------- Weichen
struct SwitchCfg {          // wird so im Flash gespeichert
  char    name[NAME_LEN];
  uint8_t src;
  uint8_t pin;
  uint8_t pos;
};
struct SwitchRt { uint8_t target; bool queued, active, failed; };
SwitchCfg swc[MAX_SWITCHES];
SwitchRt  swr[MAX_SWITCHES];
uint8_t   swCount = 0;
uint8_t   zPol = DEFAULT_POLARITY_PIN;

uint8_t  swQueue[MAX_SWITCHES];
uint8_t  swHead = 0, swLen = 0;
enum SwState : uint8_t { SW_IDLE, SW_RELAY_ON, SW_PULSE, SW_RELAY_OFF, SW_REMOTE, SW_REMOTE_WAIT, SW_GAP };
SwState  swState = SW_IDLE;
int8_t   swCur   = -1;
uint8_t  swPos   = 0;
uint32_t swT     = 0, swLastSend = 0;
uint16_t modSeq  = 0;

// ------------------------------------------------------------- Allgemein
uint32_t estopUntil  = 0;
bool     cmdDirty    = true;
uint32_t lastCmdSent = 0;

// =====================================================================
//  Hilfsfunktionen
// =====================================================================
void logEvent(const char *fmt, ...) {
  LogEv &e = logs[(logHead + logCount) % LOG_SIZE];
  if (logCount < LOG_SIZE) logCount++; else logHead = (logHead + 1) % LOG_SIZE;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(e.m, sizeof(e.m), fmt, ap);
  va_end(ap);
  e.t = millis();
  Serial.println(e.m);
}

inline void outWrite(uint8_t pin, bool on) {
  digitalWrite(pin, (on == (bool)RELAY_ACTIVE_HIGH) ? HIGH : LOW);
}
void outInit(uint8_t pin) { pinMode(pin, OUTPUT); outWrite(pin, false); }

long clampL(long v, long lo, long hi) { return v < lo ? lo : (v > hi ? hi : v); }
bool timeActive(uint32_t until) { return (int32_t)(until - millis()) > 0; }
bool estopActive() { return timeActive(estopUntil); }
bool macEq(const uint8_t *a, const uint8_t *b) { return memcmp(a, b, 6) == 0; }

String macToStr(const uint8_t *m) {
  char b[18];
  snprintf(b, sizeof(b), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
  return String(b);
}

bool parseMac(const String &s, uint8_t *out) {
  unsigned v[6];
  if (sscanf(s.c_str(), "%x:%x:%x:%x:%x:%x", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return false;
  for (int i = 0; i < 6; i++) { if (v[i] > 255) return false; out[i] = (uint8_t)v[i]; }
  return true;
}

void sanitizeName(const String &in, char *out, size_t cap) {
  size_t j = 0;
  for (size_t i = 0; i < in.length() && j < cap - 1; i++) {
    uint8_t c = (uint8_t)in[i];
    if (c < 0x20 || c == '"' || c == '\\' || c == '<' || c == '>') continue;
    out[j++] = (char)c;
  }
  size_t k = j;
  while (k > 0 && ((uint8_t)out[k - 1] & 0xC0) == 0x80) k--;
  if (k > 0) {
    uint8_t lead = (uint8_t)out[k - 1];
    size_t need = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
    if (j - (k - 1) < need) j = k - 1;
  }
  out[j] = 0;
  while (j > 0 && out[j - 1] == ' ') out[--j] = 0;
  size_t s = 0;
  while (out[s] == ' ') s++;
  if (s) memmove(out, out + s, j - s + 1);
}

bool printableOnly(const String &s) {
  for (size_t i = 0; i < s.length(); i++) if ((uint8_t)s[i] < 0x20) return false;
  return true;
}

void addJsonStr(String &o, const char *s) {
  o += '"';
  for (; *s; s++) {
    char c = *s;
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c >= 0x20) o += c;
  }
  o += '"';
}

void addJsonPins(String &o, const uint8_t *p, int n) {
  o += '[';
  for (int i = 0; i < n; i++) { if (i) o += ','; o += (int)p[i]; }
  o += ']';
}

// =====================================================================
//  Pins: welche sind an einer Quelle (Zentrale / Modul) belegt?
// =====================================================================
uint8_t modLedPin(int m) {
  uint8_t p = mods[m].pins[LP_LED];
  return gbPinSafe(p) ? p : 18;
}

bool pinUsed(uint8_t src, uint8_t pin, int ignoreSwitch = -1) {
  if (src == SRC_ZENTRALE) {
    if (pin == PIN_STATUS_LED || pin == zPol) return true;
  } else {
    int m = src - 1;
    if (pin == mods[m].pol || pin == modLedPin(m)) return true;
  }
  for (int i = 0; i < swCount; i++)
    if (i != ignoreSwitch && swc[i].src == src && swc[i].pin == pin) return true;
  return false;
}

void releaseLocalPin(uint8_t pin) {
  if (!pinUsed(SRC_ZENTRALE, pin)) pinMode(pin, INPUT);
}

uint8_t modCfgPins(int m, uint8_t *out) {
  uint8_t n = 0;
  out[n++] = mods[m].pol;
  for (int i = 0; i < swCount && n < 22; i++) if (swc[i].src == m + 1) out[n++] = swc[i].pin;
  return n;
}

uint16_t modCfgCrc(int m) {
  uint8_t p[22];
  uint8_t n = modCfgPins(m, p);
  return gbCfgCrc(RELAY_ACTIVE_HIGH, p, n);
}

// =====================================================================
//  Einstellungen (Flash)
// =====================================================================
String keyDev(char kind, char what, int i) { return String(kind) + String(what) + String(i + 1); }
String defaultName(uint8_t role, int i) { return (role == ROLE_LOCO ? "Lok " : "Weichenmodul ") + String(i + 1); }

void saveSwitches() {
  if (swCount) prefs.putBytes("swt", swc, swCount * sizeof(SwitchCfg));
  else { uint8_t z = 0; prefs.putBytes("swt", &z, 1); }
}

void saveDevice(int k) {
  Device &d = devAt(k);
  char kind = roleAt(k) == ROLE_LOCO ? 'l' : 'm';
  int  i = numAt(k) - 1;
  if (d.known) {
    prefs.putBytes(keyDev(kind, 'm', i).c_str(), d.mac, 6);
    prefs.putString(keyDev(kind, 'n', i).c_str(), d.name);
    if (kind == 'm') prefs.putUChar(keyDev(kind, 'p', i).c_str(), d.pol);
  } else {
    prefs.remove(keyDev(kind, 'm', i).c_str());
    prefs.remove(keyDev(kind, 'n', i).c_str());
    prefs.remove(keyDev(kind, 'p', i).c_str());
    if (kind == 'l') {
      memset(&fnCfg[i], 0, sizeof(FnCfg)); prefs.remove(keyDev('l', 'f', i).c_str());
      prefs.remove(keyDev('l', 'r', i).c_str());
      d.acc = DEFAULT_ACC_DS; d.brk = DEFAULT_BRK_DS; d.pwmHz = DEFAULT_PWM_HZ; d.vmin = 0;
    }
  }
}

// Fahrverhalten im Flash: Anfahren, Bremsen (Zehntelsek.), PWM-Frequenz (Hz, 2 Byte),
// Anfahrleistung (%)
void saveRamp(int i) {
  uint8_t r[5] = { locos[i].acc, locos[i].brk, (uint8_t)(locos[i].pwmHz & 0xFF), (uint8_t)(locos[i].pwmHz >> 8), locos[i].vmin };
  prefs.putBytes(keyDev('l', 'r', i).c_str(), r, 5);
}

// Reglerstellung (0..100 %) -> gesendete Leistung: 1 % entspricht der Anfahrleistung
uint8_t speedOut(const Device &l) {
  if (!l.speed || !l.vmin) return l.speed;
  uint16_t v = l.vmin + ((uint16_t)l.speed * (100 - l.vmin) + 99) / 100;
  return v > 100 ? 100 : (uint8_t)v;
}

void saveFnCfg(int i) { prefs.putBytes(keyDev('l', 'f', i).c_str(), &fnCfg[i], sizeof(FnCfg)); }

uint16_t fnCfgCrc(int i) { return gbFnCrc(fnCfg[i].count, fnCfg[i].pins, fnCfg[i].offMask); }

// Funktionen mit "bei Nothalt/Verbindungsverlust aus" abschalten
void fnSafeOff(int i) { locos[i].fnState &= ~fnCfg[i].offMask; }

void clearDevice(int k) {
  Device &d = devAt(k);
  memset(&d, 0, sizeof(d));
  strlcpy(d.name, defaultName(roleAt(k), numAt(k) - 1).c_str(), NAME_LEN);
  d.pol = MODULE_DEFAULT_POLARITY_PIN;
  memcpy(d.pins, DEFAULT_LOCO_PINS, LP_COUNT);
  d.acc = DEFAULT_ACC_DS; d.brk = DEFAULT_BRK_DS; d.pwmHz = DEFAULT_PWM_HZ; d.vmin = 0;
}

void saveKey() {
  gbSecretPut(prefs, "s_net", netKey, GB_KEY_LEN);
  prefs.putUChar("kmode", keyMode);
}

void loadSettings() {
  prefs.begin("gartenbahn", false);

  memset(&net, 0, sizeof(net));
  net.setupDone = prefs.getBool("setup", false);
  strlcpy(net.apSsid,   prefs.getString("apssid", DEFAULT_AP_SSID).c_str(), sizeof(net.apSsid));
  strlcpy(net.homeSsid, prefs.getString("hssid", "").c_str(), sizeof(net.homeSsid));
  gbSecretGetStr(prefs, "s_ap",   net.apPass,   sizeof(net.apPass));
  gbSecretGetStr(prefs, "s_home", net.homePass, sizeof(net.homePass));
  net.homeCh = prefs.getUChar("hch", 0);
  if (net.setupDone && strlen(net.apPass) < 8) {
    // Passwort nicht lesbar (z. B. Flash von anderem Chip kopiert) -> neu einrichten
    net.setupDone = false;
    logEvent("Gespeichertes WLAN-Passwort nicht lesbar – bitte neu einrichten");
  }

  // Funk-Schlüssel: beim allerersten Start zufällig erzeugen
  if (prefs.getBytes("salt", keySalt, 16) != 16) { gbRandom(keySalt, 16); prefs.putBytes("salt", keySalt, 16); }
  keyMode = prefs.getUChar("kmode", 0);
  if (gbSecretGet(prefs, "s_net", netKey, GB_KEY_LEN) != GB_KEY_LEN) {
    gbRandom(netKey, GB_KEY_LEN);
    keyMode = 0;
    saveKey();
    logEvent("Neuer zufälliger Funk-Schlüssel erzeugt (ID %s)", gbKeyId(netKey).c_str());
  }
  epoch = prefs.getUShort("boot", 0) + 1;
  prefs.putUShort("boot", epoch);

  for (int k = 0; k < NUM_DEVICES; k++) {
    clearDevice(k);
    Device &d = devAt(k);
    char kind = roleAt(k) == ROLE_LOCO ? 'l' : 'm';
    int  i = numAt(k) - 1;
    d.known = prefs.getBytes(keyDev(kind, 'm', i).c_str(), d.mac, 6) == 6;
    if (d.known) strlcpy(d.name, prefs.getString(keyDev(kind, 'n', i).c_str(), d.name).c_str(), NAME_LEN);
    d.pol = prefs.getUChar(keyDev(kind, 'p', i).c_str(), MODULE_DEFAULT_POLARITY_PIN);
    if (kind == 'l') {
      memset(&fnCfg[i], 0, sizeof(FnCfg));
      if (d.known && prefs.getBytesLength(keyDev('l', 'f', i).c_str()) == sizeof(FnCfg))
        prefs.getBytes(keyDev('l', 'f', i).c_str(), &fnCfg[i], sizeof(FnCfg));
      if (fnCfg[i].count > GB_MAX_FUNCS) memset(&fnCfg[i], 0, sizeof(FnCfg));
      for (int f = 0; f < GB_MAX_FUNCS; f++) fnCfg[i].names[f][FN_NAME_LEN - 1] = 0;
      uint8_t r[5] = { DEFAULT_ACC_DS, DEFAULT_BRK_DS, 0, 0, 0 };
      size_t rl = d.known ? prefs.getBytesLength(keyDev('l', 'r', i).c_str()) : 0;
      if (rl == 2 || rl == 4 || rl == 5) prefs.getBytes(keyDev('l', 'r', i).c_str(), r, rl);
      d.acc = r[0] ? r[0] : DEFAULT_ACC_DS;
      d.brk = r[1] ? r[1] : DEFAULT_BRK_DS;
      uint16_t hz = r[2] | (r[3] << 8);
      d.pwmHz = (hz >= GB_PWM_MIN && hz <= GB_PWM_MAX) ? hz : DEFAULT_PWM_HZ;
      d.vmin = r[4] <= VMIN_MAX ? r[4] : 0;
    }
  }
  removedCount = prefs.getBytesLength("rm") / 6;
  if (removedCount > MAX_REMOVED) removedCount = 0;
  if (removedCount) prefs.getBytes("rm", removed, removedCount * 6);

  slaveFwLen = prefs.getUInt("lfwlen", 0);
  strlcpy(slaveFwVer, prefs.getString("lfwver", "").c_str(), sizeof(slaveFwVer));
  if (!slaveFwLen) slaveFwVer[0] = 0;

  zPol = prefs.getUChar("zpol", DEFAULT_POLARITY_PIN);
  if (!gbPinSafe(zPol) || zPol == PIN_STATUS_LED) zPol = DEFAULT_POLARITY_PIN;

  if (prefs.isKey("swt")) {
    size_t len = prefs.getBytesLength("swt");
    swCount = min((size_t)MAX_SWITCHES, len / sizeof(SwitchCfg));
    if (swCount) prefs.getBytes("swt", swc, swCount * sizeof(SwitchCfg));
  } else {
    swCount = sizeof(DEFAULT_SWITCH_PINS);
    for (int i = 0; i < swCount; i++) {
      memset(&swc[i], 0, sizeof(SwitchCfg));
      snprintf(swc[i].name, NAME_LEN, "Weiche %d", i + 1);
      swc[i].src = SRC_ZENTRALE;
      swc[i].pin = DEFAULT_SWITCH_PINS[i];
    }
    saveSwitches();
  }
  for (int i = 0; i < swCount; i++) {
    swc[i].name[NAME_LEN - 1] = 0;
    memset(&swr[i], 0, sizeof(SwitchRt));
    swr[i].target = swc[i].pos;
  }
}

void saveRemoved() {
  if (removedCount) prefs.putBytes("rm", removed, removedCount * 6);
  else              prefs.remove("rm");
}

void invalidateSlaveFw() {
  slaveFwLen = 0;
  slaveFwVer[0] = 0;
  prefs.remove("lfwlen");
  prefs.remove("lfwver");
}

// =====================================================================
//  ESP-NOW: Senden (alles signiert, mit laufender Nummer)
// =====================================================================
void espSend(const void *p, size_t len) { esp_now_send(BROADCAST_MAC, (const uint8_t *)p, len); }

void sendMgmt(uint8_t type, const uint8_t *mac, uint8_t role = 0, uint8_t id = 0,
              const uint8_t *data = nullptr, size_t len = 0) {
  MgmtPacket p = {};
  p.magic = GB_MAGIC; p.ver = GB_PROTO_VER; p.type = type; p.role = role; p.id = id;
  memcpy(p.mac, mac, 6);
  p.epoch = epoch; p.seq = ++txSeq;
  if (data && len) memcpy(p.data, data, min(len, sizeof(p.data)));
  gbSign(netKey, (uint8_t *)&p, sizeof(p));
  espSend(&p, sizeof(p));
}

// WLAN-Zugangsdaten verschlüsselt an einen Slave senden (für Updates & Notfall-WLAN)
void sendCreds(const uint8_t *mac) {
  CredsPacket c = {};
  c.magic = GB_MAGIC; c.ver = GB_PROTO_VER; c.type = PKT_CREDS;
  memcpy(c.mac, mac, 6);
  c.epoch = epoch; c.seq = ++txSeq;
  strlcpy(c.ssid, activeApSsid, sizeof(c.ssid));
  strlcpy(c.pass, activeApPass, sizeof(c.pass));
  uint8_t nonce[16];
  gbNonce(nonce, c.epoch, c.seq, PKT_CREDS, mac);
  gbAesCtr(netKey, nonce, (uint8_t *)c.ssid, sizeof(c.ssid) + sizeof(c.pass));
  gbSign(netKey, (uint8_t *)&c, sizeof(c));
  espSend(&c, sizeof(c));
}

void sendModCfg(int m) {
  uint8_t d[24];
  d[0] = RELAY_ACTIVE_HIGH;
  d[1] = modCfgPins(m, d + 2);
  sendMgmt(PKT_MODCFG, mods[m].mac, 0, 0, d, 2 + d[1]);
}

void sendFnCfg(int i) {
  uint8_t d[24] = {0};
  d[0] = fnCfg[i].count;
  memcpy(d + 1, fnCfg[i].pins, GB_MAX_FUNCS);
  d[9] = fnCfg[i].offMask;
  sendMgmt(PKT_FUNCCFG, locos[i].mac, 0, 0, d, 10);
}

void sendSwitchCmd(int m, uint16_t seq, uint8_t coil, uint8_t pos) {
  uint8_t d[8];
  d[0] = seq & 0xFF; d[1] = seq >> 8;
  d[2] = coil; d[3] = mods[m].pol; d[4] = pos;
  d[5] = PULSE_MS & 0xFF; d[6] = PULSE_MS >> 8;
  d[7] = RELAY_SETTLE_MS;
  sendMgmt(PKT_SWITCH, mods[m].mac, 0, 0, d, sizeof(d));
}

// Neuen Funk-Schlüssel an einen Slave senden (verschlüsselt mit dem alten)
void sendRekey(const uint8_t *mac, const uint8_t *newKey) {
  MgmtPacket p = {};
  p.magic = GB_MAGIC; p.ver = GB_PROTO_VER; p.type = PKT_REKEY;
  memcpy(p.mac, mac, 6);
  p.epoch = epoch; p.seq = ++txSeq;
  memcpy(p.data, newKey, GB_KEY_LEN);
  uint8_t nonce[16];
  gbNonce(nonce, p.epoch, p.seq, PKT_REKEY, mac);
  gbAesCtr(netKey, nonce, p.data, GB_KEY_LEN);
  gbSign(netKey, (uint8_t *)&p, sizeof(p));
  espSend(&p, sizeof(p));
}

// =====================================================================
//  Weichen – nicht blockierender Ablauf (immer eine nach der anderen)
// =====================================================================
void queueSwitch(uint8_t i, uint8_t pos) {
  if (i >= swCount) return;
  swr[i].target = pos ? 1 : 0;
  swr[i].failed = false;
  if (!swr[i].queued && swLen < MAX_SWITCHES) {
    swQueue[(swHead + swLen) % MAX_SWITCHES] = i;
    swLen++;
    swr[i].queued = true;
  }
}

void finishSwitch(bool ok) {
  if (ok) {
    swc[swCur].pos = swPos;
    saveSwitches();
  } else {
    swr[swCur].failed = true;
    swr[swCur].target = swc[swCur].pos;
  }
  swState = SW_GAP;
  swT = millis();
}

void processSwitches() {
  uint32_t now = millis();
  switch (swState) {
    case SW_IDLE: {
      if (!swLen) return;
      swCur = swQueue[swHead];
      swHead = (swHead + 1) % MAX_SWITCHES;
      swLen--;
      swr[swCur].queued = false;
      swr[swCur].active = true;
      swPos = swr[swCur].target;
      SwitchCfg &s = swc[swCur];
      Serial.printf("Weiche %d (%s) -> %s\n", swCur + 1, s.name, swPos ? "Rechts" : "Links");
      swT = now;
      if (s.src == SRC_ZENTRALE) {
        if (swPos == 1) { outWrite(zPol, true); swState = SW_RELAY_ON; }
        else            { outWrite(s.pin, true); swState = SW_PULSE; }
      } else {
        int m = s.src - 1;
        if (!mods[m].known || !mods[m].online) {
          logEvent("Weiche \"%s\" nicht geschaltet: %s offline", s.name, mods[m].name);
          finishSwitch(false);
        } else {
          modSeq++;
          if (!modSeq) modSeq = 1;
          sendSwitchCmd(m, modSeq, s.pin, swPos);
          swLastSend = now;
          swState = SW_REMOTE;
        }
      }
      break;
    }
    case SW_RELAY_ON:
      if (now - swT >= RELAY_SETTLE_MS) { outWrite(swc[swCur].pin, true); swState = SW_PULSE; swT = now; }
      break;
    case SW_PULSE:
      if (now - swT >= PULSE_MS) {
        outWrite(swc[swCur].pin, false);
        if (swPos == 1) { swState = SW_RELAY_OFF; swT = now; }
        else finishSwitch(true);
      }
      break;
    case SW_RELAY_OFF:
      if (now - swT >= RELAY_SETTLE_MS) { outWrite(zPol, false); finishSwitch(true); }
      break;
    case SW_REMOTE: {
      int m = swc[swCur].src - 1;
      if (mods[m].ack == modSeq) { swState = SW_REMOTE_WAIT; swT = now; }
      else if (now - swT > 2500) {
        logEvent("Weiche \"%s\" nicht geschaltet: %s antwortet nicht", swc[swCur].name, mods[m].name);
        finishSwitch(false);
      }
      else if (now - swLastSend > 250) { sendSwitchCmd(m, modSeq, swc[swCur].pin, swPos); swLastSend = now; }
      break;
    }
    case SW_REMOTE_WAIT:
      if (now - swT >= PULSE_MS + 2 * RELAY_SETTLE_MS + 50) finishSwitch(true);
      break;
    case SW_GAP:
      if (now - swT >= SWITCH_GAP_MS) { swr[swCur].active = false; swCur = -1; swState = SW_IDLE; }
      break;
  }
}

void bootSwitches() {
#if BOOT_SWITCH_MODE == 1
  for (int i = 0; i < swCount; i++) if (swc[i].src == SRC_ZENTRALE) queueSwitch(i, 0);
#elif BOOT_SWITCH_MODE == 2
  for (int i = 0; i < swCount; i++) if (swc[i].src == SRC_ZENTRALE) queueSwitch(i, swc[i].pos);
#endif
}

void initLocalOutputs() {
  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, LOW);
  outInit(zPol);
  for (int i = 0; i < swCount; i++) if (swc[i].src == SRC_ZENTRALE) outInit(swc[i].pin);
}

// =====================================================================
//  ESP-NOW: Empfang
// =====================================================================
#if CORE_V3
void onEspNowRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  const uint8_t *mac = info->src_addr;
#else
void onEspNowRecv(const uint8_t *mac, const uint8_t *data, int len) {
#endif
  if (len < 6 || len > 64) return;
  if (*(const uint32_t *)data != GB_MAGIC || data[4] != GB_PROTO_VER) return;
  if (data[5] != PKT_STATUS && data[5] != PKT_HELLO) return;
  portENTER_CRITICAL(&rxMux);
  if (rxCount < 16) {
    RxItem &it = rxRing[(rxHead + rxCount) % 16];
    memcpy(it.mac, mac, 6);
    memcpy(it.data, data, len);
    it.len = len;
    rxCount++;
  }
  portEXIT_CRITICAL(&rxMux);
}

int devOfMac(const uint8_t *mac) {
  for (int k = 0; k < NUM_DEVICES; k++) if (devAt(k).known && macEq(devAt(k).mac, mac)) return k;
  return -1;
}

int removedIndex(const uint8_t *mac) {
  for (int i = 0; i < removedCount; i++) if (macEq(removed[i], mac)) return i;
  return -1;
}

void dropRemoved(int r) {
  for (int i = r; i < removedCount - 1; i++) memcpy(removed[i], removed[i + 1], 6);
  removedCount--;
  saveRemoved();
}

void addRemoved(const uint8_t *mac) {
  if (removedIndex(mac) >= 0) return;
  if (removedCount >= MAX_REMOVED) { memmove(removed[0], removed[1], (MAX_REMOVED - 1) * 6); removedCount--; }
  memcpy(removed[removedCount++], mac, 6);
  saveRemoved();
}

int newIndex(const uint8_t *mac) {
  for (int i = 0; i < MAX_NEW; i++) if (newDevs[i].used && macEq(newDevs[i].mac, mac)) return i;
  return -1;
}

// Ungekoppelter Slave meldet sich (HELLO) -> in die Liste "Gerät hinzufügen"
void handleHello(const uint8_t *mac, const HelloPacket &h, uint32_t now) {
  int r = removedIndex(mac);
  if (r >= 0) dropRemoved(r);
  if (pend.active && macEq(pend.pkt.mac, mac) && memcmp(pend.pkt.slavePub, h.pub, 32) == 0) return;  // Kopplung läuft
  int idx = newIndex(mac);
  if (idx < 0) {
    int freeIdx = -1, oldest = 0;
    for (int i = 0; i < MAX_NEW; i++) {
      if (!newDevs[i].used && freeIdx < 0) freeIdx = i;
      if (newDevs[i].lastSeen < newDevs[oldest].lastSeen) oldest = i;
    }
    idx = freeIdx >= 0 ? freeIdx : oldest;
    memcpy(newDevs[idx].mac, mac, 6);
    newDevs[idx].used = true;
    int k = devOfMac(mac);
    if (k >= 0) logEvent("%s hat seine Kopplung verloren – bitte neu hinzufügen", devAt(k).name);
    else        logEvent("Neues Gerät gefunden: %s", macToStr(mac).c_str());
  }
  newDevs[idx].lastSeen = now;
  memcpy(newDevs[idx].fw, h.fw, sizeof(h.fw));
  newDevs[idx].fw[sizeof(h.fw) - 1] = 0;
  memcpy(newDevs[idx].pub, h.pub, 32);
}

// Gekoppelter Slave meldet seinen Zustand (signiert)
void handleStatus(const uint8_t *mac, const StatusPacket &p, uint32_t now) {
  bool ok = gbVerify(netKey, (const uint8_t *)&p, sizeof(p)) ||
            (timeActive(prevKeyUntil) && gbVerify(prevKey, (const uint8_t *)&p, sizeof(p)));
  int k = devOfMac(mac);
  if (!ok) {
    if (k >= 0) {
      Device &d = devAt(k);
      if (!d.lastBadKey || now - d.lastBadKey > 60000) logEvent("%s: falscher Funk-Schlüssel", d.name);
      d.lastBadKey = now;
    }
    return;
  }

  if (k >= 0) {
    Device &d = devAt(k);
    uint8_t role = roleAt(k);
    int num = numAt(k);
    if (p.role == role && p.id == num) {
      // Sucht der Slave noch (hört uns nur über einen Nachbarkanal o. ä.), gilt er nicht als online
      if (!(p.flags & STATUS_FLAG_HUNTING)) d.lastSeen = now;
      d.lastBadKey = 0;
      d.pwm = p.pwm; d.adir = p.dir; d.flags = p.flags; d.uptime = p.uptime;
      d.cfgCrc = p.cfgCrc; d.ack = p.ack;
      memcpy(d.fw, p.fw, sizeof(d.fw)); d.fw[sizeof(d.fw) - 1] = 0;
      memcpy(d.pins, p.pins, LP_COUNT);
      if (d.pairing) {
        d.pairing = false;
        if (pend.active && pend.k == k) pend.active = false;
        logEvent("%s gekoppelt", d.name);
      }
      if (p.credCrc != credCrc && now - d.lastCredSent > 3000) { d.lastCredSent = now; sendCreds(mac); }
      if (role == ROLE_SWITCH && p.cfgCrc != modCfgCrc(num - 1) && now - d.lastCfgSent > 1000) {
        d.lastCfgSent = now;
        sendModCfg(num - 1);
      }
      if (role == ROLE_LOCO && d.pinsWanted) {               // beim Hinzufügen gewählte Pins übertragen
        if (memcmp(d.pins, d.wantPins, LP_COUNT) == 0) {
          d.pinsWanted = false;
          if (d.pinsTries) logEvent("%s: Pinbelegung übernommen", d.name);
        } else if (d.pinsTries >= 5) {
          d.pinsWanted = false;
          logEvent("%s: Pinbelegung nicht übernommen – bitte unter Pins prüfen", d.name);
        } else if (!d.lastPinsSent || now - d.lastPinsSent > 4000) {
          d.lastPinsSent = now;
          if (!d.pinsTries++) logEvent("%s: gewählte Pinbelegung wird übertragen", d.name);
          for (int i = 0; i < 3; i++) { sendMgmt(PKT_PINS, mac, 0, 0, d.wantPins, LP_COUNT); delay(5); }
        }
      }
      d.fnCrcRep = p.fnCrc;
      if (role == ROLE_LOCO && p.fnCrc != fnCfgCrc(num - 1) && now - d.lastFnSent > 1000) {
        d.lastFnSent = now;
        sendFnCfg(num - 1);
      }
    } else {
      sendMgmt(PKT_ASSIGN, mac, role, num);
    }
    return;
  }

  if (removedIndex(mac) >= 0) { sendMgmt(PKT_UNASSIGN, mac); return; }

  // Gerät mit unserem Schlüssel, aber der Zentrale unbekannt (z. B. Werkseinstellungen
  // der Zentrale mit gleichem Schlüssel). Ist der Platz frei, wird es übernommen.
  int slot = -1;
  if (p.role == ROLE_LOCO && p.id >= 1 && p.id <= GB_MAX_LOCOS && !locos[p.id - 1].known) slot = p.id - 1;
  if (p.role == ROLE_SWITCH && p.id >= 1 && p.id <= GB_MAX_MODULES && !mods[p.id - 1].known) slot = GB_MAX_LOCOS + p.id - 1;
  if (slot >= 0) {
    Device &d = devAt(slot);
    d.known = true;
    memcpy(d.mac, mac, 6);
    saveDevice(slot);
    logEvent("Gerät %s wieder übernommen", macToStr(mac).c_str());
    handleStatus(mac, p, now);
    return;
  }
  sendMgmt(PKT_UNASSIGN, mac);
}

void processRx() {
  uint32_t now = millis();
  while (true) {
    RxItem it;
    portENTER_CRITICAL(&rxMux);
    if (!rxCount) { portEXIT_CRITICAL(&rxMux); break; }
    it = rxRing[rxHead];
    rxHead = (rxHead + 1) % 16;
    rxCount--;
    portEXIT_CRITICAL(&rxMux);
    if (it.data[5] == PKT_STATUS && it.len == sizeof(StatusPacket)) {
      StatusPacket p; memcpy(&p, it.data, sizeof(p));
      handleStatus(it.mac, p, now);
    } else if (it.data[5] == PKT_HELLO && it.len == sizeof(HelloPacket)) {
      HelloPacket h; memcpy(&h, it.data, sizeof(h));
      handleHello(it.mac, h, now);
    }
  }
}

// Kopplungspaket wiederholen, bis der Slave sich mit dem neuen Schlüssel meldet
void processPairing() {
  if (!pend.active) return;
  uint32_t now = millis();
  if (now - pend.t0 > 8000) {
    pend.active = false;
    Device &d = devAt(pend.k);
    if (d.pairing) logEvent("Kopplung von %s nicht bestätigt – Gerät prüfen", d.name);
    return;
  }
  if (now - pend.last > 400) { espSend(&pend.pkt, sizeof(pend.pkt)); pend.last = now; }
}

void setupEspNow() {
  if (esp_now_init() != ESP_OK) { Serial.println("FEHLER: ESP-NOW"); return; }
  esp_now_register_recv_cb(onEspNowRecv);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, BROADCAST_MAC, 6);
  peer.channel = 0;
  peer.ifidx   = WIFI_IF_AP;
  peer.encrypt = false;
  if (esp_now_add_peer(&peer) != ESP_OK) Serial.println("FEHLER: Broadcast-Peer");
  Serial.println("ESP-NOW bereit");
}

void sendCommands(bool force) {
  uint32_t now = millis();
  bool due = (now - lastCmdSent >= CMD_INTERVAL_MS) || (cmdDirty && now - lastCmdSent >= 20);
  if (!force && !due) return;
  CmdPacket p = {};
  p.magic = GB_MAGIC; p.ver = GB_PROTO_VER; p.type = PKT_CMD;
  p.estop = estopActive() ? 1 : 0;
  p.ch    = apChannel;
  p.epoch = epoch; p.seq = ++txSeq;
  for (int i = 0; i < GB_MAX_LOCOS; i++) {
    p.loco[i].speed = speedOut(locos[i]);
    p.loco[i].dir   = locos[i].dir;
    p.loco[i].flags = (locos[i].light ? LOCO_FLAG_LIGHT : 0) |
                      (timeActive(locos[i].estopUntil) ? LOCO_FLAG_ESTOP : 0);
    p.loco[i].fn    = locos[i].fnState;
    p.loco[i].acc   = locos[i].acc;
    p.loco[i].brk   = locos[i].brk;
    p.loco[i].pwmHz = locos[i].pwmHz;
  }
  gbSign(netKey, (uint8_t *)&p, sizeof(p));
  espSend(&p, sizeof(p));
  lastCmdSent = now;
  cmdDirty = false;
}

void emergencyStop(const char *why) {
  for (int i = 0; i < GB_MAX_LOCOS; i++) { locos[i].speed = 0; locos[i].dir = 0; fnSafeOff(i); }
  estopUntil = millis() + 1500;
  cmdDirty = true;
  logEvent("NOTHALT alle Loks (%s)", why);
}

void checkDevices() {
  uint32_t now = millis();
  for (int k = 0; k < NUM_DEVICES; k++) {
    Device &d = devAt(k);
    bool on = d.known && d.lastSeen != 0 && (now - d.lastSeen) < LOCO_OFFLINE_MS;
    if (on && !d.online) logEvent("%s verbunden (Firmware %s)", d.name, d.fw);
    if (!on && d.online) {
      if (roleAt(k) == ROLE_LOCO) { d.speed = 0; d.dir = 0; fnSafeOff(k); cmdDirty = true; }
      logEvent("%s: Verbindung verloren", d.name);
    }
    d.online = on;
  }
  for (int i = 0; i < MAX_NEW; i++)
    if (newDevs[i].used && now - newDevs[i].lastSeen > NEW_TIMEOUT) newDevs[i].used = false;
}

void processUpdates() {
  uint32_t now = millis();
  for (int k = 0; k < NUM_DEVICES; k++) {
    Device &d = devAt(k);
    if (d.upd != UPD_RUNNING) continue;
    if (d.online && gbVerCmp(d.fw, slaveFwVer) == 0 && strcmp(d.fw, slaveFwVer) == 0 && !(d.flags & STATUS_FLAG_UPDATING)) {
      d.upd = UPD_DONE;
      logEvent("%s aktualisiert auf %s", d.name, d.fw);
    } else if (now - d.updT > LOCO_UPDATE_TIMEOUT) {
      d.upd = UPD_FAILED;
      logEvent("%s: Update fehlgeschlagen (Zeitüberschreitung)", d.name);
    } else if (d.online && !(d.flags & STATUS_FLAG_UPDATING) && d.updTries < 4 && now - d.updLastSend > 3000) {
      sendMgmt(PKT_UPDATE, d.mac);
      d.updTries++;
      d.updLastSend = now;
    }
    return;
  }
  for (int k = 0; k < NUM_DEVICES; k++) {
    Device &d = devAt(k);
    if (d.upd != UPD_QUEUED) continue;
    if (!slaveFwLen || !d.known) { d.upd = UPD_FAILED; continue; }
    emergencyStop("Firmware-Update");
    d.upd = UPD_RUNNING;
    d.updT = d.updLastSend = now;
    d.updTries = 1;
    sendMgmt(PKT_UPDATE, d.mac);
    logEvent("%s: Update auf %s gestartet", d.name, slaveFwVer);
    return;
  }
}

// =====================================================================
//  WLAN
// =====================================================================
void homeBegin(bool fullScan) {
  if (fullScan || !net.homeCh) WiFi.begin(net.homeSsid, net.homePass);
  else                         WiFi.begin(net.homeSsid, net.homePass, net.homeCh);
  homeState = HOME_CONNECTING;
  homeT = millis();
  Serial.printf("Verbinde mit Heimnetz \"%s\"\n", net.homeSsid);
}

void maintainHome() {
  if (homeState == HOME_OFF) return;
  uint32_t now = millis();
  bool c = WiFi.status() == WL_CONNECTED;
  switch (homeState) {
    case HOME_CONNECTING:
      if (c) {
        homeState = HOME_OK;
        homeFails = 0;
        uint8_t ch = WiFi.channel();
        logEvent("Heimnetz verbunden: %s (Kanal %d)", WiFi.localIP().toString().c_str(), ch);
        if (ch != net.homeCh) { net.homeCh = ch; prefs.putUChar("hch", ch); }
      } else if (now - homeT > 15000) {
        WiFi.disconnect();
        homeFails++;
        homeState = HOME_WAIT;
        homeT = now;
        if (homeFails == 1) logEvent("Heimnetz nicht erreichbar – neuer Versuch jede Minute");
      }
      break;
    case HOME_OK:
      if (!c) { homeState = HOME_WAIT; homeT = now; logEvent("Heimnetz: Verbindung verloren"); }
      break;
    case HOME_WAIT:
      if (now - homeT > HOME_RETRY_MS) homeBegin(homeFails > 0 && homeFails % 5 == 0);
      break;
    default: break;
  }
}

void setupWiFi() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP_STA);
  gbSetCountry();
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(false);
  if (!net.setupDone) {
    activeApSsid = SETUP_AP_SSID;
    activeApPass = "";
    apChannel = AP_CHANNEL;
    WiFi.softAP(SETUP_AP_SSID, NULL, apChannel, 0, 10);
    dns.start(53, "*", WiFi.softAPIP());
    logEvent("Ersteinrichtung: WLAN \"%s\" verbinden, http://%s", SETUP_AP_SSID, WiFi.softAPIP().toString().c_str());
  } else {
    activeApSsid = net.apSsid;
    activeApPass = net.apPass;
    apChannel = (net.homeSsid[0] && net.homeCh) ? net.homeCh : AP_CHANNEL;
    WiFi.softAP(net.apSsid, net.apPass, apChannel, 0, 10);
    // Auch im Normalbetrieb als „Anmeldeseite“ auftreten: Handys öffnen die
    // Bedienoberfläche nach dem Verbinden dann von selbst.
    dns.start(53, "*", WiFi.softAPIP());
    logEvent("WLAN \"%s\" aktiv, Kanal %d", net.apSsid, apChannel);
    if (net.homeSsid[0]) homeBegin(false);
  }
  credCrc = gbCredCrc(activeApSsid, activeApPass);
}

void setupOta() {
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(net.setupDone ? net.apPass : SETUP_OTA_PASS);
  ArduinoOTA.onStart([]() {
    emergencyStop("OTA-Update");
    sendCommands(true);
    invalidateSlaveFw();
  });
  ArduinoOTA.begin();
  MDNS.addService("http", "tcp", 80);
}

// =====================================================================
//  Webserver / API
// =====================================================================
void sendOk() { server.send(200, "application/json", "{\"ok\":true}"); }
void sendErr(int code, const char *msg) {
  String o = "{\"ok\":false,\"error\":";
  addJsonStr(o, msg);
  o += '}';
  server.send(code, "application/json; charset=utf-8", o);
}

void handleRoot() {
  server.sendHeader("Cache-Control", "no-store");
  // Direkt aus dem Flash senden: send() würde die ~68 KB erst als String in den RAM
  // kopieren; reicht der freie Block nicht, kommt eine leere (weiße) Seite an.
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML, sizeof(INDEX_HTML) - 1);
}

const char *homeStateStr() {
  switch (homeState) {
    case HOME_OK:         return "ok";
    case HOME_CONNECTING: return "connecting";
    case HOME_WAIT:       return "wait";
    default:              return "off";
  }
}

void addJsonDevCommon(String &o, Device &d, int num) {
  uint32_t now = millis();
  o += F("{\"id\":");       o += num;
  o += F(",\"name\":");     addJsonStr(o, d.name);
  o += F(",\"mac\":\"");    o += macToStr(d.mac); o += '"';
  o += F(",\"fw\":");       addJsonStr(o, d.fw);
  o += F(",\"upd\":");      o += (int)d.upd;
  o += F(",\"online\":");   o += d.online ? "true" : "false";
  o += F(",\"pairing\":");  o += d.pairing ? "true" : "false";
  o += F(",\"keyBad\":");   o += (!d.online && d.lastBadKey && now - d.lastBadKey < 5000) ? "true" : "false";
  o += F(",\"pins\":");     addJsonPins(o, d.pins, LP_COUNT);
}

void handleState() {
  String o;
  o.reserve(7500);
  o += F("{\"setup\":");  o += net.setupDone ? "false" : "true";
  o += F(",\"estop\":");  o += estopActive() ? "true" : "false";
  o += F(",\"up\":");     o += (unsigned long)(millis() / 1000);
  o += F(",\"fw\":\"" FW_VERSION "\"");
  o += F(",\"build\":\"" __DATE__ " " __TIME__ "\"");   // ändert sich mit jedem Kompilieren
  o += F(",\"slavefw\":"); addJsonStr(o, slaveFwVer);
  addGhJson(o);
  o += F(",\"safe\":");   addJsonPins(o, GB_SAFE_PINS, GB_SAFE_COUNT);
  o += F(",\"dpins\":");  addJsonPins(o, DEFAULT_LOCO_PINS, LP_COUNT);
  o += F(",\"zled\":");   o += (int)PIN_STATUS_LED;
  o += F(",\"zpol\":");   o += (int)zPol;
  o += F(",\"maxSw\":");  o += (int)MAX_SWITCHES;
  o += F(",\"key\":{\"id\":\""); o += gbKeyId(netKey); o += F("\",\"mode\":"); o += (int)keyMode; o += '}';
  o += F(",\"net\":{\"ap\":");  addJsonStr(o, activeApSsid);
  o += F(",\"ch\":");          o += (int)WiFi.channel();
  o += F(",\"home\":");        addJsonStr(o, net.homeSsid);
  o += F(",\"homeState\":\""); o += homeStateStr(); o += '"';
  o += F(",\"homeIp\":\"");    if (homeState == HOME_OK) o += WiFi.localIP().toString(); o += F("\"}");

  o += F(",\"locos\":[");
  bool first = true;
  for (int i = 0; i < GB_MAX_LOCOS; i++) {
    Device &l = locos[i];
    if (!l.known) continue;
    if (!first) o += ',';
    first = false;
    addJsonDevCommon(o, l, i + 1);
    o += F(",\"speed\":");    o += (int)l.speed;
    o += F(",\"dir\":");      o += (int)l.dir;
    o += F(",\"light\":");    o += l.light ? "true" : "false";
    o += F(",\"estop\":");    o += timeActive(l.estopUntil) ? "true" : "false";
    o += F(",\"pwm\":");      o += (int)(l.online ? l.pwm : 0);
    o += F(",\"adir\":");     o += (int)(l.online ? l.adir : 0);
    o += F(",\"latched\":");  o += (l.flags & STATUS_FLAG_LATCHED) ? "true" : "false";
    o += F(",\"acc\":");      o += (int)l.acc;
    o += F(",\"brk\":");      o += (int)l.brk;
    o += F(",\"hz\":");       o += (int)l.pwmHz;
    o += F(",\"vmin\":");     o += (int)l.vmin;
    o += F(",\"fnSynced\":"); o += (l.fnCrcRep == fnCfgCrc(i)) ? "true" : "false";
    o += F(",\"fn\":[");
    for (int f = 0; f < fnCfg[i].count; f++) {
      if (f) o += ',';
      o += F("{\"n\":");   addJsonStr(o, fnCfg[i].names[f]);
      o += F(",\"p\":");   o += (int)fnCfg[i].pins[f];
      o += F(",\"o\":");   o += (fnCfg[i].offMask & (1 << f)) ? "true" : "false";
      o += F(",\"on\":");  o += (l.fnState & (1 << f)) ? "true" : "false";
      o += '}';
    }
    o += F("]}");
  }
  o += F("],\"modules\":[");
  first = true;
  for (int m = 0; m < GB_MAX_MODULES; m++) {
    Device &d = mods[m];
    if (!d.known) continue;
    if (!first) o += ',';
    first = false;
    addJsonDevCommon(o, d, m + 1);
    o += F(",\"pol\":");    o += (int)d.pol;
    o += F(",\"led\":");    o += (int)modLedPin(m);
    o += F(",\"synced\":"); o += (d.cfgCrc == modCfgCrc(m)) ? "true" : "false";
    o += '}';
  }
  o += F("],\"new\":[");
  first = true;
  for (int i = 0; i < MAX_NEW; i++) {
    if (!newDevs[i].used) continue;
    if (!first) o += ',';
    first = false;
    int k = devOfMac(newDevs[i].mac);
    o += F("{\"mac\":\""); o += macToStr(newDevs[i].mac);
    o += F("\",\"fw\":");  addJsonStr(o, newDevs[i].fw);
    o += F(",\"was\":");   addJsonStr(o, k >= 0 ? devAt(k).name : "");
    o += F(",\"wasRole\":\""); o += k < 0 ? "" : roleAt(k) == ROLE_LOCO ? "loco" : "switch"; o += F("\"}");
  }
  o += F("],\"switches\":[");
  for (int i = 0; i < swCount; i++) {
    if (i) o += ',';
    o += F("{\"id\":");    o += (int)(i + 1);
    o += F(",\"name\":");  addJsonStr(o, swc[i].name);
    o += F(",\"src\":");   o += (int)swc[i].src;
    o += F(",\"pin\":");   o += (int)swc[i].pin;
    o += F(",\"pos\":");   o += (int)swr[i].target;
    o += F(",\"busy\":");  o += (swr[i].queued || swr[i].active) ? "true" : "false";
    o += F(",\"fail\":");  o += swr[i].failed ? "true" : "false";
    o += '}';
  }
  o += F("]}");
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json; charset=utf-8", o);
}

void handleLog() {
  String o;
  o.reserve(LOG_SIZE * 120 + 40);
  o += F("{\"now\":"); o += (unsigned long)millis(); o += F(",\"ev\":[");
  for (int i = logCount - 1; i >= 0; i--) {
    LogEv &e = logs[(logHead + i) % LOG_SIZE];
    if (i != logCount - 1) o += ',';
    o += F("{\"t\":"); o += (unsigned long)e.t; o += F(",\"m\":"); addJsonStr(o, e.m); o += '}';
  }
  o += F("]}");
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json; charset=utf-8", o);
}

int argLocoId() {
  int id = server.arg("id").toInt();
  return (id >= 1 && id <= GB_MAX_LOCOS && locos[id - 1].known) ? id : 0;
}
int argModId() {
  int id = server.arg("id").toInt();
  return (id >= 1 && id <= GB_MAX_MODULES && mods[id - 1].known) ? id : 0;
}
int argDevice() {
  if (server.arg("kind") == "mod") { int id = argModId(); return id ? GB_MAX_LOCOS + id - 1 : -1; }
  int id = argLocoId();
  return id ? id - 1 : -1;
}

void handleLoco() {
  int id = argLocoId();
  if (!id) { sendErr(404, "unbekannte Lok"); return; }
  if (ghInstalling() && !server.hasArg("estop")) { sendErr(409, "Update von GitHub läuft – bitte warten"); return; }
  Device &l = locos[id - 1];
  if (server.hasArg("estop")) {
    l.speed = 0; l.dir = 0;
    fnSafeOff(id - 1);
    l.estopUntil = millis() + 1500;
    cmdDirty = true;
    sendCommands(true);
    logEvent("NOTHALT %s", l.name);
    sendOk();
    return;
  }
  if (server.hasArg("acc") || server.hasArg("brk") || server.hasArg("hz") || server.hasArg("vmin")) {   // Fahrverhalten (auch offline)
    if (server.hasArg("vmin")) {
      long v = server.arg("vmin").toInt();
      if (v < 0 || v > VMIN_MAX) { sendErr(400, "Anfahrleistung: 0–" GB_STR(VMIN_MAX) " %"); return; }
      l.vmin = (uint8_t)v;
    }
    if (server.hasArg("hz")) {
      long hz = server.arg("hz").toInt();
      if (hz < GB_PWM_MIN || hz > GB_PWM_MAX) { sendErr(400, "PWM-Frequenz: 30–20000 Hz"); return; }
      l.pwmHz = (uint16_t)hz;
    }
    if (server.hasArg("acc")) l.acc = (uint8_t)clampL(server.arg("acc").toInt(), 1, 250);
    if (server.hasArg("brk")) l.brk = (uint8_t)clampL(server.arg("brk").toInt(), 1, 250);
    saveRamp(id - 1);
    logEvent("%s: Anfahren %d,%d s, Bremsen %d,%d s, PWM %u Hz, Anfahrleistung %d %%", l.name, l.acc / 10, l.acc % 10, l.brk / 10, l.brk % 10, l.pwmHz, l.vmin);
    cmdDirty = true;
    sendOk();
    return;
  }
  if (!l.online) { sendErr(409, "Lok ist offline"); return; }
  if (server.hasArg("speed")) l.speed = (uint8_t)clampL(server.arg("speed").toInt(), 0, 100);
  if (server.hasArg("dir"))   l.dir   = (int8_t)clampL(server.arg("dir").toInt(), -1, 1);
  if (server.hasArg("dir") && l.dir == 0) l.speed = 0;      // Stop: Regler auf 0, Lok bremst über die Rampe
  if (server.hasArg("light")) l.light = server.arg("light").toInt() != 0;
  if (server.hasArg("fn")) {
    int f = server.arg("fn").toInt();
    if (f < 0 || f >= fnCfg[id - 1].count) { sendErr(404, "unbekannte Funktion"); return; }
    if (server.arg("on").toInt()) l.fnState |= (1 << f); else l.fnState &= ~(1 << f);
  }
  cmdDirty = true;
  sendOk();
}

// ---------- Zusatzfunktionen einer Lok verwalten ----------
// Pin ist frei, wenn er sicher ist, kein Grund-Pin der Lok und keine andere Funktion
bool fnPinFree(int i, uint8_t pin, int ignore) {
  if (!gbPinSafe(pin)) return false;
  for (int k = 0; k < LP_COUNT; k++) if (locos[i].pins[k] == pin) return false;
  for (int f = 0; f < fnCfg[i].count; f++) if (f != ignore && fnCfg[i].pins[f] == pin) return false;
  return true;
}

void handleFnAdd() {
  int id = argLocoId();
  if (!id) { sendErr(404, "unbekannte Lok"); return; }
  int i = id - 1;
  FnCfg &c = fnCfg[i];
  if (c.count >= GB_MAX_FUNCS) { sendErr(409, "Maximal 8 Zusatzfunktionen pro Lok"); return; }
  int pin = server.arg("pin").toInt();
  if (!fnPinFree(i, pin, -1)) { sendErr(409, "Pin ist nicht frei"); return; }
  char buf[FN_NAME_LEN];
  sanitizeName(server.arg("name"), buf, FN_NAME_LEN);
  if (!buf[0]) snprintf(buf, sizeof(buf), "Funktion %d", c.count + 1);
  strlcpy(c.names[c.count], buf, FN_NAME_LEN);
  c.pins[c.count] = pin;
  if (server.arg("off").toInt()) c.offMask |= (1 << c.count); else c.offMask &= ~(1 << c.count);
  c.count++;
  saveFnCfg(i);
  locos[i].lastFnSent = 0;
  logEvent("%s: Funktion \"%s\" an IO%d hinzugefügt", locos[i].name, buf, pin);
  sendOk();
}

void handleFnEdit() {
  int id = argLocoId();
  if (!id) { sendErr(404, "unbekannte Lok"); return; }
  int i = id - 1, f = server.arg("idx").toInt();
  FnCfg &c = fnCfg[i];
  if (f < 0 || f >= c.count) { sendErr(404, "unbekannte Funktion"); return; }
  if (server.hasArg("name")) {
    char buf[FN_NAME_LEN];
    sanitizeName(server.arg("name"), buf, FN_NAME_LEN);
    if (!buf[0]) { sendErr(400, "Name fehlt"); return; }
    strlcpy(c.names[f], buf, FN_NAME_LEN);
  }
  if (server.hasArg("pin")) {
    int pin = server.arg("pin").toInt();
    if (pin != c.pins[f]) {
      if (!fnPinFree(i, pin, f)) { sendErr(409, "Pin ist nicht frei"); return; }
      logEvent("%s: Funktion \"%s\" IO%d -> IO%d", locos[i].name, c.names[f], c.pins[f], pin);
      c.pins[f] = pin;
      locos[i].fnState &= ~(1 << f);
    }
  }
  if (server.hasArg("off")) { if (server.arg("off").toInt()) c.offMask |= (1 << f); else c.offMask &= ~(1 << f); }
  saveFnCfg(i);
  locos[i].lastFnSent = 0;
  cmdDirty = true;
  sendOk();
}

void handleFnDel() {
  int id = argLocoId();
  if (!id) { sendErr(404, "unbekannte Lok"); return; }
  int i = id - 1, f = server.arg("idx").toInt();
  FnCfg &c = fnCfg[i];
  if (f < 0 || f >= c.count) { sendErr(404, "unbekannte Funktion"); return; }
  logEvent("%s: Funktion \"%s\" entfernt", locos[i].name, c.names[f]);
  // nachfolgende Funktionen rücken auf (Name, Pin, Bits)
  uint8_t low = (1 << f) - 1;
  for (int k = f; k < c.count - 1; k++) { strlcpy(c.names[k], c.names[k + 1], FN_NAME_LEN); c.pins[k] = c.pins[k + 1]; }
  c.count--;
  c.names[c.count][0] = 0; c.pins[c.count] = 0;
  c.offMask = (c.offMask & low) | ((c.offMask >> 1) & ~low);
  locos[i].fnState = (locos[i].fnState & low) | ((locos[i].fnState >> 1) & ~low);
  saveFnCfg(i);
  locos[i].lastFnSent = 0;
  cmdDirty = true;
  sendOk();
}

void removeSwitchAt(int i);

// Gerät koppeln: Funk-Schlüssel per X25519 verschlüsselt an den Slave
void handlePair() {
  uint8_t mac[6];
  if (!parseMac(server.arg("mac"), mac)) { sendErr(400, "ungültige MAC"); return; }
  int ni = newIndex(mac);
  if (ni < 0) { sendErr(409, "Gerät nicht mehr gefunden – ist es eingeschaltet?"); return; }
  bool isMod = server.arg("role") == "switch";

  // Optional: Pinbelegung für eine neue Lok gleich beim Hinzufügen wählen
  static const char *pinArgs[LP_COUNT] = {"fwd", "bwd", "ena", "light", "led"};
  uint8_t wp[LP_COUNT];
  bool withPins = !isMod && server.hasArg("fwd");
  if (withPins) {
    for (int i = 0; i < LP_COUNT; i++) {
      wp[i] = (uint8_t)server.arg(pinArgs[i]).toInt();
      if (!gbPinSafe(wp[i])) { sendErr(400, "Ungültiger Pin"); return; }
      for (int j = 0; j < i; j++) if (wp[j] == wp[i]) { sendErr(400, "Jeder Pin darf nur einmal vorkommen"); return; }
    }
  }

  int old = devOfMac(mac), k = -1;
  if (old >= 0 && (roleAt(old) == ROLE_SWITCH) == isMod) {
    k = old;                                            // gleiches Gerät, gleiche Rolle: Platz behalten
  } else {
    if (old >= 0) {
      if (swState != SW_IDLE || swLen) { sendErr(409, "Bitte warten, Weichen schalten gerade"); return; }
      if (roleAt(old) == ROLE_SWITCH) {
        for (int i = swCount - 1; i >= 0; i--) if (swc[i].src == numAt(old)) removeSwitchAt(i);
        saveSwitches();
      }
      clearDevice(old); saveDevice(old);
    }
    if (isMod) { for (int m = 0; m < GB_MAX_MODULES; m++) if (!mods[m].known) { k = GB_MAX_LOCOS + m; break; } }
    else       { for (int i = 0; i < GB_MAX_LOCOS; i++)   if (!locos[i].known) { k = i; break; } }
    if (k < 0) { sendErr(409, isMod ? "Maximal 4 Weichenmodule möglich" : "Keine freie Lok-Nummer mehr"); return; }
    clearDevice(k);
  }

  if (withPins)                                         // Lok behält ihren Platz: Zusatzfunktionen nicht überschreiben
    for (int i = 0; i < LP_COUNT; i++)
      for (int f = 0; f < fnCfg[k].count; f++)
        if (fnCfg[k].pins[f] == wp[i]) { sendErr(409, "Pin wird schon von einer Zusatzfunktion benutzt"); return; }

  // Schlüsselaustausch
  uint8_t zPriv[32], zPub[32], shared[32], encK[16], macK[16];
  if (!gbX25519Keygen(zPriv, zPub) || !gbX25519Shared(zPriv, newDevs[ni].pub, shared)) {
    sendErr(500, "Schlüsselaustausch fehlgeschlagen"); return;
  }
  gbPairKeys(shared, encK, macK);

  Device &d = devAt(k);
  d.known = true;
  d.pairing = true;
  memcpy(d.mac, mac, 6);
  char buf[NAME_LEN];
  sanitizeName(server.arg("name"), buf, NAME_LEN);
  if (buf[0]) strlcpy(d.name, buf, NAME_LEN);
  saveDevice(k);
  d.pinsWanted = withPins; d.pinsTries = 0; d.lastPinsSent = 0;
  if (withPins) memcpy(d.wantPins, wp, LP_COUNT);

  PairPacket &p = pend.pkt;
  memset(&p, 0, sizeof(p));
  p.magic = GB_MAGIC; p.ver = GB_PROTO_VER; p.type = PKT_PAIR;
  p.role = roleAt(k); p.id = numAt(k);
  memcpy(p.mac, mac, 6);
  memcpy(p.slavePub, newDevs[ni].pub, 32);
  memcpy(p.zPub, zPub, 32);
  memcpy(p.encKey, netKey, GB_KEY_LEN);
  uint8_t nonce[16] = {0};
  gbAesCtr(encK, nonce, p.encKey, GB_KEY_LEN);
  gbSign(macK, (uint8_t *)&p, sizeof(p));
  memset(zPriv, 0, sizeof(zPriv)); memset(shared, 0, sizeof(shared)); memset(encK, 0, sizeof(encK));

  pend.active = true; pend.k = k; pend.t0 = millis(); pend.last = 0;
  int r = removedIndex(mac);
  if (r >= 0) dropRemoved(r);
  newDevs[ni].used = false;
  logEvent("Kopple %s als %s Nr. %d", d.name, isMod ? "Weichenmodul" : "Lok", numAt(k));
  server.send(200, "application/json", "{\"ok\":true,\"id\":" + String(numAt(k)) + "}");
}

void handleIdentify() {
  uint8_t mac[6];
  int k = argDevice();
  if (k >= 0) { for (int i = 0; i < 3; i++) { sendMgmt(PKT_IDENTIFY, devAt(k).mac); delay(5); } sendOk(); return; }
  if (!parseMac(server.arg("mac"), mac)) { sendErr(400, "Gerät fehlt"); return; }
  // Ungekoppeltes Gerät kennt den Schlüssel noch nicht -> unsigniertes Blink-Signal
  MgmtPacket p = {};
  p.magic = GB_MAGIC; p.ver = GB_PROTO_VER; p.type = PKT_IDENTIFY;
  memcpy(p.mac, mac, 6);
  for (int i = 0; i < 3; i++) { espSend(&p, sizeof(p)); delay(5); }
  sendOk();
}

void handleForget() {
  int k = argDevice();
  if (k < 0) { sendErr(404, "unbekanntes Gerät"); return; }
  if (swState != SW_IDLE || swLen) { sendErr(409, "Bitte warten, Weichen schalten gerade"); return; }
  Device &d = devAt(k);
  uint8_t mac[6];
  memcpy(mac, d.mac, 6);
  logEvent("%s entfernt", d.name);
  if (roleAt(k) == ROLE_SWITCH) {
    uint8_t src = numAt(k);
    for (int i = swCount - 1; i >= 0; i--) if (swc[i].src == src) removeSwitchAt(i);
    saveSwitches();
  }
  for (int i = 0; i < 3; i++) { sendMgmt(PKT_UNASSIGN, mac); delay(5); }
  clearDevice(k);
  saveDevice(k);
  addRemoved(mac);
  cmdDirty = true;
  sendOk();
}

void handleEstop() { emergencyStop("Knopf"); sendCommands(true); sendOk(); }

void handleRename() {
  int k = argDevice();
  char buf[NAME_LEN];
  sanitizeName(server.arg("name"), buf, NAME_LEN);
  if (!buf[0]) { sendErr(400, "Name fehlt"); return; }
  if (k < 0) { sendErr(404, "unbekanntes Gerät"); return; }
  strlcpy(devAt(k).name, buf, NAME_LEN);
  saveDevice(k);
  sendOk();
}

void handlePins() {
  int id = argLocoId();
  if (!id) { sendErr(404, "unbekannte Lok"); return; }
  if (!locos[id - 1].online) { sendErr(409, "Lok ist offline"); return; }
  static const char *names[LP_COUNT] = {"fwd", "bwd", "ena", "light", "led"};
  uint8_t p[LP_COUNT];
  for (int i = 0; i < LP_COUNT; i++) {
    p[i] = (uint8_t)server.arg(names[i]).toInt();
    if (!gbPinSafe(p[i])) { sendErr(400, "Ungültiger Pin"); return; }
    for (int j = 0; j < i; j++) if (p[j] == p[i]) { sendErr(400, "Jeder Pin darf nur einmal vorkommen"); return; }
    for (int f = 0; f < fnCfg[id - 1].count; f++)
      if (fnCfg[id - 1].pins[f] == p[i]) { sendErr(409, "Pin wird schon von einer Zusatzfunktion benutzt"); return; }
  }
  for (int i = 0; i < 3; i++) { sendMgmt(PKT_PINS, locos[id - 1].mac, 0, 0, p, LP_COUNT); delay(5); }
  logEvent("%s: neue Pinbelegung gesendet", locos[id - 1].name);
  sendOk();
}

// ---------- Weichen verwalten ----------
void handleSwitch() {
  int id = server.arg("id").toInt();
  if (id < 1 || id > swCount) { sendErr(404, "unbekannte Weiche"); return; }
  uint8_t pos = server.hasArg("pos") ? (server.arg("pos").toInt() ? 1 : 0) : (swr[id - 1].target ^ 1);
  queueSwitch(id - 1, pos);
  sendOk();
}

bool validSrc(int src) { return src == SRC_ZENTRALE || (src >= 1 && src <= GB_MAX_MODULES && mods[src - 1].known); }

void handleSwAdd() {
  if (swCount >= MAX_SWITCHES) { sendErr(409, "Maximale Anzahl Weichen erreicht"); return; }
  int src = server.arg("src").toInt();
  int pin = server.arg("pin").toInt();
  if (!validSrc(src)) { sendErr(400, "Unbekannter Anschlussort"); return; }
  if (!gbPinSafe(pin) || pinUsed(src, pin)) { sendErr(409, "Pin ist nicht frei"); return; }
  SwitchCfg &s = swc[swCount];
  memset(&s, 0, sizeof(s));
  char buf[NAME_LEN];
  sanitizeName(server.arg("name"), buf, NAME_LEN);
  if (buf[0]) strlcpy(s.name, buf, NAME_LEN);
  else        snprintf(s.name, NAME_LEN, "Weiche %d", swCount + 1);
  s.src = src;
  s.pin = pin;
  memset(&swr[swCount], 0, sizeof(SwitchRt));
  swCount++;
  if (src == SRC_ZENTRALE) outInit(pin);
  saveSwitches();
  logEvent("Weiche \"%s\" hinzugefügt (%s, IO%d)", s.name, src ? mods[src - 1].name : "Zentrale", pin);
  sendOk();
}

void handleSwEdit() {
  int id = server.arg("id").toInt();
  if (id < 1 || id > swCount) { sendErr(404, "unbekannte Weiche"); return; }
  int i = id - 1;
  SwitchCfg &s = swc[i];
  if (server.hasArg("name")) {
    char buf[NAME_LEN];
    sanitizeName(server.arg("name"), buf, NAME_LEN);
    if (!buf[0]) { sendErr(400, "Name fehlt"); return; }
    strlcpy(s.name, buf, NAME_LEN);
  }
  if (server.hasArg("pin")) {
    int pin = server.arg("pin").toInt();
    if (pin != s.pin) {
      if (swr[i].queued || swr[i].active) { sendErr(409, "Weiche schaltet gerade"); return; }
      if (!gbPinSafe(pin) || pinUsed(s.src, pin, i)) { sendErr(409, "Pin ist nicht frei"); return; }
      uint8_t old = s.pin;
      s.pin = pin;
      if (s.src == SRC_ZENTRALE) { outInit(pin); releaseLocalPin(old); }
      logEvent("Weiche \"%s\": Pin IO%d -> IO%d", s.name, old, pin);
    }
  }
  saveSwitches();
  sendOk();
}

void removeSwitchAt(int i) {
  uint8_t src = swc[i].src, pin = swc[i].pin;
  for (int j = i; j < swCount - 1; j++) { swc[j] = swc[j + 1]; swr[j] = swr[j + 1]; }
  swCount--;
  if (src == SRC_ZENTRALE) releaseLocalPin(pin);
}

void handleSwDel() {
  int id = server.arg("id").toInt();
  if (id < 1 || id > swCount) { sendErr(404, "unbekannte Weiche"); return; }
  if (swState != SW_IDLE || swLen) { sendErr(409, "Bitte warten, Weichen schalten gerade"); return; }
  logEvent("Weiche \"%s\" entfernt", swc[id - 1].name);
  removeSwitchAt(id - 1);
  saveSwitches();
  sendOk();
}

void handlePolarity() {
  if (swState != SW_IDLE || swLen) { sendErr(409, "Bitte warten, Weichen schalten gerade"); return; }
  int src = server.arg("src").toInt();
  int pin = server.arg("pin").toInt();
  if (!validSrc(src)) { sendErr(400, "Unbekannter Anschlussort"); return; }
  if (!gbPinSafe(pin) || (pinUsed(src, pin) && pin != (src ? mods[src - 1].pol : zPol))) { sendErr(409, "Pin ist nicht frei"); return; }
  if (src == SRC_ZENTRALE) {
    uint8_t old = zPol;
    zPol = pin;
    outInit(zPol);
    releaseLocalPin(old);
    prefs.putUChar("zpol", zPol);
  } else {
    mods[src - 1].pol = pin;
    saveDevice(GB_MAX_LOCOS + src - 1);
  }
  logEvent("Umschaltrelais %s: IO%d", src ? mods[src - 1].name : "Zentrale", pin);
  sendOk();
}

// ---------- Funk-Schlüssel ändern ----------
void handleRekey() {
  uint8_t newKey[GB_KEY_LEN];
  String mode = server.arg("mode");
  if (mode == "pass") {
    String p1 = server.arg("pass1"), p2 = server.arg("pass2");
    if (p1 != p2) { sendErr(400, "Die beiden Eingaben stimmen nicht überein"); return; }
    if (p1.length() < 12 || p1.length() > 63) { sendErr(400, "Funk-Passwort: 12–63 Zeichen"); return; }
    gbDeriveKey(p1.c_str(), keySalt, newKey);
  } else if (mode == "random") {
    gbRandom(newKey, GB_KEY_LEN);
  } else { sendErr(400, "ungültig"); return; }
  if (memcmp(newKey, netKey, GB_KEY_LEN) == 0) { sendErr(409, "Das ist bereits der aktuelle Schlüssel"); return; }

  emergencyStop("Funk-Schlüssel wird gewechselt");
  sendCommands(true);
  // Allen erreichbaren Geräten den neuen Schlüssel geben (verschlüsselt mit dem alten)
  String missing;
  for (int r = 0; r < 3; r++) {
    for (int k = 0; k < NUM_DEVICES; k++) {
      Device &d = devAt(k);
      if (d.known && d.online) sendRekey(d.mac, newKey);
    }
    delay(30);
  }
  for (int k = 0; k < NUM_DEVICES; k++) {
    Device &d = devAt(k);
    if (d.known && !d.online) { if (missing.length()) missing += ", "; missing += d.name; }
  }
  memcpy(prevKey, netKey, GB_KEY_LEN);
  prevKeyUntil = millis() + 20000;
  memcpy(netKey, newKey, GB_KEY_LEN);
  keyMode = mode == "pass" ? 1 : 0;
  saveKey();
  memset(newKey, 0, sizeof(newKey));
  logEvent("Funk-Schlüssel gewechselt (neue ID %s)", gbKeyId(netKey).c_str());
  String o = "{\"ok\":true,\"missing\":";
  addJsonStr(o, missing.c_str());
  o += '}';
  server.send(200, "application/json; charset=utf-8", o);
}

// ---------- WLAN-Einstellungen ----------
void handleScan() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED) { WiFi.scanNetworks(true); n = WIFI_SCAN_RUNNING; }
  if (n == WIFI_SCAN_RUNNING) { server.send(200, "application/json", "{\"scanning\":true}"); return; }
  String o = "{\"scanning\":false,\"nets\":[";
  bool first = true;
  for (int i = 0; i < n; i++) {
    String ssid = WiFi.SSID(i);
    if (!ssid.length() || ssid == activeApSsid) continue;
    bool dup = false;
    for (int j = 0; j < i; j++) if (WiFi.SSID(j) == ssid && WiFi.RSSI(j) >= WiFi.RSSI(i)) dup = true;
    if (dup) continue;
    if (!first) o += ',';
    first = false;
    o += F("{\"ssid\":");  addJsonStr(o, ssid.c_str());
    o += F(",\"rssi\":");  o += (int)WiFi.RSSI(i);
    o += F(",\"ch\":");    o += (int)WiFi.channel(i);
    o += F(",\"lock\":");  o += WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "false" : "true";
    o += '}';
  }
  o += "]}";
  WiFi.scanDelete();
  server.send(200, "application/json; charset=utf-8", o);
}

void handleWifiSave() {
  String apSsid = server.arg("apSsid");
  String apPass = server.arg("apPass"), apPass2 = server.arg("apPass2");
  String home   = server.arg("homeMode");      // keep | set | none
  apSsid.trim();
  if (apSsid.length() < 1 || apSsid.length() > 32 || !printableOnly(apSsid)) { sendErr(400, "Name des Gartenbahn-WLANs: 1–32 Zeichen"); return; }
  if (apSsid == SETUP_AP_SSID) { sendErr(400, "Bitte einen anderen Namen wählen"); return; }
  bool keepPass = apPass.length() == 0 && net.setupDone && net.apPass[0];
  if (!keepPass) {
    if (apPass != apPass2) { sendErr(400, "Die beiden Passwort-Eingaben stimmen nicht überein"); return; }
    if (apPass.length() < 8 || apPass.length() > 63 || !printableOnly(apPass)) { sendErr(400, "Passwort des Gartenbahn-WLANs: 8–63 Zeichen"); return; }
  }
  if (home == "set") {
    String hs = server.arg("homeSsid"), hp = server.arg("homePass");
    if (hs.length() < 1 || hs.length() > 32) { sendErr(400, "Heimnetz fehlt"); return; }
    if (hp.length() > 63) { sendErr(400, "Heimnetz-Passwort zu lang"); return; }
    if (hp.length() == 0 && hs == net.homeSsid) hp = net.homePass;
    strlcpy(net.homeSsid, hs.c_str(), sizeof(net.homeSsid));
    strlcpy(net.homePass, hp.c_str(), sizeof(net.homePass));
    net.homeCh = (uint8_t)clampL(server.arg("homeCh").toInt(), 0, 13);
  } else if (home == "none") {
    net.homeSsid[0] = 0; net.homePass[0] = 0; net.homeCh = 0;
  }
  strlcpy(net.apSsid, apSsid.c_str(), sizeof(net.apSsid));
  if (!keepPass) strlcpy(net.apPass, apPass.c_str(), sizeof(net.apPass));
  net.setupDone = true;
  prefs.putString("apssid", net.apSsid);
  prefs.putString("hssid", net.homeSsid);
  prefs.putUChar("hch", net.homeCh);
  gbSecretPutStr(prefs, "s_ap", net.apPass);
  gbSecretPutStr(prefs, "s_home", net.homePass);
  prefs.putBool("setup", true);
  logEvent("WLAN-Einstellungen gespeichert – Neustart");
  sendOk();
  restartAt = millis() + 1500;
}

void handleReboot() { emergencyStop("Neustart"); sendCommands(true); sendOk(); restartAt = millis() + 1000; }

void handleFactory() {
  emergencyStop("Werkseinstellungen"); sendCommands(true);
  prefs.clear();
  Serial.println("Werkseinstellungen – Neustart");
  sendOk();
  restartAt = millis() + 1000;
}

// ---------- Firmware ----------
struct UploadState {
  bool     failed, ok;
  char     err[96];
  size_t   total, erased;
  GbMarkerScan scan;
  const esp_partition_t *part;
} up;

void upFail(const char *msg) {
  if (!up.failed) { up.failed = true; strlcpy(up.err, msg, sizeof(up.err)); logEvent("Upload: %s", msg); }
}

void uploadDone() {
  upActive = false;
  if (up.ok) sendOk();
  else       sendErr(400, up.err[0] ? up.err : "Upload fehlgeschlagen");
}

void handleZentraleUpload() {
  HTTPUpload &u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    memset(&up, 0, sizeof(up));
    up.scan.begin(GB_PAT_ZENTRALE);
    if (ghBusy()) { upFail("Update von GitHub läuft gerade"); return; }
    upActive = true;
    ghMarkValid();   // alte Version im freien Bereich wird überschrieben
    emergencyStop("Firmware-Update Zentrale"); sendCommands(true);
    invalidateSlaveFw();
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) upFail("Update konnte nicht gestartet werden");
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (up.failed) return;
    if (up.total == 0 && u.currentSize && u.buf[0] != 0xE9) { Update.abort(); upFail("Keine gültige ESP32-Firmware (.bin)"); return; }
    up.scan.feed(u.buf, u.currentSize);
    if (Update.write(u.buf, u.currentSize) != u.currentSize) { upFail(Update.errorString()); Update.abort(); return; }
    up.total += u.currentSize;
  } else if (u.status == UPLOAD_FILE_END) {
    if (up.failed) return;
    if (!up.scan.found) { Update.abort(); upFail("Das ist keine Zentrale-Firmware (evtl. die Slave-Firmware?)"); return; }
    if (!Update.end(true)) { upFail(Update.errorString()); return; }
    up.ok = true;
    restartAt = millis() + 1500;
    logEvent("Zentrale-Firmware %s installiert – Neustart", up.scan.ver);
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    Update.abort(); upFail("Upload abgebrochen"); upActive = false;
  }
}

void handleSlaveUpload() {
  HTTPUpload &u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    memset(&up, 0, sizeof(up));
    up.scan.begin(GB_PAT_SLAVE);
    if (ghBusy()) { upFail("Update von GitHub läuft gerade"); return; }
    upActive = true;
    ghMarkValid();   // alte Version im freien Bereich wird überschrieben
    emergencyStop("Firmware-Upload"); sendCommands(true);
    invalidateSlaveFw();
    up.part = esp_ota_get_next_update_partition(NULL);
    if (!up.part) upFail("Kein Speicherplatz (Partition Scheme prüfen)");
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (up.failed) return;
    if (up.total == 0 && u.currentSize && u.buf[0] != 0xE9) { upFail("Keine gültige ESP32-Firmware (.bin)"); return; }
    if (up.total + u.currentSize > up.part->size) { upFail("Datei zu groß"); return; }
    while (up.erased < up.total + u.currentSize) {
      if (esp_partition_erase_range(up.part, up.erased, 4096) != ESP_OK) { upFail("Speicher konnte nicht gelöscht werden"); return; }
      up.erased += 4096;
    }
    if (esp_partition_write(up.part, up.total, u.buf, u.currentSize) != ESP_OK) { upFail("Schreibfehler"); return; }
    up.scan.feed(u.buf, u.currentSize);
    up.total += u.currentSize;
  } else if (u.status == UPLOAD_FILE_END) {
    if (up.failed) return;
    if (!up.scan.found) { upFail("Das ist keine Slave-Firmware (evtl. die Zentrale-Firmware?)"); return; }
    slaveFwLen = up.total;
    strlcpy(slaveFwVer, up.scan.ver[0] ? up.scan.ver : "?", sizeof(slaveFwVer));
    prefs.putUInt("lfwlen", slaveFwLen);
    prefs.putString("lfwver", slaveFwVer);
    for (int k = 0; k < NUM_DEVICES; k++) if (devAt(k).upd == UPD_DONE || devAt(k).upd == UPD_FAILED) devAt(k).upd = UPD_NONE;
    up.ok = true;
    logEvent("Slave-Firmware %s gespeichert", slaveFwVer);
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    upFail("Upload abgebrochen"); upActive = false;
  }
}

void handleSlaveBin() {
  const esp_partition_t *part = esp_ota_get_next_update_partition(NULL);
  if (!slaveFwLen || !part) { server.send(404, "text/plain", "keine Slave-Firmware"); return; }
  server.setContentLength(slaveFwLen);
  server.send(200, "application/octet-stream", "");
  static uint8_t buf[2048];
  for (uint32_t off = 0; off < slaveFwLen; ) {
    size_t n = min((uint32_t)sizeof(buf), slaveFwLen - off);
    if (esp_partition_read(part, off, buf, n) != ESP_OK) break;
    server.sendContent((const char *)buf, n);
    off += n;
  }
}

void handleDevUpdate() {
  if (!slaveFwLen) { sendErr(409, "Zuerst eine Slave-Firmware hochladen"); return; }
  bool all = server.hasArg("all");
  int one = all ? -1 : argDevice();
  int count = 0;
  for (int k = 0; k < NUM_DEVICES; k++) {
    Device &d = devAt(k);
    if (!d.known || !d.online) continue;
    if (!all && k != one) continue;
    if (all && strcmp(d.fw, slaveFwVer) == 0) continue;
    if (d.upd == UPD_QUEUED || d.upd == UPD_RUNNING) continue;
    d.upd = UPD_QUEUED;
    count++;
  }
  if (!count) { sendErr(409, "Nichts zu aktualisieren (offline oder schon aktuell)"); return; }
  emergencyStop("Firmware-Update");
  server.send(200, "application/json", "{\"ok\":true,\"count\":" + String(count) + "}");
}

void handleNotFound() {
  // Fremde Adressen (z. B. Prüfseiten der Handys) zur Oberfläche umleiten → Handy
  // öffnet sie automatisch. API- und Firmware-Pfade bleiben echte 404.
  String u = server.uri();
  if (!u.startsWith("/api/") && !u.startsWith("/fw/")) {
    server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/");
    server.send(302, "text/plain", "");
  } else {
    server.send(404, "text/plain", "Nicht gefunden");
  }
}

void setupWeb() {
  server.on("/",                    HTTP_GET,  handleRoot);
  server.on("/api/state",           HTTP_GET,  handleState);
  server.on("/api/log",             HTTP_GET,  handleLog);
  server.on("/api/loco",            HTTP_POST, handleLoco);
  server.on("/api/pins",            HTTP_POST, handlePins);
  server.on("/api/fn/add",          HTTP_POST, handleFnAdd);
  server.on("/api/fn/edit",         HTTP_POST, handleFnEdit);
  server.on("/api/fn/del",          HTTP_POST, handleFnDel);
  server.on("/api/switch",          HTTP_POST, handleSwitch);
  server.on("/api/sw/add",          HTTP_POST, handleSwAdd);
  server.on("/api/sw/edit",         HTTP_POST, handleSwEdit);
  server.on("/api/sw/del",          HTTP_POST, handleSwDel);
  server.on("/api/polarity",        HTTP_POST, handlePolarity);
  server.on("/api/estop",           HTTP_POST, handleEstop);
  server.on("/api/rename",          HTTP_POST, handleRename);
  server.on("/api/pair",            HTTP_POST, handlePair);
  server.on("/api/identify",        HTTP_POST, handleIdentify);
  server.on("/api/forget",          HTTP_POST, handleForget);
  server.on("/api/rekey",           HTTP_POST, handleRekey);
  server.on("/api/scan",            HTTP_GET,  handleScan);
  server.on("/api/wifi",            HTTP_POST, handleWifiSave);
  server.on("/api/reboot",          HTTP_POST, handleReboot);
  server.on("/api/factory",         HTTP_POST, handleFactory);
  server.on("/api/update/zentrale", HTTP_POST, uploadDone, handleZentraleUpload);
  server.on("/api/update/slave",    HTTP_POST, uploadDone, handleSlaveUpload);
  server.on("/api/devupdate",       HTTP_POST, handleDevUpdate);
  server.on("/api/gh/check",         HTTP_POST, handleGhCheck);
  server.on("/api/gh/install",       HTTP_POST, handleGhInstall);
  server.on("/fw/lok.bin",          HTTP_GET,  handleSlaveBin);
  server.onNotFound(handleNotFound);
  server.begin();
}

// =====================================================================
//  Status-LED: an = mind. eine Lok verbunden, langsam blinken = keine Lok,
//  schnell blinken = Nothalt, kurz blitzen = Ersteinrichtung
// =====================================================================
void updateStatusLed() {
  bool any = false;
  for (int i = 0; i < GB_MAX_LOCOS; i++) any |= locos[i].online;
  uint32_t t = millis();
  bool on;
  if (estopActive())       on = (t / 100) & 1;
  else if (!net.setupDone) on = (t % 1000) < 80;
  else                     on = any ? true : ((t / 500) & 1);
  digitalWrite(PIN_STATUS_LED, on ? HIGH : LOW);
}

// =====================================================================
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\n=== Gartenbahn Zentrale %s ===\n", FW_ID + 11);
  loadSettings();
  initLocalOutputs();
  logEvent("Zentrale gestartet (Firmware %s, Funk-Schlüssel-ID %s)", FW_VERSION, gbKeyId(netKey).c_str());
  ghSetup();
  setupWiFi();
  setupEspNow();
  setupOta();
  setupWeb();
  bootSwitches();
}

void loop() {
  dns.processNextRequest();
  server.handleClient();
  if (!ghBusy() && !upActive) ArduinoOTA.handle();
  processRx();
  processPairing();
  processSwitches();
  checkDevices();
  processUpdates();
  maintainHome();
  ghLoop();
  sendCommands(false);
  updateStatusLed();
  if (restartAt && (int32_t)(millis() - restartAt) >= 0) ESP.restart();
}

// ---------- Update von GitHub ----------
#include "ghupdate.h"
