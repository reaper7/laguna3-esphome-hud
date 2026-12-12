@echo off
setlocal EnableDelayedExpansion
title ESPHome Portable CLI Builder - Laguna JC3248W535

REM Use directory where this .bat file is located (portable across PCs)
set "PROJECT_DIR=%~dp0"
if "%PROJECT_DIR:~-1%"=="\" set "PROJECT_DIR=%PROJECT_DIR:~0,-1%"
set "YAML_FILE=laguna-jc3248w535.yaml"
set "ESPHOME_EXE="

REM 1. Check standard ESPHome Device Builder location for current user
if exist "%LOCALAPPDATA%\io.esphome.builder\python\Scripts\esphome.exe" (
    set "ESPHOME_EXE=%LOCALAPPDATA%\io.esphome.builder\python\Scripts\esphome.exe"
    goto :found_exe
)

REM 2. Check global PATH (standard pip / venv installation)
for /f "delims=" %%F in ('where esphome.exe 2^> nul') do (
    set "ESPHOME_EXE=%%F"
    goto :found_exe
)

REM 3. Fallback search inside LOCALAPPDATA
for /f "delims=" %%F in ('dir /b /s "%LOCALAPPDATA%\esphome.exe" 2^> nul') do (
    set "ESPHOME_EXE=%%F"
    goto :found_exe
)

:found_exe
if "%ESPHOME_EXE%"=="" (
    echo [ERROR] ESPHome executable not found!
    echo Please install ESPHome Device Builder or Python ESPHome package.
    pause
    exit /b 1
)

REM Configure PATH for Scripts and Python root
for %%I in ("%ESPHOME_EXE%") do set "ESPHOME_SCRIPTS=%%~dpI"
if "%ESPHOME_SCRIPTS:~-1%"=="\" set "ESPHOME_SCRIPTS=%ESPHOME_SCRIPTS:~0,-1%"
for %%I in ("%ESPHOME_SCRIPTS%") do set "ESPHOME_PYTHON=%%~dpI"
set "PATH=%ESPHOME_SCRIPTS%;%ESPHOME_PYTHON%;%PATH%"

REM Reuse existing C:\esphb cache if present, otherwise use default PlatformIO dir
if exist "C:\esphb" (
    set "PLATFORMIO_CORE_DIR=C:\esphb"
)

cd /d "%PROJECT_DIR%"
if not exist "%YAML_FILE%" (
    echo [ERROR] Configuration file not found: %PROJECT_DIR%\%YAML_FILE%
    echo Place this .bat file in the same folder as %YAML_FILE%.
    pause
    exit /b 1
)

:menu
cls
echo ============================================================================
echo   ESPHome Portable CLI Builder - Renault Laguna III Cockpit (JC3248W535C)
echo   Project: %PROJECT_DIR%\%YAML_FILE%
echo   Engine:  %ESPHOME_EXE%
echo ============================================================================
echo.
echo   [1] COMPILE ONLY       (build firmware .bin without USB device)
echo   [2] COMPILE ^& FLASH    (build + upload via USB + serial logs)
echo   [3] CLEAN BUILD FILES  (clear .esphome build cache)
echo   [0] EXIT
echo.
set /p "CHOICE=Select option [1-3, 0]: "

if "%CHOICE%"=="1" goto :do_compile
if "%CHOICE%"=="2" goto :do_run
if "%CHOICE%"=="3" goto :do_clean
if "%CHOICE%"=="0" exit /b 0
goto :menu

:do_compile
echo.
echo [INFO] Compiling %YAML_FILE%...
echo.
"%ESPHOME_EXE%" compile "%YAML_FILE%"
echo.
if %ERRORLEVEL% EQU 0 (
    echo [OK] Build succeeded!
    echo Firmware binary location:
    echo %PROJECT_DIR%\.esphome\build\laguna-jc3248w535\.pioenvs\laguna-jc3248w535\firmware.bin
) else (
    echo [ERROR] Build failed with exit code %ERRORLEVEL%.
)
echo.
pause
goto :menu

:do_run
echo.
echo [INFO] Compiling and flashing via USB...
echo.
"%ESPHOME_EXE%" run "%YAML_FILE%"
echo.
pause
goto :menu

:do_clean
echo.
echo [INFO] Cleaning build cache...
"%ESPHOME_EXE%" clean "%YAML_FILE%"
echo [OK] Cleaned.
echo.
pause
goto :menu
