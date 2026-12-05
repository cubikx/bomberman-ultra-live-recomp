@echo off
rem Configure and build with clang-cl + Ninja inside the Visual Studio build environment.
rem usage: build.cmd [Release|Debug] [x64|arm64]
rem   x64 (default) builds into build\clang-<config>.
rem   arm64 builds a Windows on ARM64 exe into build\clang-<config>-arm64, natively on an ARM64 PC
rem   or cross-compiled on an x64 PC; it needs Visual Studio's "MSVC ARM64 build tools" component.
setlocal
set CONFIG=%1
if "%CONFIG%"=="" set CONFIG=Release
set ARCH=%2
if "%ARCH%"=="" set ARCH=x64
if /i not "%ARCH%"=="x64" if /i not "%ARCH%"=="arm64" (echo Unknown architecture "%ARCH%": use x64 or arm64. & exit /b 1)

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "delims=" %%i in ('call "%VSWHERE%" -latest -products * -property installationPath') do set "VSDIR=%%i"
set "VCVARS=%VSDIR%\VC\Auxiliary\Build"

set BUILD=build\clang-%CONFIG%
set TARGET_ARGS=
if /i "%ARCH%"=="x64" (
	call "%VCVARS%\vcvars64.bat" >nul || exit /b 1
) else (
	call :arm64_env || exit /b 1
	set BUILD=build\clang-%CONFIG%-arm64
	set "TARGET_ARGS=-DCMAKE_C_COMPILER_TARGET=aarch64-pc-windows-msvc -DCMAKE_CXX_COMPILER_TARGET=aarch64-pc-windows-msvc"
)

set CLANG_CL=clang-cl
where clang-cl >nul 2>nul || set "CLANG_CL=%ProgramFiles%\LLVM\bin\clang-cl.exe"

rem configure every time (cheap) so the compiler choice for C and C++ always matches
cmake -S . -B %BUILD% -G Ninja -DCMAKE_BUILD_TYPE=%CONFIG% "-DCMAKE_C_COMPILER=%CLANG_CL%" "-DCMAKE_CXX_COMPILER=%CLANG_CL%" %TARGET_ARGS% || exit /b 1
cmake --build %BUILD% || exit /b 1

rem The exe looks for game\ and user\ beside itself; in the build folder those are
rem junctions to this folder's NPUB30051\ (game data) and user\ folders.
if not exist "%~dp0user" mkdir "%~dp0user"
if not exist "%BUILD%\game" mklink /J "%BUILD%\game" "%~dp0NPUB30051" >nul || exit /b 1
if not exist "%BUILD%\user" mklink /J "%BUILD%\user" "%~dp0user" >nul || exit /b 1
rem live\ holds the optional Bomberman LIVE files (tools\media\make_live.py); linked even
rem while empty, so files made after this build are found
if not exist "%~dp0live" mkdir "%~dp0live"
if not exist "%BUILD%\live" mklink /J "%BUILD%\live" "%~dp0live" >nul || exit /b 1
exit /b 0

rem ARM64 environment: the native ARM64 tools on an ARM64 PC, the x64-hosted cross tools
rem otherwise (they also run under emulation on an ARM64 PC).
:arm64_env
set HOST=%PROCESSOR_ARCHITECTURE%
if defined PROCESSOR_ARCHITEW6432 set HOST=%PROCESSOR_ARCHITEW6432%
if /i "%HOST%"=="ARM64" if exist "%VCVARS%\vcvarsarm64.bat" (
	call "%VCVARS%\vcvarsarm64.bat" >nul
	exit /b
)
if exist "%VCVARS%\vcvarsamd64_arm64.bat" (
	call "%VCVARS%\vcvarsamd64_arm64.bat" >nul
	exit /b
)
echo The ARM64 build needs Visual Studio's "MSVC ARM64 build tools" component
echo (Microsoft.VisualStudio.Component.VC.Tools.ARM64). Add it with the Visual Studio Installer.
exit /b 1
