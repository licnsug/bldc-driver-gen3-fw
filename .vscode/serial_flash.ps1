[CmdletBinding()]
param(
    [string]$Firmware = "",
    [string]$Port = "",
    [int]$Version = 0,
    [switch]$SkipBuild
)

$workspace = Split-Path -Parent $PSScriptRoot
$buildDirectory = Join-Path $workspace "build"
$iapDirectory = Join-Path $workspace "IAP"
$at32Tools = Join-Path $env:LOCALAPPDATA "at32-tools"

$cmake = Get-ChildItem -LiteralPath (Join-Path $at32Tools "cmake") `
    -Recurse -File -Filter "cmake.exe" -ErrorAction SilentlyContinue |
    Sort-Object FullName -Descending |
    Select-Object -First 1

$python = Get-Command python.exe -ErrorAction SilentlyContinue
if (-not $python) {
    throw "Python 3 was not found in PATH."
}

& $python.Source -c "import serial" 2>$null
if ($LASTEXITCODE -ne 0) {
    throw "pyserial is missing. Run: python -m pip install pyserial"
}

if (-not $SkipBuild) {
    if (-not $cmake) {
        throw "AT32 CMake executable was not found under $at32Tools\cmake."
    }
    Write-Host "Building App and Bootloader..." -ForegroundColor Cyan
    & $cmake.FullName --build $buildDirectory
    if ($LASTEXITCODE -ne 0) {
        throw "Build failed with exit code $LASTEXITCODE."
    }
}

if ([string]::IsNullOrWhiteSpace($Firmware)) {
    $Firmware = Join-Path $buildDirectory "AT32M412KBT7_wsdj.bin"
}
if (-not (Test-Path -LiteralPath $Firmware)) {
    throw "App binary not found: $Firmware"
}

$arguments = @(
    (Join-Path $iapDirectory "iap.py"),
    "flash",
    $Firmware,
    "--version",
    $Version
)
if (-not [string]::IsNullOrWhiteSpace($Port)) {
    $arguments += @("--port", $Port)
}

& $python.Source @arguments
if ($LASTEXITCODE -ne 0) {
    throw "Serial flash failed with exit code $LASTEXITCODE."
}
