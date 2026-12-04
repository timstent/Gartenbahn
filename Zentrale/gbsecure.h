#pragma once
// =====================================================================
//  Gartenbahn – Sicherheitsfunktionen
//  WICHTIG: Diese Datei muss in "Zentrale" und "Slave" IDENTISCH sein!
//
//  - Zufallszahlen aus dem Hardware-Zufallsgenerator des ESP32
//  - Signatur aller Funkpakete (HMAC-SHA256, 8 Byte) mit dem Funk-Schlüssel
//  - Schlüsselaustausch beim Koppeln (X25519): der Funk-Schlüssel wird nie
//    im Klartext übertragen
//  - Ableitung eines Schlüssels aus einem Passwort (PBKDF2-HMAC-SHA256)
//  - verschlüsselte Ablage von Geheimnissen im Flash (AES-128-CTR + HMAC)
//    mit einem Schlüssel, der aus der eindeutigen Chip-ID abgeleitet wird
// =====================================================================
#include <Arduino.h>
#include <Preferences.h>
#include <esp_random.h>
#include <mbedtls/md.h>
#include <mbedtls/aes.h>
#include <mbedtls/ecp.h>
#include <mbedtls/ecdh.h>

#define GB_KEY_LEN  16
#define GB_TAG_LEN  8

static inline void gbRandom(uint8_t *buf, size_t n) { esp_fill_random(buf, n); }
static int gbRngCb(void *, unsigned char *buf, size_t n) { esp_fill_random(buf, n); return 0; }

// ---------- Hash / HMAC ----------
static inline void gbSha256(const uint8_t *d, size_t n, uint8_t out[32]) {
  mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), d, n, out);
}

static inline void gbHmac(const uint8_t *key, size_t klen, const uint8_t *d, size_t n, uint8_t out[32]) {
  mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), key, klen, d, n, out);
}

// ---------- Paket-Signatur: die letzten 8 Byte eines Pakets sind die Signatur ----------
static inline void gbSign(const uint8_t key[GB_KEY_LEN], uint8_t *pkt, size_t len) {
  uint8_t h[32];
  gbHmac(key, GB_KEY_LEN, pkt, len - GB_TAG_LEN, h);
  memcpy(pkt + len - GB_TAG_LEN, h, GB_TAG_LEN);
}

static inline bool gbVerify(const uint8_t key[GB_KEY_LEN], const uint8_t *pkt, size_t len) {
  uint8_t h[32], diff = 0;
  gbHmac(key, GB_KEY_LEN, pkt, len - GB_TAG_LEN, h);
  for (int i = 0; i < GB_TAG_LEN; i++) diff |= h[i] ^ pkt[len - GB_TAG_LEN + i];
  return diff == 0;
}

// ---------- AES-128-CTR (ver- und entschlüsseln ist dieselbe Operation) ----------
static inline void gbAesCtr(const uint8_t key[16], const uint8_t nonce[16], uint8_t *buf, size_t n) {
  mbedtls_aes_context a;
  mbedtls_aes_init(&a);
  mbedtls_aes_setkey_enc(&a, key, 128);
  size_t off = 0;
  uint8_t nc[16], sb[16];
  memcpy(nc, nonce, 16);
  mbedtls_aes_crypt_ctr(&a, n, &off, nc, sb, buf, buf);
  mbedtls_aes_free(&a);
}

// Eindeutiger Zählerblock pro Paket (Startnummer + laufende Nummer + Typ + Ziel)
static inline void gbNonce(uint8_t out[16], uint16_t epoch, uint32_t seq, uint8_t type, const uint8_t mac[6]) {
  memset(out, 0, 16);
  memcpy(out, &epoch, 2);
  memcpy(out + 2, &seq, 4);
  out[6] = type;
  memcpy(out + 7, mac, 6);
}

// ---------- Schlüssel aus Passwort ableiten (PBKDF2-HMAC-SHA256, 4096 Runden) ----------
static inline void gbDeriveKey(const char *pass, const uint8_t salt[16], uint8_t out[GB_KEY_LEN]) {
  uint8_t s[20], u[32], t[32];
  memcpy(s, salt, 16);
  s[16] = 0; s[17] = 0; s[18] = 0; s[19] = 1;
  size_t pl = strlen(pass);
  gbHmac((const uint8_t *)pass, pl, s, 20, u);
  memcpy(t, u, 32);
  for (int i = 1; i < 4096; i++) {
    uint8_t v[32];
    gbHmac((const uint8_t *)pass, pl, u, 32, v);
    memcpy(u, v, 32);
    for (int j = 0; j < 32; j++) t[j] ^= u[j];
    if ((i & 255) == 0) yield();
  }
  memcpy(out, t, GB_KEY_LEN);
}

// Kurzer "Fingerabdruck" eines Schlüssels zum Vergleichen (verrät den Schlüssel nicht)
static inline String gbKeyId(const uint8_t key[GB_KEY_LEN]) {
  uint8_t h[32];
  gbHmac(key, GB_KEY_LEN, (const uint8_t *)"GB-KEY-ID", 9, h);
  char b[7];
  snprintf(b, sizeof(b), "%02X%02X%02X", h[0], h[1], h[2]);
  return String(b);
}

