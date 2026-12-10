<#
.SYNOPSIS
    Opens the serial monitor for LaskaKit ESPink-4.2 at 115200 baud (configurable).
#>
[CmdletBinding()]
param(
    [string]$Port = '',
    [switch]$AutoDetect,
    [ValidateRange(9600, 2000000)]
    [int]$BaudRate = 115200
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

if ($PSVersionTable.PSVersion.Major -lt 7) {
    Write-Error "PowerShell 7 or newer is required. Run with 'pwsh'."
    exit 1
}

. (Join-Path $PSScriptRoot 'common.ps1')

$cli = Get-ArduinoCli
$selectedPort = Select-SerialPort -Port $Port -AutoDetect:$AutoDetect -CliPath $cli

Write-Host "Opening serial monitor on $selectedPort at $BaudRate baud (Ctrl+C to exit)..." -ForegroundColor Cyan
Invoke-Checked $cli @(
    'monitor',
    '--port', $selectedPort,
    '--config', "baudrate=$BaudRate"
)
exit 0
