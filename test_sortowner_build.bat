@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d D:\craftFtp
cl /nologo /EHsc /Fe:test_sortowner.exe test_sortowner.cpp 1>test_sortowner_cl.log 2>&1
echo CL_EXIT=%ERRORLEVEL%
if exist test_sortowner.exe test_sortowner.exe 1>test_sortowner_out.txt 2>&1
echo TEST_EXIT=%ERRORLEVEL%
