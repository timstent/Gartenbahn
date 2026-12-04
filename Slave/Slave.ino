/*
  =====================================================================
   Gartenbahn – SLAVE (Standard-Sketch für Loks UND Weichenmodule)
   WEMOS D1 Mini ESP32
  =====================================================================
   - Sucht die Zentrale selbstständig auf allen WLAN-Kanälen (ESP-NOW).
   - Erster Start: Kopplungsmodus (Status-LED blinkt schnell). In der
     Weboberfläche wählst du beim Hinzufügen "Lok" oder "Weichenmodul".
   - Beim Koppeln bekommt der Slave den Funk-Schlüssel der Anlage per
     X25519-Schlüsselaustausch. Danach werden nur noch signierte Pakete
     der Zentrale angenommen.
   - LOK: Motor mit Rampe, Licht, Nothalt, Failsafe (2 s ohne Befehl ->
     sofortiger Halt). Pins in der Weboberfläche änderbar.
   - WEICHENMODUL: schaltet Weichen-Spulen + Umschaltrelais auf Befehl der
     Zentrale; welche Pins Ausgänge sind, bestimmt die Zentrale.
   - Findet er 2 Minuten lang keine Zentrale: Notfall-WLAN "Lok-XXXXXX"
     mit Statusseite und Firmware-Upload unter http://192.168.4.1
   - Serieller Monitor (115200): "reset" = Kopplung löschen, "info" = Status

   Arduino IDE: Board "WEMOS D1 MINI ESP32",
                Partition Scheme "Minimal SPIFFS (Large APPS with OTA)"
   Lizenz: GPL-3.0 (geplant für die Veröffentlichung)
  =====================================================================
*/
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include <Update.h>
#include <HTTPUpdate.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_mac.h>

#include "version.h"
#include "config.h"
#include "protocol.h"
#include "gbsecure.h"

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  #define CORE_V3 1
#else
  #define CORE_V3 0
#endif

// Kennung im Programm – daran erkennt die Update-Funktion eine Slave-Firmware
const char FW_ID[] = "GBLOKFW:" FW_VERSION;

static const uint8_t BROADCAST_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
portMUX_TYPE rxMux = portMUX_INITIALIZER_UNLOCKED;
Preferences prefs;
WebServer   web(80);

enum Mode : uint8_t { M_HUNT, M_LINKED, M_FALLBACK };
Mode mode = M_HUNT;

uint8_t  myMac[6];
uint8_t  myRole = ROLE_NONE;
uint8_t  myId = 0;
uint8_t  pins[LP_COUNT];
char     credSsid[33] = "", credPass[65] = "";
uint16_t myCredCrc = 0;
uint8_t  curCh = 1, savedCh = 0;
char     hostName[16];

// ---------- Funk-Schlüssel ----------
bool     haveKey = false;
uint8_t  netKey[GB_KEY_LEN];
uint8_t  prevKey[GB_KEY_LEN];
uint32_t prevKeyUntil = 0;
uint8_t  myPriv[32], myPub[32];       // nur im Kopplungsmodus
uint8_t  zMac[6];                     // MAC der eigenen Zentrale
bool     haveZMac = false;
uint16_t lastEpoch = 0;
uint32_t lastSeq = 0;
uint32_t lastValidCmd = 0;            // letztes gültiges Fahrbefehl-Paket
uint32_t lastAnyCmd = 0;              // letztes Paket mit Gartenbahn-Kennung (auch fremd)
uint32_t lastBadOwn = 0, badOwnSince = 0;  // eigene Zentrale, aber falsche Signatur

// ---------- Empfangspuffer (rohe Pakete, ausgewertet in loop) ----------
#define RX_MAX 250   // = ESP_NOW_MAX_DATA_LEN
struct RxItem { uint8_t src[6]; uint8_t len; uint8_t data[RX_MAX]; };
static_assert(sizeof(CmdPacket) <= RX_MAX, "Fahrbefehl passt nicht in den Empfangspuffer");
RxItem  rxRing[10];
uint8_t rxHead = 0, rxCount = 0;

// ---------- Lok: Fahrzustand ----------
uint8_t  cmdSpeed = 0, cmdFlags = 0, cmdEstop = 0;
int8_t   cmdDir = 0;
bool     cmdFresh = false;
int      curPwm    = 0;
int      targetPwm = 0;
int8_t   curDir    = 0;
int8_t   targetDir = 0;
bool     lightOn   = false;
bool     latched   = true;
bool     linkOk    = false;
bool     updating  = false;
uint32_t identifyUntil = 0;
uint32_t lastRamp = 0, lastStatus = 0, lastHop = 0, huntStart = 0, fbIdle = 0, restartAt = 0;
String   serialLine;

// ---------- Lok: Zusatzfunktionen (Fahrstandlicht, Rauch, ...) ----------
uint8_t  cmdFn = 0;
uint8_t  cmdAcc = DEFAULT_ACC_DS, cmdBrk = DEFAULT_BRK_DS;   // Rampe, Zehntelsekunden 0 <-> 100 %
float    rampPwm = 0;                                       // Rampe mit Nachkommastellen
bool     traceOn = false;                                   // serieller Befehl "trace": Rampe mitschreiben
uint32_t lastTrace = 0;
uint8_t  fnCount = 0, fnPins[GB_MAX_FUNCS], fnOff = 0, fnState = 0;
uint16_t fnCrc = 0;

// ---------- Weichenmodul ----------
uint8_t  mActiveHigh = 1;
uint8_t  mPins[22];
uint8_t  mCount = 0;
uint16_t mCfgCrc = 0;
struct SwCmd { uint8_t coil, pol, pos, settle; uint16_t pulse; };
SwCmd    swQ[8];
uint8_t  swQHead = 0, swQLen = 0;
uint16_t lastSwSeq = 0;
enum MsState : uint8_t { MS_IDLE, MS_RELAY_ON, MS_PULSE, MS_RELAY_OFF, MS_GAP };
MsState  msState = MS_IDLE;
SwCmd    msCur;
uint32_t msT = 0;

