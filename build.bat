@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
rc /nologo /fo craftFtp.res craftFtp.rc
if errorlevel 1 (echo RC_FAILED & exit /b 1)
cl /nologo /O2 /GS- /MT /W3 /Zi /D_CRT_SECURE_NO_WARNINGS /DUNICODE /D_UNICODE /utf-8 /Ithird_party\libssh2\include craftFtp.cpp craftFtp.res /Fe:craftFtp.exe /link /SUBSYSTEM:WINDOWS imm32.lib bcrypt.lib crypt32.lib third_party\libssh2\lib\libssh2.lib /MAP:craftFtp.map
if errorlevel 1 (echo LINK_FAILED & exit /b 1)
REM T-09/T-03: SSH_ASKPASS helper - sftp.exe password auth needs askpass.exe next to the exe.
cl /nologo /O2 /GS- /MT /W3 /D_CRT_SECURE_NO_WARNINGS askpass.c /Fe:askpass.exe /link /SUBSYSTEM:CONSOLE
if errorlevel 1 (echo ASKPASS_FAILED & exit /b 1)
echo BUILD_OK
