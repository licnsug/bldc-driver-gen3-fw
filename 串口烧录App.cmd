@echo off
setlocal
chcp 65001 >nul
cd /d "%~dp0"
title AT32M412KBT7_wsdj - Serial IAP

echo ==========================================
echo  AT32 Serial IAP: build and flash App
echo  UART2 PA2/PA3, 115200 8N1
echo ==========================================
echo.

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0.vscode\serial_flash.ps1"
set "FLASH_EXIT=%ERRORLEVEL%"

echo.
if not "%FLASH_EXIT%"=="0" (
    echo [FAILED] Serial upgrade did not complete successfully.
) else (
    echo [OK] App was programmed and verified over the serial port.
)

echo.
pause
exit /b %FLASH_EXIT%