bool isLoco()   { return myRole != ROLE_SWITCH; }
bool isModule() { return myRole == ROLE_SWITCH; }
bool paired()   { return myRole != ROLE_NONE && haveKey; }

// =====================================================================
//  Lok: Motor
// =====================================================================
void pwmInit() {
#if CORE_V3
  ledcAttach(pins[LP_ENA], PWM_FREQ, PWM_RES);
#else
  ledcSetup(PWM_CHANNEL, PWM_FREQ, PWM_RES);
  ledcAttachPin(pins[LP_ENA], PWM_CHANNEL);
#endif
}

// PWM-Frequenz kommt mit jedem Fahrbefehl von der Zentrale; nur bei Änderung umstellen.
uint16_t pwmHzNow = PWM_FREQ;
void pwmSetFreq(uint16_t hz) {
  if (!isLoco() || hz < GB_PWM_MIN || hz > GB_PWM_MAX || hz == pwmHzNow) return;
#if CORE_V3
  uint32_t got = ledcChangeFrequency(pins[LP_ENA], hz, PWM_RES);
#else
  uint32_t got = ledcChangeFrequency(PWM_CHANNEL, hz, PWM_RES);
#endif
  pwmHzNow = hz;
  Serial.printf("PWM-Frequenz %u Hz (eingestellt: %u Hz)\n", hz, (unsigned)got);
  pwmWrite(curPwm);
}

void pwmWrite(int v) {
  if (!isLoco()) return;
#if CORE_V3
  ledcWrite(pins[LP_ENA], v);
#else
  ledcWrite(PWM_CHANNEL, v);
#endif
}

void setDirPins(int8_t d) {
  if (!isLoco()) return;
  digitalWrite(pins[LP_FWD], d > 0 ? HIGH : LOW);
  digitalWrite(pins[LP_BWD], d < 0 ? HIGH : LOW);
}

void hardStop() {
  curPwm = targetPwm = 0;
  rampPwm = 0;
  curDir = targetDir = 0;
  pwmWrite(0);
  setDirPins(0);
}

void updateRamp(uint32_t now) {
  if (!isLoco() || now - lastRamp < RAMP_STEP_MS) return;
  uint32_t dt = now - lastRamp;
  if (dt > 100) dt = 100;                 // nach Pausen keinen Sprung machen
  lastRamp = now;
  int goal = (curDir != 0 && targetDir == curDir) ? targetPwm : 0;
  // Zeitbasiert: volle 255 Stufen in cmdAcc bzw. cmdBrk Zehntelsekunden
  if (rampPwm < goal) {
    rampPwm += 255.0f * dt / (cmdAcc * 100.0f);
    if (rampPwm > goal) rampPwm = goal;
  } else if (rampPwm > goal) {
    rampPwm -= 255.0f * dt / (cmdBrk * 100.0f);
    if (rampPwm < goal) rampPwm = goal;
  }
  curPwm = (int)(rampPwm + 0.5f);
  if (curPwm == goal && curPwm == 0 && targetDir != curDir) {
    curDir = targetDir;
    setDirPins(curDir);
    Serial.println(curDir > 0 ? "Vorwärts" : curDir < 0 ? "Rückwärts" : "STOP");
  }
  pwmWrite(curPwm);
}

bool pinsValid(const uint8_t *p) {
  for (int i = 0; i < LP_COUNT; i++) {
    if (!gbPinSafe(p[i])) return false;
    for (int j = 0; j < i; j++) if (p[i] == p[j]) return false;
  }
  return true;
}

// =====================================================================
//  Lok: Zusatzfunktionen
// =====================================================================
void writeFns() {
  for (int f = 0; f < fnCount; f++)
    if (fnPins[f]) digitalWrite(fnPins[f], (fnState & (1 << f)) ? HIGH : LOW);
}

// Konfiguration übernehmen: Pins prüfen, alte freigeben, neue sicher AUS
void applyFnCfg(uint8_t n, const uint8_t *p, uint8_t off, bool store) {
  if (n > GB_MAX_FUNCS) n = GB_MAX_FUNCS;
  for (int f = 0; f < fnCount; f++) if (fnPins[f]) pinMode(fnPins[f], INPUT);
  fnCount = 0;
  for (int f = 0; f < n; f++) {
    bool ok = gbPinSafe(p[f]);
    for (int k = 0; k < LP_COUNT; k++) if (pins[k] == p[f]) ok = false;   // Grund-Pin der Lok
    fnPins[f] = ok ? p[f] : 0;
    if (ok) { pinMode(p[f], OUTPUT); digitalWrite(p[f], LOW); }
  }
  fnCount = n;
  fnOff = off;
  fnState = 0;
  fnCrc = gbFnCrc(n, p, off);                    // wie von der Zentrale berechnet
  if (store) {
    uint8_t b[2 + GB_MAX_FUNCS] = {n, off};
    memcpy(b + 2, p, n);
    prefs.putBytes("fcfg", b, 2 + n);
    Serial.printf("Zusatzfunktionen übernommen: %d\n", n);
  }
}

void fnSafeOff() { fnState &= ~fnOff; writeFns(); }

// =====================================================================
//  Weichenmodul
// =====================================================================
inline void mOut(uint8_t pin, bool on) { digitalWrite(pin, (on == (bool)mActiveHigh) ? HIGH : LOW); }

bool inCfg(uint8_t pin) {
  for (int i = 0; i < mCount; i++) if (mPins[i] == pin) return true;
  return false;
}

void applyModCfg(uint8_t ah, const uint8_t *p, uint8_t n, bool store) {
  if (n > sizeof(mPins)) n = sizeof(mPins);
  uint8_t valid[22], vn = 0;
  for (int i = 0; i < n; i++)
    if (gbPinSafe(p[i]) && p[i] != pins[LP_LED]) valid[vn++] = p[i];
  for (int i = 0; i < mCount; i++) {
    bool keep = false;
    for (int j = 0; j < vn; j++) if (valid[j] == mPins[i]) keep = true;
    if (!keep) pinMode(mPins[i], INPUT);
  }
  mActiveHigh = ah ? 1 : 0;
  memcpy(mPins, valid, vn);
  mCount = vn;
  for (int i = 0; i < mCount; i++) { pinMode(mPins[i], OUTPUT); mOut(mPins[i], false); }
  mCfgCrc = gbCfgCrc(ah, p, n);
  if (store) {
    prefs.putUChar("mah", ah);
    prefs.putBytes("mcfg", p, n);
    Serial.printf("Weichen-Ausgänge übernommen: %d Pins\n", mCount);
  }
}

