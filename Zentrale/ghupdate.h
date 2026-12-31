// =====================================================================
//  Update von GitHub (ab 1.2.0)
//
//  Sicherheitskonzept:
//   1. Nur auf Knopfdruck. Ohne Klick nimmt die Zentrale keinen Kontakt zum Internet auf.
//   2. Nur über das Heimnetz, nur per HTTPS, nur zu github.com und den Download-Servern
//      von GitHub. Die Zertifikate werden geprüft (gbcerts.h).
//   3. Jedes Paket muss mit dem privaten Schlüssel des Herausgebers signiert sein
//      (ECDSA P-256 über das ganze Paket, update_key.h). Erst nach geprüfter Signatur wird
//      die neue Firmware aktiviert. Ein verändertes oder fremdes Paket wird verworfen,
//      auch wenn jemand das GitHub-Konto oder die Verbindung übernommen hätte.
//   4. Nur neuere Versionen (kein Zurückspielen alter, evtl. fehlerhafter Versionen).
//   5. Die neue Firmware startet zuerst „auf Probe“. Startet sie nicht sauber, kehrt die
//      Zentrale beim nächsten Neustart automatisch zur alten Version zurück.
//
//  Ablauf:
//   Teil 1: Paket laden, Zentrale-Firmware in den freien Speicherbereich schreiben,
//           Signatur prüfen, aktivieren, Neustart.
//   Teil 2: (neue Firmware) Paket erneut laden, Slave-Firmware speichern, Signatur prüfen,
//           danach alle eingeschalteten Loks und Weichenmodule aktualisieren.
// =====================================================================
#pragma once
// Wird am Ende von Zentrale.ino eingebunden (nutzt deren globale Variablen).
#include <NetworkClientSecure.h>
#include <HTTPClient.h>
#include <mbedtls/sha256.h>
#include <mbedtls/ecdsa.h>
#include "gbcerts.h"
#include "update_key.h"

#define GH_MAX_PKG       4500000UL   // größtes erlaubtes Paket
#define GH_MAX_HDR       2048        // größter erlaubter Paketkopf
#define GH_MAX_URL       1500
#define GH_IDLE_MS       20000       // so lange ohne Daten -> Abbruch
#define GH_P2_DELAY_MS   25000       // Teil 2 frühestens so lange nach dem Start
#define GH_P2_TRIES      3

static const char *GH_HOSTS[] = { "github.com", "release-assets.githubusercontent.com", "objects.githubusercontent.com" };

enum GhSt : uint8_t { GH_IDLE, GH_CHECKING, GH_CURRENT, GH_AVAILABLE, GH_DOWNLOAD, GH_VERIFY, GH_PHASE2, GH_DONE, GH_ERROR };
enum GhJob : uint8_t { GHJ_NONE, GHJ_CHECK, GHJ_INSTALL, GHJ_PHASE2 };

struct GhState {
  volatile GhSt    st = GH_IDLE;
  volatile uint8_t prog = 0;          // 0..100
  volatile bool    running = false;   // Hintergrund-Aufgabe läuft
  volatile bool    finished = false;  // Ergebnis liegt vor (wertet loop() aus)
  volatile bool    ok = false;
  GhJob   job = GHJ_NONE;
  char    latest[12] = "";            // neueste Version laut GitHub
  char    want[12] = "";              // zu installierende Version
  char    err[100] = "";
  uint32_t slaveLen = 0;              // Teil 2: Länge der gespeicherten Slave-Firmware
  // Teil 2 nach dem Neustart
  char    p2ver[12] = "";
  uint8_t p2tries = 0;
  uint32_t p2next = 0;
} gh;

bool fwPendingVerify = false;         // neue Firmware läuft noch „auf Probe“

// Arduino: Firmware nicht sofort bestätigen, das macht ghMarkValid()
extern "C" bool verifyRollbackLater() { return true; }

bool ghEnabled() { return sizeof(GB_UPDATE_REPO) > 1; }
bool ghBusy() { return gh.running; }

