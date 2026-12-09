@echo off
setlocal enabledelayedexpansion

echo Checking dependencies...

if not exist "libs\MemProcFS\vmmdll.h" (
    echo [ERROR] MemProcFS not found in libs\MemProcFS.
    echo         Run setup_dependencies.py or download it manually.
    exit /b 1
)

if not exist "libs\unicorn\include\unicorn\unicorn.h" (
    echo [ERROR] Unicorn headers not found in libs\unicorn\include.
    echo         Download Unicorn and extract it to libs\unicorn.
    exit /b 1
)

rem --- Locate the MSVC toolchain (MinGW is not supported: vmm.lib and
rem --- unicorn.lib are MSVC binaries).
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSPATH="
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
)
if defined VSPATH if exist "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul

where cl >nul 2>&1
if errorlevel 1 (
    echo [ERROR] MSVC compiler not found.
    echo         Run this from a "x64 Native Tools Command Prompt for VS" window.
    exit /b 1
)

rem --- Locate CMake / Ninja, falling back to the CLion bundles.
set "CMAKE=cmake"
where cmake >nul 2>&1 || set "CMAKE=%LOCALAPPDATA%\Programs\CLion\bin\cmake\win\x64\bin\cmake.exe"

set "NINJA=%LOCALAPPDATA%\Programs\CLion\bin\ninja\win\x64"
if exist "%NINJA%\ninja.exe" set "PATH=%NINJA%;%PATH%"

echo Configuring...
"%CMAKE%" -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 (
    echo [ERROR] CMake configuration failed.
    exit /b 1
)

echo Building...
"%CMAKE%" --build build
if errorlevel 1 (
    echo [ERROR] Build failed.
    exit /b 1
)

echo.
echo [SUCCESS] Built build\ArcRaidersRadar.exe
endlocal
