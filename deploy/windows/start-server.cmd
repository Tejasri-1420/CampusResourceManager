@echo off
rem deploy/windows/start-server.cmd - double-click to start the server.
rem It runs start-server.ps1 from the same folder; close the window to stop it.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0start-server.ps1" %*
pause
