@echo off
rem Configure, build and test one preset from a Visual Studio build environment.
rem Usage: scripts\build.cmd [preset] [mode] [extra ctest arguments, quoted]   (default msvc-release, changed)
rem Presets: msvc-debug msvc-release
rem Modes (CLAUDE.md, Tests; scripts\select_tests.py does the selection):
rem   changed        (default) the quick tier plus the tests of the areas the change can reach
rem   quick          the quick tier only: seconds, between edits
rem   area:a+b       the quick tier plus every test of those areas (cd app)
rem   full           every test: once per gate on the final tree (the command must carry the marker gate-run)
rem   build          configure and build, no tests
rem   target:<name>  configure and build that one target only (going on past errors), no tests
setlocal
set "PRESET=%~1"
if "%PRESET%"=="" set "PRESET=msvc-release"
set "MODE=%~2"
if "%MODE%"=="" set "MODE=changed"
rem cl prints its /showIncludes lines in the language of Windows and encodes them in the console's code page.
rem CMake records the prefix it saw at configure time and Ninja strips lines by it, so a configure and a build
rem under different code pages record no header dependencies (Kamata D1844). Fix both for every step.
set "VSLANG=1033"
chcp 65001 >nul
set "VSROOT=%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools"
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0.." || exit /b 1
cmake --preset %PRESET% || exit /b 1
rem target:<name> builds that one target, going on past errors (tools/port/port_queue.py check: spe_draft_check).
if /i "%MODE:~0,7%"=="target:" goto target
cmake --build --preset %PRESET% || exit /b 1
if /i "%MODE%"=="build" exit /b 0
if not defined CTEST_PARALLEL_LEVEL set "CTEST_PARALLEL_LEVEL=%NUMBER_OF_PROCESSORS%"
set "EXTRA=%~3"
echo build.cmd: %PRESET% tests in mode %MODE%
if defined EXTRA (
  py -I scripts\select_tests.py --run --preset %PRESET% --mode "%MODE%" -- "%EXTRA%" || exit /b 1
) else (
  py -I scripts\select_tests.py --run --preset %PRESET% --mode "%MODE%" || exit /b 1
)
exit /b 0

:target
cmake --build --preset %PRESET% --target %MODE:~7% -- -k 0
exit /b %ERRORLEVEL%
