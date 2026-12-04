# Baut Gartenbahn-Flasher.html aus der Vorlage, esptool-js und den kompilierten Firmware-Teilen,
# dazu das Update-Paket Update\Gartenbahn-<Version>.gbu für „Alles aktualisieren“ in der Zentrale.
#
# Aufruf:
#   powershell -File build-flasher.ps1 -BuildDir <Ordner mit Zentrale\ und Slave\> [-Version 0.3.0-beta]
#
# BuildDir enthält die Ausgabe von
#   arduino-cli compile --fqbn esp32:esp32:d1_mini32:PartitionScheme=min_spiffs --output-dir <BuildDir>\Zentrale Zentrale
#   arduino-cli compile --fqbn esp32:esp32:d1_mini32:PartitionScheme=min_spiffs --output-dir <BuildDir>\Slave Slave
param(
  [Parameter(Mandatory = $true)][string]$BuildDir,
  [string]$Version,
  [string]$BootApp0 = "$env:LOCALAPPDATA\Arduino15\packages\esp32\hardware\esp32\3.0.7\tools\partitions\boot_app0.bin",
  [string]$Out
)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = Split-Path -Parent $here                      # ...\Flasher
if (-not $Out) { $Out = Join-Path $root 'Gartenbahn-Flasher.html' }
if (-not $Version) {
  $vh = Get-Content -Raw (Join-Path (Split-Path -Parent $root) 'Zentrale\version.h')
  if ($vh -match 'FW_VERSION\s+"([^"]+)"') { $Version = $Matches[1] } else { throw 'FW_VERSION nicht gefunden' }
}

function Get-Part([string]$path, [int]$addr, [string]$name) {
  if (-not (Test-Path $path)) { throw "Fehlt: $path" }
  $bytes = [IO.File]::ReadAllBytes($path)
  [ordered]@{ addr = $addr; name = $name; size = $bytes.Length; b64 = [Convert]::ToBase64String($bytes) }
}
function Get-Role([string]$dir, [string]$sketch) {
  $d = Join-Path $BuildDir $dir
  @(
    (Get-Part (Join-Path $d "$sketch.ino.bootloader.bin") 0x1000  'Bootloader'),
    (Get-Part (Join-Path $d "$sketch.ino.partitions.bin") 0x8000  'Partitionstabelle'),
    (Get-Part $BootApp0                                   0xE000  'Startauswahl'),
    (Get-Part (Join-Path $d "$sketch.ino.bin")            0x10000 'Firmware')
  )
}

$fw = [ordered]@{
  version  = $Version
  built    = (Get-Date -Format 'yyyy-MM-dd HH:mm')
  zentrale = @{ parts = (Get-Role 'Zentrale' 'Zentrale') }
  slave    = @{ parts = (Get-Role 'Slave' 'Slave') }
}
$fwJson = $fw | ConvertTo-Json -Depth 6 -Compress

$esptool = [IO.File]::ReadAllText((Join-Path $root 'vendor\esptool-js-0.7.1.bundle.js'))
$exp = $esptool.LastIndexOf('export{')
if ($exp -lt 0) { throw 'export{ in esptool-js nicht gefunden' }
$tail = $esptool.Substring($exp)
$mLoader = [regex]::Match($tail, '(\w+) as ESPLoader\b'); $mTrans = [regex]::Match($tail, '(\w+) as Transport\b')
if (-not $mLoader.Success -or -not $mTrans.Success) { throw 'ESPLoader/Transport-Export nicht gefunden' }
$esptool = $esptool.Substring(0, $exp) + "globalThis.EspTool={ESPLoader:$($mLoader.Groups[1].Value),Transport:$($mTrans.Groups[1].Value)};"
if ($esptool -match '(?i)</script') { throw 'esptool-js enthält </script' }

$tpl = [IO.File]::ReadAllText((Join-Path $here 'flasher-template.html'))
$html = $tpl.Replace('/*@@ESPTOOL@@*/', $esptool).Replace('/*@@FIRMWARE@@*/', $fwJson)
[IO.File]::WriteAllText($Out, $html, (New-Object Text.UTF8Encoding $false))

# ---- Update-Paket (.gbu) für „Alles aktualisieren“ in der Weboberfläche ----
# "GBUPKG01" | Kopflänge uint32 LE | Kopf (JSON, UTF-8) | Zentrale.ino.bin | Slave.ino.bin
if (-not ('GbCrc' -as [type])) {
  Add-Type -TypeDefinition @'
public static class GbCrc {
  public static uint Crc32(byte[] d) {
    uint[] t = new uint[256];
    for (uint n = 0; n < 256; n++) { uint c = n; for (int k = 0; k < 8; k++) c = (c & 1) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1; t[n] = c; }
    uint r = 0xFFFFFFFFu;
    foreach (byte b in d) r = t[(r ^ b) & 0xFF] ^ (r >> 8);
    return r ^ 0xFFFFFFFFu;
  }
}
'@
}
$zBin = [IO.File]::ReadAllBytes((Join-Path $BuildDir 'Zentrale\Zentrale.ino.bin'))
$sBin = [IO.File]::ReadAllBytes((Join-Path $BuildDir 'Slave\Slave.ino.bin'))
$head = [ordered]@{
  format = 1; version = $Version; built = $fw.built
  parts = @(
    [ordered]@{ role = 'zentrale'; version = $Version; size = $zBin.Length; crc32 = ('{0:x8}' -f [GbCrc]::Crc32($zBin)) },
    [ordered]@{ role = 'slave';    version = $Version; size = $sBin.Length; crc32 = ('{0:x8}' -f [GbCrc]::Crc32($sBin)) }
  )
} | ConvertTo-Json -Depth 4 -Compress
$headBytes = [Text.Encoding]::UTF8.GetBytes($head)
$pkgDir = Join-Path (Split-Path -Parent $root) 'Update'
New-Item -ItemType Directory -Force $pkgDir | Out-Null
$pkgPath = Join-Path $pkgDir "Gartenbahn-$Version.gbu"
$ms = New-Object IO.MemoryStream
$ms.Write([Text.Encoding]::ASCII.GetBytes('GBUPKG01'), 0, 8)
$ms.Write([BitConverter]::GetBytes([uint32]$headBytes.Length), 0, 4)
$ms.Write($headBytes, 0, $headBytes.Length)
$ms.Write($zBin, 0, $zBin.Length)
$ms.Write($sBin, 0, $sBin.Length)
[IO.File]::WriteAllBytes($pkgPath, $ms.ToArray())
"Update-Paket: $pkgPath ($([math]::Round((Get-Item $pkgPath).Length / 1MB, 2)) MB)  $head"

$fw.zentrale.parts + $fw.slave.parts | ForEach-Object { '{0,-18} 0x{1:X5} {2,9} B' -f $_.name, $_.addr, $_.size }
"Geschrieben: $Out ($([math]::Round((Get-Item $Out).Length / 1MB, 2)) MB), Version $Version"
