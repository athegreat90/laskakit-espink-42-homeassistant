<#
.SYNOPSIS
    Diagnoses PowerShell, Arduino CLI, pinned dependencies, serial ports, and firmware configuration.
#>
[CmdletBinding()]
param()

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

. (Join-Path $PSScriptRoot 'common.ps1')

Write-Host '=== LaskaKit ESPink-4.2 Environment Diagnostics ===' -ForegroundColor Cyan
Write-Host ("PowerShell     : {0} ({1})" -f $PSVersionTable.PSVersion, $PSVersionTable.OS)
Write-Host ("Repo Root      : {0}" -f $Script:RepoRoot)
Write-Host ("Target Version : {0}" -f (Get-FirmwareVersion))
Write-Host ("Hardware FQBN  : {0}" -f $Script:Fqbn)

$ready = $true

# Arduino CLI
$cli = $null
try {
    $cli = Get-ArduinoCli
    $cliVer = Get-ArduinoCliVersion -CliPath $cli
    Write-Host ("Arduino CLI    : {0} ({1})" -f $cliVer, $cli) -ForegroundColor Green
} catch {
    Write-Host ("Arduino CLI    : MISSING ({0})" -f $_.Exception.Message) -ForegroundColor Red
    $ready = $false
}

# Core & Libraries
if ($cli) {
    $coreRaw = & $cli core list --format json 2>$null | ConvertFrom-Json
    $cores = if ($coreRaw -is [array]) { $coreRaw } elseif ($coreRaw -and $coreRaw.PSObject.Properties['platforms']) { @($coreRaw.platforms) } else { @() }
    $coreMatch = $cores | Where-Object { $_.id -eq $Script:Dependencies.Esp32PlatformId }
    if ($coreMatch -and $coreMatch.installed_version -eq $Script:Dependencies.Esp32CoreVersion) {
        Write-Host ("ESP32 Core     : {0}@{1} (OK)" -f $coreMatch.id, $coreMatch.installed_version) -ForegroundColor Green
    } else {
        $foundVer = if ($coreMatch) { $coreMatch.installed_version } else { 'NOT INSTALLED' }
        Write-Host ("ESP32 Core     : expected {0}@{1}, found {2}" -f $Script:Dependencies.Esp32PlatformId, $Script:Dependencies.Esp32CoreVersion, $foundVer) -ForegroundColor Yellow
        $ready = $false
    }

    $libRaw = & $cli lib list --format json 2>$null | ConvertFrom-Json
    $libs = if ($libRaw -is [array]) { $libRaw } elseif ($libRaw -and $libRaw.PSObject.Properties['installed_libraries']) { @($libRaw.installed_libraries) } else { @() }
    Write-Host 'Dependencies   :'
    foreach ($dep in $Script:Dependencies.Libraries) {
        $m = $libs | Where-Object { $_.library.name -eq $dep.Name }
        if ($m -and $m.library.version -eq $dep.Version) {
            Write-Host ("  [OK] {0}@{1}" -f $dep.Name, $dep.Version) -ForegroundColor Green
        } else {
            $got = if ($m) { $m.library.version } else { 'missing' }
            Write-Host ("  [!!] {0}: expected {1}, found {2}" -f $dep.Name, $dep.Version, $got) -ForegroundColor Yellow
            $ready = $false
        }
    }

    Write-Host 'Serial Ports   :'
    $ports = @(Get-SerialPorts -CliPath $cli)
    if ($ports.Count -eq 0) {
        Write-Host '  (none detected)' -ForegroundColor Yellow
    } else {
        foreach ($p in $ports) {
            Write-Host ("  - {0} [{1}] VID={2} PID={3} Boards={4}" -f $p.Address, $p.ProtocolLabel, $p.Vid, $p.Pid, $p.Boards)
        }
    }
}

# Config validation (sanitized)
$cfgPath = Get-ConfigPath
if (Test-Path -LiteralPath $cfgPath) {
    $res = Test-FirmwareConfig -Path $cfgPath
    if ($res.IsValid) {
        Write-Host 'Configuration  : config.h present and VALID (secrets redacted)' -ForegroundColor Green
    } else {
        Write-Host 'Configuration  : config.h present with validation issues:' -ForegroundColor Yellow
        foreach ($e in $res.Errors) {
            Write-Host ("  - {0}" -f $e) -ForegroundColor Yellow
        }
    }
} else {
    Write-Host 'Configuration  : config.h NOT FOUND (run scripts/configure-firmware.ps1; offline preview builds still work)' -ForegroundColor Yellow
}

Write-Host ("Build Ready    : {0}" -f $(if ($ready) { 'YES' } else { 'NO (run scripts/setup-arduino.ps1)' })) -ForegroundColor $(if ($ready) { 'Green' } else { 'Red' })
if (-not $ready) { exit 1 }
exit 0
