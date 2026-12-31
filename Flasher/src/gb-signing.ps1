# Gartenbahn – gemeinsame Funktionen für die Signatur von Update-Paketen.
# Wird von new-signing-key.ps1 und sign-package.ps1 eingebunden (". .\gb-signing.ps1").
#
# Verfahren:
#   - ECDSA mit Kurve P-256 und SHA-256 (in der Zentrale per mbedTLS geprüft).
#   - Signiert wird das ganze Paket (.gbu) ohne den Signaturblock.
#   - Signaturblock am Ende des Pakets: "GBSIG001" (8 Byte) | r (32 Byte) | s (32 Byte).
#     Ältere Zentralen (bis 1.1.0) lesen nur die angegebenen Teile und überspringen ihn.
#
# Schlüsseldatei (.gbkey), nur mit Passwort nutzbar:
#   "GBKEY001" | Salt (16) | IV (16) | verschlüsselter Schlüssel (AES-256-CBC) | HMAC-SHA256 (32)
#   Schlüssel für AES und HMAC: PBKDF2-HMAC-SHA256 mit 600 000 Durchläufen aus dem Passwort.

Set-StrictMode -Version 2
$ErrorActionPreference = 'Stop'

$script:GbKeyMagic = [Text.Encoding]::ASCII.GetBytes('GBKEY001')
$script:GbSigMagic = [Text.Encoding]::ASCII.GetBytes('GBSIG001')
$script:GbKdfIter  = 600000

function Get-GbDefaultKeyPath { Join-Path $env:USERPROFILE '.gartenbahn\update-signing-key.gbkey' }

function ConvertFrom-GbSecure([Security.SecureString]$s) {
  $p = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($s)
  try { [Runtime.InteropServices.Marshal]::PtrToStringBSTR($p) } finally { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($p) }
}

function Get-GbKdf([string]$password, [byte[]]$salt) {
  $kdf = New-Object Security.Cryptography.Rfc2898DeriveBytes($password, $salt, $script:GbKdfIter, [Security.Cryptography.HashAlgorithmName]::SHA256)
  try { , $kdf.GetBytes(64) } finally { $kdf.Dispose() }   # 32 Byte AES + 32 Byte HMAC
}

function Test-GbBytesEqual([byte[]]$a, [byte[]]$b) {
  if ($a.Length -ne $b.Length) { return $false }
  $d = 0; for ($i = 0; $i -lt $a.Length; $i++) { $d = $d -bor ($a[$i] -bxor $b[$i]) }   # zeitkonstant
  return ($d -eq 0)
}

function Protect-GbKey([byte[]]$privBlob, [string]$password) {
  $salt = New-Object byte[] 16; $iv = New-Object byte[] 16
  $rng = [Security.Cryptography.RandomNumberGenerator]::Create(); $rng.GetBytes($salt); $rng.GetBytes($iv); $rng.Dispose()
  $k = Get-GbKdf $password $salt
  $aes = [Security.Cryptography.Aes]::Create(); $aes.Key = $k[0..31]; $aes.IV = $iv
  $aes.Mode = 'CBC'; $aes.Padding = 'PKCS7'
  $ct = $aes.CreateEncryptor().TransformFinalBlock($privBlob, 0, $privBlob.Length); $aes.Dispose()
  $body = $script:GbKeyMagic + $salt + $iv + $ct
  $h = New-Object Security.Cryptography.HMACSHA256(, [byte[]]$k[32..63])
  $mac = $h.ComputeHash([byte[]]$body); $h.Dispose()
  [Array]::Clear($k, 0, $k.Length)
  , [byte[]]($body + $mac)
}

function Unprotect-GbKey([byte[]]$file, [string]$password) {
  if ($file.Length -lt 8 + 16 + 16 + 16 + 32 -or -not (Test-GbBytesEqual $file[0..7] $script:GbKeyMagic)) {
    throw 'Das ist keine Gartenbahn-Schlüsseldatei.'
  }
  $salt = [byte[]]$file[8..23]; $iv = [byte[]]$file[24..39]
  $ct = [byte[]]$file[40..($file.Length - 33)]; $mac = [byte[]]$file[($file.Length - 32)..($file.Length - 1)]
  $k = Get-GbKdf $password $salt
  $h = New-Object Security.Cryptography.HMACSHA256(, [byte[]]$k[32..63])
  $calc = $h.ComputeHash([byte[]]$file[0..($file.Length - 33)]); $h.Dispose()
  if (-not (Test-GbBytesEqual $calc $mac)) { [Array]::Clear($k, 0, $k.Length); throw 'Falsches Passwort oder beschädigte Schlüsseldatei.' }
  $aes = [Security.Cryptography.Aes]::Create(); $aes.Key = $k[0..31]; $aes.IV = $iv
  $aes.Mode = 'CBC'; $aes.Padding = 'PKCS7'
  $blob = $aes.CreateDecryptor().TransformFinalBlock($ct, 0, $ct.Length); $aes.Dispose()
  [Array]::Clear($k, 0, $k.Length)
  , [byte[]]$blob
}