const char *ghStStr() {
  switch (gh.st) {
    case GH_CHECKING:  return "checking";
    case GH_CURRENT:   return "current";
    case GH_AVAILABLE: return "available";
    case GH_DOWNLOAD:  return "download";
    case GH_VERIFY:    return "verify";
    case GH_PHASE2:    return "phase2";
    case GH_DONE:      return "done";
    case GH_ERROR:     return "error";
    default:           return "idle";
  }
}

// Neue Firmware als funktionsfähig bestätigen (kein Zurückkehren zur alten Version mehr).
// Muss vor jedem Überschreiben des freien Speicherbereichs passieren, denn dort liegt die
// alte Version für den Notfall.
void ghMarkValid() {
  if (!fwPendingVerify) return;
  if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
    fwPendingVerify = false;
    logEvent("Firmware %s läuft stabil und ist bestätigt", FW_VERSION);
  }
}

void ghSetup() {
  const esp_partition_t *run = esp_ota_get_running_partition();
  esp_ota_img_states_t s;
  fwPendingVerify = run && esp_ota_get_state_partition(run, &s) == ESP_OK && s == ESP_OTA_IMG_PENDING_VERIFY;
  if (fwPendingVerify) logEvent("Neue Firmware %s startet auf Probe", FW_VERSION);
  const esp_partition_t *bad = esp_ota_get_last_invalid_partition();
  if (bad && esp_ota_get_state_partition(bad, &s) == ESP_OK && s == ESP_OTA_IMG_ABORTED && !prefs.getBool("rbseen", false)) {
    logEvent("Eine neue Firmware startete nicht sauber – die vorherige Version %s läuft wieder", FW_VERSION);
    prefs.putBool("rbseen", true);
  } else if (!bad) {
    if (prefs.isKey("rbseen")) prefs.remove("rbseen");
  }

  // Teil 2 eines Updates von GitHub fortsetzen?
  String p2 = prefs.getString("ghp2", "");
  if (p2.length()) {
    if (p2 == FW_VERSION) {
      strlcpy(gh.p2ver, p2.c_str(), sizeof(gh.p2ver));
      gh.p2tries = 0;
      gh.p2next = GH_P2_DELAY_MS;
      gh.st = GH_PHASE2;
      logEvent("Update von GitHub: Zentrale ist auf %s, Slave-Firmware folgt", FW_VERSION);
    } else {
      logEvent("Update von GitHub auf %s wurde zurückgenommen – es läuft %s", p2.c_str(), FW_VERSION);
      prefs.remove("ghp2");
    }
  }
}

// ---------- kleine, streng begrenzte Hilfen ----------
static bool ghVerOk(const char *v) {   // genau "a.b.c" mit 1–3 Ziffern je Teil
  int parts = 0, digits = 0;
  for (const char *p = v; ; p++) {
    if (*p >= '0' && *p <= '9') { if (++digits > 3) return false; continue; }
    if (*p == '.' || *p == 0) {
      if (!digits) return false;
      parts++; digits = 0;
      if (*p == 0) break;
      if (parts >= 3) return false;
      continue;
    }
    return false;
  }
  return parts == 3;
}

// Wert zu "key" im Bereich [b,e): Zeichenkette (nur harmlose Zeichen) oder Zahl
static bool ghJsonStr(const char *b, const char *e, const char *key, char *out, size_t cap) {
  size_t kl = strlen(key);
  for (const char *p = b; p + kl + 3 < e; p++) {
    if (*p != '"' || strncmp(p + 1, key, kl) || p[kl + 1] != '"') continue;
    const char *q = p + kl + 2;
    while (q < e && (*q == ' ' || *q == ':')) q++;
    if (q >= e || *q != '"') return false;
    q++;
    size_t n = 0;
    while (q < e && *q != '"') {
      char c = *q++;
      if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-' || c == ' ' || c == ':')) return false;
      if (n + 1 >= cap) return false;
      out[n++] = c;
    }
    out[n] = 0;
    return q < e;
  }
  return false;
}
static bool ghJsonNum(const char *b, const char *e, const char *key, uint32_t &v) {
  size_t kl = strlen(key);
  for (const char *p = b; p + kl + 3 < e; p++) {
    if (*p != '"' || strncmp(p + 1, key, kl) || p[kl + 1] != '"') continue;
    const char *q = p + kl + 2;
    while (q < e && (*q == ' ' || *q == ':')) q++;
    uint64_t x = 0; int n = 0;
    while (q < e && *q >= '0' && *q <= '9') { x = x * 10 + (*q++ - '0'); if (++n > 9) return false; }
    if (!n) return false;
    v = (uint32_t)x;
    return true;
  }
  return false;
}

