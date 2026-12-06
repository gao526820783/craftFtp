@echo off
rem ============================================================
rem  CraftFtp Install Script (inner setup)
rem  Extracted and run by the self-extracting installer.
rem  Usage: install.bat [--silent]
rem ============================================================
setlocal EnableExtensions EnableDelayedExpansion

rem ---- auto elevate to admin ----
net session >nul 2>&1
if errorlevel 1 (
    echo [setup] Requesting administrator privileges...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b 0
)

rem ---- parse args: --silent ----
set "SILENT=0"
for %%a in (%*) do if /i "%%a"=="--silent" set "SILENT=1"

rem ---- paths ----
set "APP_NAME=CraftFtp"
set "INSTALL_DIR=%ProgramFiles%\CraftFtp"
set "BIN_NAME=craftFtp.exe"
set "ASKPASS_NAME=askpass.exe"

echo ============================================================
echo   CraftFtp Setup
echo ============================================================
echo.

rem ---- close running instance ----
taskkill /f /im "%BIN_NAME%" >nul 2>&1

rem ---- create install dir ----
if not exist "%INSTALL_DIR%" mkdir "%INSTALL_DIR%" 2>nul
if errorlevel 1 (
    echo [setup] Failed to create: %INSTALL_DIR%
    pause
    exit /b 1
)

rem ---- copy main exe ----
copy /y "%~dp0%BIN_NAME%" "%INSTALL_DIR%\%BIN_NAME%" >nul 2>&1
if errorlevel 1 (
    echo [setup] Failed to copy main exe!
    pause
    exit /b 1
)

echo [setup] Installed to: %INSTALL_DIR%\%BIN_NAME%

rem ---- copy askpass helper (T-09/T-03: SFTP password auth needs it next to the exe) ----
copy /y "%~dp0%ASKPASS_NAME%" "%INSTALL_DIR%\%ASKPASS_NAME%" >nul 2>&1
if errorlevel 1 (
    echo [setup] Failed to copy askpass helper!
    pause
    exit /b 1
)
echo [setup] Installed to: %INSTALL_DIR%\%ASKPASS_NAME%

rem ---- start menu shortcuts ----
set "START_MENU=%ProgramData%\Microsoft\Windows\Start Menu\Programs\CraftFtp"
if not exist "%START_MENU%" mkdir "%START_MENU%" 2>nul
if exist "%START_MENU%" (
    powershell -NoProfile -Command "$ws=New-Object -ComObject WScript.Shell; $s=$ws.CreateShortcut('%START_MENU%\CraftFtp.lnk'); $s.TargetPath='%INSTALL_DIR%\%BIN_NAME%'; $s.WorkingDirectory='%INSTALL_DIR%'; $s.Save()" >nul 2>&1
    powershell -NoProfile -Command "$ws=New-Object -ComObject WScript.Shell; $s=$ws.CreateShortcut('%START_MENU%\Uninstall CraftFtp.lnk'); $s.TargetPath='%INSTALL_DIR%\uninstall.bat'; $s.WorkingDirectory='%INSTALL_DIR%'; $s.Save()" >nul 2>&1
    echo [setup] Start menu shortcuts created
)

rem ---- copy uninstaller ----
copy /y "%~dp0uninstall.bat" "%INSTALL_DIR%\uninstall.bat" >nul 2>&1

rem ---- desktop shortcut (skip in silent) ----
if "%SILENT%"=="0" (
    powershell -NoProfile -Command "$ws=New-Object -ComObject WScript.Shell; $s=$ws.CreateShortcut('%USERPROFILE%\Desktop\CraftFtp.lnk'); $s.TargetPath='%INSTALL_DIR%\%BIN_NAME%'; $s.WorkingDirectory='%INSTALL_DIR%'; $s.Save()" >nul 2>&1
    echo [setup] Desktop shortcut created
)

echo.
echo [setup] Installation complete.
echo [setup] Location: %INSTALL_DIR%\%BIN_NAME%
echo.

if "%SILENT%"=="0" (
    echo Launch CraftFtp now? [Y/N]
    choice /c YN /n /m "Select: "
    if errorlevel 2 (
        echo [setup] Done.
    ) else (
        start "" "%INSTALL_DIR%\%BIN_NAME%"
    )
)

exit /b 0