void queueSwitchCmd(const SwCmd &c) {
  if (swQLen >= 8) return;
  swQ[(swQHead + swQLen) % 8] = c;
  swQLen++;
}

void processModule(uint32_t now) {
  switch (msState) {
    case MS_IDLE:
      if (!swQLen) return;
      msCur = swQ[swQHead];
      swQHead = (swQHead + 1) % 8;
      swQLen--;
      if (!inCfg(msCur.coil) || (msCur.pos && !inCfg(msCur.pol))) {
        Serial.printf("Weiche an IO%d nicht konfiguriert – ignoriert\n", msCur.coil);
        return;
      }
      Serial.printf("Weiche an IO%d -> %s\n", msCur.coil, msCur.pos ? "Rechts" : "Links");
      msT = now;
      if (msCur.pos) { mOut(msCur.pol, true); msState = MS_RELAY_ON; }
      else           { mOut(msCur.coil, true); msState = MS_PULSE; }
      break;
    case MS_RELAY_ON:
      if (now - msT >= msCur.settle) { mOut(msCur.coil, true); msState = MS_PULSE; msT = now; }
      break;
    case MS_PULSE:
      if (now - msT >= msCur.pulse) { mOut(msCur.coil, false); msState = msCur.pos ? MS_RELAY_OFF : MS_GAP; msT = now; }
      break;
    case MS_RELAY_OFF:
      if (now - msT >= msCur.settle) { mOut(msCur.pol, false); msState = MS_GAP; msT = now; }
      break;
    case MS_GAP:
      if (now - msT >= 50) msState = MS_IDLE;
      break;
  }
}

// =====================================================================
//  Kopplung / Schlüssel / Zugangsdaten
// =====================================================================
void saveRole(uint8_t role, uint8_t id) {
  prefs.putUChar("role", role);
  prefs.putUChar("id", id);
}

// Kopplung komplett löschen und neu starten (-> Kopplungsmodus)
void unpairAndRestart(const char *why) {
  if (restartAt) return;            // Befehl kommt mehrfach – nur einmal ausführen
  hardStop();
  saveRole(ROLE_NONE, 0);
  prefs.remove("s_net");
  prefs.remove("zmac");
  prefs.remove("mcfg");
  Serial.printf("%s -> Kopplung gelöscht, Neustart im Kopplungsmodus\n", why);
  restartAt = millis() + 300;
}

void applyCreds(const char *s, const char *p) {
  if (strcmp(s, credSsid) == 0 && strcmp(p, credPass) == 0) return;
  strlcpy(credSsid, s, sizeof(credSsid));
  strlcpy(credPass, p, sizeof(credPass));
  char buf[100];
  snprintf(buf, sizeof(buf), "%s\n%s", credSsid, credPass);
  gbSecretPutStr(prefs, "s_cred", buf);
  memset(buf, 0, sizeof(buf));
  myCredCrc = gbCredCrc(credSsid, credPass);
  Serial.printf("Zugangsdaten der Zentrale erhalten (WLAN \"%s\")\n", credSsid);
}

void loadCreds() {
  char buf[100];
  if (gbSecretGetStr(prefs, "s_cred", buf, sizeof(buf))) {
    char *nl = strchr(buf, '\n');
    if (nl) { *nl = 0; strlcpy(credSsid, buf, sizeof(credSsid)); strlcpy(credPass, nl + 1, sizeof(credPass)); }
  }
  memset(buf, 0, sizeof(buf));
  myCredCrc = gbCredCrc(credSsid, credPass);
}

const char *fallbackPass() { return strlen(credPass) >= 8 ? credPass : FALLBACK_AP_PASS; }

// =====================================================================
//  ESP-NOW
// =====================================================================
#if CORE_V3
void onEspNowRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  const uint8_t *src = info->src_addr;
#else
void onEspNowRecv(const uint8_t *src, const uint8_t *data, int len) {
#endif
  if (len < 6 || len > RX_MAX) return;
  if (*(const uint32_t *)data != GB_MAGIC || data[4] != GB_PROTO_VER) return;
  portENTER_CRITICAL(&rxMux);
  if (rxCount < 10) {
    RxItem &it = rxRing[(rxHead + rxCount) % 10];
    memcpy(it.src, src, 6);
    memcpy(it.data, data, len);
    it.len = len;
    rxCount++;
  }
  portEXIT_CRITICAL(&rxMux);
}

void espSend(const void *p, size_t len) { esp_now_send(BROADCAST_MAC, (const uint8_t *)p, len); }

void sendStatus() {
  if (!paired()) {                              // Kopplungsmodus: nur "Hallo" mit öffentlichem Schlüssel
    HelloPacket h = {};
    h.magic = GB_MAGIC; h.ver = GB_PROTO_VER; h.type = PKT_HELLO;
    strlcpy(h.fw, FW_VERSION, sizeof(h.fw));
    memcpy(h.pub, myPub, 32);
    espSend(&h, sizeof(h));
    return;
  }
  StatusPacket p = {};
  p.magic   = GB_MAGIC;
  p.ver     = GB_PROTO_VER;
  p.type    = PKT_STATUS;
  p.role    = myRole;
  p.id      = myId;
  p.pwm     = (uint8_t)curPwm;
  p.dir     = curDir;
  p.flags   = (lightOn ? STATUS_FLAG_LIGHT : 0) | (latched && isLoco() ? STATUS_FLAG_LATCHED : 0) |
              (updating ? STATUS_FLAG_UPDATING : 0) | (msState != MS_IDLE || swQLen ? STATUS_FLAG_BUSY : 0) |
              (mode != M_LINKED ? STATUS_FLAG_HUNTING : 0);
  p.credCrc = myCredCrc;
  p.cfgCrc  = mCfgCrc;
  p.ack     = lastSwSeq;
  p.fnCrc   = fnCrc;
  p.fn      = fnState;
  p.uptime  = millis() / 1000;
  strlcpy(p.fw, FW_VERSION, sizeof(p.fw));
  memcpy(p.pins, pins, LP_COUNT);
  gbSign(netKey, (uint8_t *)&p, sizeof(p));
  espSend(&p, sizeof(p));
}

