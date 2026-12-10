Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$Script:RepoRoot = Split-Path -Path $PSScriptRoot -Parent
$Script:ManifestPath = Join-Path $PSScriptRoot 'dependencies.psd1'
$Script:Dependencies = Import-PowerShellDataFile -Path $Script:ManifestPath
$Script:VersionFile = Join-Path $Script:RepoRoot 'VERSION'

function Get-FirmwareVersion {
    if (-not (Test-Path -LiteralPath $Script:VersionFile)) {
        throw "VERSION file not found at $Script:VersionFile"
    }
    return (Get-Content -LiteralPath $Script:VersionFile -Raw).Trim()
}

function Get-BoardFqbn {
    param(
        [string]$UploadSpeedOverride = '',
        [string]$EraseFlash = 'none'
    )
    $opts = @{}
    foreach ($k in $Script:Dependencies.BoardOptions.Keys) {
        $opts[$k] = $Script:Dependencies.BoardOptions[$k]
    }
    if (-not [string]::IsNullOrWhiteSpace($UploadSpeedOverride)) {
        $opts['UploadSpeed'] = $UploadSpeedOverride
    }
    if ($EraseFlash -eq 'all') {
        $opts['EraseFlash'] = 'all'
    }
    $pairs = ($opts.GetEnumerator() | Sort-Object Name | ForEach-Object { "$($_.Name)=$($_.Value)" }) -join ','
    return "$($Script:Dependencies.BoardFqbnBase):$pairs"
}

$Script:Fqbn = Get-BoardFqbn

function Get-ArduinoCli {
    $cmd = Get-Command arduino-cli -CommandType Application -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }

    $candidates = @(
        (Join-Path $env:ProgramFiles 'Arduino CLI/arduino-cli.exe'),
        (Join-Path $env:LOCALAPPDATA 'Programs/Arduino CLI/arduino-cli.exe'),
        (Join-Path $env:LOCALAPPDATA 'Programs/arduino-ide/resources/app/lib/backend/resources/arduino-cli.exe'),
        (Join-Path $env:ProgramFiles 'Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe'),
        '/usr/local/bin/arduino-cli',
        '/usr/bin/arduino-cli'
    )
    foreach ($path in $candidates) {
        if (-not [string]::IsNullOrWhiteSpace($path) -and (Test-Path -LiteralPath $path)) {
            return $path
        }
    }
    throw 'Arduino CLI could not be found. Run scripts/setup-arduino.ps1 or install Arduino CLI.'
}

function Get-ArduinoCliVersion {
    param([Parameter(Mandatory)][string]$CliPath)
    $raw = & $CliPath version --format json 2>$null
    if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($raw)) {
        $txt = (& $CliPath version) -join ' '
        if ($txt -match '(\d+\.\d+\.\d+)') { return $Matches[1] }
        return '0.0.0'
    }
    $obj = $raw | ConvertFrom-Json
    return [string]$obj.VersionString
}

function Invoke-Checked {
    param(
        [Parameter(Mandatory)][string]$Command,
        [string[]]$Arguments = @(),
        [switch]$RedactSecrets
    )
    & $Command @Arguments
    $code = $LASTEXITCODE
    if ($code -ne 0) {
        $safeArgs = if ($RedactSecrets) { '<redacted>' } else { ($Arguments -join ' ') }
        throw "Command '$Command $safeArgs' failed with exit code $code."
    }
}

function Get-SketchPath {
    param(
        [Parameter(Mandatory)]
        [ValidateSet('Dashboard', 'Hello', 'Hardware', 'BatteryCalibration')]
        [string]$Target
    )
    switch ($Target) {
        'Dashboard'          { Join-Path $Script:RepoRoot 'firmware/ESPink42' }
        'Hello'              { Join-Path $Script:RepoRoot 'firmware/HelloDisplay' }
        'Hardware'           { Join-Path $Script:RepoRoot 'firmware/VerifyHardware' }
        'BatteryCalibration' { Join-Path $Script:RepoRoot 'firmware/BatteryCalibration' }
    }
}

