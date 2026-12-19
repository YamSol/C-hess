@echo off
setlocal EnableExtensions
cd /d "%~dp0"

set "MODE=%~1"
if "%MODE%"=="" set "MODE=run"
if /I "%MODE%"=="run" goto :mode_ok
if /I "%MODE%"=="test" goto :mode_ok
if /I "%MODE%"=="release" goto :mode_ok
if /I "%MODE%"=="clean" goto :mode_ok
echo Usage: run.cmd [run^|test^|release^|clean]
exit /b 2

:mode_ok
call :find_cc
if not errorlevel 1 goto :build
call :download_toolchain
if errorlevel 1 goto :no_toolchain
call :find_cc
if errorlevel 1 goto :no_toolchain

:build
where make >nul 2>nul
if not errorlevel 1 (
    if /I "%MODE%"=="run" (
        call make run
    ) else (
        call make %MODE%
    )
    exit /b %errorlevel%
)

if not exist "nob.exe" (
    "%CC%" -std=c11 -O2 -Wall -Wextra -o nob.exe nob.c
    if errorlevel 1 exit /b 1
)
.\nob.exe %MODE%
exit /b %errorlevel%

:find_cc
set "CC="
where cc >nul 2>nul
if not errorlevel 1 (
    set "CC=cc"
    exit /b 0
)
for %%D in ("%W64DEVKIT_HOME%" "%USERPROFILE%\tools\w64devkit" "%USERPROFILE%\w64devkit" "%LOCALAPPDATA%\w64devkit" "%LOCALAPPDATA%\C-hess\tools\w64devkit" "C:\w64devkit" "%~dp0tools\w64devkit" "%~dp0w64devkit") do (
    if not "%%~D"=="" if exist "%%~D\bin\cc.exe" (
        set "PATH=%%~D\bin;%PATH%"
        set "CC=cc"
        exit /b 0
    )
)
for %%D in ("%W64DEVKIT_HOME%" "%USERPROFILE%\tools\w64devkit" "%USERPROFILE%\w64devkit" "%LOCALAPPDATA%\w64devkit" "%LOCALAPPDATA%\C-hess\tools\w64devkit" "C:\w64devkit" "%~dp0tools\w64devkit" "%~dp0w64devkit") do (
    if not "%%~D"=="" if exist "%%~D\bin\gcc.exe" (
        set "PATH=%%~D\bin;%PATH%"
        set "CC=gcc"
        exit /b 0
    )
)
where gcc >nul 2>nul
if not errorlevel 1 (
    set "CC=gcc"
    exit /b 0
)
exit /b 1

:download_toolchain
echo.
echo No C compiler found. Downloading w64devkit (one-time, ~70 MB)...
set "TOOLS=%LOCALAPPDATA%\C-hess\tools"
if not exist "%TOOLS%" mkdir "%TOOLS%"
set "SFX=%TEMP%\w64devkit-x64-2.12.1.7z.exe"
where curl.exe >nul 2>nul
if errorlevel 1 (
    echo Could not find curl.exe to download w64devkit.
    exit /b 1
)
curl.exe -L --fail --silent --show-error -o "%SFX%" "https://github.com/skeeto/w64devkit/releases/download/v2.12.1/w64devkit-x64-2.12.1.7z.exe"
if errorlevel 1 (
    echo Download failed. Check your internet connection.
    exit /b 1
)
echo Extracting...
"%SFX%" -y "-o%TOOLS%"
if errorlevel 1 (
    echo Extraction failed.
    del "%SFX%" >nul 2>nul
    exit /b 1
)
del "%SFX%" >nul 2>nul
echo w64devkit installed in "%TOOLS%\w64devkit".
exit /b 0

:no_toolchain
echo.
echo C-hess needs a C compiler to build. Install w64devkit:
echo   1. Download: https://github.com/skeeto/w64devkit/releases
echo   2. Extract it so that gcc.exe is at: %USERPROFILE%\tools\w64devkit\bin\gcc.exe
echo   3. Run this file again.
echo.
pause
exit /b 1
