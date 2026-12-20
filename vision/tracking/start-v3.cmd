@echo off
setlocal
cd /d "%~dp0" || exit /b 1
"..\..\..\.gpu-venv\Scripts\python.exe" -B track.py --camera 0
pause