function Get-BuildOutputPath {
    param(
        [Parameter(Mandatory)][string]$Target,
        [switch]$OfflinePreview
    )
    $folder = if ($OfflinePreview) { '.build-preview' } else { '.build' }
    return (Join-Path (Join-Path $Script:RepoRoot $folder) $Target)
}

function Get-ConfigPath {
    return (Join-Path $Script:RepoRoot 'firmware/ESPink42/config.h')
}

function Get-ConfigExamplePath {
    return (Join-Path $Script:RepoRoot 'firmware/ESPink42/config.example.h')
}

function Protect-SecretText {
    param([AllowEmptyString()][string]$Value)
    if ([string]::IsNullOrEmpty($Value)) { return '<empty>' }
    if ($Value.Length -le 2) { return '***' }
    return ('***' + $Value.Substring($Value.Length - 2) + " (len $($Value.Length))")
}

function ConvertTo-CppStringLiteral {
    param([AllowEmptyString()][string]$Value)
    if ($null -eq $Value) { return '' }
    $sb = [System.Text.StringBuilder]::new()
    foreach ($rune in $Value.EnumerateRunes()) {
        $cp = $rune.Value
        switch ($cp) {
            0x5C { [void]$sb.Append('\\') }
            0x22 { [void]$sb.Append('\"') }
            0x0A { [void]$sb.Append('\n') }
            0x0D { [void]$sb.Append('\r') }
            0x09 { [void]$sb.Append('\t') }
            default {
                if ($cp -lt 0x20 -or $cp -eq 0x7F) {
                    [void]$sb.AppendFormat('\x{0:X2}', $cp)
                } else {
                    [void]$sb.Append($rune.ToString())
                }
            }
        }
    }
    return $sb.ToString()
}

function Parse-ConfigDefines {
    param([Parameter(Mandatory)][string]$Path)
    if (-not (Test-Path -LiteralPath $Path)) {
        throw "Config file not found: $Path"
    }
    $map = @{}
    $lines = Get-Content -LiteralPath $Path -Encoding UTF8
    foreach ($line in $lines) {
        if ($line -match '^\s*#define\s+([A-Z0-9_]+)\s+(.+?)\s*$') {
            $name = $Matches[1]
            $raw = $Matches[2].Trim()
            if ($raw -match '^"(.*)"$') {
                $inner = $Matches[1] -replace '\\"', '"' -replace '\\\\', '\'
                $map[$name] = $inner
            } else {
                $map[$name] = $raw
            }
        }
    }
    return $map
}

