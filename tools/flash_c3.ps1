<#
.SYNOPSIS
    Build, upload and start the PixelDesk firmware on the ESP32-C3 SuperMini (COM4).

.DESCRIPTION
    Uses only the project-local environment (.venv + .platformio), nothing global.
    After flashing, the ESP32-C3 SuperMini does not reliably restart the application
    from esptool's RTS pulse on this board, so this script starts it through the
    built-in USB-JTAG with OpenOCD ("reset run"). Without that step the board stays
    in the flasher/download state: no serial output and no Wi-Fi access point.

.PARAMETER Port
    Serial port of the board, default COM4.

.PARAMETER SkipBuild
    Upload the existing firmware.bin without rebuilding.

.EXAMPLE
    .\tools\flash_c3.ps1
#>
param(
    [string]$Port = 'COM4',
    [switch]$SkipBuild
)

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
# All build/tool paths must stay ASCII on Windows; D:\PixelDesk-C3 is the junction.
if (Test-Path 'D:/PixelDesk-C3') { $root = 'D:/PixelDesk-C3' }

$env:PLATFORMIO_CORE_DIR = "$root/.platformio"
$pio = "$root/.venv/Scripts/platformio.exe"
$openocd = "$root/.platformio/packages/tool-openocd-esp32/bin/openocd.exe"

if (-not (Test-Path $pio)) { throw "Project-local PlatformIO not found: $pio" }
if (-not (Test-Path $openocd)) { throw "OpenOCD not found: $openocd" }

if (-not $SkipBuild) {
    Write-Host '[1/3] Building esp32c3 ...'
    & $pio run -e esp32c3
    if ($LASTEXITCODE -ne 0) { throw "Build failed (exit $LASTEXITCODE)" }
} else {
    Write-Host '[1/3] Skipping build (existing firmware.bin)'
}

Write-Host "[2/3] Uploading to $Port ..."
& $pio run -e esp32c3 -t upload --upload-port $Port
if ($LASTEXITCODE -ne 0) { throw "Upload failed (exit $LASTEXITCODE)" }

Write-Host '[3/3] Starting application via USB-JTAG reset ...'
& $openocd -f board/esp32c3-builtin.cfg -c 'init; reset run; shutdown'
if ($LASTEXITCODE -ne 0) { throw "OpenOCD reset failed (exit $LASTEXITCODE)" }

Write-Host ''
Write-Host 'Done. The application is running.'
Write-Host 'Wi-Fi AP: PixelDesk-XXXXXX (WPA2 password 12345678), web UI: http://192.168.4.1'
Write-Host 'Serial log: .venv\Scripts\python.exe diagnostics\serial_capture.py 20'
