@echo off
rem TapLite Build: benoetigt llvm-mingw (UCRT, x86_64) unter toolchain\
rem Aufruf: build.cmd        -> Release\TapLite.exe
rem         build.cmd bench  -> zusaetzlich build\TapLite_bench.exe (nur Benchmark, mit --total=/--browser)
setlocal
set T=%~dp0toolchain\llvm-mingw-20261202-ucrt-x86_64\bin
set F=-std=c++17 -Os -flto -municode -mwindows -static -fno-exceptions -fno-rtti -Wall -Wextra -Wl,--gc-sections -s
if not exist "%~dp0build" mkdir "%~dp0build"
if not exist "%~dp0Release" mkdir "%~dp0Release"
"%T%\x86_64-w64-mingw32-windres.exe" "%~dp0src\taplite.rc" -O coff -o "%~dp0build\res.o" || exit /b 1
"%T%\clang++.exe" %F% "%~dp0src\taplite.cpp" "%~dp0build\res.o" -o "%~dp0Release\TapLite.exe" -ldwmapi -lgdi32 -luser32 -lshcore || exit /b 1
for %%F in ("%~dp0Release\TapLite.exe") do echo OK: %%~zF Bytes
if /i "%1"=="bench" "%T%\clang++.exe" %F% -DTL_BENCH "%~dp0src\taplite.cpp" "%~dp0build\res.o" -o "%~dp0build\TapLite_bench.exe" -ldwmapi -lgdi32 -luser32 -lshcore || exit /b 1
