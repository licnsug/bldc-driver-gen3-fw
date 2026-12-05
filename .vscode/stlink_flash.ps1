[CmdletBinding()]
param(
    [switch]$SkipBuild
)

$workspace = Split-Path -Parent $PSScriptRoot
$buildDirectory = Join-Path $workspace "build"
$firmware = Join-Path $buildDirectory "AT32M412KBT7_boot.elf"
$at32Tools = Join-Path $env:LOCALAPPDATA "at32-tools"
$localOpenocd = Join-Path $workspace "tools\openocd\bin\openocd.exe"

$cmake = Get-ChildItem -LiteralPath (Join-Path $at32Tools "cmake") `
    -Recurse -File -Filter "cmake.exe" -ErrorAction SilentlyContinue |
    Sort-Object FullName -Descending |
    Select-Object -First 1

if (Test-Path -LiteralPath $localOpenocd) {
    $openocd = Get-Item -LiteralPath $localOpenocd
} else {
    $openocd = Get-ChildItem -LiteralPath (Join-Path $at32Tools "OpenOCD") `
        -Recurse -File -Filter "openocd.exe" -ErrorAction SilentlyContinue |
        Sort-Object FullName -Descending |
        Select-Object -First 1
}

if (-not $SkipBuild) {
    if (-not $cmake) {
        throw "AT32 CMake executable was not found under $at32Tools\cmake."
    }

    Write-Host "Building Bootloader and App..." -ForegroundColor Cyan
    & $cmake.FullName --build $buildDirectory
    if ($LASTEXITCODE -ne 0) {
        throw "Build failed with exit code $LASTEXITCODE."
    }
}

if (-not $openocd) {
    throw "OpenOCD executable was not found under $at32Tools\OpenOCD."
}

if (-not (Test-Path -LiteralPath $firmware)) {
    throw "Firmware not found: $firmware"
}

$openocdRoot = $openocd.Directory.Parent.FullName
$scripts = Join-Path $openocdRoot "scripts"
$firmwareForOpenocd = (Resolve-Path -LiteralPath $firmware).Path.Replace("\", "/")

Write-Host "OpenOCD: $($openocd.FullName)" -ForegroundColor Cyan
Write-Host "Flashing Bootloader with ST-Link: $firmware" -ForegroundColor Cyan
$openocdOutput = & $openocd.FullName `
    -s $scripts `
    -f "interface/stlink.cfg" `
    -f "target/at32m412xx.cfg" `
    -c "adapter speed 1000; program {$firmwareForOpenocd} verify reset exit" 2>&1
$openocdExitCode = $LASTEXITCODE
$openocdOutput | ForEach-Object { Write-Host $_ }

if ($openocdExitCode -ne 0) {
    throw "ST-Link flash failed with exit code $openocdExitCode."
}

Write-Host "Bootloader flash completed successfully." -ForegroundColor Green