// ---------- X25519-Schlüsselaustausch ----------
static inline bool gbX25519Keygen(uint8_t priv[32], uint8_t pub[32]) {
  mbedtls_ecp_group grp; mbedtls_mpi d; mbedtls_ecp_point Q;
  mbedtls_ecp_group_init(&grp); mbedtls_mpi_init(&d); mbedtls_ecp_point_init(&Q);
  size_t olen = 0;
  bool ok = mbedtls_ecp_group_load(&grp, MBEDTLS_ECP_DP_CURVE25519) == 0 &&
            mbedtls_ecdh_gen_public(&grp, &d, &Q, gbRngCb, NULL) == 0 &&
            mbedtls_mpi_write_binary_le(&d, priv, 32) == 0 &&
            mbedtls_ecp_point_write_binary(&grp, &Q, MBEDTLS_ECP_PF_UNCOMPRESSED, &olen, pub, 32) == 0 &&
            olen == 32;
  mbedtls_ecp_point_free(&Q); mbedtls_mpi_free(&d); mbedtls_ecp_group_free(&grp);
  return ok;
}

static inline bool gbX25519Shared(const uint8_t priv[32], const uint8_t peerPub[32], uint8_t out[32]) {
  mbedtls_ecp_group grp; mbedtls_mpi d, z; mbedtls_ecp_point Q;
  mbedtls_ecp_group_init(&grp); mbedtls_mpi_init(&d); mbedtls_mpi_init(&z); mbedtls_ecp_point_init(&Q);
  bool ok = mbedtls_ecp_group_load(&grp, MBEDTLS_ECP_DP_CURVE25519) == 0 &&
            mbedtls_mpi_read_binary_le(&d, priv, 32) == 0 &&
            mbedtls_ecp_point_read_binary(&grp, &Q, peerPub, 32) == 0 &&
            mbedtls_ecdh_compute_shared(&grp, &z, &Q, &d, gbRngCb, NULL) == 0 &&
            mbedtls_mpi_write_binary_le(&z, out, 32) == 0;
  mbedtls_ecp_point_free(&Q); mbedtls_mpi_free(&z); mbedtls_mpi_free(&d); mbedtls_ecp_group_free(&grp);
  return ok;
}

// Aus dem gemeinsamen Geheimnis: 16 Byte zum Verschlüsseln + 16 Byte zum Signieren
static inline void gbPairKeys(const uint8_t shared[32], uint8_t encKey[16], uint8_t macKey[16]) {
  uint8_t h[32];
  gbHmac(shared, 32, (const uint8_t *)"GB-PAIR-v1", 10, h);
  memcpy(encKey, h, 16);
  memcpy(macKey, h + 16, 16);
}

// ---------- Geheimnisse verschlüsselt im Flash ablegen ----------
// Format im Flash: Zufalls-IV (16) | verschlüsselte Daten | Prüfsumme (8)
// Der Schlüssel dafür wird aus der eindeutigen Chip-ID abgeleitet. Ein kopierter
// Flash-Inhalt ist damit auf einem anderen Chip unbrauchbar.
static inline void gbWrapKey(uint8_t k[32]) {
  uint8_t b[24];
  uint64_t id = ESP.getEfuseMac();
  memcpy(b, "GB-WRAP-v1-", 11);
  memcpy(b + 11, &id, 8);
  memcpy(b + 19, "-key", 4);
  b[23] = 0x5A;
  gbSha256(b, sizeof(b), k);
}

static inline bool gbSecretPut(Preferences &p, const char *name, const uint8_t *data, size_t n) {
  if (n > 200) return false;
  uint8_t buf[16 + 200 + GB_TAG_LEN], wk[32], h[32];
  gbWrapKey(wk);
  gbRandom(buf, 16);
  memcpy(buf + 16, data, n);
  gbAesCtr(wk, buf, buf + 16, n);
  gbHmac(wk + 16, 16, buf, 16 + n, h);
  memcpy(buf + 16 + n, h, GB_TAG_LEN);
  bool ok = p.putBytes(name, buf, 16 + n + GB_TAG_LEN) == 16 + n + GB_TAG_LEN;
  memset(wk, 0, sizeof(wk));
  return ok;
}

// Liefert die Länge der Daten oder -1 (fehlt / beschädigt / anderer Chip)
static inline int gbSecretGet(Preferences &p, const char *name, uint8_t *out, size_t max) {
  if (!p.isKey(name)) return -1;
  size_t len = p.getBytesLength(name);
  if (len < 16 + GB_TAG_LEN || len > 16 + 200 + GB_TAG_LEN) return -1;
  uint8_t buf[16 + 200 + GB_TAG_LEN], wk[32], h[32], diff = 0;
  p.getBytes(name, buf, len);
  size_t n = len - 16 - GB_TAG_LEN;
  if (n > max) return -1;
  gbWrapKey(wk);
  gbHmac(wk + 16, 16, buf, 16 + n, h);
  for (int i = 0; i < GB_TAG_LEN; i++) diff |= h[i] ^ buf[16 + n + i];
  if (diff) { memset(wk, 0, sizeof(wk)); return -1; }
  memcpy(out, buf + 16, n);
  gbAesCtr(wk, buf, out, n);
  memset(wk, 0, sizeof(wk));
  return (int)n;
}

static inline bool gbSecretPutStr(Preferences &p, const char *name, const char *s) {
  return gbSecretPut(p, name, (const uint8_t *)s, strlen(s));
}

static inline bool gbSecretGetStr(Preferences &p, const char *name, char *out, size_t cap) {
  int n = gbSecretGet(p, name, (uint8_t *)out, cap - 1);
  if (n < 0) { out[0] = 0; return false; }
  out[n] = 0;
  return true;
}
