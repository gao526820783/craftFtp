@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
rem ---- resources ----
rc /nologo /fo craftFtp.res craftFtp.rc
if errorlevel 1 (echo RC_FAILED & exit /b 1)
rem ---- bundled zlib (MODE-Z compressed transfer) ----
pushd "%~dp0third_party\zlib\zlib-1.3.1"
cl /nologo /c /O2 /MT /D_CRT_SECURE_NO_WARNINGS adler32.c crc32.c deflate.c inflate.c inffast.c inftrees.c trees.c zutil.c /Fo:..\ >nul 2>&1
if errorlevel 1 (echo ZLIB_FAILED & popd & exit /b 1)
popd
rem ---- main exe (static /MT, no VC redist needed) ----
cl /nologo /O2 /GS- /MT /W3 /Zi /D_CRT_SECURE_NO_WARNINGS /DUNICODE /D_UNICODE /utf-8 ^
  /Ithird_party\libssh2\include /Ithird_party\zlib\zlib-1.3.1 ^
  craftFtp.cpp craftFtp.res /Fe:craftFtp.exe /link /SUBSYSTEM:WINDOWS ^
  imm32.lib bcrypt.lib crypt32.lib third_party\libssh2\lib\libssh2.lib ^
  third_party\zlib\adler32.obj third_party\zlib\crc32.obj third_party\zlib\deflate.obj ^
  third_party\zlib\inffast.obj third_party\zlib\inflate.obj third_party\zlib\inftrees.obj ^
  third_party\zlib\trees.obj third_party\zlib\zutil.obj /MAP:craftFtp.map
if errorlevel 1 (echo LINK_FAILED & exit /b 1)
rem T-09/T-03: SSH_ASKPASS helper - SFTP password auth needs askpass.exe next to the exe.
cl /nologo /O2 /GS- /MT /W3 /D_CRT_SECURE_NO_WARNINGS askpass.c /Fe:askpass.exe /link /SUBSYSTEM:CONSOLE
if errorlevel 1 (echo ASKPASS_FAILED & exit /b 1)
echo BUILD_OK
