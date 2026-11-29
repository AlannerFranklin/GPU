@echo off
REM Build + run the pointer sizeof experiment (ASCII only)
call "E:\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~dp0"
cl /nologo /EHsc /utf-8 /std:c++17 ptr_sizeof.cpp /Fe:ptr_sizeof.exe
if errorlevel 1 exit /b 1
echo.
.\ptr_sizeof.exe
