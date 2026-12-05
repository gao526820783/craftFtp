@echo off
rem ============================================================
rem  CraftFtp Cleanup Script
rem  Deletes temporary/debug files from the project root.
rem  SAFE: never deletes source (.cpp/.rc/.inc/.manifest/.ico),
rem        main exe (craftFtp.exe), config, or the script/ and
rem        dist/ deliverables.
rem  Usage: cleanup.bat [--force]
rem    --force  delete without asking for confirmation
rem ============================================================
setlocal EnableExtensions EnableDelayedExpansion

rem ---- project root (this script lives in script\) ----
set "ROOT=%~dp0.."
for %%i in ("%ROOT%") do set "ROOT=%%~fi"
cd /d "%ROOT%" || ( echo [clean] ERROR: cannot cd to %ROOT% & exit /b 1 )

set "FORCE=0"
for %%a in (%*) do if /i "%%a"=="--force" set "FORCE=1"

echo ============================================================
echo   CraftFtp Cleanup
echo   Root: %ROOT%
echo ============================================================
echo.

rem ============================================================
rem  PASS 1: scan and list what will be deleted
rem ============================================================
set "COUNT=0"

echo [scan] Temporary files:
for /f "delims=" %%f in ('dir /b /a-d "_*" 2^>nul') do (
    echo   - %%f
    set /a COUNT+=1
)

echo.
echo [scan] Build artifacts (.obj/.map/.res/.ilk/.pdb):
for %%e in (obj map res ilk pdb) do (
    for /f "delims=" %%f in ('dir /b *.%%e 2^>nul') do (
        echo   - %%f
        set /a COUNT+=1
    )
)

echo.
echo [scan] Test executables (main exe craftFtp.exe is KEPT):
for %%e in (_tp2.exe askpass.exe tls_probe.exe tls_renego_repro.exe tlsprobe.exe tlsprobe2.exe craftFtp5.exe) do (
    if exist "%%e" (
        echo   - %%e
        set /a COUNT+=1
    )
)

echo.
echo [scan] Temporary directories:
for /d %%d in ("_*") do (
    echo   - %%d
    set /a COUNT+=1
)

echo.
echo [scan] Total items to delete: %COUNT%
echo.

if "%COUNT%"=="0" (
    echo [clean] Nothing to clean. Project is already clean.
    exit /b 0
)

rem ============================================================
rem  PASS 2: confirm
rem ============================================================
if "%FORCE%"=="0" (
    echo WARNING: This will delete the files listed above.
    echo           Source files and deliverables will NOT be touched.
    echo.
    choice /c YN /n /m "Proceed with cleanup? [Y/N]: "
    if errorlevel 2 (
        echo.
        echo [clean] Cancelled by user.
        exit /b 0
    )
)

rem ============================================================
rem  PASS 3: delete
rem ============================================================
echo.
echo [clean] Deleting temporary files...
set "DELETED=0"

for /f "delims=" %%f in ('dir /b /a-d "_*" 2^>nul') do (
    del /q "%%f" 2>nul && set /a DELETED+=1
)
for %%e in (obj map res ilk pdb) do (
    for /f "delims=" %%f in ('dir /b *.%%e 2^>nul') do (
        del /q "%%f" 2>nul && set /a DELETED+=1
    )
)
for %%e in (_tp2.exe askpass.exe tls_probe.exe tls_renego_repro.exe tlsprobe.exe tlsprobe2.exe craftFtp5.exe) do (
    if exist "%%e" del /q "%%e" 2>nul && set /a DELETED+=1
)
for /d %%d in ("_*") do (
    rmdir /s /q "%%d" 2>nul && set /a DELETED+=1
)

echo [clean] Deleted %DELETED% items.

rem ============================================================
rem  PASS 4: verify key files still present
rem ============================================================
echo.
echo [verify] Key files kept:
set "KEEP_OK=1"
for %%f in (craftFtp.cpp craftFtp.rc craftFtp.manifest app.ico build.bat craftFtp.exe) do (
    if exist "%%f" (
        echo   [OK] %%f
    ) else (
        echo   [MISSING] %%f
        set "KEEP_OK=0"
    )
)
echo.
if "!KEEP_OK!"=="1" (
    echo [clean] Cleanup complete. All source files preserved.
) else (
    echo [clean] WARNING: some key files missing! Check above.
)

exit /b 0
