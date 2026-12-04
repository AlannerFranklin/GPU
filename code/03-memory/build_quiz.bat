@echo off
REM Build + run the pointer-declaration quiz (ASCII only).
REM Compiler auto-detected so the same script works on both machines.
setlocal

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSDIR="

REM Home machine: VS 2022 Build Tools
if exist "E:\BuildTools\VC\Auxiliary\Build\vcvars64.bat" set "VSDIR=E:\BuildTools"

REM Fallback: whatever vswhere finds (office machine: VS 2026)
if not defined VSDIR if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
)

if not defined VSDIR (
    echo [ERROR] MSVC not found.
    exit /b 1
)

call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~dp0"

cl /nologo /EHsc /utf-8 /std:c++17 ptr_quiz.cpp /Fe:ptr_quiz.exe
if not "%errorlevel%"=="0" (
    echo [ERROR] compile failed
    exit /b 1
)

echo.
.\ptr_quiz.exe
