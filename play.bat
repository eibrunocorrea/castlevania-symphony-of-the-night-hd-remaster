@echo off
rem Opens the game on Windows. Two clicks, or from a terminal:
rem
rem   play.bat "D:\path\to\your\game.cue"     the first time
rem   play.bat                                from then on
rem
rem The game is built by play.sh, the same script as on macOS and Linux, and it
rem has the options too: play.bat --help. That needs tools that Windows does not
rem have, and this file gets them from MSYS2 (https://www.msys2.org). They are
rem all in one folder, C:\sotn-msys2, and nothing else is installed: to take them
rem away, delete it. To have it in another place, write that in SOTN_MSYS2. MSYS2
rem asks for a short name there, without spaces nor accents.
setlocal DisableDelayedExpansion
set "here=%~dp0"
set "here=%here:\=/%"
if not defined SOTN_MSYS2 set "SOTN_MSYS2=%SystemDrive%\sotn-msys2"
set "bash=%SOTN_MSYS2%\msys64\usr\bin\bash.exe"
set MSYSTEM=CLANG64
set CHERE_INVOKING=1
set MSYS2_PATH_TYPE=minimal

if "%~d0"=="\\" (
    echo This folder is in another computer. Copy it to a disk of this one.
    goto stopped
)
fc /b "%~dp0scripts\windows-packages.txt" "%SOTN_MSYS2%\msys64\sotn-packages.txt" >nul 2>nul || call :tools || goto stopped

rem in a single line, because --update may write this file again
"%bash%" -l "%here%play.sh" %* && exit /b 0 || (pause & exit /b 1)

:tools
set release=2026-12-16
set file=msys2-base-x86_64-20261216.sfx.exe
set sum=a05733f07e50a41649316ed7d850f50ecaf1750b2a1bfba3fd31f9d9dfe41024
echo First, the tools that build the game. It is a download of 0.5 GB, and they
echo take 2.5 GB in %SOTN_MSYS2%
echo.
if exist "%SOTN_MSYS2%\msys64\sotn-base.txt" goto packages
if not exist "%SOTN_MSYS2%\" mkdir "%SOTN_MSYS2%"
if not exist "%SOTN_MSYS2%\" (
    echo That folder cannot be made. Write another one in SOTN_MSYS2, for example
    echo set SOTN_MSYS2=D:\sotn-msys2
    exit /b 1
)
echo 1 of 3: downloading MSYS2...
curl.exe -fL --retry 3 --progress-bar -o "%SOTN_MSYS2%\%file%" "https://github.com/msys2/msys2-installer/releases/download/%release%/%file%"
if errorlevel 1 (
    echo The download stopped. Is there a connection to the internet?
    exit /b 1
)
certutil -hashfile "%SOTN_MSYS2%\%file%" SHA256 | find /i "%sum%" >nul
if errorlevel 1 (
    echo The file did not arrive whole.
    del "%SOTN_MSYS2%\%file%"
    exit /b 1
)
echo 2 of 3: unpacking it, which takes a minute or two...
"%SOTN_MSYS2%\%file%" -y "-o%SOTN_MSYS2%" >nul
if errorlevel 1 goto toolsfailed
rem the first time it opens, it writes a lot about the keys of its packages
"%bash%" -lc "exit 0" >"%SOTN_MSYS2%\log.txt" 2>&1
if errorlevel 1 goto toolsfailed
echo done>"%SOTN_MSYS2%\msys64\sotn-base.txt"
del "%SOTN_MSYS2%\%file%"
:packages
echo 3 of 3: getting the compilers...
rem the first time it may update itself, and then it closes before the end
"%bash%" -l "%here%scripts/windows-tools.sh" update
"%bash%" -l "%here%scripts/windows-tools.sh" update
if errorlevel 1 goto toolsfailed
"%bash%" -l "%here%scripts/windows-tools.sh" install
if errorlevel 1 goto toolsfailed
echo.
exit /b 0

:toolsfailed
echo.
echo It did not work. What is written above says why.
exit /b 1

:stopped
echo.
echo Open play.bat again to go on from here. If it fails again, open an issue at
echo https://github.com/eibrunocorrea/castlevania-symphony-of-the-night-hd-remaster/issues
echo.
pause
exit /b 1