static bool ghHostAllowed(const String &url, String &host) {
  if (!url.startsWith("https://") || url.length() > GH_MAX_URL) return false;
  int s = 8, e = s;
  while (e < (int)url.length() && url[e] != '/' && url[e] != '?' && url[e] != '#') e++;
  host = url.substring(s, e);
  if (host.indexOf('@') >= 0 || host.indexOf(':') >= 0) return false;   // keine Zugangsdaten, kein fremder Port
  for (const char *h : GH_HOSTS) if (host.equalsIgnoreCase(h)) return true;
  return false;
}

static bool ghVerifySig(const uint8_t hash[32], const uint8_t sig[64]) {
  mbedtls_ecp_group grp; mbedtls_ecp_point Q; mbedtls_mpi r, s;
  mbedtls_ecp_group_init(&grp); mbedtls_ecp_point_init(&Q); mbedtls_mpi_init(&r); mbedtls_mpi_init(&s);
  int ret = mbedtls_ecp_group_load(&grp, MBEDTLS_ECP_DP_SECP256R1);
  if (!ret) ret = mbedtls_ecp_point_read_binary(&grp, &Q, GB_UPDATE_PUBKEY, sizeof(GB_UPDATE_PUBKEY));
  if (!ret) ret = mbedtls_ecp_check_pubkey(&grp, &Q);
  if (!ret) ret = mbedtls_mpi_read_binary(&r, sig, 32);
  if (!ret) ret = mbedtls_mpi_read_binary(&s, sig + 32, 32);
  if (!ret) ret = mbedtls_ecdsa_verify(&grp, hash, 32, &Q, &r, &s);
  mbedtls_mpi_free(&s); mbedtls_mpi_free(&r); mbedtls_ecp_point_free(&Q); mbedtls_ecp_group_free(&grp);
  return ret == 0;
}

static void ghFail(const char *m) { if (!gh.err[0]) strlcpy(gh.err, m, sizeof(gh.err)); }

// HTTPS-Anfrage mit eigener Behandlung von Weiterleitungen (nur erlaubte Server)
// follow=false: liefert bei einer Weiterleitung deren Ziel in 'loc' zurück
static int ghRequest(NetworkClientSecure &cli, HTTPClient &http, String url, bool follow, String *loc) {
  static const char *hk[] = { "Location" };
  for (int hop = 0; hop < 6; hop++) {
    String host;
    if (!ghHostAllowed(url, host)) { ghFail("Weiterleitung zu einem nicht erlaubten Server"); return -1; }
    http.end();
    if (!http.begin(cli, url)) { ghFail("Verbindung konnte nicht vorbereitet werden"); return -1; }
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    http.setTimeout(15000);
    http.setUserAgent("Gartenbahn-Zentrale/" FW_VERSION);
    http.collectHeaders(hk, 1);
    int code = http.GET();
    if (code <= 0) {
      char m[90]; snprintf(m, sizeof(m), "Keine Verbindung zu %s (%s)", host.c_str(), http.errorToString(code).c_str());
      ghFail(m); return -1;
    }
    if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
      String l = http.header("Location");
      if (l.startsWith("/")) l = "https://" + host + l;
      if (!follow) { if (loc) *loc = l; return code; }
      url = l;
      continue;
    }
    return code;
  }
  ghFail("Zu viele Weiterleitungen");
  return -1;
}

// ---------- Job: neueste Version erfragen ----------
static void ghDoCheck(NetworkClientSecure &cli, HTTPClient &http) {
  String loc;
  int code = ghRequest(cli, http, "https://github.com/" GB_UPDATE_REPO "/releases/latest", false, &loc);
  http.end();
  if (code < 0) return;
  if (code == 404) { ghFail("Auf GitHub gibt es noch keine Veröffentlichung"); return; }
  String pre = "https://github.com/" GB_UPDATE_REPO "/releases/tag/v";
  if (code != 302 || !loc.startsWith(pre)) { ghFail("Unerwartete Antwort von GitHub"); return; }
  String v = loc.substring(pre.length());
  if (v.length() >= sizeof(gh.latest) || !ghVerOk(v.c_str())) { ghFail("Unbekanntes Versionsformat auf GitHub"); return; }
  strlcpy(gh.latest, v.c_str(), sizeof(gh.latest));
  gh.ok = true;
}

