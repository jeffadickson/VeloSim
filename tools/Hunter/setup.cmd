@echo off
rem Sets up Hunter on this PC. Double-click it. It shows what is missing and asks before it installs anything.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0setup.ps1" %*
pause
