# Gartenbahn – neuen Signierschlüssel für Updates von GitHub anlegen.
#
#   powershell -ExecutionPolicy Bypass -File new-signing-key.ps1
#
# Erzeugt:
#   - die private Schlüsseldatei (Standard: %USERPROFILE%\.gartenbahn\update-signing-key.gbkey),
#     verschlüsselt mit einem Passwort, das du zweimal eingibst. Ohne Passwort ist sie wertlos.
#   - Zentrale\update_key.h mit dem öffentlichen Schlüssel (der gehört ins Repository).
#
# WICHTIG: Schlüsseldatei UND Passwort sicher aufbewahren (z. B. Kopie auf einem USB-Stick,
# Passwort im Passwort-Manager). Geht beides verloren, nehmen die Zentralen keine Updates von
# GitHub mehr an, bis sie einmal per Paket-Upload oder Flasher eine Firmware mit neuem Schlüssel
# bekommen. Gelangt beides in fremde Hände, kann jemand Updates signieren: dann sofort einen
# neuen Schlüssel erzeugen und eine neue Version veröffentlichen.
param(
  [string]$KeyFile = '',
  [string]$HeaderFile = '',
  [Security.SecureString]$Password = $null,   # nur für automatische Tests; sonst wird gefragt
  [switch]$Force
)
. (Join-Path $PSScriptRoot 'gb-signing.ps1')

if (-not $KeyFile)    { $KeyFile = Get-GbDefaultKeyPath }
if (-not $HeaderFile) { $HeaderFile = Join-Path $PSScriptRoot '..\..\Zentrale\update_key.h' }
$HeaderFile = [IO.Path]::GetFullPath($HeaderFile)

if ((Test-Path $KeyFile) -and -not $Force) {
  throw "Es gibt schon einen Schlüssel: $KeyFile`nEin neuer Schlüssel macht alle bisherigen Zentralen für GitHub-Updates blind. Nur mit -Force überschreiben."
}

if ($Password) {
  $pw = ConvertFrom-GbSecure $Password
} else {
  Write-Host 'Passwort für den Signierschlüssel (mindestens 12 Zeichen):'
  $p1 = ConvertFrom-GbSecure (Read-Host -AsSecureString 'Passwort')
  $p2 = ConvertFrom-GbSecure (Read-Host -AsSecureString 'Passwort wiederholen')
  if ($p1 -cne $p2) { throw 'Die Passwörter stimmen nicht überein.' }
  $pw = $p1; $p1 = $null; $p2 = $null
}
if ($pw.Length -lt 12) { throw 'Das Passwort muss mindestens 12 Zeichen lang sein.' }

$blob = New-GbKeyBlob
$pub = Get-GbPublicKey $blob
$enc = Protect-GbKey $blob $pw

# Probe: Datei lässt sich wieder öffnen und signiert gültig
$back = Unprotect-GbKey $enc $pw
$e = Get-GbEcdsa $back
$test = [Text.Encoding]::ASCII.GetBytes('Gartenbahn-Probe')
$sha = [Security.Cryptography.SHA256]::Create(); $sig = $e.SignHash($sha.ComputeHash($test)); $sha.Dispose(); $e.Dispose()
if (-not (Test-GbSignature $test $sig $pub)) { throw 'Probe-Signatur fehlgeschlagen.' }
[Array]::Clear($blob, 0, $blob.Length); [Array]::Clear($back, 0, $back.Length); $pw = $null

New-Item -ItemType Directory -Force (Split-Path $KeyFile) | Out-Null
[IO.File]::WriteAllBytes($KeyFile, $enc)
$id = Write-GbPublicKeyHeader $HeaderFile $pub

Write-Host ''
Write-Host "Schlüssel-ID:          $id"
Write-Host "Private Schlüsseldatei: $KeyFile"
Write-Host "Öffentlicher Schlüssel: $HeaderFile"
Write-Host ''
Write-Host 'Jetzt eine Kopie der Schlüsseldatei an einem sicheren Ort ablegen (z. B. USB-Stick)'
Write-Host 'und das Passwort im Passwort-Manager speichern. Die Datei nie ins Repository legen.'