// ---------- Job: Paket laden (Teil 1: Zentrale, Teil 2: Slave) ----------
static void ghDoPackage(NetworkClientSecure &cli, HTTPClient &http, bool phase2) {
  const char *ver = phase2 ? gh.p2ver : gh.want;
  String url = String("https://github.com/" GB_UPDATE_REPO "/releases/download/v") + ver + "/Gartenbahn-" + ver + ".gbu";
  int code = ghRequest(cli, http, url, true, nullptr);
  if (code < 0) { http.end(); return; }
  if (code != 200) { char m[80]; snprintf(m, sizeof(m), "Paket nicht gefunden (HTTP %d)", code); ghFail(m); http.end(); return; }
  int32_t clen = http.getSize();
  if (clen <= 0 || (uint32_t)clen > GH_MAX_PKG) { ghFail("Unerwartete Paketgröße"); http.end(); return; }
  NetworkClient *st = http.getStreamPtr();

  const esp_partition_t *slavePart = phase2 ? esp_ota_get_next_update_partition(NULL) : nullptr;
  if (phase2 && !slavePart) { ghFail("Kein Speicherplatz für die Slave-Firmware"); http.end(); return; }

  mbedtls_sha256_context sha; mbedtls_sha256_init(&sha); mbedtls_sha256_starts(&sha, 0);
  uint8_t *buf = (uint8_t *)malloc(4096);
  char *hdr = nullptr;
  if (!buf) { ghFail("Zu wenig Speicher"); http.end(); return; }

  // Aufbau: "GBUPKG01" | Kopflänge (4) | Kopf | Teil 1 | Teil 2 | "GBSIG001" | Signatur (64)
  uint8_t head[12]; uint32_t hlen = 0;
  uint32_t zOff = 0, zLen = 0, sOff = 0, sLen = 0, sigOff = 0;
  char hVer[12] = "", zVer[12] = "", sVer[12] = "";
  uint8_t trailer[72];
  GbMarkerScan scan;
  bool updBegun = false, firstZ = true, firstS = true;
  uint32_t pos = 0, erased = 0, lastData = millis();

  while (pos < (uint32_t)clen && !gh.err[0]) {
    size_t avail = st->available();
    if (!avail) {
      if (!st->connected()) { ghFail("Verbindung abgebrochen"); break; }
      if (millis() - lastData > GH_IDLE_MS) { ghFail("Zeitüberschreitung beim Herunterladen"); break; }
      delay(5);
      continue;
    }
    size_t want = min(avail, (size_t)4096);
    if (want > (uint32_t)clen - pos) want = clen - pos;
    // An den Grenzen zwischen den Abschnitten anhalten, damit jeder Block nur einen Abschnitt enthält
    uint32_t bounds[] = { 12, 12 + hlen, zOff + zLen, sOff + sLen, sigOff };
    for (uint32_t bd : bounds) if (bd > pos && bd - pos < want) want = bd - pos;
    int n = st->readBytes(buf, want);
    if (n <= 0) continue;
    lastData = millis();

    if (pos < 12) {                                              // Kennung und Kopflänge
      memcpy(head + pos, buf, n);
      if (pos + n == 12) {
        if (memcmp(head, "GBUPKG01", 8)) { ghFail("Das ist kein Gartenbahn-Update-Paket"); break; }
        hlen = head[8] | head[9] << 8 | head[10] << 16 | (uint32_t)head[11] << 24;
        if (hlen < 20 || hlen > GH_MAX_HDR) { ghFail("Paketkopf ungültig"); break; }
        hdr = (char *)malloc(hlen + 1);
        if (!hdr) { ghFail("Zu wenig Speicher"); break; }
      }
    } else if (pos < 12 + hlen) {                                // Kopf (JSON)
      memcpy(hdr + (pos - 12), buf, n);
      if (pos + n == 12 + hlen) {
        hdr[hlen] = 0;
        const char *b = hdr, *e = hdr + hlen;
        uint32_t fmt = 0;
        if (!ghJsonNum(b, e, "format", fmt) || fmt != 1) { ghFail("Paketformat wird nicht unterstützt"); break; }
        // Kopfversion steht vor "parts", die Teile danach
        const char *parts = strstr(hdr, "\"parts\"");
        if (!parts || !ghJsonStr(b, parts, "version", hVer, sizeof(hVer))) { ghFail("Paketkopf ungültig"); break; }
        uint32_t off = 12 + hlen;
        const char *p = parts;
        for (int i = 0; i < 2; i++) {
          const char *ob = strchr(p, '{'); const char *oe = ob ? strchr(ob, '}') : nullptr;
          if (!ob || !oe) { ghFail("Paketkopf ungültig"); break; }
          char role[12], pv[12]; uint32_t sz = 0;
          if (!ghJsonStr(ob, oe, "role", role, sizeof(role)) || !ghJsonStr(ob, oe, "version", pv, sizeof(pv)) ||
              !ghJsonNum(ob, oe, "size", sz) || sz < 1024 || sz > 0x1E0000) { ghFail("Paketkopf ungültig"); break; }
          if (!strcmp(role, "zentrale") && !zLen)   { zOff = off; zLen = sz; strlcpy(zVer, pv, sizeof(zVer)); }
          else if (!strcmp(role, "slave") && !sLen) { sOff = off; sLen = sz; strlcpy(sVer, pv, sizeof(sVer)); }
          else { ghFail("Paketkopf ungültig"); break; }
          off += sz;
          p = oe + 1;
        }
        if (gh.err[0]) break;
        sigOff = off;
        if (strchr(p, '{')) { ghFail("Paket enthält unbekannte Teile"); break; }
        if (sigOff + 72 != (uint32_t)clen) { ghFail("Paketlänge passt nicht – ist das Paket signiert?"); break; }
        if (strcmp(hVer, ver) || strcmp(zVer, ver) || strcmp(sVer, ver)) { ghFail("Versionsangaben im Paket passen nicht"); break; }
        if (!phase2) {
          scan.begin(GB_PAT_ZENTRALE);
          if (!Update.begin(zLen)) { ghFail("Update konnte nicht gestartet werden"); break; }
          updBegun = true;
        } else {
          scan.begin(GB_PAT_SLAVE);
          if (sLen > slavePart->size) { ghFail("Slave-Firmware zu groß"); break; }
        }
      }
    } else if (pos < sigOff) {                                   // Firmware-Teile
      bool isZ = pos >= zOff && pos < zOff + zLen;
      bool isS = pos >= sOff && pos < sOff + sLen;
      if (isZ && firstZ) { firstZ = false; if (buf[0] != 0xE9) { ghFail("Keine gültige Zentrale-Firmware"); break; } }
      if (isS && firstS) { firstS = false; if (buf[0] != 0xE9) { ghFail("Keine gültige Slave-Firmware"); break; } }
      if (isZ && !phase2) {
        scan.feed(buf, n);
        if (Update.write(buf, n) != (size_t)n) { ghFail(Update.errorString()); break; }
      }
      if (isS && phase2) {
        scan.feed(buf, n);
        uint32_t rel = pos - sOff;
        while (erased < rel + n) {
          if (esp_partition_erase_range(slavePart, erased, 4096) != ESP_OK) { ghFail("Speicher konnte nicht gelöscht werden"); break; }
          erased += 4096;
        }
        if (gh.err[0]) break;
        if (esp_partition_write(slavePart, rel, buf, n) != ESP_OK) { ghFail("Schreibfehler"); break; }
      }
    } else {                                                     // Signaturblock
      memcpy(trailer + (pos - sigOff), buf, n);
    }
    if (!sigOff || pos < sigOff) mbedtls_sha256_update(&sha, buf, n);   // alles vor dem Signaturblock, auch der Kopf
    pos += n;
    gh.prog = (uint8_t)((uint64_t)pos * 95 / clen);
  }
  http.end();
  free(buf);
  free(hdr);

  uint8_t hash[32];
  mbedtls_sha256_finish(&sha, hash);
  mbedtls_sha256_free(&sha);

  if (!gh.err[0] && pos != (uint32_t)clen) ghFail("Paket unvollständig");
  if (!gh.err[0]) {
    gh.st = GH_VERIFY;
    if (memcmp(trailer, "GBSIG001", 8))          ghFail("Paket ist nicht signiert – wird nicht installiert");
    else if (!ghVerifySig(hash, trailer + 8))     ghFail("Signatur ungültig – Paket wird NICHT installiert");
    else if (!scan.found || strcmp(scan.ver, ver)) ghFail(phase2 ? "Slave-Firmware im Paket passt nicht" : "Zentrale-Firmware im Paket passt nicht");
  }
  if (gh.err[0]) { if (updBegun) Update.abort(); return; }

  if (!phase2) {
    if (!Update.end(true)) { ghFail(Update.errorString()); return; }
  } else {
    gh.slaveLen = sLen;
  }
  gh.prog = 100;
  gh.ok = true;
}

