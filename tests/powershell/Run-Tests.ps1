<#
.SYNOPSIS
    Runs PowerShell tests via Pester v5 (if installed) or native PowerShell 7 runner fallback.
#>
[CmdletBinding()]
param()

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

if ($PSVersionTable.PSVersion.Major -lt 7) {
    Write-Error "PowerShell 7 or newer is required. Run with 'pwsh'."
    exit 1
}

$pester5 = Get-Module -ListAvailable Pester | Where-Object { $_.Version.Major -ge 5 } | Sort-Object Version -Descending | Select-Object -First 1
if ($pester5) {
    Import-Module $pester5 -Force
    $cfg = New-PesterConfiguration
    $cfg.Run.Path = $PSScriptRoot
    $cfg.Run.Exit = $true
    $cfg.Output.Verbosity = 'Detailed'
    Invoke-Pester -Configuration $cfg
    exit $LASTEXITCODE
}

Write-Host 'Pester v5 not installed locally; running built-in PowerShell 7 test suite (identical assertions)...' -ForegroundColor Yellow
$RepoRoot = Split-Path -Path (Split-Path -Path $PSScriptRoot -Parent) -Parent
. (Join-Path $RepoRoot 'scripts/common.ps1')
$ConfigureScript = Join-Path $RepoRoot 'scripts/configure-firmware.ps1'
$DeployScript = Join-Path $RepoRoot 'scripts/deploy-firmware.ps1'

$passed = 0
$failed = 0

function Assert-True { param([bool]$Cond, [string]$Msg) if (-not $Cond) { throw "Assertion failed: $Msg" } }
function Assert-Eq { param($Actual, $Expected, [string]$Msg) if ($Actual -ne $Expected) { throw "$Msg (expected '$Expected', got '$Actual')" } }
function Run-Case {
    param([string]$Name, [scriptblock]$Body)
    try {
        & $Body
        $script:passed++
        Write-Host "  [PASS] $Name" -ForegroundColor Green
    } catch {
        $script:failed++
        Write-Host "  [FAIL] $Name -> $($_.Exception.Message)" -ForegroundColor Red
    }
}

Run-Case 'VERSION is valid semver' {
    $v = Get-FirmwareVersion
    Assert-True ($v -match '^\d+\.\d+\.\d+$') "Invalid version '$v'"
}

Run-Case 'C++ string literal escaping handles quotes, backslashes, tabs, spaces, Unicode' {
    $raw = 'My "WiFi"\Net' + "`t" + 'Café & José'
    Assert-Eq (ConvertTo-CppStringLiteral $raw) 'My \"WiFi\"\\Net\tCafé & José' 'Escaped mismatch'
}

Run-Case 'Secret redaction masks plaintext' {
    $r = Protect-SecretText 'SuperSecretPass123!'
    Assert-True ($r -notmatch 'SuperSecret') 'Leaked plaintext'
    Assert-True ($r -match '\*\*\*3!') 'Missing suffix mask'
    Assert-Eq (Protect-SecretText '') '<empty>' 'Empty secret mismatch'
}

Run-Case 'Arduino CLI discovery succeeds' {
    $cli = Get-ArduinoCli
    Assert-True (Test-Path -LiteralPath $cli) 'CLI path missing'
}

Run-Case 'Serial port selection handles 0, 1, and missing ports' {
    $threwEmpty = $false
    try { Select-SerialPort -AutoDetect -AvailablePorts @() | Out-Null } catch { $threwEmpty = $true }
    Assert-True $threwEmpty 'Should throw on 0 ports'

    $one = @([PSCustomObject]@{ Address = 'COM7'; Protocol = 'serial'; ProtocolLabel = 'USB'; Vid = '0x303A'; Pid = '0x1001'; Boards = 'ESP32S3'; IsCandidate = $true })
    Assert-Eq (Select-SerialPort -AutoDetect -AvailablePorts $one) 'COM7' 'AutoDetect 1 port failed'
    Assert-Eq (Select-SerialPort -Port 'com7' -AvailablePorts $one) 'COM7' 'Explicit case-insensitive port failed'

    $threwMissing = $false
    try { Select-SerialPort -Port 'COM99' -AvailablePorts $one | Out-Null } catch { $threwMissing = $true }
    Assert-True $threwMissing 'Should throw on absent explicit port'
}

