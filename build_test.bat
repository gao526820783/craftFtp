@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cl /nologo /O2 /Ithird_party\libssh2\include scratch\libssh2_test.c /Fe:scratch\libssh2_test.exe /link third_party\libssh2\lib\libssh2.lib ws2_32.lib
echo CL_TEST_EXIT=%ERRORLEVEL%
