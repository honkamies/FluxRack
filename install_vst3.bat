@echo off
echo Installing FluxRack.vst3 to C:\Program Files\Common Files\VST3 ...
if not exist "C:\Program Files\Common Files\VST3" mkdir "C:\Program Files\Common Files\VST3"
xcopy /E /I /Y "%~dp0dist\FluxRack.vst3" "C:\Program Files\Common Files\VST3\FluxRack.vst3"
if %errorlevel% equ 0 (
    echo.
    echo [SUCCESS] FluxRack.vst3 installed! Open your DAW and rescan VST3 plugins.
) else (
    echo.
    echo [ERROR] Please right-click install_vst3.bat and choose "Run as administrator".
)
pause
