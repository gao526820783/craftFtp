@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cl /nologo /EHsc /Fe:.screenshots\sort_owner_test.exe .screenshots\sort_owner_test.cpp 1>.screenshots\cl.log 2>&1
echo CL_EXIT=%ERRORLEVEL%
.screenshots\sort_owner_test.exe 1>.screenshots\sort_result.txt 2>&1
echo TEST_EXIT=%ERRORLEVEL%
