<#
.SYNOPSIS
    Compiles a LaskaKit ESPink-4.2 firmware target using pinned Arduino CLI configuration.
#>
[CmdletBinding()]
param(
    [ValidateSet('Dashboard', 'Hello', 'Hardware', 'BatteryCalibration')]
    [string]$Target = 'Dashboard',
    [switch]$Clean,
    [switch]$OfflinePreview
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

if ($PSVersionTable.PSVersion.Major -lt 7) {
    Write-Error "PowerShell 7 or newer is required. Run with 'pwsh'."
    exit 1
}

. (Join-Path $PSScriptRoot 'common.ps1')

$cli = Get-ArduinoCli
$sketchDir = Get-SketchPath -Target $Target
if (-not (Test-Path -LiteralPath $sketchDir)) {
    throw "Sketch directory not found: $sketchDir"
}

$configPath = Get-ConfigPath
if ($Target -eq 'Dashboard' -and -not $OfflinePreview) {
    if (-not (Test-Path -LiteralPath $configPath)) {
        throw "firmware/ESPink42/config.h is missing. Run scripts/configure-firmware.ps1 or pass -OfflinePreview for dummy-config compilation."
    }
    $cfgCheck = Test-FirmwareConfig -Path $configPath
    if (-not $cfgCheck.IsValid) {
        throw "config.h validation failed:`n - $($cfgCheck.Errors -join "`n - ")"
    }
}

$buildOut = Get-BuildOutputPath -Target $Target -OfflinePreview:$OfflinePreview
if ($Clean -and (Test-Path -LiteralPath $buildOut)) {
    Remove-Item -LiteralPath $buildOut -Recurse -Force
}
New-Item -ItemType Directory -Path $buildOut -Force | Out-Null

$fwVersion = Get-FirmwareVersion
$espinkDirSlash = ((Join-Path $Script:RepoRoot 'firmware/ESPink42') -replace '\\', '/')
$defines = "-I$espinkDirSlash -DFW_VERSION_RAW=$fwVersion"
if ($OfflinePreview) {
    $defines += ' -DESPINK_OFFLINE_PREVIEW=1'
}

$argsList = @(
    'compile',
    '--fqbn', $Script:Fqbn,
    '--build-path', $buildOut,
    '--build-property', "build.defines=$defines",
    '--warnings', 'default'
)
if ($Clean) {
    $argsList += '--clean'
}
$argsList += $sketchDir

Write-Host "Building target '$Target' (version $fwVersion, offlinePreview=$OfflinePreview)..." -ForegroundColor Cyan
Write-Host "FQBN: $Script:Fqbn" -ForegroundColor DarkGray
Invoke-Checked $cli $argsList

$binFiles = @(Get-ChildItem -LiteralPath $buildOut -Filter '*.ino.bin' -ErrorAction SilentlyContinue)
$elfFiles = @(Get-ChildItem -LiteralPath $buildOut -Filter '*.ino.elf' -ErrorAction SilentlyContinue)

$meta = [ordered]@{
    target          = $Target
    version         = $fwVersion
    fqbn            = $Script:Fqbn
    offline_preview = [bool]$OfflinePreview
    built_at_utc    = (Get-Date).ToUniversalTime().ToString('o')
    build_path      = $buildOut
    binary          = if ($binFiles.Count -gt 0) { $binFiles[0].Name } else { '' }
    binary_bytes    = if ($binFiles.Count -gt 0) { $binFiles[0].Length } else { 0 }
    elf             = if ($elfFiles.Count -gt 0) { $elfFiles[0].Name } else { '' }
}
$metaPath = Join-Path $buildOut 'build-metadata.json'
$meta | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $metaPath -Encoding UTF8

Write-Host "Build succeeded: $buildOut (binary=$($meta.binary), size=$($meta.binary_bytes) bytes)" -ForegroundColor Green
exit 0
