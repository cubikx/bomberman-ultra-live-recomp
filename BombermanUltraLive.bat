@echo off
rem Sets up and starts Bomberman ULTRA LIVE! from your own copy of the game, in one program.
rem RecompLauncher runs it (see recomplauncher.json); you can run it yourself too.
rem
rem   BombermanUltraLive.bat --prepare --game=<NPUB30051 folder or .pkg> [--install-tools] [--xbox360=<folder or LIVE package>] [--live-voice]
rem       Copies the game files you need into the data folder, recompiles the game code and builds the
rem       game there (5 to 15 minutes the first time). Run again after an update: it only does what
rem       changed, and prints "progress 1 Already built" when nothing did. Details: tools\launcher\setup.ps1.
rem   BombermanUltraLive.bat [--play] [game options]
rem       Starts the built game. With log_file = on in settings.ini, its messages go to
rem       logs\bomberman.log in the data folder.
rem
rem The data folder is RECOMPLAUNCHER_DATA when RecompLauncher starts this, else recompdata\ here.
setlocal EnableExtensions
set "DATA=%RECOMPLAUNCHER_DATA%"
if "%DATA%"=="" set "DATA=%~dp0recompdata"

if /i not "%~1"=="--prepare" goto play
rem Windows PowerShell finds its own modules only without a PSModulePath from PowerShell 7
set "PSModulePath="
powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%~dp0tools\launcher\setup.ps1" %*
exit /b %ERRORLEVEL%

:play

rem --play is optional; everything after it goes to the game as it is
set "EXTRA="
:args
if "%~1"=="" goto run
if /i not "%~1"=="--play" set EXTRA=%EXTRA% %1
shift
goto args

:run
set "EXE=%DATA%\build\bomberman.exe"
if not exist "%EXE%" (
	echo Bomberman ULTRA LIVE! isn't built yet. Run: BombermanUltraLive.bat --prepare --game=^<your NPUB30051 folder^>
	exit /b 120
)
if not exist "%DATA%\game\USRDIR\EBOOT.elf" (
	echo The game files are missing from %DATA%\game. Run the --prepare step again with your copy of the game.
	exit /b 120
)

rem with log_file = on the game writes bomberman.log there, keeping the last five as .1 to .5
"%EXE%" --game "%DATA%\game" --user "%DATA%\user" --live "%DATA%\live" --log "%DATA%\logs\bomberman.log" %EXTRA%
exit /b %ERRORLEVEL%
