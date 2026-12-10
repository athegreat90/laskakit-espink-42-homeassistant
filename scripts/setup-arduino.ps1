<#
.SYNOPSIS
    Idempotent Arduino CLI environment setup for LaskaKit ESPink-4.2 firmware.
.DESCRIPTION
    Validates PowerShell 7+, detects Arduino CLI (offering user-scoped install if authorized),
    configures the Espressif board index, installs pinned esp32:esp32 core and libraries,
    and verifies installed versions against scripts/dependencies.psd1.
#>
[CmdletBinding()]
param(
    [switch]$InstallMissingCli
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

if ($PSVersionTable.PSVersion.Major -lt 7) {
    Write-Error "PowerShell 7 or newer is required (detected $($PSVersionTable.PSVersion)). Run with 'pwsh'."
    exit 1
}

. (Join-Path $PSScriptRoot 'common.ps1')

function Install-ArduinoCliUserScoped {
    if (-not $IsWindows) {
        throw 'Automatic Arduino CLI installation is only implemented for Windows. Install arduino-cli via your package manager or official archive.'
    }
    $targetDir = Join-Path $env:LOCALAPPDATA 'Programs/Arduino CLI'
    New-Item -ItemType Directory -Path $targetDir -Force | Out-Null
    $zipPath = Join-Path $env:TEMP 'arduino-cli-install.zip'
    $ver = $Script:Dependencies.ArduinoCliPinnedVersion
    $url = "https://downloads.arduino.cc/arduino-cli/arduino-cli_${ver}_Windows_64bit.zip"
    Write-Host "Downloading Arduino CLI $ver from official Arduino CDN..." -ForegroundColor Cyan
    Invoke-WebRequest -Uri $url -OutFile $zipPath -UseBasicParsing
    Expand-Archive -Path $zipPath -DestinationPath $targetDir -Force
    Remove-Item -Path $zipPath -Force -ErrorAction SilentlyContinue
    $exe = Join-Path $targetDir 'arduino-cli.exe'
    if (-not (Test-Path -LiteralPath $exe)) {
        throw "Failed to unpack arduino-cli.exe to $targetDir"
    }
    Write-Host "Installed Arduino CLI to $exe" -ForegroundColor Green
    return $exe
}

$cli = $null
try {
    $cli = Get-ArduinoCli
} catch {
    if ($InstallMissingCli) {
        $cli = Install-ArduinoCliUserScoped
    } else {
        $answer = if ([Environment]::UserInteractive) {
            Read-Host "Arduino CLI was not found. Install pinned v$($Script:Dependencies.ArduinoCliPinnedVersion) to user directory? (y/N)"
        } else { 'N' }
        if ($answer -match '^(y|yes)$') {
            $cli = Install-ArduinoCliUserScoped
        } else {
            Write-Error $_
            exit 1
        }
    }
}

$cliVer = Get-ArduinoCliVersion -CliPath $cli
if ([version]$cliVer -lt [version]$Script:Dependencies.ArduinoCliMinVersion) {
    Write-Error "Arduino CLI >= $($Script:Dependencies.ArduinoCliMinVersion) required, found $cliVer."
    exit 1
}
Write-Host "Using Arduino CLI $cliVer ($cli)" -ForegroundColor Cyan

# Ensure config exists and includes Espressif URL
& $cli config init 2>$null | Out-Null
$boardUrl = $Script:Dependencies.Esp32BoardPackageUrl
$currentUrls = & $cli config dump --format json | ConvertFrom-Json
$cfgRoot = if ($currentUrls.PSObject.Properties['config']) { $currentUrls.config } else { $currentUrls }
$existingUrls = @()
if ($cfgRoot -and $cfgRoot.PSObject.Properties['board_manager'] -and $cfgRoot.board_manager.PSObject.Properties['additional_urls'] -and $cfgRoot.board_manager.additional_urls) {
    $existingUrls = @($cfgRoot.board_manager.additional_urls)
}
if ($boardUrl -notin $existingUrls) {
    Invoke-Checked $cli @('config', 'add', 'board_manager.additional_urls', $boardUrl)
}

function Get-InstalledCoreList {
    param([string]$CliPath)
    $raw = & $CliPath core list --format json
    if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($raw)) { return @() }
    $obj = $raw | ConvertFrom-Json
    if ($null -eq $obj) { return @() }
    if ($obj -is [array]) { return $obj }
    if ($obj.PSObject.Properties['platforms']) { return @($obj.platforms) }
    return @()
}

function Get-InstalledLibList {
    param([string]$CliPath)
    $raw = & $CliPath lib list --format json
    if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($raw)) { return @() }
    $obj = $raw | ConvertFrom-Json
    if ($null -eq $obj) { return @() }
    if ($obj -is [array]) { return $obj }
    if ($obj.PSObject.Properties['installed_libraries']) { return @($obj.installed_libraries) }
    return @()
}

# Check whether pinned core is already installed
$coreSpec = "$($Script:Dependencies.Esp32PlatformId)@$($Script:Dependencies.Esp32CoreVersion)"
$coreList = @(Get-InstalledCoreList -CliPath $cli)
$hasCore = $coreList | Where-Object { $_.id -eq $Script:Dependencies.Esp32PlatformId -and $_.installed_version -eq $Script:Dependencies.Esp32CoreVersion }

if (-not $hasCore) {
    Write-Host "Updating board index and installing $coreSpec..." -ForegroundColor Cyan
    Invoke-Checked $cli @('core', 'update-index')
    Invoke-Checked $cli @('core', 'install', $coreSpec)
} else {
    Write-Host "Core $coreSpec already installed." -ForegroundColor Green
}

# Install / verify pinned libraries
$installedLibs = @(Get-InstalledLibList -CliPath $cli)

$updatedLibIndex = $false
foreach ($lib in $Script:Dependencies.Libraries) {
    $match = $installedLibs | Where-Object { $_.library.name -eq $lib.Name -and $_.library.version -eq $lib.Version }
    if ($match) {
        Write-Host "Library $($lib.Name)@$($lib.Version) already installed." -ForegroundColor Green
        continue
    }
    if (-not $updatedLibIndex) {
        Write-Host 'Updating Arduino library index...' -ForegroundColor Cyan
        Invoke-Checked $cli @('lib', 'update-index')
        $updatedLibIndex = $true
    }
    Write-Host "Installing $($lib.Name)@$($lib.Version)..." -ForegroundColor Cyan
    Invoke-Checked $cli @('lib', 'install', "$($lib.Name)@$($lib.Version)")
}

# Final verification
$verifyCoreList = @(Get-InstalledCoreList -CliPath $cli)
$coreOk = $verifyCoreList | Where-Object { $_.id -eq $Script:Dependencies.Esp32PlatformId -and $_.installed_version -eq $Script:Dependencies.Esp32CoreVersion }
if (-not $coreOk) {
    Write-Error "Verification failed: expected $coreSpec."
    exit 1
}

$verifyLibs = @(Get-InstalledLibList -CliPath $cli)
foreach ($lib in $Script:Dependencies.Libraries) {
    $ok = $verifyLibs | Where-Object { $_.library.name -eq $lib.Name -and $_.library.version -eq $lib.Version }
    if (-not $ok) {
        Write-Error "Verification failed: expected library $($lib.Name)@$($lib.Version)."
        exit 1
    }
}

Write-Host 'Arduino environment setup and verification complete.' -ForegroundColor Green
exit 0
