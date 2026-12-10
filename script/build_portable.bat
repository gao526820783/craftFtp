@echo off
rem ============================================================
rem  CraftFtp Portable Package Builder
rem  Builds a green/portable zip: extract anywhere and run
rem  craftFtp.exe directly - NO install, NO registry writes,
rem  NO Start-menu/desktop shortcuts, NO Program Files.
rem  Output: dist\CraftFtp_Portable.zip
rem ============================================================
setlocal EnableExtensions
cd /d "%~dp0.."

set "PAYLOAD=%TEMP%\craftftp_portable_payload"
set "OUT=dist\CraftFtp_Portable.zip"

rem ---- preflight: built binaries ----
for %%f in (craftFtp.exe askpass.exe) do (
    if not exist "%%f" (
        echo [portable] Missing %%f - run build.bat first.
        exit /b 1
    )
)

rem ---- prepare clean payload dir ----
if exist "%PAYLOAD%" rmdir /s /q "%PAYLOAD%" 2>nul
mkdir "%PAYLOAD%" 2>nul
if errorlevel 1 ( echo [portable] Cannot create payload dir. & exit /b 1 )

rem ---- copy the runtime files (only what the app needs) ----
copy /y craftFtp.exe  "%PAYLOAD%\" >nul 2>&1
copy /y askpass.exe   "%PAYLOAD%\" >nul 2>&1
if errorlevel 1 ( echo [portable] Copy failed. & exit /b 1 )

echo [portable] Zipping...
if exist "%OUT%" del /f /q "%OUT%" 2>nul
powershell -NoProfile -ExecutionPolicy Bypass -Command "Compress-Archive -Path '%PAYLOAD%\*' -DestinationPath '%OUT%' -Force"
if errorlevel 1 ( echo [portable] Compress-Archive failed. & exit /b 1 )

echo [portable] Portable package built: %OUT%
for %%z in ("%OUT%") do echo [portable] Size: %%~zz bytes
exit /b 0