static void ghTask(void *) {
  NetworkClientSecure *cli = new NetworkClientSecure();
  HTTPClient *http = new HTTPClient();
  if (cli && http) {
    cli->setCACert(GB_GITHUB_ROOT_CAS);
    cli->setHandshakeTimeout(20);
    if (gh.job == GHJ_CHECK) ghDoCheck(*cli, *http);
    else                     ghDoPackage(*cli, *http, gh.job == GHJ_PHASE2);
  } else {
    ghFail("Zu wenig Speicher");
  }
  delete http;
  delete cli;
  gh.finished = true;
  gh.running = false;
  vTaskDelete(NULL);
}

static bool ghStart(GhJob job, GhSt st) {
  if (gh.running) return false;
  gh.job = job; gh.err[0] = 0; gh.ok = false; gh.finished = false; gh.prog = 0; gh.st = st;
  gh.running = true;
  if (xTaskCreatePinnedToCore(ghTask, "ghupd", 16384, NULL, 1, NULL, 1) != pdPASS) {
    gh.running = false; strlcpy(gh.err, "Hintergrund-Aufgabe konnte nicht starten", sizeof(gh.err)); gh.st = GH_ERROR;
    return false;
  }
  return true;
}

// Gemeinsame Vorbedingungen für Prüfen und Installieren
static const char *ghBlocked() {
  if (!ghEnabled())                 return "In dieser Firmware ist kein Update-Server eingetragen";
  if (homeState != HOME_OK)         return "Nur mit Verbindung zum Heimnetz möglich (Einstellungen → Heimnetz)";
  if (gh.running)                   return "Es läuft schon ein Vorgang";
  if (upActive)                     return "Gerade läuft ein Upload";
  for (int k = 0; k < NUM_DEVICES; k++) {
    Device &d = devAt(k);
    if (d.upd == UPD_QUEUED || d.upd == UPD_RUNNING) return "Gerade werden Geräte aktualisiert";
  }
  if (ESP.getMaxAllocHeap() < 40000 || ESP.getFreeHeap() < 70000) return "Zu wenig freier Speicher – bitte Zentrale neu starten";
  return nullptr;
}

