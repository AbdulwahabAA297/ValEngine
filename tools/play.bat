@echo off
rem Opens the game from its own folder, "play", so that building and testing never touch the one being played.
rem play\next is what tools\dev.ps1 publish left ready: it goes in here, when the game is not open.
rem The update button of the game passes "wait": the game is closing, so give it up to 20 seconds.
setlocal
cd /d "%~dp0.." || exit /b 1
rem in the project folder, local\play-folder.txt says where the game is played: these files only open that one
set player=
if exist local\play-folder.txt set /p player=<local\play-folder.txt
if defined player if exist "%player%\tools\play.bat" (
  call "%player%\tools\play.bat" %*
  exit /b
)
if not exist play mkdir play
if not exist play\settings.ini if exist build\Release\settings.ini copy /y build\Release\settings.ini play\ >nul
if not exist play\next goto open
set tries=0
:free
if not exist play\ValEngine.exe goto update
2>nul (>>play\ValEngine.exe echo off) && goto update
if not "%~2"=="wait" goto open
set /a tries+=1
if %tries% gtr 20 goto open
ping -n 2 127.0.0.1 >nul
goto free
:update
if exist play\next\data robocopy play\next\data data /e /r:2 /w:1 >nul
if errorlevel 8 goto open
robocopy play\next\app play /e /r:2 /w:1 >nul
if errorlevel 8 goto open
rem everything is in its place: what is left here is only the copy
rmdir /s /q play\next
:open
set game=play\ValEngine.exe
if not exist %game% set game=build\Release\ValEngine.exe
if not exist %game% (
  echo The game is not built yet. README.md says how, in "Build".
  pause
  exit /b 1
)
rem no map: the main menu
set map=%~1
if not defined map set map=Menu
start "" "%cd%\%game%" --map "%cd%\data\%map%.map"
