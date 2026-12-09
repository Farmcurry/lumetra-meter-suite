@echo off
setlocal
rem ---------------------------------------------------------------------------
rem  Builds ONE folder (and a zip of it) with everything to send:
rem    dist\Lumetra Meter Suite <version>\
rem       READ ME FIRST.txt, Install / Uninstall .bat, the VST3 plug-in,
rem       the standalone app, a screenshot, and Source Code\ (zip of the project)
rem    dist\Lumetra-Meter-Suite-<version>.zip
rem  Run it from this folder after "cmake --build build --config Release".
rem ---------------------------------------------------------------------------
cd /d "%~dp0"
set "VER=1.6.0"
set "ART=build\LumetraMeterSuite_artefacts\Release"
set "NAME=Lumetra Meter Suite %VER%"
set "OUT=dist\%NAME%"
set "ZIP=dist\Lumetra-Meter-Suite-%VER%.zip"

if not exist "%ART%\VST3\Lumetra Meter Suite.vst3\" goto notbuilt
if not exist "%ART%\Standalone\Lumetra Meter Suite.exe" goto notbuilt

echo Collecting files...
if exist dist rmdir /s /q dist
mkdir "%OUT%"
mkdir "%OUT%\Source Code"

rem 1. Plug-in, app, installer, uninstaller, guide
robocopy "%ART%\VST3\Lumetra Meter Suite.vst3" "%OUT%\Lumetra Meter Suite.vst3" /E /NFL /NDL /NJH /NJS /NP >nul
copy /Y "%ART%\Standalone\Lumetra Meter Suite.exe" "%OUT%\" >nul
copy /Y "Distribution\Windows\*.*" "%OUT%\" >nul
if exist "docs\screenshot-1080p.png" copy /Y "docs\screenshot-1080p.png" "%OUT%\Screenshot.png" >nul

rem 2. Source code (everything except build output)
echo Zipping the source code...
powershell -NoProfile -ExecutionPolicy Bypass -Command "Compress-Archive -Path (Get-ChildItem -Force -Exclude 'build','dist','.vs','out').FullName -DestinationPath '%OUT%\Source Code\LumetraMeterSuite-source.zip' -Force"
if errorlevel 1 goto zipfailed

rem 3. One zip of the whole folder
echo Zipping the package...
powershell -NoProfile -ExecutionPolicy Bypass -Command "Compress-Archive -Path '%OUT%' -DestinationPath '%ZIP%' -Force"
if errorlevel 1 goto zipfailed

echo.
echo ============================================================
echo  Ready to send:
echo    Folder: %~dp0%OUT%
echo    Zip:    %~dp0%ZIP%
echo ============================================================
echo.
explorer /select,"%~dp0%ZIP%"
exit /b 0

:notbuilt
echo The plug-in and app haven't been built yet. Run this first:
echo   cmake --build build --config Release --parallel
exit /b 1

:zipfailed
echo Zipping failed. The folder "%OUT%" is complete - you can zip it by hand
echo (right-click ^> Send to ^> Compressed folder).
exit /b 1
