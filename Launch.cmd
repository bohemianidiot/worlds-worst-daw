@echo off
rem Double-click to open The World's Worst DAW. It first builds whatever changed (the Release build, so it runs fast
rem and leaves Visual Studio's Debug build alone), then opens the app and closes this window. If the build fails, the
rem window stays open with the error. Anything after the name is passed to the app, e.g. --settings=<folder>.
title The World's Worst DAW
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" -Config Release
if errorlevel 1 (
    echo.
    echo The build failed, so the app didn't open. The error is above.
    pause
    exit /b 1
)
start "" "%~dp0build\release\src\WorldsWorstDAW_artefacts\Release\WorldsWorstDAW.exe" %*
