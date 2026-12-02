@echo off
setlocal EnableExtensions EnableDelayedExpansion
title ESP32 DualMotor Controller - Setup

rem ============================================================
rem  setup.bat - one-click software setup, build and upload.
rem  Safe to run repeatedly. Does NOT modify config.h.
rem
rem  Optional overrides:
rem    set ARDUINO_CLI_PATH=C:\path\to\arduino-cli.exe
rem    set ESP32_FQBN=esp32-bluepad32:esp32:esp32
rem    setup.bat -Port COM3       (skip automatic port detection)
rem ============================================================

set "FQBN=esp32-bluepad32:esp32:esp32"
if defined ESP32_FQBN set "FQBN=%ESP32_FQBN%"
set "BP_CORE=esp32-bluepad32:esp32"
set "BP_VERSION=4.1.0"
set "ESP_CORE=esp32:esp32"
set "SERVO_LIB=ESP32Servo"
set "SERVO_VERSION=3.2.1"
set "BUILD_DIR=build"
set "TMP_PREFIX=esp32_setup_"
set "PF86=%ProgramFiles(x86)%"
set "CLI="

echo ============================================================
echo  ESP32 DualMotor Controller - setup
echo ============================================================
echo.

rem ---------- 1. Locate arduino-cli (portable discovery) ----------
call :find_cli
if not defined CLI goto :no_cli
echo [OK] arduino-cli: !CLI!
echo.

rem ---------- 2. Board manager index URLs ----------
set "URL1=https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json"
set "URL2=https://raw.githubusercontent.com/ricardoquesada/esp32-arduino-lib-builder/master/bluepad32_files/package_esp32_bluepad32_index.json"
set "CFGDUMP=%TEMP%\%TMP_PREFIX%cfg.txt"
"!CLI!" config dump > "!CFGDUMP!" 2>&1
if errorlevel 1 goto :cli_fail

findstr /C:"%URL1%" "!CFGDUMP!" >nul
if errorlevel 1 (
    "!CLI!" config add board_manager.additional_urls "%URL1%"
    if errorlevel 1 goto :cli_fail
    echo [OK] Added ESP32 board index URL
) else (
    echo [OK] ESP32 board index URL already configured
)

findstr /C:"%URL2%" "!CFGDUMP!" >nul
if errorlevel 1 (
    "!CLI!" config add board_manager.additional_urls "%URL2%"
    if errorlevel 1 goto :cli_fail
    echo [OK] Added Bluepad32 board index URL
) else (
    echo [OK] Bluepad32 board index URL already configured
)
echo.

rem ---------- 3. Cores ----------
echo [*] Updating board index...
"!CLI!" core update-index
if errorlevel 1 (
    echo [WARN] Could not update the board index ^(offline?^).
    echo         Continuing with locally cached packages...
)

set "CORELIST=%TEMP%\%TMP_PREFIX%cores.txt"
"!CLI!" core list > "!CORELIST!" 2>&1
if errorlevel 1 goto :cli_fail

set "BP_VER="
for /f "tokens=1,2" %%a in ('findstr /C:"%BP_CORE%" "!CORELIST!"') do (
    if not defined BP_VER set "BP_VER=%%b"
)
if not "%BP_VER%"=="%BP_VERSION%" (
    echo [*] Installing %BP_CORE%@%BP_VERSION% ...
    "!CLI!" core install %BP_CORE%@%BP_VERSION%
    if errorlevel 1 goto :cli_fail
    echo [OK] Bluepad32 core ready
) else (
    echo [OK] Bluepad32 core !BP_VER! already installed
)

set "ESPV="
for /f "tokens=1,2" %%a in ('findstr /C:"%ESP_CORE%" "!CORELIST!"') do (
    if not defined ESPV set "ESPV=%%b"
)
if not defined ESPV (
    echo [*] Installing %ESP_CORE% ...
    "!CLI!" core install %ESP_CORE%
    if errorlevel 1 goto :cli_fail
    echo [OK] ESP32 core ready
) else (
    echo [OK] ESP32 core !ESPV! already installed
)
echo.

rem ---------- 4. Libraries ----------
set "LIBLIST=%TEMP%\%TMP_PREFIX%libs.txt"
"!CLI!" lib list > "!LIBLIST!" 2>&1
if errorlevel 1 goto :cli_fail

set "SERVO_VER="
for /f "tokens=1,2" %%a in ('findstr /C:"%SERVO_LIB%" "!LIBLIST!"') do (
    if not defined SERVO_VER set "SERVO_VER=%%b"
)
if not "%SERVO_VER%"=="%SERVO_VERSION%" (
    echo [*] Installing %SERVO_LIB%@%SERVO_VERSION% ...
    "!CLI!" lib install %SERVO_LIB%@%SERVO_VERSION%
    if errorlevel 1 goto :cli_fail
    echo [OK] ESP32Servo ready
) else (
    echo [OK] ESP32Servo !SERVO_VER! already installed
)

findstr /C:"Bluepad32_ESP32" "!LIBLIST!" >nul
if errorlevel 1 (
    echo [WARN] Bluepad32_ESP32 was not found in the library list.
    echo         If Bluepad32.h is missing, reinstall the bluepad32 core.
) else (
    echo [OK] Bluepad32_ESP32 present
)
echo.