void setupEspNow() {
  if (esp_now_init() != ESP_OK) { Serial.println("FEHLER: ESP-NOW"); return; }
  esp_now_register_recv_cb(onEspNowRecv);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, BROADCAST_MAC, 6);
  peer.channel = 0;
  peer.ifidx   = WIFI_IF_STA;
  peer.encrypt = false;
  esp_now_add_peer(&peer);
}

void setChannel(uint8_t ch) {
  curCh = ch;
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);
}

// Die Zentrale nennt ihren Kanal in jedem Fahrbefehl. Wurde sie nur über einen
// Nachbarkanal gehört, sofort auf den richtigen wechseln (nicht im Notfall-WLAN).
void followChannel(uint8_t ch) {
  if (ch < 1 || ch > 13 || ch == curCh || mode == M_FALLBACK) return;
  Serial.printf("Wechsle auf Kanal %d der Zentrale\n", ch);
  setChannel(ch);
  if (savedCh != ch) { savedCh = ch; prefs.putUChar("ch", ch); }
}

// Prüft Signatur (aktueller oder kurz vorher gültiger Schlüssel) und Aktualität.
// Liefert den passenden Schlüssel oder nullptr.
const uint8_t *checkPacket(const uint8_t *d, size_t len, uint16_t ep, uint32_t seq) {
  const uint8_t *key = nullptr;
  if (gbVerify(netKey, d, len)) key = netKey;
  else if ((int32_t)(prevKeyUntil - millis()) > 0 && gbVerify(prevKey, d, len)) key = prevKey;
  if (!key) return nullptr;
  if (ep < lastEpoch || (ep == lastEpoch && seq <= lastSeq)) return nullptr;   // alt / wiederholt
  lastEpoch = ep;
  lastSeq = seq;
  return key;
}

// =====================================================================
//  Update über die Zentrale (Slave verbindet sich kurz mit deren WLAN)
// =====================================================================
void updateFromZentrale() {
  if (!credSsid[0]) { Serial.println("Update: keine Zugangsdaten der Zentrale"); return; }
  hardStop();
  latched = true;
  updating = true;
  for (int i = 0; i < 3; i++) { sendStatus(); delay(40); }
  Serial.println("Update: verbinde mit dem Gartenbahn-WLAN ...");
  WiFi.begin(credSsid, credPass, curCh);
  uint32_t t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 20000) {
    delay(100);
    digitalWrite(pins[LP_LED], (millis() / 100) & 1);
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("Update: lade Firmware von der Zentrale ...");
    WiFiClient client;
    httpUpdate.rebootOnUpdate(true);
    httpUpdate.setLedPin(pins[LP_LED], HIGH);
    t_httpUpdate_return r = httpUpdate.update(client, "http://192.168.4.1/fw/lok.bin");
    if (r != HTTP_UPDATE_OK) Serial.printf("Update fehlgeschlagen: %s\n", httpUpdate.getLastErrorString().c_str());
  } else {
    Serial.println("Update: WLAN der Zentrale nicht erreichbar");
  }
  WiFi.disconnect();
  updating = false;
  mode = M_HUNT;
  huntStart = lastHop = millis();
}

// =====================================================================
//  Pakete der Zentrale verarbeiten
// =====================================================================
void handlePair(const PairPacket &p, uint32_t now) {
  if (paired() || memcmp(p.mac, myMac, 6) != 0 || memcmp(p.slavePub, myPub, 32) != 0) return;
  uint8_t max = p.role == ROLE_LOCO ? GB_MAX_LOCOS : p.role == ROLE_SWITCH ? GB_MAX_MODULES : 0;
  if (!max || p.id < 1 || p.id > max) return;
  uint8_t shared[32], encK[16], macK[16];
  if (!gbX25519Shared(myPriv, p.zPub, shared)) return;
  gbPairKeys(shared, encK, macK);
  memset(shared, 0, sizeof(shared));
  if (!gbVerify(macK, (const uint8_t *)&p, sizeof(p))) { Serial.println("Kopplung: Signatur ungültig"); return; }
  uint8_t key[GB_KEY_LEN];
  memcpy(key, p.encKey, GB_KEY_LEN);
  uint8_t nonce[16] = {0};
  gbAesCtr(encK, nonce, key, GB_KEY_LEN);
  gbSecretPut(prefs, "s_net", key, GB_KEY_LEN);
  memset(key, 0, sizeof(key)); memset(encK, 0, sizeof(encK));
  saveRole(p.role, p.id);
  prefs.remove("zmac");
  Serial.printf("Gekoppelt als %s Nr. %d – Neustart\n", p.role == ROLE_LOCO ? "Lok" : "Weichenmodul", p.id);
  restartAt = now + 300;
}