void handleGhCheck() {
  const char *b = ghBlocked();
  if (b) { sendErr(409, b); return; }
  ghStart(GHJ_CHECK, GH_CHECKING);
  sendOk();
}

void handleGhInstall() {
  const char *b = ghBlocked();
  if (b) { sendErr(409, b); return; }
  String v = server.arg("ver");
  if (gh.st != GH_AVAILABLE || v != gh.latest) { sendErr(409, "Bitte zuerst nach Updates suchen"); return; }
  if (gbVerCmp(gh.latest, FW_VERSION) <= 0) { sendErr(409, "Diese Version ist nicht neuer"); return; }
  strlcpy(gh.want, gh.latest, sizeof(gh.want));
  emergencyStop("Update von GitHub"); sendCommands(true);
  invalidateSlaveFw();                     // freier Speicherbereich wird gleich überschrieben
  ghMarkValid();
  logEvent("Update von GitHub: lade %s", gh.want);
  ghStart(GHJ_INSTALL, GH_DOWNLOAD);
  sendOk();
}

void addGhJson(String &o) {
  o += F(",\"fwpend\":"); o += fwPendingVerify ? "true" : "false";
  o += F(",\"gh\":{\"en\":"); o += ghEnabled() ? "true" : "false";
  o += F(",\"repo\":"); addJsonStr(o, GB_UPDATE_REPO);
  o += F(",\"key\":\"" GB_UPDATE_KEY_ID "\"");
#ifdef GB_UPDATE_KEY_TEST
  o += F(",\"testkey\":true");
#endif
  o += F(",\"st\":\""); o += ghStStr(); o += '"';
  o += F(",\"latest\":"); addJsonStr(o, gh.latest);
  o += F(",\"prog\":"); o += gh.prog;
  o += F(",\"err\":"); addJsonStr(o, gh.err);
  o += '}';
}

