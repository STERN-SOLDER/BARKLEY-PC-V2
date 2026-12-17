@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0sync_time.ps1" -Port "%~1"
pause