void handleMgmt(const MgmtPacket &m, const uint8_t *key, uint32_t now) {
  switch (m.type) {
    case PKT_ASSIGN: {
      uint8_t max = m.role == ROLE_LOCO ? GB_MAX_LOCOS : m.role == ROLE_SWITCH ? GB_MAX_MODULES : 0;
      if (!max || m.id < 1 || m.id > max) break;
      if (m.role != myRole || m.id != myId) {
        hardStop();
        saveRole(m.role, m.id);
        Serial.printf("Neue Rolle/Nummer: %s Nr. %d – Neustart\n", m.role == ROLE_LOCO ? "Lok" : "Weichenmodul", m.id);
        restartAt = now + 300;
      }
      break;
    }
    case PKT_UNASSIGN:
      unpairAndRestart("Von der Zentrale entfernt");
      break;
    case PKT_IDENTIFY:
      identifyUntil = now + IDENTIFY_MS;
      break;
    case PKT_UPDATE:
      updateFromZentrale();
      break;
    case PKT_PINS:
      if (myRole == ROLE_LOCO && pinsValid(m.data) && memcmp(m.data, pins, LP_COUNT) != 0) {
        hardStop();
        prefs.putBytes("pins", m.data, LP_COUNT);
        Serial.println("Neue Pinbelegung gespeichert – Neustart");
        restartAt = now + 300;
      }
      break;
    case PKT_FUNCCFG:
      if (myRole == ROLE_LOCO && m.data[0] <= GB_MAX_FUNCS) applyFnCfg(m.data[0], m.data + 1, m.data[9], true);
      break;
    case PKT_MODCFG:
      if (myRole == ROLE_SWITCH && m.data[1] <= 22) applyModCfg(m.data[0], m.data + 2, m.data[1], true);
      break;
    case PKT_SWITCH:
      if (myRole == ROLE_SWITCH) {
        uint16_t seq = m.data[0] | (m.data[1] << 8);
        if (seq != lastSwSeq) {
          lastSwSeq = seq;
          SwCmd c;
          c.coil = m.data[2]; c.pol = m.data[3]; c.pos = m.data[4];
          c.pulse = m.data[5] | (m.data[6] << 8); c.settle = m.data[7];
          if (c.pulse > 2000) c.pulse = 2000;     // Schutz der Spulen
          queueSwitchCmd(c);
        }
        sendStatus();                              // Empfang sofort bestätigen
      }
      break;
    case PKT_REKEY: {
      uint8_t nk[GB_KEY_LEN], nonce[16];
      memcpy(nk, m.data, GB_KEY_LEN);
      gbNonce(nonce, m.epoch, m.seq, PKT_REKEY, myMac);
      gbAesCtr(key, nonce, nk, GB_KEY_LEN);
      if (memcmp(nk, netKey, GB_KEY_LEN) != 0) {
        memcpy(prevKey, netKey, GB_KEY_LEN);
        prevKeyUntil = now + 20000;
        memcpy(netKey, nk, GB_KEY_LEN);
        gbSecretPut(prefs, "s_net", netKey, GB_KEY_LEN);
        Serial.printf("Neuer Funk-Schlüssel übernommen (ID %s)\n", gbKeyId(netKey).c_str());
      }
      memset(nk, 0, sizeof(nk));
      break;
    }
  }
}

void processRx(uint32_t now) {
  while (true) {
    RxItem it;
    portENTER_CRITICAL(&rxMux);
    if (!rxCount) { portEXIT_CRITICAL(&rxMux); break; }
    it = rxRing[rxHead];
    rxHead = (rxHead + 1) % 10;
    rxCount--;
    portEXIT_CRITICAL(&rxMux);

    uint8_t type = it.data[5];
    if (type == PKT_CMD && it.len == sizeof(CmdPacket)) {
      lastAnyCmd = now;
      CmdPacket c; memcpy(&c, it.data, sizeof(c));
      if (!paired()) {                                      // nur zum Finden des Kanals
        lastValidCmd = now;
        followChannel(c.ch);
        continue;
      }
      if (!checkPacket(it.data, it.len, c.epoch, c.seq)) {
        if (haveZMac && memcmp(it.src, zMac, 6) == 0 && gbVerify(netKey, it.data, it.len) == false) {
          if (!badOwnSince) badOwnSince = now;
          lastBadOwn = now;
        }
        continue;
      }
      badOwnSince = 0;
      lastValidCmd = now;
      followChannel(c.ch);
      if (!haveZMac || memcmp(zMac, it.src, 6) != 0) {
        memcpy(zMac, it.src, 6); haveZMac = true;
        prefs.putBytes("zmac", zMac, 6);
      }
      if (myRole == ROLE_LOCO && myId >= 1 && myId <= GB_MAX_LOCOS) {
        cmdSpeed = c.loco[myId - 1].speed; cmdDir = c.loco[myId - 1].dir; cmdFlags = c.loco[myId - 1].flags;
        cmdFn = c.loco[myId - 1].fn;
        if (c.loco[myId - 1].acc) cmdAcc = c.loco[myId - 1].acc;
        if (c.loco[myId - 1].brk) cmdBrk = c.loco[myId - 1].brk;
        pwmSetFreq(c.loco[myId - 1].pwmHz);
      } else { cmdSpeed = 0; cmdDir = 0; cmdFlags = 0; cmdFn = 0; }
      cmdEstop = c.estop;
      cmdFresh = true;
    } else if (type == PKT_PAIR && it.len == sizeof(PairPacket)) {
      PairPacket p; memcpy(&p, it.data, sizeof(p));
      handlePair(p, now);
    } else if (type == PKT_CREDS && it.len == sizeof(CredsPacket) && paired()) {
      CredsPacket c; memcpy(&c, it.data, sizeof(c));
      if (memcmp(c.mac, myMac, 6) != 0) continue;
      const uint8_t *key = checkPacket(it.data, it.len, c.epoch, c.seq);
      if (!key) continue;
      uint8_t nonce[16];
      gbNonce(nonce, c.epoch, c.seq, PKT_CREDS, myMac);
      gbAesCtr(key, nonce, (uint8_t *)c.ssid, sizeof(c.ssid) + sizeof(c.pass));
      c.ssid[32] = 0; c.pass[64] = 0;
      applyCreds(c.ssid, c.pass);
      memset(&c, 0, sizeof(c));
    } else if (it.len == sizeof(MgmtPacket) && type != PKT_HELLO && type != PKT_STATUS) {
      MgmtPacket m; memcpy(&m, it.data, sizeof(m));
      if (memcmp(m.mac, myMac, 6) != 0) continue;
      if (!paired()) {                                       // ungekoppelt: nur "Blinken"
        if (m.type == PKT_IDENTIFY) identifyUntil = now + IDENTIFY_MS;
        continue;
      }
      const uint8_t *key = checkPacket(it.data, it.len, m.epoch, m.seq);
      if (key) handleMgmt(m, key, now);
    }
  }
}

