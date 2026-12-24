@echo off
REM Build + run the std::string probe for MyVector exam5 (ASCII only)
setlocal
set "VSDIR="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "E:\BuildTools\VC\Auxiliary\Build\vcvars64.bat" set "VSDIR=E:\BuildTools"
REM NOTE: VSWHERE must be set OUTSIDE the block below (delay-expansion trap)
if not defined VSDIR if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
)
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~dp0"
cl /nologo /EHsc /utf-8 /std:c++17 /W4 probe_exam5.cpp /Fe:probe_exam5.exe
if not "%errorlevel%"=="0" ( echo [ERROR] compile failed & exit /b 1 )
echo.
.\probe_exam5.exe