function Test-FirmwareConfig {
    param(
        [Parameter(Mandatory)][string]$Path,
        [switch]$AllowPlaceholders
    )
    $errors = [System.Collections.Generic.List[string]]::new()
    if (-not (Test-Path -LiteralPath $Path)) {
        $errors.Add("Missing config file: $Path")
        return [PSCustomObject]@{ IsValid = $false; Errors = $errors; Values = @{} }
    }

    $cfg = Parse-ConfigDefines -Path $Path
    $required = @(
        'WIFI_SSID', 'WIFI_PASSWORD', 'MQTT_HOST', 'MQTT_PORT',
        'MQTT_USERNAME', 'MQTT_PASSWORD', 'MQTT_TLS_ENABLED',
        'MQTT_DISCOVERY_PREFIX', 'MQTT_TOPIC_PREFIX',
        'NTP_SERVER_PRIMARY', 'NTP_SERVER_SECONDARY', 'TIMEZONE_POSIX',
        'CLOCK_FORMAT_12H', 'DISPLAY_LANGUAGE', 'DEFAULT_POWER_PROFILE',
        'PREDICTIVE_REFRESH_ENABLED', 'FAST_REFRESH_ENABLED',
        'BATTERY_CAPACITY_MAH', 'BATTERY_DIVIDER_RATIO',
        'BATTERY_CALIBRATION_GAIN', 'BATTERY_CALIBRATION_OFFSET',
        'TEMPERATURE_OFFSET', 'HUMIDITY_OFFSET'
    )
    foreach ($key in $required) {
        if (-not $cfg.ContainsKey($key)) {
            $errors.Add("Missing required macro: $key")
        }
    }

    if (-not $AllowPlaceholders) {
        $placeholders = @{
            WIFI_SSID     = @('YOUR_2_4_GHZ_WIFI', '')
            WIFI_PASSWORD = @('YOUR_WIFI_PASSWORD')
            MQTT_HOST     = @('YOUR_MQTT_BROKER', '')
            MQTT_USERNAME = @('YOUR_MQTT_USERNAME')
            MQTT_PASSWORD = @('YOUR_MQTT_PASSWORD')
        }
        foreach ($k in $placeholders.Keys) {
            if ($cfg.ContainsKey($k) -and ($cfg[$k] -in $placeholders[$k])) {
                $errors.Add("$k still contains placeholder or empty required value.")
            }
        }
    }

    if ($cfg.ContainsKey('MQTT_PORT')) {
        $port = 0
        if (-not [int]::TryParse($cfg['MQTT_PORT'], [ref]$port) -or $port -lt 1 -or $port -gt 65535) {
            $errors.Add("MQTT_PORT must be an integer between 1 and 65535 (got '$($cfg['MQTT_PORT'])').")
        }
    }

    if ($cfg.ContainsKey('DISPLAY_LANGUAGE')) {
        if ($cfg['DISPLAY_LANGUAGE'] -notin @('en', 'es')) {
            $errors.Add("DISPLAY_LANGUAGE must be 'en' or 'es' (got '$($cfg['DISPLAY_LANGUAGE'])').")
        }
    }

    if ($cfg.ContainsKey('DEFAULT_POWER_PROFILE')) {
        $allowedProfiles = @('clock_priority', 'performance', 'balanced', 'maximum_battery')
        if ($cfg['DEFAULT_POWER_PROFILE'] -eq 'realtime_experimental') {
            $errors.Add("DEFAULT_POWER_PROFILE 'realtime_experimental' is blocked by display safety policy.")
        } elseif ($cfg['DEFAULT_POWER_PROFILE'] -notin $allowedProfiles) {
            $errors.Add("DEFAULT_POWER_PROFILE '$($cfg['DEFAULT_POWER_PROFILE'])' is invalid.")
        }
    }

    if ($cfg.ContainsKey('BATTERY_CAPACITY_MAH')) {
        $cap = 0
        if (-not [int]::TryParse($cfg['BATTERY_CAPACITY_MAH'], [ref]$cap) -or $cap -lt 0 -or $cap -gt 50000) {
            $errors.Add("BATTERY_CAPACITY_MAH must be >= 0 and <= 50000.")
        }
    }

    foreach ($boolKey in @('MQTT_TLS_ENABLED', 'CLOCK_FORMAT_12H', 'PREDICTIVE_REFRESH_ENABLED', 'FAST_REFRESH_ENABLED')) {
        if ($cfg.ContainsKey($boolKey) -and $cfg[$boolKey] -notin @('true', 'false')) {
            $errors.Add("$boolKey must be 'true' or 'false' (got '$($cfg[$boolKey])').")
        }
    }

    foreach ($hourKey in @('FAST_REFRESH_START_HOUR', 'FAST_REFRESH_END_HOUR')) {
        if ($cfg.ContainsKey($hourKey)) {
            $hourVal = 0
            if (-not [int]::TryParse($cfg[$hourKey], [ref]$hourVal) -or $hourVal -lt 0 -or $hourVal -gt 23) {
                $errors.Add("$hourKey must be an integer between 0 and 23 (got '$($cfg[$hourKey])').")
            }
        }
    }

    return [PSCustomObject]@{
        IsValid = ($errors.Count -eq 0)
        Errors  = $errors
        Values  = $cfg
    }
}