// =====================================================================
//  Notfall-WLAN mit Statusseite und Firmware-Upload
// =====================================================================
String htmlEsc(const char *s) {
  String o;
  for (; *s; s++) {
    if (*s == '<') o += "&lt;"; else if (*s == '>') o += "&gt;";
    else if (*s == '&') o += "&amp;"; else if (*s == '"') o += "&quot;"; else o += *s;
  }
  return o;
}

const char *roleName() { return myRole == ROLE_LOCO ? "Lok" : myRole == ROLE_SWITCH ? "Weichenmodul" : "nicht gekoppelt"; }

void handleFbRoot() {
  char mac[18];
  snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X", myMac[0], myMac[1], myMac[2], myMac[3], myMac[4], myMac[5]);
  String h;
  h.reserve(3000);
  h += F("<!doctype html><html lang=de><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
         "<title>Slave</title><style>"
         ":root{color-scheme:light;--bg:#e9eaec;--card:#fff;--ink:#1f2124;--mute:#686c73;--line:#d4d6da;--acc:#c3121c}"
         "@media(prefers-color-scheme:dark){:root{color-scheme:dark;--bg:#1b1c1f;--card:#25272b;--ink:#eceef1;--mute:#9a9ea6;--line:#383b40;--acc:#d42a33}}"
         "body{font:16px system-ui,sans-serif;max-width:520px;margin:0 auto;padding:16px;background:var(--bg);color:var(--ink)}"
         ".c{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:16px;margin:12px 0}td{padding:3px 14px 3px 0}"
         "button,input[type=submit]{font:inherit;padding:10px 14px;border-radius:10px;border:1px solid var(--acc);background:var(--acc);color:#fff;margin-top:8px}"
         ".s{background:var(--card);color:var(--acc)}p{color:var(--mute);font-size:14px}</style></head><body>");
  h += "<h2>&#128642; " + String(hostName) + "</h2><div class=c><table>";
  h += "<tr><td>Firmware</td><td>" FW_VERSION "</td></tr>";
  h += "<tr><td>MAC</td><td>" + String(mac) + "</td></tr>";
  h += "<tr><td>Rolle</td><td>" + String(roleName()) + (myId ? " Nr. " + String(myId) : String("")) + "</td></tr>";
  h += "<tr><td>Zentrale</td><td>" + (credSsid[0] ? htmlEsc(credSsid) : String("unbekannt")) + "</td></tr>";
  if (haveKey) h += "<tr><td>Funk-Schlüssel-ID</td><td>" + gbKeyId(netKey) + "</td></tr>";
  if (isLoco()) {
    h += "<tr><td>Pins</td><td>Vor IO" + String(pins[LP_FWD]) + ", Rück IO" + String(pins[LP_BWD]) +
         ", PWM IO" + String(pins[LP_ENA]) + ", Licht IO" + String(pins[LP_LIGHT]) + ", LED IO" + String(pins[LP_LED]) + "</td></tr>";
    if (fnCount) {
      h += "<tr><td>Funktionen</td><td>";
      for (int f = 0; f < fnCount; f++) h += (f ? ", F" : "F") + String(f + 1) + " IO" + String(fnPins[f]);
      h += "</td></tr>";
    }
  } else {
    h += "<tr><td>Ausgänge</td><td>";
    for (int i = 0; i < mCount; i++) h += (i ? ", IO" : "IO") + String(mPins[i]);
    h += "</td></tr>";
  }
  h += F("</table><p>Es wurde keine Zentrale gefunden, deshalb ist dieses Notfall-WLAN offen. "
         "Sobald sich hier niemand mehr verbindet, sucht das Gerät wieder nach der Zentrale.</p></div>"
         "<div class=c><b>Firmware aktualisieren</b><p>Slave-Firmware als .bin-Datei auswählen. Der Motor ist während des Updates aus.</p>"
         "<form method=post action=/update enctype=multipart/form-data><input type=file name=f accept=.bin required><br>"
         "<input type=submit value=Hochladen></form></div>"
         "<div class=c><form method=post action=/reboot style=display:inline><button class=s>Neu starten &amp; Zentrale suchen</button></form> "
         "<form method=post action=/unpair style=display:inline onsubmit=\"return confirm('Kopplung löschen?')\"><button class=s>Kopplung löschen</button></form></div>"
         "</body></html>");
  web.send(200, "text/html; charset=utf-8", h);
}

GbMarkerScan upScan;
bool   upFailed = false;
String upErr;
size_t upTotal = 0;

void upFail(const String &e) { if (!upFailed) { upFailed = true; upErr = e; Serial.println("Upload: " + e); } }

void handleFbUpload() {
  HTTPUpload &u = web.upload();
  if (u.status == UPLOAD_FILE_START) {
    hardStop(); latched = true;
    upFailed = false; upErr = ""; upTotal = 0;
    upScan.begin(GB_PAT_SLAVE);
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) upFail("Update konnte nicht gestartet werden");
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (upFailed) return;
    if (upTotal == 0 && u.currentSize && u.buf[0] != 0xE9) { Update.abort(); upFail("Keine gültige ESP32-Firmware"); return; }
    upScan.feed(u.buf, u.currentSize);
    if (Update.write(u.buf, u.currentSize) != u.currentSize) { upFail(Update.errorString()); Update.abort(); return; }
    upTotal += u.currentSize;
  } else if (u.status == UPLOAD_FILE_END) {
    if (upFailed) return;
    if (!upScan.found) { Update.abort(); upFail("Das ist keine Slave-Firmware (evtl. die Zentrale-Firmware?)"); return; }
    if (!Update.end(true)) upFail(Update.errorString());
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    Update.abort(); upFail("Upload abgebrochen");
  }
}

