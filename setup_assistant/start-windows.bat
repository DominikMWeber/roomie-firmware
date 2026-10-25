@echo off
rem Starts the roomie assistant on Windows. Installs uv first if it's missing;
rem uv then fetches Python and the dependencies (pinned in uv.lock) on the first run.
setlocal
cd /d "%~dp0"
title roomie-Assistent

rem Windows on ARM: cryptography (needed by esptool) has no win_arm64 wheel,
rem so run an emulated x64 Python instead of letting uv try to compile it.
if /i "%PROCESSOR_ARCHITECTURE%"=="ARM64" set "UV_PYTHON=cpython-3.12-windows-x86_64-none"

set "UV=uv"
where uv >nul 2>nul && goto run
rem Where the uv installer puts uv. It isn't added to PATH (UV_NO_MODIFY_PATH),
rem this script finds it on its own.
set "UV=%USERPROFILE%\.local\bin\uv.exe"
if exist "%UV%" goto run

echo uv wird installiert ... / Installing uv ...
set "UV_NO_MODIFY_PATH=1"
powershell -NoProfile -ExecutionPolicy Bypass -Command "irm https://astral.sh/uv/install.ps1 | iex"
set "UV_NO_MODIFY_PATH="
if exist "%UV%" goto run
echo.
echo uv konnte nicht installiert werden (Internetverbindung?).
echo Could not install uv (internet connection?).
pause
exit /b 1

:run
"%UV%" run --frozen --no-dev roomie-assistant %*
set "RC=%ERRORLEVEL%"
rem Keep the window open if uv itself failed (e.g. no internet on the first run).
rem 1 = the assistant crashed (it already waited for ENTER), 130 = CTRL+C.
if not "%RC%"=="0" if not "%RC%"=="1" if not "%RC%"=="130" pause
exit /b %RC%
