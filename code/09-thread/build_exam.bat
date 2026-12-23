@echo off
REM Build + run the thread-pool / SPSC exam programs (ASCII only)
REM Usage: build_exam.bat pool_exam   |   build_exam.bat spsc_exam
setlocal
if "%~1"=="" ( echo Usage: build_exam.bat ^<pool_exam^|spsc_exam^> & exit /b 1 )

set "VSDIR="
if exist "E:\BuildTools\VC\Auxiliary\Build\vcvars64.bat" set "VSDIR=E:\BuildTools"
REM NOTE: VSWHERE must be set OUTSIDE the block below. Inside ( ... ) the
REM %VSWHERE% expansion happens at parse time (before set runs) -> empty ->
REM cmd tries to run "-latest" itself.
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not defined VSDIR if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
)
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1

cd /d "%~dp0"
cl /nologo -utf-8 /EHsc /W4 /O2 %~1.cpp /Fe:%~1.exe
if errorlevel 1 ( echo [ERROR] compile failed & exit /b 1 )
echo.
.\%~1.exe
