@echo off
setlocal
title Install Lumetra Meter Suite

rem ---------------------------------------------------------------------------
rem  Installs Lumetra Meter Suite for all users of this computer:
rem    VST3 plug-in  -> C:\Program Files\Common Files\VST3\
rem    Standalone    -> C:\Program Files\Lumetra Meter Suite\  (+ Start menu entry)
rem  Needs administrator rights; it asks for them automatically.
rem ---------------------------------------------------------------------------

net session >nul 2>&1
if errorlevel 1 goto elevate
goto install

:elevate
echo Asking for administrator permission...
powershell -NoProfile -ExecutionPolicy Bypass -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
exit /b

:install
set "SRC=%~dp0"
set "VST3DIR=%CommonProgramFiles%\VST3"
set "APPDIR=%ProgramFiles%\Lumetra Meter Suite"
set "PLUGIN=Lumetra Meter Suite.vst3"
set "APP=Lumetra Meter Suite.exe"

if not exist "%SRC%%PLUGIN%\" goto missing

echo.
echo Installing the VST3 plug-in to:
echo   %VST3DIR%\%PLUGIN%
if not exist "%VST3DIR%" mkdir "%VST3DIR%"
if exist "%VST3DIR%\%PLUGIN%" rmdir /s /q "%VST3DIR%\%PLUGIN%"
robocopy "%SRC%%PLUGIN%" "%VST3DIR%\%PLUGIN%" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 goto copyfailed

if not exist "%SRC%%APP%" goto skipapp
echo.
echo Installing the standalone app to:
echo   %APPDIR%
if not exist "%APPDIR%" mkdir "%APPDIR%"
copy /Y "%SRC%%APP%" "%APPDIR%\" >nul
if errorlevel 1 goto copyfailed
powershell -NoProfile -ExecutionPolicy Bypass -Command "$s = (New-Object -ComObject WScript.Shell).CreateShortcut([Environment]::GetFolderPath('CommonPrograms') + '\Lumetra Meter Suite.lnk'); $s.TargetPath = '%APPDIR%\%APP%'; $s.Save()"
:skipapp

rem Files that came from a download/zip are "blocked" by Windows; unblock the installed copies.
powershell -NoProfile -ExecutionPolicy Bypass -Command "Get-ChildItem -LiteralPath '%VST3DIR%\%PLUGIN%' -Recurse -File | Unblock-File; if (Test-Path -LiteralPath '%APPDIR%\%APP%') { Unblock-File -LiteralPath '%APPDIR%\%APP%' }"

echo.
echo ============================================================
echo  Lumetra Meter Suite is installed.
echo  In your DAW, re-scan VST3 plug-ins, then add
echo  "Lumetra Meter Suite" to the master bus.
echo  The standalone app is in the Start menu.
echo ============================================================
echo.
pause
exit /b 0

:missing
echo.
echo ERROR: "%PLUGIN%" was not found next to this installer.
echo Unzip the WHOLE package first, then run the installer from the unzipped folder.
echo.
pause
exit /b 1

:copyfailed
echo.
echo ERROR: copying failed. Close all DAWs and the Lumetra app, then run the installer again.
echo.
pause
exit /b 1
