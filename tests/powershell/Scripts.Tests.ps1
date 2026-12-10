#requires -Version 7.0

BeforeAll {
    $RepoRoot = Split-Path -Path (Split-Path -Path $PSScriptRoot -Parent) -Parent
    . (Join-Path $RepoRoot 'scripts/common.ps1')
    $ConfigureScript = Join-Path $RepoRoot 'scripts/configure-firmware.ps1'
    $BuildScript = Join-Path $RepoRoot 'scripts/build-firmware.ps1'
    $DeployScript = Join-Path $RepoRoot 'scripts/deploy-firmware.ps1'
}

Describe 'common.ps1 utilities' {
    It 'loads semantic VERSION from repository root' {
        $ver = Get-FirmwareVersion
        $ver | Should -Match '^\d+\.\d+\.\d+$'
    }

    It 'escapes quotes, backslashes, control chars, spaces, and Unicode for C++ string literals' {
        $raw = 'My "WiFi"\Net' + "`t" + 'Café & José'
        $escaped = ConvertTo-CppStringLiteral $raw
        $escaped | Should -Be 'My \"WiFi\"\\Net\tCafé & José'
    }

    It 'redacts secrets without leaking plaintext' {
        $redacted = Protect-SecretText 'SuperSecretPass123!'
        $redacted | Should -Not -Match 'SuperSecret'
        $redacted | Should -Match '\*\*\*3!'
        (Protect-SecretText '') | Should -Be '<empty>'
    }

    It 'finds Arduino CLI executable' {
        $cli = Get-ArduinoCli
        $cli | Should -Not -BeNullOrEmpty
        Test-Path -LiteralPath $cli | Should -BeTrue
    }

    It 'handles serial port selection for 0, 1, and missing explicit ports' {
        $none = @()
        { Select-SerialPort -AutoDetect -AvailablePorts $none } | Should -Throw '*No compatible serial devices*'

        $one = @(
            [PSCustomObject]@{ Address = 'COM7'; Protocol = 'serial'; ProtocolLabel = 'Serial Port (USB)'; Vid = '0x303A'; Pid = '0x1001'; Boards = 'ESP32S3'; IsCandidate = $true }
        )
        (Select-SerialPort -AutoDetect -AvailablePorts $one) | Should -Be 'COM7'
        (Select-SerialPort -Port 'com7' -AvailablePorts $one) | Should -Be 'COM7'
        { Select-SerialPort -Port 'COM99' -AvailablePorts $one } | Should -Throw '*not found*'
    }

    It 'rejects invalid configuration values and unedited placeholders' {
        $tmp = Join-Path ([IO.Path]::GetTempPath()) ("cfg_test_{0}.h" -f [Guid]::NewGuid().ToString('N'))
        try {
            $example = Get-Content -LiteralPath (Get-ConfigExamplePath) -Raw
            Set-Content -LiteralPath $tmp -Value $example -Encoding UTF8

            $resStrict = Test-FirmwareConfig -Path $tmp
            $resStrict.IsValid | Should -BeFalse
            ($resStrict.Errors -join ' ') | Should -Match 'placeholder'

            $resTemplate = Test-FirmwareConfig -Path $tmp -AllowPlaceholders
            $resTemplate.IsValid | Should -BeTrue

            # Test invalid port and blocked realtime_experimental profile
            $bad = $example `
                -replace 'YOUR_2_4_GHZ_WIFI', 'HomeIoT' `
                -replace 'YOUR_WIFI_PASSWORD', 'secret123' `
                -replace 'YOUR_MQTT_BROKER', '192.168.1.10' `
                -replace 'YOUR_MQTT_USERNAME', 'mqttuser' `
                -replace 'YOUR_MQTT_PASSWORD', 'mqttpass' `
                -replace '#define MQTT_PORT 1883', '#define MQTT_PORT 70000' `
                -replace '"clock_priority"', '"realtime_experimental"'
            Set-Content -LiteralPath $tmp -Value $bad -Encoding UTF8
            $resBad = Test-FirmwareConfig -Path $tmp
            $resBad.IsValid | Should -BeFalse
            ($resBad.Errors -join ' ') | Should -Match 'MQTT_PORT'
            ($resBad.Errors -join ' ') | Should -Match 'realtime_experimental'
        } finally {
            Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue
        }
    }

    It 'propagates non-zero exit codes in Invoke-Checked' {
        { Invoke-Checked 'pwsh' @('-NoProfile', '-Command', 'exit 42') } | Should -Throw '*exit code 42*'
    }
}

Describe 'configure-firmware.ps1' {
    It 'validates template config.example.h and rejects missing config.h on -ValidateOnly' {
        $cfgPath = Get-ConfigPath
        $hadCfg = Test-Path -LiteralPath $cfgPath
        $backup = if ($hadCfg) { Get-Content -LiteralPath $cfgPath -Raw } else { $null }
        try {
            if ($hadCfg) { Remove-Item -LiteralPath $cfgPath -Force }
            & pwsh -NoProfile -File $ConfigureScript -ValidateOnly 2>$null
            $LASTEXITCODE | Should -Not -Be 0
        } finally {
            if ($hadCfg) {
                [IO.File]::WriteAllText($cfgPath, $backup)
            }
        }
    }

    It 'generates valid config.h non-interactively, escapes special chars, and redacts secrets' {
        $cfgPath = Get-ConfigPath
        $hadCfg = Test-Path -LiteralPath $cfgPath
        $backup = if ($hadCfg) { Get-Content -LiteralPath $cfgPath -Raw } else { $null }

        $prevEnv = @{
            ESPINK_WIFI_SSID       = $env:ESPINK_WIFI_SSID
            ESPINK_WIFI_PASSWORD   = $env:ESPINK_WIFI_PASSWORD
            ESPINK_MQTT_HOST       = $env:ESPINK_MQTT_HOST
            ESPINK_MQTT_PORT       = $env:ESPINK_MQTT_PORT
            ESPINK_MQTT_USERNAME   = $env:ESPINK_MQTT_USERNAME
            ESPINK_MQTT_PASSWORD   = $env:ESPINK_MQTT_PASSWORD
            ESPINK_LANGUAGE        = $env:ESPINK_LANGUAGE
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
            $LASTEXITCODE | Should -Be 0
            $out | Should -Not -Match 'P@ss\\Word'
            $out | Should -Not -Match 'MqttSecret#99'

            $check = Test-FirmwareConfig -Path $cfgPath
            $check.IsValid | Should -BeTrue
            $check.Values['WIFI_SSID'] | Should -Be 'IoT "Net" 2.4'
            $check.Values['DISPLAY_LANGUAGE'] | Should -Be 'es'
            $check.Values['BATTERY_CAPACITY_MAH'] | Should -Be '3000'

            # ValidateOnly must succeed on generated file
            & pwsh -NoProfile -File $ConfigureScript -ValidateOnly | Out-Null
            $LASTEXITCODE | Should -Be 0
        } finally {
            foreach ($k in $prevEnv.Keys) {
                if ($null -eq $prevEnv[$k]) { Remove-Item "Env:$k" -ErrorAction SilentlyContinue }
                else { Set-Item "Env:$k" $prevEnv[$k] }
            }
            if ($hadCfg) {
                [IO.File]::WriteAllText($cfgPath, $backup)
            } else {
                Remove-Item -LiteralPath $cfgPath -Force -ErrorAction SilentlyContinue
            }
        }
    }
}

Describe 'deploy-firmware.ps1 safety guards' {
    It 'fails cleanly when -Port refers to an absent port' {
        & pwsh -NoProfile -File $DeployScript -Target Hardware -Port 'COM254' -DryRun 2>$null
        $LASTEXITCODE | Should -Not -Be 0
    }
}
