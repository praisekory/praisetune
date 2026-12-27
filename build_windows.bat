@echo off
REM Builds PraiseTune.vst3 on Windows.
REM Needs: Visual Studio 2022 (or Build Tools) with "Desktop development with C++", CMake, Git.
cd /d "%~dp0"

echo === Configuring (first run downloads JUCE, takes a few minutes) ===
cmake -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 goto :fail

echo === Building Release ===
cmake --build build --config Release --target PraiseTune_VST3
if errorlevel 1 goto :fail

set "OUT=build\PraiseTune_artefacts\Release\VST3\PraiseTune.vst3"
set "DEST=%CommonProgramFiles%\VST3"

echo === Installing to %DEST% ===
xcopy /E /I /Y "%OUT%" "%DEST%\PraiseTune.vst3" >nul
if errorlevel 1 (
    echo.
    echo Could not copy automatically - right-click build_windows.bat and choose
    echo "Run as administrator", or copy this folder by hand:
    echo   %CD%\%OUT%
    echo into:
    echo   %DEST%
    pause
    exit /b 1
)

echo.
echo Done! PraiseTune.vst3 is in %DEST%
echo In FL Studio: Options ^> Manage plugins ^> Find plugins, then look for "PraiseTune".
pause
exit /b 0

:fail
echo.
echo Build failed - see the messages above.
pause
exit /b 1
