@echo off
rem ============================================================
rem  CraftFtp Uninstall Script
rem  Removes install dir, start menu and desktop shortcuts.
rem ============================================================
setlocal EnableExtensions

net session >nul 2>&1
if errorlevel 1 (
    echo [setup] Requesting administrator privileges...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b 0
)

set "APP_NAME=CraftFtp"
set "INSTALL_DIR=%ProgramFiles%\CraftFtp"
set "BIN_NAME=craftFtp.exe"

echo ============================================================
echo   CraftFtp Uninstall
echo ============================================================
echo.

rem ---- close running instance ----
taskkill /f /im "%BIN_NAME%" >nul 2>&1

rem ---- remove shortcuts ----
del /q "%USERPROFILE%\Desktop\CraftFtp.lnk" >nul 2>&1
if exist "%ProgramData%\Microsoft\Windows\Start Menu\Programs\CraftFtp" (
    rmdir /s /q "%ProgramData%\Microsoft\Windows\Start Menu\Programs\CraftFtp" >nul 2>&1
)
echo [setup] Shortcuts removed

rem ---- remove install dir ----
if exist "%INSTALL_DIR%" (
    rmdir /s /q "%INSTALL_DIR%" >nul 2>&1
    echo [setup] Removed: %INSTALL_DIR%
) else (
    echo [setup] Install dir not found, already uninstalled.
)

echo.
echo [setup] Uninstall complete.
pause
exit /b 0
