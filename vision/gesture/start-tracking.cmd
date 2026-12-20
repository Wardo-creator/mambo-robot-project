@echo off
setlocal
cd /d "%~dp0" || exit /b 1
set "ROOT=..\..\.."
"%ROOT%\.gpu-venv\Scripts\python.exe" target_tracking.py --model "%ROOT%\person-seg-data\runs\pilot\weights\best.pt" --camera 0 --device 0
pause
