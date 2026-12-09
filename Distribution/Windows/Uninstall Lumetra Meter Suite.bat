@echo off
setlocal
title Uninstall Lumetra Meter Suite

net session >nul 2>&1
if errorlevel 1 goto elevate
goto uninstall

:elevate
echo Asking for administrator permission...
powershell -NoProfile -ExecutionPolicy Bypass -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
exit /b

:uninstall
set "VST3DIR=%CommonProgramFiles%\VST3"
set "APPDIR=%ProgramFiles%\Lumetra Meter Suite"

echo Removing the plug-in, the app and its Start menu entry...
if exist "%VST3DIR%\Lumetra Meter Suite.vst3" rmdir /s /q "%VST3DIR%\Lumetra Meter Suite.vst3"
if exist "%APPDIR%" rmdir /s /q "%APPDIR%"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$l = [Environment]::GetFolderPath('CommonPrograms') + '\Lumetra Meter Suite.lnk'; if (Test-Path -LiteralPath $l) { Remove-Item -LiteralPath $l }"

echo.
echo Lumetra Meter Suite has been removed.
echo (User presets in %%APPDATA%%\Lumetra were left in place.)
echo.
pause