void handleFbUploadDone() {
  if (!upFailed) {
    web.send(200, "text/html; charset=utf-8",
             "<meta charset=utf-8><meta http-equiv=refresh content='15;url=/'>Update installiert – das Gerät startet neu …");
    restartAt = millis() + 1000;
  } else {
    web.send(400, "text/html; charset=utf-8", "<meta charset=utf-8>Fehler: " + htmlEsc(upErr.c_str()) + " – <a href=/>zurück</a>");
  }
}

void setupFallbackWeb() {
  web.on("/", HTTP_GET, handleFbRoot);
  web.on("/update", HTTP_POST, handleFbUploadDone, handleFbUpload);
  web.on("/reboot", HTTP_POST, []() { web.send(200, "text/plain", "Neustart ..."); restartAt = millis() + 500; });
  web.on("/unpair", HTTP_POST, []() { web.send(200, "text/plain", "Kopplung gelöscht – Neustart ..."); unpairAndRestart("Notfall-WLAN"); });
  web.onNotFound([]() { web.sendHeader("Location", "http://192.168.4.1/"); web.send(302); });
  ArduinoOTA.setHostname(hostName);
  ArduinoOTA.onStart([]() { hardStop(); latched = true; Serial.println("OTA-Update startet – Motor aus"); });
}

void startFallback(uint32_t now) {
  char ssid[16];
  snprintf(ssid, sizeof(ssid), "Lok-%02X%02X%02X", myMac[3], myMac[4], myMac[5]);
  uint8_t ch = savedCh ? savedCh : 1;
  WiFi.mode(WIFI_AP_STA);
  gbSetCountry();
  WiFi.softAP(ssid, fallbackPass(), ch);
  curCh = ch;
  ArduinoOTA.setPassword(fallbackPass());
  web.begin();
  ArduinoOTA.begin();
  mode = M_FALLBACK;
  fbIdle = now;
  Serial.printf("Keine Zentrale gefunden -> Notfall-WLAN \"%s\" (Passwort: %s), http://192.168.4.1\n", ssid,
                strlen(credPass) >= 8 ? "wie dein Gartenbahn-WLAN" : "Standard aus config.h");
}

void stopFallback() {
  ArduinoOTA.end();
  web.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  gbSetCountry();
  setChannel(curCh);
  Serial.println("Notfall-WLAN beendet");
}

// =====================================================================
//  Serieller Monitor
// =====================================================================
void printInfo() {
  Serial.printf("%s, Firmware %s, MAC %02X:%02X:%02X:%02X:%02X:%02X\n", hostName, FW_VERSION,
                myMac[0], myMac[1], myMac[2], myMac[3], myMac[4], myMac[5]);
  Serial.printf("Rolle %s, Nr. %d, Kanal %d, Modus %s, Funk-Schlüssel-ID %s\n", roleName(), myId, curCh,
                mode == M_LINKED ? "verbunden" : mode == M_HUNT ? "Suche" : "Notfall-WLAN",
                haveKey ? gbKeyId(netKey).c_str() : "-");
  if (isLoco()) {
    Serial.printf("Pins: Vor IO%d, Rück IO%d, PWM IO%d, Licht IO%d, LED IO%d\n",
                  pins[LP_FWD], pins[LP_BWD], pins[LP_ENA], pins[LP_LIGHT], pins[LP_LED]);
    for (int f = 0; f < fnCount; f++) Serial.printf("Funktion %d: IO%d%s\n", f + 1, fnPins[f], (fnOff & (1 << f)) ? " (aus bei Nothalt)" : "");
  }
  else          Serial.printf("Weichen-Ausgänge: %d, LED IO%d\n", mCount, pins[LP_LED]);
}

void handleSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      serialLine.trim();
      if (serialLine.equalsIgnoreCase("reset")) unpairAndRestart("Serieller Befehl");
      else if (serialLine.equalsIgnoreCase("info")) printInfo();
      else if (serialLine.equalsIgnoreCase("trace")) { traceOn = !traceOn; Serial.printf("Trace %s\n", traceOn ? "an" : "aus"); }
      serialLine = "";
    } else if (serialLine.length() < 20) {
      serialLine += c;
    }
  }
}

// =====================================================================
void setup() {
  Serial.begin(115200);
  delay(200);

  prefs.begin("lok", false);
  myRole = prefs.getUChar("role", ROLE_NONE);
  myId   = prefs.getUChar("id", 0);
  haveKey = gbSecretGet(prefs, "s_net", netKey, GB_KEY_LEN) == GB_KEY_LEN;
  if (myRole > ROLE_SWITCH) myRole = ROLE_NONE;
  if (!haveKey || myRole == ROLE_NONE || myId == 0 ||
      myId > (myRole == ROLE_LOCO ? GB_MAX_LOCOS : GB_MAX_MODULES)) { myRole = ROLE_NONE; myId = 0; haveKey = false; }
  haveZMac = prefs.getBytes("zmac", zMac, 6) == 6;

  const uint8_t def[LP_COUNT] = {DEFAULT_PIN_FWD, DEFAULT_PIN_BWD, DEFAULT_PIN_ENA, DEFAULT_PIN_LIGHT, DEFAULT_PIN_STATUS_LED};
  if (prefs.getBytes("pins", pins, LP_COUNT) != LP_COUNT || !pinsValid(pins)) memcpy(pins, def, LP_COUNT);

  pinMode(pins[LP_LED], OUTPUT);
  digitalWrite(pins[LP_LED], LOW);
  if (isLoco()) {
    pinMode(pins[LP_FWD], OUTPUT);
    pinMode(pins[LP_BWD], OUTPUT);
    pinMode(pins[LP_LIGHT], OUTPUT);
    digitalWrite(pins[LP_LIGHT], LOW);
    setDirPins(0);
    pwmInit();
    pwmWrite(0);
    if (myRole == ROLE_LOCO) {                  // Zusatzfunktionen sicher AUS
      uint8_t b[2 + GB_MAX_FUNCS];
      size_t n = prefs.getBytes("fcfg", b, sizeof(b));
      if (n >= 2 && b[0] <= GB_MAX_FUNCS && n == (size_t)(2 + b[0])) applyFnCfg(b[0], b + 2, b[1], false);
    }
  } else {
    uint8_t p[22];
    size_t n = prefs.getBytes("mcfg", p, sizeof(p));
    applyModCfg(prefs.getUChar("mah", 1), p, n, false);
  }

  loadCreds();
  savedCh = prefs.getUChar("ch", 0);
  if (!paired() && !gbX25519Keygen(myPriv, myPub)) Serial.println("FEHLER: Schlüsselpaar");

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  gbSetCountry();
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  esp_read_mac(myMac, ESP_MAC_WIFI_STA);   // WiFi.macAddress() liefert hier noch 00:00:..
  snprintf(hostName, sizeof(hostName), "lok-%02x%02x%02x", myMac[3], myMac[4], myMac[5]);

  setupEspNow();
  setChannel(savedCh ? savedCh : 1);
  setupFallbackWeb();
  huntStart = lastHop = millis();

  Serial.printf("\n=== Gartenbahn Slave, Firmware %s ===\n", FW_ID + 8);
  printInfo();
  if (!paired()) Serial.println("Nicht gekoppelt -> in der Weboberfläche hinzufügen (Lok oder Weichenmodul)");
}

