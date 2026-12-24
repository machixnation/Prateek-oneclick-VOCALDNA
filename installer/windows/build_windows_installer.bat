@echo off
setlocal enabledelayedexpansion

set "SCRIPT_DIR=%~dp0"
for %%I in ("%SCRIPT_DIR%..\..") do set "REPO_ROOT=%%~fI"
cd /d "%REPO_ROOT%"

set "BUILD_DIR=build-win"
set "SKIP_BUILD=0"

:parse_args
if "%~1"=="" goto args_done
if /I "%~1"=="--skip-build" set "SKIP_BUILD=1"
if /I "%~1"=="--build-dir" (
    set "BUILD_DIR=%~2"
    shift
)
shift
goto parse_args
:args_done

if "%SKIP_BUILD%"=="0" (
    cmake -B "%BUILD_DIR%" -A x64 -DALCHEMY_COPY_PLUGIN_AFTER_BUILD=OFF -DALCHEMY_BUILD_TESTS=OFF
    if errorlevel 1 exit /b 1
    cmake --build "%BUILD_DIR%" --config Release --parallel
    if errorlevel 1 exit /b 1
)

set "ISCC="
for %%P in (
    "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
    "%ProgramFiles%\Inno Setup 6\ISCC.exe"
    "%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe"
) do (
    if exist %%~P set "ISCC=%%~P"
)
if "%ISCC%"=="" (
    for /f "delims=" %%W in ('where iscc 2^>nul') do set "ISCC=%%W"
)
if "%ISCC%"=="" (
    echo [ERROR] Inno Setup 6 ISCC.exe not found. Download Inno Setup 6 from https://jrsoftware.org/isinfo.php
    exit /b 1
)

"%ISCC%" "/DBuildDir=%REPO_ROOT%\%BUILD_DIR%" "%REPO_ROOT%\installer\windows\Prateek_VOCAL_ALCHEMY.iss"
exit /b %errorlevel%
