@echo off
rem ============================================================
rem  CraftFtp Installer Builder
rem  Packs craftFtp.exe + install.bat + uninstall.bat into a
rem  self-extracting installer (dist\CraftFtp_Setup.bat).
rem  Uses PowerShell (Compress-Archive) + copy /b.
rem  Usage: build_installer.bat
rem ============================================================
setlocal EnableExtensions EnableDelayedExpansion

rem ---- project root (this script lives in script\) ----
set "ROOT=%~dp0.."
for %%i in ("%ROOT%") do set "ROOT=%%~fi"

set "SRC_EXE=%ROOT%\craftFtp.exe"
set "SRC_ASKPASS=%ROOT%\askpass.exe"
set "SCRIPT_DIR=%ROOT%\script"
set "DIST_DIR=%ROOT%\dist"
set "PAYLOAD_DIR=%TEMP%\craftftp_payload"
set "ZIP_FILE=%TEMP%\craftftp_payload.zip"
set "HEADER=%SCRIPT_DIR%\sfx_header.bat"
set "OUT_EXE=%DIST_DIR%\CraftFtp_Setup.bat"

echo ============================================================
echo   CraftFtp Installer Builder
echo ============================================================
echo Project root: %ROOT%
echo Output      : %OUT_EXE%
echo.

if not exist "%SRC_EXE%" (
    echo [build] ERROR: main exe not found: %SRC_EXE%
    echo [build] Run build.bat first.
    exit /b 1
)
if not exist "%SRC_ASKPASS%" (
    echo [build] ERROR: askpass helper not found: %SRC_ASKPASS%
    echo [build] Run build.bat first. It builds askpass.exe for SFTP password auth.
    exit /b 1
)
if not exist "%HEADER%" (
    echo [build] ERROR: sfx header not found: %HEADER%
    exit /b 1
)
if not exist "%DIST_DIR%" mkdir "%DIST_DIR%"

rem ---- prepare payload ----
if exist "%PAYLOAD_DIR%" rmdir /s /q "%PAYLOAD_DIR%"
mkdir "%PAYLOAD_DIR%" 2>nul
copy /y "%SRC_EXE%" "%PAYLOAD_DIR%\craftFtp.exe" >nul 2>&1
copy /y "%SRC_ASKPASS%" "%PAYLOAD_DIR%\askpass.exe" >nul 2>&1
copy /y "%SCRIPT_DIR%\install.bat" "%PAYLOAD_DIR%\install.bat" >nul 2>&1
copy /y "%SCRIPT_DIR%\uninstall.bat" "%PAYLOAD_DIR%\uninstall.bat" >nul 2>&1

echo [build] payload files:
dir /b "%PAYLOAD_DIR%"
echo.

rem ---- zip the payload ----
if exist "%ZIP_FILE%" del /q "%ZIP_FILE%"
powershell -NoProfile -ExecutionPolicy Bypass -Command "Compress-Archive -Path (Join-Path $env:TEMP 'craftftp_payload\*') -DestinationPath (Join-Path $env:TEMP 'craftftp_payload.zip') -CompressionLevel Optimal -Force"
if errorlevel 1 (
    echo [build] Compress-Archive failed.
    exit /b 1
)
if not exist "%ZIP_FILE%" (
    echo [build] ERROR: zip not created.
    exit /b 1
)
for %%f in ("%ZIP_FILE%") do echo [build] zip size: %%~zf bytes

rem ---- assemble self-extracting installer ----
if exist "%OUT_EXE%" del /q "%OUT_EXE%"
copy /b "%HEADER%" + "%ZIP_FILE%" "%OUT_EXE%" >nul 2>&1
if errorlevel 1 (
    echo [build] failed to assemble installer.
    exit /b 1
)

rem ---- verify installer ----
if not exist "%OUT_EXE%" (
    echo [build] ERROR: installer not created: %OUT_EXE%
    exit /b 1
)

echo.
echo ============================================================
echo   [build] SUCCESS
echo   Installer: %OUT_EXE%
echo ============================================================
for %%f in ("%OUT_EXE%") do echo   Size: %%~zf bytes
echo.
echo   Double-click the installer to install CraftFtp.
echo.

rem ---- cleanup ----
if exist "%PAYLOAD_DIR%" rmdir /s /q "%PAYLOAD_DIR%"
if exist "%ZIP_FILE%" del /q "%ZIP_FILE%"

exit /b 0