void loop() {
  uint32_t now = millis();
  handleSerial();
  if (mode == M_FALLBACK) { web.handleClient(); ArduinoOTA.handle(); }
  processRx(now);

  // --- Eigene Zentrale sendet nur noch mit anderem Schlüssel? -> neu koppeln ---
  if (paired() && badOwnSince && now - lastBadOwn < 3000 && now - lastValidCmd > ORPHAN_MS && now - badOwnSince > ORPHAN_MS)
    unpairAndRestart("Funk-Schlüssel der Zentrale hat sich geändert");

  // --- Failsafe (Lok) ---
  bool ok = lastValidCmd != 0 && (now - lastValidCmd) < FAILSAFE_MS;
  if (linkOk && !ok) {
    hardStop();
    fnSafeOff();
    latched = true;
    Serial.println("Verbindung zur Zentrale verloren" + String(isLoco() ? " -> NOTHALT" : ""));
  }
  linkOk = ok;

  // --- Zentrale suchen / Notfall-WLAN ---
  switch (mode) {
    case M_LINKED:
      if (!lastValidCmd || now - lastValidCmd > LINK_LOST_MS) { mode = M_HUNT; huntStart = lastHop = now; Serial.println("Suche Zentrale ..."); }
      break;
    case M_HUNT:
      if (ok) {
        mode = M_LINKED;
        if (curCh != savedCh) { savedCh = curCh; prefs.putUChar("ch", curCh); }
        Serial.printf("Zentrale gefunden (Kanal %d)\n", curCh);
      } else {
        if (now - lastHop >= HOP_MS) { lastHop = now; setChannel(curCh % 13 + 1); sendStatus(); }
        if (now - huntStart > FALLBACK_AFTER_MS) startFallback(now);
      }
      break;
    case M_FALLBACK: {
      bool clients = WiFi.softAPgetStationNum() > 0;
      if (clients) fbIdle = now;
      if (ok && !clients) { stopFallback(); mode = M_LINKED; }
      else if (!clients && now - fbIdle > FALLBACK_IDLE_MS) { stopFallback(); mode = M_HUNT; huntStart = lastHop = now; }
      break;
    }
  }

  // --- Fahrbefehle (Lok) ---
  if (cmdFresh && myRole == ROLE_LOCO) {
    cmdFresh = false;
    if (cmdEstop || (cmdFlags & LOCO_FLAG_ESTOP)) {
      if (curPwm || curDir) Serial.println("NOTHALT");
      hardStop();
      cmdFn &= ~fnOff;                           // z. B. Rauch sofort aus
    } else {
      if (latched && (cmdSpeed == 0 || cmdDir == 0)) { latched = false; Serial.println("Freigegeben"); }
      if (!latched) {
        targetDir = (cmdDir > 0) ? 1 : (cmdDir < 0) ? -1 : 0;
        targetPwm = map(cmdSpeed > 100 ? 100 : cmdSpeed, 0, 100, 0, 255);
      } else {
        targetDir = 0;
        targetPwm = 0;
      }
    }
    bool l = cmdFlags & LOCO_FLAG_LIGHT;
    if (l != lightOn) { lightOn = l; Serial.println(lightOn ? "LIGHT ON" : "LIGHT OFF"); }
    uint8_t fm = fnCount >= 8 ? 0xFF : (uint8_t)((1 << fnCount) - 1);
    if ((cmdFn & fm) != fnState) { fnState = cmdFn & fm; writeFns(); }
  }
  cmdFresh = false;

  updateRamp(now);
  if (traceOn && isLoco() && now - lastTrace >= 100) {
    lastTrace = now;
    Serial.printf("T %lu cmd %d/%d%% tgt %d/%d cur %d/%d ramp %.1f acc %u brk %u lat %d\n", (unsigned long)now,
                  cmdDir, cmdSpeed, targetDir, targetPwm, curDir, curPwm, rampPwm, cmdAcc, cmdBrk, latched);
  }
  if (isModule()) processModule(now);

  if (now - lastStatus >= STATUS_INTERVAL_MS) { lastStatus = now; sendStatus(); }

  bool identifying = (int32_t)(identifyUntil - now) > 0;
  if (isLoco()) digitalWrite(pins[LP_LIGHT], (identifying ? ((now / 150) & 1) : lightOn) ? HIGH : LOW);

  // Status-LED: an = verbunden & gekoppelt, schnell = Kopplungsmodus,
  // langsam = sucht Zentrale, Doppelblitz = Notfall-WLAN, flackern = Blinken
  bool led;
  uint32_t p = now % 1500;
  if (identifying)              led = (now / 75) & 1;
  else if (mode == M_FALLBACK)  led = p < 100 || (p > 250 && p < 350);
  else if (mode == M_HUNT)      led = (now / 400) & 1;
  else if (!paired())           led = (now / 100) & 1;
  else                          led = true;
  digitalWrite(pins[LP_LED], led ? HIGH : LOW);

  if (restartAt && (int32_t)(now - restartAt) >= 0) ESP.restart();
}