rem ---------- 5. config.h check (READ ONLY - never modified) ----------
set "CFG=%~dp0config.h"
if not exist "!CFG!" (
    echo [ERROR] config.h not found next to setup.bat
    goto :failure
)
findstr /C:"vivo X90" "!CFG!" >nul
if not errorlevel 1 (
    echo [WARN] config.h still has the default Wi-Fi SSID "vivo X90".
    echo         Edit WIFI_SSID / WIFI_PASSWORD in config.h yourself.
    echo         ESP32 only supports 2.4 GHz Wi-Fi.
) else (
    echo [OK] Wi-Fi SSID is not the default value
)
findstr /C:"248163264128256" "!CFG!" >nul
if not errorlevel 1 (
    echo [WARN] config.h still has the default Wi-Fi password.
)
echo [INFO] GPIO pins and servo angles in config.h are unverified;
echo         check them against your actual wiring.
echo.

rem ---------- 6. Compile ----------
echo [*] Compiling sketch...
if exist "%BUILD_DIR%" rmdir /s /q "%BUILD_DIR%"
"!CLI!" compile --fqbn %FQBN% --output-dir "%BUILD_DIR%" .
if errorlevel 1 (
    echo [ERROR] Compilation failed - see messages above.
    goto :failure
)
echo [OK] Compilation succeeded.
if exist "%BUILD_DIR%" rmdir /s /q "%BUILD_DIR%"
echo.

rem ---------- 7. Upload ----------
set "PORT="
if /i "%~1"=="-Port" set "PORT=%~2"
if not defined PORT if not "%~1"=="" set "PORT=%~1"

if not defined PORT (
    set "PORTS=%TEMP%\%TMP_PREFIX%ports.txt"
    "!CLI!" board list > "!PORTS!" 2>&1
    if errorlevel 1 goto :cli_fail
    set "PORT_COUNT=0"
    for /f "tokens=1" %%p in ('findstr /R /C:"COM[0-9][0-9]*" "!PORTS!"') do (
        set /a PORT_COUNT+=1
        set "PORT!PORT_COUNT!=%%p"
    )
    if !PORT_COUNT! EQU 0 (
        echo [WARN] No serial port found. Check USB data cable and
        echo         CH340/CP210x driver. Upload skipped.
        echo         Re-run with: setup.bat -Port COM3
        goto :success
    )
    if !PORT_COUNT! EQU 1 (
        set "PORT=!PORT1!"
    ) else (
        echo [WARN] Multiple serial ports found:
        for /L %%i in (1,1,!PORT_COUNT!) do echo         !PORT%%i!
        echo         Re-run with: setup.bat -Port COMx
        goto :success
    )
)

echo [*] Uploading to !PORT! ...
"!CLI!" upload -p "!PORT!" --fqbn %FQBN% .
if errorlevel 1 (
    echo [ERROR] Upload failed. Try holding BOOT on the board,
    echo         check the cable/driver, and close other programs
    echo         that may be using the port.
    goto :failure
)
echo [OK] Upload finished. Serial Monitor: 115200 baud.
echo.

goto :success

rem ================= subroutines / handlers =================

:find_cli
set "CLI="
if defined ARDUINO_CLI_PATH (
    if exist "%ARDUINO_CLI_PATH%" (
        set "CLI=%ARDUINO_CLI_PATH%"
        goto :eof
    )
)
for /f "delims=" %%P in ('where arduino-cli 2^>nul') do (
    if not defined CLI set "CLI=%%P"
)
if defined CLI goto :eof

rem Bounded guesses only - no recursive search of the whole C: drive.
call :probe "%LOCALAPPDATA%\Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
if defined CLI goto :eof
call :probe "%ProgramFiles%\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
if defined CLI goto :eof
call :probe "%ProgramFiles%\Arduino\arduino-cli.exe"
if defined CLI goto :eof
call :probe "%PF86%\Arduino\arduino-cli.exe"
if defined CLI goto :eof

for /d %%D in ("%LOCALAPPDATA%\Programs\*Arduino*" "%ProgramFiles%\*Arduino*") do (
    call :probe "%%~D\resources\app\lib\backend\resources\arduino-cli.exe"
    if not defined CLI call :probe "%%~D\arduino-cli.exe"
)
if defined CLI goto :eof

if defined PF86 (
    for /d %%D in ("%PF86%\*Arduino*") do (
        call :probe "%%~D\arduino-cli.exe"
    )
)
goto :eof

:probe
if not defined CLI (
    if exist %1 set "CLI=%~1"
)
goto :eof

:no_cli
echo [ERROR] arduino-cli.exe was not found.
echo         Options:
echo           1) set ARDUINO_CLI_PATH=C:\path\to\arduino-cli.exe
echo           2) add arduino-cli.exe to your PATH
echo           3) install Arduino IDE 2.x
goto :failure

:cli_fail
echo [ERROR] An arduino-cli command failed. See output above.
goto :failure

:success
set "EXITCODE=0"
goto :cleanup

:failure
set "EXITCODE=1"
goto :cleanup

:cleanup
del /q "%TEMP%\%TMP_PREFIX%cfg.txt" "%TEMP%\%TMP_PREFIX%cores.txt" "%TEMP%\%TMP_PREFIX%libs.txt" "%TEMP%\%TMP_PREFIX%ports.txt" >nul 2>&1
endlocal & exit /b %EXITCODE%
