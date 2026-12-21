@echo off
rem The owner's one-click portable build: builds the preset (default msvc-release, no tests), then scripts\package.py
rem assembles local\dist\<port>\ (supra.exe, supra.ini, README.txt, LICENSE, THIRD_PARTY_NOTICES.txt) and
rem local\dist\<port>-<version>-win64.zip, after checking that no game data, BIOS or save is in them.
rem Usage: scripts\package.cmd [preset]
setlocal
set "PRESET=%~1"
if "%PRESET%"=="" set "PRESET=msvc-release"
cd /d "%~dp0.." || exit /b 1
call scripts\build.cmd %PRESET% build || exit /b 1
py -I scripts\package.py --preset %PRESET% || exit /b 1
