@echo off
rem Builds build\peek.exe and runs the tests. Needs Visual Studio 2022 (or its Build Tools) with C++.
setlocal
set "VS=%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools"
if not exist "%VS%" for %%e in (Community Professional Enterprise) do if exist "%ProgramFiles%\Microsoft Visual Studio\2022\%%e" set "VS=%ProgramFiles%\Microsoft Visual Studio\2022\%%e"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || (echo Visual Studio C++ tools not found & exit /b 1)
cd /d "%~dp0.."
set "NINJA=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_MAKE_PROGRAM=%NINJA%" -DCMAKE_CXX_COMPILER=cl >build-configure.log 2>&1 || (type build-configure.log & exit /b 1)
move /y build-configure.log build\configure.log >nul
cmake --build build || exit /b 1
build\tests.exe || exit /b 1
where python >nul 2>nul && (python scripts\check-design.py || exit /b 1)
