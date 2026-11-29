@echo off
REM Build + run MyVector second closed-book test (ASCII only)
call "E:\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~dp0"
cl /nologo /EHsc /utf-8 /std:c++17 /W4 myvector_exam2_test.cpp /Fe:myvector_exam2_test.exe
if errorlevel 1 ( echo [ERROR] compile failed & exit /b 1 )
echo.
.\myvector_exam2_test.exe