function Get-SerialPorts {
    param([string]$CliPath = '')
    if ([string]::IsNullOrWhiteSpace($CliPath)) {
        $CliPath = Get-ArduinoCli
    }
    $jsonRaw = & $CliPath board list --format json 2>$null
    if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($jsonRaw)) {
        return @()
    }
    $parsed = $jsonRaw | ConvertFrom-Json
    $portsList = if ($parsed -is [array]) { $parsed } elseif ($parsed -and $parsed.PSObject.Properties['detected_ports']) { @($parsed.detected_ports) } else { @() }

    $results = [System.Collections.Generic.List[object]]::new()
    foreach ($entry in $portsList) {
        if ($null -eq $entry -or -not $entry.PSObject.Properties['port'] -or $null -eq $entry.port) { continue }
        $portObj = $entry.port
        if (-not $portObj.PSObject.Properties['address'] -or [string]::IsNullOrWhiteSpace($portObj.address)) { continue }
        $props = if ($portObj.PSObject.Properties['properties']) { $portObj.properties } else { $null }
        $vid = if ($props -and $props.PSObject.Properties['vid'] -and $props.vid) { [string]$props.vid } else { '' }
        $pidVal = if ($props -and $props.PSObject.Properties['pid'] -and $props.pid) { [string]$props.pid } else { '' }
        $boardNames = @()
        if ($entry.PSObject.Properties['matching_boards'] -and $entry.matching_boards) {
            $boardNames = @($entry.matching_boards | ForEach-Object { $_.name })
        }
        $proto = if ($portObj.PSObject.Properties['protocol']) { [string]$portObj.protocol } else { '' }
        $protoLabel = if ($portObj.PSObject.Properties['protocol_label']) { [string]$portObj.protocol_label } else { $proto }
        $isEspCandidate = ($vid -ieq '0x303A') -or ($vid -ieq '0x1A86') -or ($vid -ieq '0x10C4') -or ($proto -eq 'serial')
        $results.Add([PSCustomObject]@{
            Address       = [string]$portObj.address
            Protocol      = $proto
            ProtocolLabel = $protoLabel
            Vid           = $vid
            Pid           = $pidVal
            Boards        = ($boardNames -join ', ')
            IsCandidate   = $isEspCandidate
        })
    }
    return @($results)
}

function Select-SerialPort {
    param(
        [string]$Port = '',
        [switch]$AutoDetect,
        [string]$CliPath = '',
        [object[]]$AvailablePorts = $null
    )
    if ($null -eq $AvailablePorts) {
        $AvailablePorts = Get-SerialPorts -CliPath $CliPath
    }

    if (-not [string]::IsNullOrWhiteSpace($Port)) {
        $match = $AvailablePorts | Where-Object { $_.Address -ieq $Port } | Select-Object -First 1
        if (-not $match) {
            $known = if ($AvailablePorts.Count -gt 0) { ($AvailablePorts.Address -join ', ') } else { 'none' }
            throw "Serial port '$Port' was not found. Detected ports: $known. Run scripts/diagnose-environment.ps1."
        }
        return $match.Address
    }

    if (-not $AutoDetect) {
        throw 'Specify -Port <PORT> or -AutoDetect.'
    }

    $candidates = @($AvailablePorts | Where-Object { $_.IsCandidate })
    if ($candidates.Count -eq 0) {
        throw 'No compatible serial devices detected. Check USB-C data cable and drivers, or run scripts/diagnose-environment.ps1.'
    }
    if ($candidates.Count -eq 1) {
        return $candidates[0].Address
    }

    Write-Host 'Multiple serial devices detected:' -ForegroundColor Yellow
    for ($i = 0; $i -lt $candidates.Count; $i++) {
        $c = $candidates[$i]
        Write-Host ("  [{0}] {1} ({2}; VID={3} PID={4}; Boards={5})" -f ($i + 1), $c.Address, $c.ProtocolLabel, $c.Vid, $c.Pid, $c.Boards)
    }
    $choiceRaw = Read-Host "Select port number (1-$($candidates.Count))"
    $choice = 0
    if (-not [int]::TryParse($choiceRaw, [ref]$choice) -or $choice -lt 1 -or $choice -gt $candidates.Count) {
        throw 'Invalid serial port selection. Aborting without flashing.'
    }
    return $candidates[$choice - 1].Address
}