// Aus loop(): Ergebnisse auswerten (Protokoll, Einstellungen, Neustart nur hier)
void ghLoop() {
  uint32_t now = millis();
  if (fwPendingVerify && now > 20000) ghMarkValid();     // 20 s ohne Absturz: neue Firmware bestätigen

  if (gh.finished) {
    gh.finished = false;
    switch (gh.job) {
      case GHJ_CHECK:
        if (!gh.ok) { gh.st = GH_ERROR; logEvent("Update von GitHub: %s", gh.err); break; }
        gh.st = gbVerCmp(gh.latest, FW_VERSION) > 0 ? GH_AVAILABLE : GH_CURRENT;
        logEvent(gh.st == GH_AVAILABLE ? "Update von GitHub: Version %s verfügbar" : "Update von GitHub: %s ist aktuell", gh.st == GH_AVAILABLE ? gh.latest : FW_VERSION);
        break;
      case GHJ_INSTALL:
        if (!gh.ok) { gh.st = GH_ERROR; logEvent("Update von GitHub abgebrochen: %s", gh.err); break; }
        prefs.putString("ghp2", gh.want);
        gh.st = GH_DONE;
        logEvent("Update von GitHub: Signatur gültig, Zentrale %s installiert – Neustart", gh.want);
        restartAt = now + 1500;
        break;
      case GHJ_PHASE2:
        if (!gh.ok) {
          logEvent("Update von GitHub: Slave-Firmware nicht geladen (%s)", gh.err);
          if (++gh.p2tries >= GH_P2_TRIES) {
            prefs.remove("ghp2"); gh.p2ver[0] = 0; gh.st = GH_ERROR;
            logEvent("Bitte das Update-Paket von Hand hochladen, um die Loks zu aktualisieren");
          } else {
            gh.st = GH_PHASE2; gh.p2next = now + 60000;
          }
          break;
        }
        slaveFwLen = gh.slaveLen;
        strlcpy(slaveFwVer, gh.p2ver, sizeof(slaveFwVer));
        prefs.putUInt("lfwlen", slaveFwLen);
        prefs.putString("lfwver", slaveFwVer);
        prefs.remove("ghp2");
        gh.p2ver[0] = 0;
        gh.st = GH_DONE;
        logEvent("Update von GitHub: Signatur gültig, Slave-Firmware %s gespeichert", slaveFwVer);
        {
          int count = 0;
          for (int k = 0; k < NUM_DEVICES; k++) {
            Device &d = devAt(k);
            if (!d.known || !d.online || strcmp(d.fw, slaveFwVer) == 0) continue;
            if (d.upd == UPD_QUEUED || d.upd == UPD_RUNNING) continue;
            d.upd = UPD_QUEUED; count++;
          }
          if (count) { emergencyStop("Firmware-Update"); logEvent("Update von GitHub: %d Gerät(e) werden aktualisiert", count); }
        }
        break;
      default: break;
    }
  }

  // Teil 2 starten, sobald die neue Firmware bestätigt ist und das Heimnetz steht
  if (gh.p2ver[0] && !gh.running && (int32_t)(now - gh.p2next) >= 0 && !fwPendingVerify) {
    if (homeState == HOME_OK && !upActive) {
      invalidateSlaveFw();
      ghStart(GHJ_PHASE2, GH_PHASE2);
    } else {
      gh.p2next = now + 5000;
    }
  }
}

bool ghInstalling() { return gh.running && gh.job == GHJ_INSTALL; }
