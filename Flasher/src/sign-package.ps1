# Gartenbahn – Update-Paket (.gbu) signieren oder prüfen.
#
#   powershell -ExecutionPolicy Bypass -File sign-package.ps1 -Package ..\..\Update\Gartenbahn-1.2.0.gbu
#   powershell -ExecutionPolicy Bypass -File sign-package.ps1 -Package <Datei> -VerifyOnly
#
# Fragt nach dem Passwort des Signierschlüssels, hängt die Signatur an das Paket an und prüft
# sie danach mit dem öffentlichen Schlüssel aus Zentrale\update_key.h. Nur signierte Pakete
# installiert die Zentrale über „Update von GitHub“.
param(
  [Parameter(Mandatory = $true)][string]$Package,
  [string]$KeyFile = '',
  [string]$HeaderFile = '',
  [Security.SecureString]$Password = $null,   # nur für automatische Tests; sonst wird gefragt
  [switch]$VerifyOnly
)
. (Join-Path $PSScriptRoot 'gb-signing.ps1')

if (-not $KeyFile)    { $KeyFile = Get-GbDefaultKeyPath }
if (-not $HeaderFile) { $HeaderFile = Join-Path $PSScriptRoot '..\..\Zentrale\update_key.h' }
$Package = (Resolve-Path $Package).Path
$pub = Read-GbPublicKeyHeader ([IO.Path]::GetFullPath($HeaderFile))
$id = Get-GbKeyId $pub

$b = [IO.File]::ReadAllBytes($Package)
$info = Get-GbPackageInfo $b
$data = New-Object byte[] $info.Length
[Array]::Copy($b, $data, $info.Length)

if ($VerifyOnly) {
  if (-not $info.Signed) { Write-Host "NICHT signiert: $Package"; exit 1 }
  $sig = [byte[]]$b[($info.Length + 8)..($b.Length - 1)]
  if (Test-GbSignature $data $sig $pub) { Write-Host "Signatur gültig (Schlüssel $id), Version $($info.Header.version): $Package"; exit 0 }
  Write-Host "Signatur UNGÜLTIG für Schlüssel ${id}: $Package"; exit 1
}

if ($info.Signed) { throw 'Das Paket ist schon signiert.' }
if (-not (Test-Path $KeyFile)) { throw "Schlüsseldatei nicht gefunden: $KeyFile" }

if ($Password) { $pw = ConvertFrom-GbSecure $Password }
else { $pw = ConvertFrom-GbSecure (Read-Host -AsSecureString "Passwort für den Signierschlüssel $id") }
$blob = Unprotect-GbKey ([IO.File]::ReadAllBytes($KeyFile)) $pw
$pw = $null
if (-not (Test-GbBytesEqual (Get-GbPublicKey $blob) $pub)) {
  [Array]::Clear($blob, 0, $blob.Length)
  throw "Die Schlüsseldatei passt nicht zu $HeaderFile (anderer Schlüssel)."
}

$e = Get-GbEcdsa $blob
$sha = [Security.Cryptography.SHA256]::Create(); $hash = $sha.ComputeHash($data); $sha.Dispose()
$sig = $e.SignHash($hash); $e.Dispose()
[Array]::Clear($blob, 0, $blob.Length)
if ($sig.Length -ne 64) { throw 'Unerwartete Signaturlänge.' }
if (-not (Test-GbSignature $data $sig $pub)) { throw 'Die neue Signatur ist ungültig – Paket nicht verändert.' }

$out = New-Object byte[] ($data.Length + 72)
[Array]::Copy($data, 0, $out, 0, $data.Length)
[Array]::Copy($script:GbSigMagic, 0, $out, $data.Length, 8)
[Array]::Copy($sig, 0, $out, $data.Length + 8, 64)
$tmp = "$Package.tmp"
[IO.File]::WriteAllBytes($tmp, $out)
Move-Item -Force $tmp $Package
Write-Host "Signiert mit Schlüssel ${id}: $Package ($($out.Length) Byte, Version $($info.Header.version))"
