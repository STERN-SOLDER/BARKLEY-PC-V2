@echo off
setlocal
set "STERN_COM=%~1"
set "STERN_BAUD=%~2"
if not defined STERN_BAUD set "STERN_BAUD=2000000"
set "STERN_PORT_ARGS="
if defined STERN_COM set "STERN_PORT_ARGS=--port "%STERN_COM%""
set "STERN_PY=%USERPROFILE%\.platformio\penv\Scripts\python.exe"
set "STERN_ESPTOOL=%USERPROFILE%\.platformio\packages\tool-esptoolpy\esptool.py"
if not exist "%STERN_PY%" (
 echo PlatformIO Python was not found. Use pio run -e barkley_s3 -t upload from the project instead.
 pause
 exit /b 1
)
if not exist "%STERN_ESPTOOL%" (
 echo The PlatformIO esptool package was not found. Use pio run -e barkley_s3 -t upload instead.
 pause
 exit /b 1
)
echo Close PuTTY and the PC clock companion before flashing.
"%STERN_PY%" "%~dp0flash_fast.py" --bpc-esptool "%STERN_ESPTOOL%" --chip esp32s3 %STERN_PORT_ARGS% --baud %STERN_BAUD% --before default_reset --after hard_reset write_flash --flash_mode dout --flash_freq 80m --flash_size 32MB 0x0 "%~dp0bootloader.bin" 0x8000 "%~dp0partitions.bin" 0xe000 "%~dp0boot_app0.bin" 0x10000 "%~dp0stern_os.bin" 0x810000 "%~dp0converter_assets.bin"
set "STERN_RESULT=%ERRORLEVEL%"
pause
exit /b %STERN_RESULT%
