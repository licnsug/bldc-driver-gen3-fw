@echo off
setlocal
chcp 65001 >nul
title Install pyserial

python -m pip install pyserial
set "RESULT=%ERRORLEVEL%"

echo.
if not "%RESULT%"=="0" (
    echo [FAILED] pyserial installation failed.
) else (
    echo [OK] pyserial is installed.
)

echo.
pause
exit /b %RESULT%
