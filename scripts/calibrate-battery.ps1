<#
.SYNOPSIS
    Interactive battery ADC calibration calculator and optional config.h updater.
.DESCRIPTION
    Supports 1-point gain calibration (offset=0) or 2+ point least-squares linear fit
    using resting multimeter readings vs BatteryCalibration ADC readings (taken with USB unplugged).
#>
[CmdletBinding()]
param(
    [switch]$ApplyToConfig
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

if ($PSVersionTable.PSVersion.Major -lt 7) {
    Write-Error "PowerShell 7 or newer is required. Run with 'pwsh'."
    exit 1
}

. (Join-Path $PSScriptRoot 'common.ps1')

Write-Host '=== LaskaKit ESPink-4.2 Battery ADC Calibration ===' -ForegroundColor Cyan
Write-Host 'IMPORTANT: Take resting measurements with USB-C UNPLUGGED so the charger does not alter VBAT.' -ForegroundColor Yellow
Write-Host 'Never discharge a LiPo battery below safe manufacturer limits (typically >= 3.30 V).' -ForegroundColor Yellow

$divider = 1.769388
$pairs = [System.Collections.Generic.List[object]]::new()

while ($true) {
    $dmmRaw = Read-Host "`nEnter multimeter voltage in Volts (e.g. 3.942), or press Enter when finished"
    if ([string]::IsNullOrWhiteSpace($dmmRaw)) {
        if ($pairs.Count -ge 1) { break }
        Write-Host 'Enter at least 1 measurement pair.' -ForegroundColor Yellow
        continue
    }
    $dmmV = 0.0
    if (-not [double]::TryParse($dmmRaw, [System.Globalization.NumberStyles]::Float, [System.Globalization.CultureInfo]::InvariantCulture, [ref]$dmmV) -or $dmmV -lt 2.8 -or $dmmV -gt 4.35) {
        Write-Host 'Invalid multimeter voltage (expected 2.80 - 4.35 V).' -ForegroundColor Yellow
        continue
    }

    $adcRaw = Read-Host 'Enter RAW VBAT shown on e-paper/serial (e.g. 3.890)'
    $rawV = 0.0
    if (-not [double]::TryParse($adcRaw, [System.Globalization.NumberStyles]::Float, [System.Globalization.CultureInfo]::InvariantCulture, [ref]$rawV) -or $rawV -lt 2.0 -or $rawV -gt 4.5) {
        Write-Host 'Invalid RAW VBAT reading.' -ForegroundColor Yellow
        continue
    }

    $pairs.Add([PSCustomObject]@{ DmmV = $dmmV; RawV = $rawV })
}

$gain = 1.0
$offset = 0.0

if ($pairs.Count -eq 1) {
    $gain = $pairs[0].DmmV / $pairs[0].RawV
    $offset = 0.0
} else {
    $n = [double]$pairs.Count
    $sumX = ($pairs | Measure-Object -Property RawV -Sum).Sum
    $sumY = ($pairs | Measure-Object -Property DmmV -Sum).Sum
    $meanX = $sumX / $n
    $meanY = $sumY / $n
    $num = 0.0
    $den = 0.0
    foreach ($p in $pairs) {
        $dx = $p.RawV - $meanX
        $num += $dx * ($p.DmmV - $meanY)
        $den += $dx * $dx
    }
    if ([math]::Abs($den) -lt 1e-9) {
        $gain = $meanY / $meanX
        $offset = 0.0
    } else {
        $gain = $num / $den
        $offset = $meanY - ($gain * $meanX)
    }
}

Write-Host "`n--- Calculated Calibration Parameters ---" -ForegroundColor Green
Write-Host ("Points used               : {0}" -f $pairs.Count)
Write-Host ("BATTERY_DIVIDER_RATIO     : {0:F6}f" -f $divider)
Write-Host ("BATTERY_CALIBRATION_GAIN  : {0:F6}f" -f $gain)
Write-Host ("BATTERY_CALIBRATION_OFFSET: {0:F6}f" -f $offset)

foreach ($p in $pairs) {
    $pred = $p.RawV * $gain + $offset
    $errMv = ($pred - $p.DmmV) * 1000.0
    Write-Host ("  Check DMM={0:F3}V vs Calibrated={1:F3}V (err={2:+0.0;-0.0;0.0} mV)" -f $p.DmmV, $pred, $errMv)
}

$cfgPath = Get-ConfigPath
if ($ApplyToConfig -or (Test-Path -LiteralPath $cfgPath)) {
    $doApply = $ApplyToConfig
    if (-not $doApply) {
        $ans = Read-Host "Update BATTERY_CALIBRATION_GAIN and BATTERY_CALIBRATION_OFFSET in config.h? (y/N)"
        $doApply = ($ans -match '^(y|yes)$')
    }
    if ($doApply) {
        if (-not (Test-Path -LiteralPath $cfgPath)) {
            throw "config.h not found at $cfgPath. Run scripts/configure-firmware.ps1 first."
        }
        $content = Get-Content -LiteralPath $cfgPath -Raw -Encoding UTF8
        $gainLit = [string]::Format([System.Globalization.CultureInfo]::InvariantCulture, '{0:F6}f', $gain)
        $offLit = [string]::Format([System.Globalization.CultureInfo]::InvariantCulture, '{0:F6}f', $offset)
        $content = $content -replace '#define\s+BATTERY_CALIBRATION_GAIN\s+.*', "#define BATTERY_CALIBRATION_GAIN $gainLit"
        $content = $content -replace '#define\s+BATTERY_CALIBRATION_OFFSET\s+.*', "#define BATTERY_CALIBRATION_OFFSET $offLit"
        $tmp = "$cfgPath.tmp.$([Guid]::NewGuid().ToString('N'))"
        [IO.File]::WriteAllText($tmp, $content, [Text.UTF8Encoding]::new($false))
        [IO.File]::Move($tmp, $cfgPath, $true)
        Write-Host "Updated $cfgPath with calibrated battery gain/offset." -ForegroundColor Green
    }
}
exit 0