Run-Case 'Config validator rejects placeholders, bad ports, and realtime_experimental' {
    $tmp = Join-Path ([IO.Path]::GetTempPath()) ("cfg_test_{0}.h" -f [Guid]::NewGuid().ToString('N'))
    try {
        $ex = Get-Content -LiteralPath (Get-ConfigExamplePath) -Raw
        Set-Content -LiteralPath $tmp -Value $ex -Encoding UTF8
        Assert-True (-not (Test-FirmwareConfig -Path $tmp).IsValid) 'Placeholder template should fail strict check'
        Assert-True (Test-FirmwareConfig -Path $tmp -AllowPlaceholders).IsValid 'Template should pass AllowPlaceholders'

        $bad = $ex -replace 'YOUR_2_4_GHZ_WIFI', 'HomeIoT' -replace 'YOUR_WIFI_PASSWORD', 'secret123' -replace 'YOUR_MQTT_BROKER', '192.168.1.10' -replace 'YOUR_MQTT_USERNAME', 'u' -replace 'YOUR_MQTT_PASSWORD', 'p' -replace '#define MQTT_PORT 1883', '#define MQTT_PORT 70000' -replace '"clock_priority"', '"realtime_experimental"'
        Set-Content -LiteralPath $tmp -Value $bad -Encoding UTF8
        $res = Test-FirmwareConfig -Path $tmp
        Assert-True (-not $res.IsValid) 'Invalid port/profile should fail'
        $joined = $res.Errors -join ' '
        Assert-True ($joined -match 'MQTT_PORT' -and $joined -match 'realtime_experimental') 'Missing expected error messages'
    } finally {
        Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue
    }
}

Run-Case 'Invoke-Checked propagates non-zero exit codes' {
    $threw = $false
    try { Invoke-Checked 'pwsh' @('-NoProfile', '-Command', 'exit 42') } catch { $threw = $true }
    Assert-True $threw 'Did not throw on exit 42'
}

Run-Case 'configure-firmware.ps1 -NonInteractive generates valid config.h without leaking secrets' {
    $cfgPath = Get-ConfigPath
    $hadCfg = Test-Path -LiteralPath $cfgPath
    $backup = if ($hadCfg) { Get-Content -LiteralPath $cfgPath -Raw } else { $null }
    $prev = @{
        ESPINK_WIFI_SSID = $env:ESPINK_WIFI_SSID
        ESPINK_WIFI_PASSWORD = $env:ESPINK_WIFI_PASSWORD
        ESPINK_MQTT_HOST = $env:ESPINK_MQTT_HOST
        ESPINK_MQTT_PORT = $env:ESPINK_MQTT_PORT
        ESPINK_MQTT_USERNAME = $env:ESPINK_MQTT_USERNAME
        ESPINK_MQTT_PASSWORD = $env:ESPINK_MQTT_PASSWORD
        ESPINK_LANGUAGE = $env:ESPINK_LANGUAGE
        ESPINK_BATTERY_CAPACITY_MAH = $env:ESPINK_BATTERY_CAPACITY_MAH
    }
    try {
        $env:ESPINK_WIFI_SSID = 'IoT "Net" 2.4'
        $env:ESPINK_WIFI_PASSWORD = 'P@ss\Word"Secret!'
        $env:ESPINK_MQTT_HOST = '192.168.50.10'
        $env:ESPINK_MQTT_PORT = '1883'
        $env:ESPINK_MQTT_USERNAME = 'espink'
        $env:ESPINK_MQTT_PASSWORD = 'MqttSecret#99'
        $env:ESPINK_LANGUAGE = 'es'
        $env:ESPINK_BATTERY_CAPACITY_MAH = '3000'

        $out = (& pwsh -NoProfile -File $ConfigureScript -NonInteractive -Reset) -join "`n"
        Assert-Eq $LASTEXITCODE 0 'configure-firmware failed'
        Assert-True ($out -notmatch 'P@ss\\Word') 'Wi-Fi secret leaked to stdout'
        Assert-True ($out -notmatch 'MqttSecret#99') 'MQTT secret leaked to stdout'

        $chk = Test-FirmwareConfig -Path $cfgPath
        Assert-True $chk.IsValid 'Generated config.h failed validation'
        Assert-Eq $chk.Values['WIFI_SSID'] 'IoT "Net" 2.4' 'SSID roundtrip mismatch'
        Assert-Eq $chk.Values['DISPLAY_LANGUAGE'] 'es' 'Language mismatch'
        Assert-Eq $chk.Values['BATTERY_CAPACITY_MAH'] '3000' 'Capacity mismatch'

        & pwsh -NoProfile -File $ConfigureScript -ValidateOnly | Out-Null
        Assert-Eq $LASTEXITCODE 0 '-ValidateOnly failed'
    } finally {
        foreach ($k in $prev.Keys) {
            if ($null -eq $prev[$k]) { Remove-Item "Env:$k" -ErrorAction SilentlyContinue }
            else { Set-Item "Env:$k" $prev[$k] }
        }
        if ($hadCfg) { [IO.File]::WriteAllText($cfgPath, $backup) }
        else { Remove-Item -LiteralPath $cfgPath -Force -ErrorAction SilentlyContinue }
    }
}

Run-Case 'deploy-firmware.ps1 fails cleanly on absent -Port' {
    & pwsh -NoProfile -File $DeployScript -Target Hardware -Port 'COM254' -DryRun 2>$null
    Assert-True ($LASTEXITCODE -ne 0) 'Should return non-zero exit code for absent port'
}

Write-Host "`nPowerShell test summary: $passed passed, $failed failed." -ForegroundColor $(if ($failed -eq 0) { 'Green' } else { 'Red' })
if ($failed -gt 0) { exit 1 }
exit 0
