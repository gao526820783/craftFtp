@echo off
rem ============================================================
rem  CraftFtp Self-Extracting Installer Header
rem  This file is the header of dist\CraftFtp_Setup.bat.
rem  The payload (a zip) is appended by build_installer.bat
rem  using copy /b.  Running this bat extracts the zip and
rem  launches install.bat.
rem ============================================================
setlocal EnableExtensions
set "WORK=%TEMP%\craftftp_sfx"
if exist "%WORK%" rmdir /s /q "%WORK%" 2>nul
mkdir "%WORK%" 2>nul

rem ---- locate ZIP signature (PK 03 04) in this file ----
powershell -NoProfile -ExecutionPolicy Bypass -Command "$b=[IO.File]::ReadAllBytes('%~f0');$sig=[byte[]]@(0x50,0x4B,0x03,0x04);$i=0;while($i -lt $b.Length-4){if($b[$i]-eq $sig[0] -and $b[$i+1]-eq $sig[1] -and $b[$i+2]-eq $sig[2] -and $b[$i+3]-eq $sig[3]){break};$i++};if($i -ge $b.Length-4){Write-Host '[SFX] payload not found';exit 1};[IO.File]::WriteAllBytes((Join-Path $env:TEMP 'craftftp_sfx\payload.zip'),$b[$i..($b.Length-1)])"
if errorlevel 1 (
    echo [SFX] Failed to extract payload from installer.
    pause
    exit /b 1
)

rem ---- expand the zip ----
powershell -NoProfile -ExecutionPolicy Bypass -Command "Expand-Archive -Path (Join-Path $env:TEMP 'craftftp_sfx\payload.zip') -DestinationPath (Join-Path $env:TEMP 'craftftp_sfx') -Force"
if errorlevel 1 (
    echo [SFX] Failed to expand payload.
    pause
    exit /b 1
)

rem ---- run the actual installer ----
call "%WORK%\install.bat"
exit /b %errorlevel%
