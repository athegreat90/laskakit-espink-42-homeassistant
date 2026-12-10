<#
.SYNOPSIS
    Safe build-before-upload deployment script for LaskaKit ESPink-4.2 firmware.
#>
[CmdletBinding()]
param(
    [string]$Port = '',
    [switch]$AutoDetect,
    [switch]$Configure,
    [ValidateSet('Dashboard', 'Hello', 'Hardware', 'BatteryCalibration')]
    [string]$Target = 'Dashboard',
    [switch]$Monitor,
    [ValidateRange(9600, 2000000)]
    [int]$BaudRate = 115200,
    [switch]$Clean,
    [string]$UploadSpeed = '',
    [switch]$DryRun,
    [switch]$EraseAll
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

if ($PSVersionTable.PSVersion.Major -lt 7) {
    Write-Error "PowerShell 7 or newer is required. Run with 'pwsh'."
    exit 1
}

. (Join-Path $PSScriptRoot 'common.ps1')

Write-Host '=== LaskaKit ESPink-4.2 Firmware Deployment ===' -ForegroundColor Cyan

# 1. Validate environment
$cli = Get-ArduinoCli

# 2. Optional interactive configuration
if ($Configure) {
    & (Join-Path $PSScriptRoot 'configure-firmware.ps1')
    if ($LASTEXITCODE -ne 0) {
        throw "configure-firmware.ps1 failed with exit code $LASTEXITCODE."
    }
}

# 3. Validate configuration for Dashboard target
$useOfflinePreviewForDryRun = $false
if ($Target -eq 'Dashboard') {
    $cfgPath = Get-ConfigPath
    if (-not (Test-Path -LiteralPath $cfgPath)) {
        if ($DryRun) {
            Write-Warning 'config.h not found; DryRun will compile in -OfflinePreview mode.'
            $useOfflinePreviewForDryRun = $true
        } else {
            throw "Missing $cfgPath. Run scripts/configure-firmware.ps1 or pass -Configure."
        }
    } else {
        $cfgRes = Test-FirmwareConfig -Path $cfgPath
        if (-not $cfgRes.IsValid) {
            throw "config.h validation failed:`n - $($cfgRes.Errors -join "`n - ")"
        }
    }
}

# 4. Identify serial port safely (no auto-flash if ambiguous)
$selectedPort = ''
if (-not $DryRun -or -not [string]::IsNullOrWhiteSpace($Port) -or $AutoDetect) {
    if ($DryRun -and [string]::IsNullOrWhiteSpace($Port) -and $AutoDetect) {
        $ports = @(Get-SerialPorts -CliPath $cli)
        if ($ports.Count -eq 0) {
            Write-Warning 'DryRun: no serial ports connected; continuing build verification only.'
        } else {
            $selectedPort = Select-SerialPort -Port $Port -AutoDetect:$AutoDetect -CliPath $cli -AvailablePorts $ports
        }
    } elseif (-not $DryRun) {
        $selectedPort = Select-SerialPort -Port $Port -AutoDetect:$AutoDetect -CliPath $cli
    } else {
        $selectedPort = Select-SerialPort -Port $Port -CliPath $cli
    }
}

# 5. Confirm target & FQBN
$eraseSetting = if ($EraseAll) { 'all' } else { 'none' }
if ($EraseAll -and -not $DryRun) {
    $confirm = Read-Host 'WARNING: -EraseAll will wipe NVS and all flash contents. Type ERASE to confirm'
    if ($confirm -ne 'ERASE') {
        throw 'Full flash erasure cancelled.'
    }
}
$deployFqbn = Get-BoardFqbn -UploadSpeedOverride $UploadSpeed -EraseFlash $eraseSetting
$sketchDir = Get-SketchPath -Target $Target
Write-Host ("Target : {0} ({1})" -f $Target, $sketchDir)
Write-Host ("FQBN   : {0}" -f $deployFqbn)
if ($selectedPort) {
    Write-Host ("Port   : {0}" -f $selectedPort)
}

# 6-7. Build firmware before upload
$buildScript = Join-Path $PSScriptRoot 'build-firmware.ps1'
$buildParams = @{ Target = $Target }
if ($Clean) { $buildParams['Clean'] = $true }
if ($useOfflinePreviewForDryRun) { $buildParams['OfflinePreview'] = $true }
& $buildScript @buildParams
if ($LASTEXITCODE -ne 0) {
    throw "Build failed for target '$Target'."
}

# 8. Verify build artifacts
$buildOut = Get-BuildOutputPath -Target $Target -OfflinePreview:$useOfflinePreviewForDryRun
$metaPath = Join-Path $buildOut 'build-metadata.json'
if (-not (Test-Path -LiteralPath $metaPath)) {
    throw "Missing build metadata at $metaPath."
}
$meta = Get-Content -LiteralPath $metaPath -Raw | ConvertFrom-Json
if ([string]::IsNullOrWhiteSpace($meta.binary) -or -not (Test-Path -LiteralPath (Join-Path $buildOut $meta.binary))) {
    throw "Compiled binary missing in $buildOut."
}
if ($meta.offline_preview -and -not $DryRun) {
    throw 'Safety block: refusing to flash an offline-preview dummy build to hardware.'
}

# 9. Dry-run exit or upload
if ($DryRun) {
    Write-Host ("DryRun complete: target={0}, version={1}, binary={2} ({3} bytes). No hardware was flashed." -f $Target, $meta.version, $meta.binary, $meta.binary_bytes) -ForegroundColor Green
    exit 0
}

Write-Host "Uploading $($meta.binary) to $selectedPort (preserving NVS)..." -ForegroundColor Cyan
try {
    Invoke-Checked $cli @(
        'upload',
        '--verbose',
        '--verify',
        '--fqbn', $deployFqbn,
        '--port', $selectedPort,
        '--input-dir', $buildOut,
        $sketchDir
    )
} catch {
    Write-Error ("Upload failed on {0}: {1}`nTroubleshooting: ensure USB-C data cable is connected, port is not busy in another monitor, and hold BOOT while tapping RESET if needed." -f $selectedPort, $_.Exception.Message)
    exit 1
}

# 10-13. Summary & optional monitor
Write-Host "`n--- Deployment Summary ---" -ForegroundColor Green
Write-Host ("Target   : {0}" -f $Target)
Write-Host ("Version  : {0}" -f $meta.version)
Write-Host ("Port     : {0}" -f $selectedPort)
Write-Host ("Binary   : {0} ({1} bytes)" -f $meta.binary, $meta.binary_bytes)
Write-Host ("NVS      : {0}" -f $(if ($EraseAll) { 'ERASED' } else { 'Preserved' }))

if ($Monitor) {
    & (Join-Path $PSScriptRoot 'monitor-firmware.ps1') -Port $selectedPort -BaudRate $BaudRate
}
exit 0
