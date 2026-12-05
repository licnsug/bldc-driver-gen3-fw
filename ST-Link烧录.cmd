@echo off
setlocal
chcp 65001 >nul
cd /d "%~dp0"
title AT32M412KBT7 Bootloader - ST-Link Build and Flash

echo ==========================================
echo  AT32 First-install Bootloader (ST-Link)
echo ==========================================
echo.

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0.vscode\stlink_flash.ps1"
set "FLASH_EXIT=%ERRORLEVEL%"

echo.
if not "%FLASH_EXIT%"=="0" (
    echo [FAILED] Build or flash did not complete successfully.
) else (
    echo [OK] Bootloader was programmed and verified.
)

echo.
pause
exit /b %FLASH_EXIT%