# Neuer Schlüssel: liefert den privaten Schlüssel als CNG-Blob (ECS2 | 32 | X | Y | D)
function New-GbKeyBlob {
  $p = New-Object Security.Cryptography.CngKeyCreationParameters
  $p.ExportPolicy = [Security.Cryptography.CngExportPolicies]::AllowPlaintextExport
  # Ohne Namen (NullString) bleibt der Schlüssel nur im Speicher. Ein $null würde PowerShell
  # in einen leeren Namen verwandeln und den Schlüssel dauerhaft in Windows ablegen.
  $key = [Security.Cryptography.CngKey]::Create([Security.Cryptography.CngAlgorithm]::ECDsaP256, [NullString]::Value, $p)
  if (-not $key.IsEphemeral) { $key.Delete(); throw 'Schlüssel wurde unerwartet dauerhaft gespeichert – abgebrochen.' }
  try { , $key.Export([Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob) } finally { $key.Dispose() }
}

function Get-GbEcdsa([byte[]]$privBlob) {
  $key = [Security.Cryptography.CngKey]::Import($privBlob, [Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)   # Import ist immer nur im Speicher
  New-Object Security.Cryptography.ECDsaCng($key)
}

# Öffentlicher Schlüssel als 65 Byte: 0x04 | X | Y
function Get-GbPublicKey([byte[]]$privBlob) {
  if ($privBlob.Length -ne 8 + 96 -or [BitConverter]::ToUInt32($privBlob, 0) -ne 0x32534345) { throw 'Unerwartetes Schlüsselformat.' }
  , [byte[]](@([byte]4) + $privBlob[8..71])
}

function Get-GbKeyId([byte[]]$pub65) {
  $sha = [Security.Cryptography.SHA256]::Create(); $h = $sha.ComputeHash($pub65); $sha.Dispose()
  (($h[0..3] | ForEach-Object { $_.ToString('X2') }) -join '')
}

function Test-GbSignature([byte[]]$data, [byte[]]$sig64, [byte[]]$pub65) {
  $blob = [BitConverter]::GetBytes([uint32]0x31534345) + [BitConverter]::GetBytes([uint32]32) + $pub65[1..64]
  $key = [Security.Cryptography.CngKey]::Import([byte[]]$blob, [Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob)
  $e = New-Object Security.Cryptography.ECDsaCng($key)
  $sha = [Security.Cryptography.SHA256]::Create(); $h = $sha.ComputeHash($data); $sha.Dispose()
  try { $e.VerifyHash($h, $sig64) } finally { $e.Dispose(); $key.Dispose() }
}

# Öffentlichen Schlüssel aus Zentrale\update_key.h lesen
function Read-GbPublicKeyHeader([string]$path) {
  if (-not (Test-Path $path)) { throw "Nicht gefunden: $path" }
  $t = [IO.File]::ReadAllText($path)
  if ($t -notmatch 'GB_UPDATE_PUBKEY\[65\]\s*=\s*\{([^}]*)\}') { throw "Kein öffentlicher Schlüssel in $path (zuerst new-signing-key.ps1 ausführen)." }
  $b = [regex]::Matches($Matches[1], '0x([0-9A-Fa-f]{2})') | ForEach-Object { [Convert]::ToByte($_.Groups[1].Value, 16) }
  if (@($b).Count -ne 65 -or $b[0] -ne 4) { throw "Öffentlicher Schlüssel in $path ist ungültig." }
  , [byte[]]$b
}

function Write-GbPublicKeyHeader([string]$path, [byte[]]$pub65) {
  $id = Get-GbKeyId $pub65
  $rows = for ($i = 0; $i -lt 65; $i += 13) { '  ' + (($pub65[$i..([Math]::Min($i + 12, 64))] | ForEach-Object { '0x' + $_.ToString('X2') }) -join ', ') }
  $t = @"
#pragma once
// Öffentlicher Schlüssel für Updates von GitHub (ECDSA P-256, Schlüssel-ID $id).
// Die Zentrale installiert ein Paket aus dem Internet nur, wenn es mit dem passenden
// privaten Schlüssel signiert ist. Der private Schlüssel liegt NUR beim Herausgeber
// (Datei .gbkey, mit Passwort geschützt) und gehört nie in das Repository.
// Erzeugt mit Flasher\src\new-signing-key.ps1. Wer eine eigene Variante veröffentlicht,
// erzeugt einen eigenen Schlüssel und trägt in config.h sein eigenes Repository ein.
#define GB_UPDATE_KEY_ID "$id"
static const uint8_t GB_UPDATE_PUBKEY[65] = {
$($rows -join ",`n")
};
"@
  [IO.File]::WriteAllText($path, $t.Replace("`r`n", "`n"), (New-Object Text.UTF8Encoding $false))
  $id
}

# Prüft den Aufbau eines Pakets und liefert die Länge des signierten Teils
function Get-GbPackageInfo([byte[]]$b) {
  if ($b.Length -lt 12 -or [Text.Encoding]::ASCII.GetString($b, 0, 8) -ne 'GBUPKG01') { throw 'Das ist kein Gartenbahn-Update-Paket (.gbu).' }
  $jl = [BitConverter]::ToUInt32($b, 8)
  $h = [Text.Encoding]::UTF8.GetString($b, 12, $jl) | ConvertFrom-Json
  $len = 12 + $jl; foreach ($p in $h.parts) { $len += [int]$p.size }
  $signed = $false
  if ($b.Length -eq $len + 72) {
    if (-not (Test-GbBytesEqual $b[$len..($len + 7)] $script:GbSigMagic)) { throw 'Unbekannte Daten am Ende des Pakets.' }
    $signed = $true
  } elseif ($b.Length -ne $len) { throw 'Paketlänge passt nicht zum Inhalt.' }
  [pscustomobject]@{ Header = $h; Length = $len; Signed = $signed }
}
